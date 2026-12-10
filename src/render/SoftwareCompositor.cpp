// Copyright 2026 Antmicro <antmicro.com>
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#include <grvl/ImageContent.h>
#include <grvl/grvl.h>
#include <grvl/render/SoftwareCompositor.h>
#include <grvl/render/SoftwareRasterizer.h>
#include <grvl/render/SoftwareRasterizerState.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace grvl {
    SoftwareCompositor::SoftwareCompositor(uint32_t width, uint32_t height, Format format)
        : width(width)
        , height(height)
        , format(format)
    {
        const size_t fbSize = static_cast<size_t>(GetFormatStride(format)) * width * height;

        framebuffers = std::array<std::unique_ptr<uint8_t[]>, 2> {
            std::make_unique<uint8_t[]>(fbSize),
            std::make_unique<uint8_t[]>(fbSize)
        };
    }

    SoftwareCompositor::SoftwareCompositor(uint32_t width, uint32_t height, Format format,
                                           std::array<uint8_t*, 2> framebuffers)
        : width(width)
        , height(height)
        , format(format)
        , framebuffers(framebuffers)
    {
    }

    void SoftwareCompositor::Enqueue(const RasterizerState& state)
    {
        queue.push_back(state);
    }

    void SoftwareCompositor::EnqueueDrawingBound(const DrawingBound& bound)
    {
        queue.push_back(bound);
    }

    void SoftwareCompositor::EnqueueDrawingBoundPop()
    {
        queue.push_back(DrawingBoundPop {});
    }

    void SoftwareCompositor::EnqueueOpacityLayer(const DrawingBound& bound)
    {
        queue.push_back(OpacityLayerStart { bound });
    }

    void SoftwareCompositor::EnqueueOpacityLayerEnd(float opacity)
    {
        queue.push_back(OpacityLayerEnd { opacity });
    }

    void SoftwareCompositor::WaitForQueue()
    {
        while(!boundsStack.empty()) {
            boundsStack.pop();
        }
        boundsStack.push({ 0, 0, width, height });

        while(!queue.empty()) {
            ProcessQueueItem();
        }
    }

    [[nodiscard]] Painter& SoftwareCompositor::GetFramebufferPainter()
    {
        if(framebufferPainter == nullptr) {
            framebufferPainter = std::make_unique<SoftwareRasterizer>();
        }
        framebufferPainter->AssignBuffer(GetDrawBuffer(), format);
        framebufferPainter->SetDisplaySize(width, height);
        return *framebufferPainter;
    }

    void SoftwareCompositor::SetRotation(bool rot)
    {
        rotated = rot;
        if(rotated && unrotatedBuffer == nullptr) {
            unrotatedBuffer = std::make_unique<uint8_t[]>(static_cast<size_t>(GetFormatStride(format)) * width * height);
        } else if(!rotated) {
            unrotatedBuffer.reset();
        }
    }

    uint8_t* SoftwareCompositor::GetDrawBuffer() const
    {
        return rotated ? unrotatedBuffer.get() : GetFramebufferPointer(0);
    }

    void SoftwareCompositor::RotateIntoFramebuffer()
    {
        const size_t stride = GetFormatStride(format);
        const uint8_t* in = unrotatedBuffer.get();
        uint8_t* out = GetFramebufferPointer(0);

        for(int32_t y = 0; y < height; ++y) {
            for(int32_t x = 0; x < width; ++x) {
                std::memcpy(out + (static_cast<size_t>(width - 1 - x) * height + y) * stride,
                            in + (static_cast<size_t>(y) * width + x) * stride, stride);
            }
        }
    }

    void SoftwareCompositor::FinishFrame()
    {
        ResetBoundsStack();

        if(rotated) {
            RotateIntoFramebuffer();
        }

        if(grvl::Callbacks()->wait_for_vsync) {
            grvl::Callbacks()->wait_for_vsync();
        }

        grvl::Callbacks()->set_layer_pointer(reinterpret_cast<uintptr_t>(GetFramebufferPointer(0)));
        std::visit([](auto& arr) { std::swap(arr[0], arr[1]); }, framebuffers);

        if(grvl::Callbacks()->flipping_completed) {
            grvl::Callbacks()->flipping_completed();
        }
    }

    [[nodiscard]] std::string SoftwareCompositor::GetDebugString() const
    {
        return "Software Compositor";
    }

    void SoftwareCompositor::ProcessQueueItem()
    {
        const QueueItem& item { queue.front() };

        if(std::holds_alternative<DrawingBound>(item)) {
            if(boundsStack.empty()) {
                assert(false && "Bounds stack is empty when it should not be.");
                ResetBoundsStack();
            }
            boundsStack.push(boundsStack.top().intersection(std::get<DrawingBound>(item)));
        } else if(std::holds_alternative<DrawingBoundPop>(item)) {
            if(!boundsStack.empty()) {
                boundsStack.pop();
            } else {
                assert(false && "Tried to pop bounds stack when its empty.");
            }
        } else if(std::holds_alternative<std::reference_wrapper<const RasterizerState>>(item)) {
            ProcessRasterizerState(std::get<std::reference_wrapper<const RasterizerState>>(item));
        } else if(std::holds_alternative<OpacityLayerStart>(item)) {
            StartOpacityLayer(std::get<OpacityLayerStart>(item).bound);
        } else if(std::holds_alternative<OpacityLayerEnd>(item)) {
            EndOpacityLayer(std::get<OpacityLayerEnd>(item).opacity);
        }

        queue.pop_front();
    }

    void SoftwareCompositor::ProcessRasterizerState(const RasterizerState& state)
    {
        const auto& swState = dynamic_cast<const SoftwareRasterizerState&>(state);

        if(swState.GetWidth() <= 0 || swState.GetHeight() <= 0) {
            return;
        }

        const DrawingBound stateBounds {
            .startX = swState.GetX(),
            .startY = swState.GetY(),
            .endX = swState.GetX() + swState.GetWidth(),
            .endY = swState.GetY() + swState.GetHeight()
        };
        const DrawingBound curBounds = BoundsStackTop().intersection(stateBounds);
        if(!curBounds.Valid()) {
            return;
        }

        const uintptr_t outPositionOffset = (curBounds.startY * width + curBounds.startX) * GetFormatStride(format);
        const uintptr_t inPositionOffset = ((curBounds.startY - swState.GetY()) * swState.GetWidth() + curBounds.startX - swState.GetX()) * GetFormatStride(swState.GetFormat());

        if(swState.IsSingleColor() && (swState.GetSingleColor() >> 24) == 0) {
            return;
        }

        if(swState.IsSingleColor() && (swState.GetSingleColor() >> 24) != 0xFF) {
            // The fill callback can't blend, so blend a row of the color line by line
            blendRow.assign(curBounds.Width(), swState.GetSingleColor());
            for(int32_t row = 0; row < curBounds.Height(); ++row) {
                const uintptr_t out = reinterpret_cast<uintptr_t>(GetDrawBuffer()) + outPositionOffset
                    + static_cast<uintptr_t>(row) * width * GetFormatStride(format);
                grvl::Callbacks()->blit(
                    reinterpret_cast<uintptr_t>(blendRow.data()), out, out,
                    curBounds.Width(), 1, 0, 0, 0,
                    Format::ARGB8888, format, format, 0);
            }
        } else if(swState.IsSingleColor()) {
            grvl::Callbacks()->fill(
                reinterpret_cast<uintptr_t>(GetDrawBuffer()) + outPositionOffset,
                curBounds.Width(),
                curBounds.Height(),
                width - curBounds.Width(),
                swState.GetSingleColor(),
                GetMainFormat());
        } else {
            grvl::Callbacks()->blit(
                reinterpret_cast<uintptr_t>(swState.GetPixelData()) + inPositionOffset,
                GetFormatAlphaChannel(swState.GetFormat()) ? reinterpret_cast<uintptr_t>(GetDrawBuffer()) + outPositionOffset : 0,
                reinterpret_cast<uintptr_t>(GetDrawBuffer()) + outPositionOffset,
                curBounds.Width(),
                curBounds.Height(),
                swState.GetWidth() - curBounds.Width(),
                width - curBounds.Width(),
                width - curBounds.Width(),
                swState.GetFormat(),
                format,
                format,
                0);
        }
    }

    Compositor::DrawingBound SoftwareCompositor::OpacityLayerDrawnArea() const
    {
        // The union of the queued states up to the end of the layer. Their clipping is left out, it can only make
        // what they draw smaller.
        DrawingBound area { 0, 0, 0, 0 };
        bool empty = true;
        int depth = 0;
        for(auto item = queue.begin() + 1; item != queue.end(); ++item) {
            if(std::holds_alternative<OpacityLayerStart>(*item)) {
                depth++;
            } else if(std::holds_alternative<OpacityLayerEnd>(*item)) {
                if(depth-- == 0) {
                    break;
                }
            } else if(std::holds_alternative<std::reference_wrapper<const RasterizerState>>(*item)) {
                const auto* swState = dynamic_cast<const SoftwareRasterizerState*>(
                    &std::get<std::reference_wrapper<const RasterizerState>>(*item).get());
                if(swState == nullptr) {
                    continue;
                }
                const SoftwareRasterizerState& state = *swState;
                if(state.GetWidth() <= 0 || state.GetHeight() <= 0
                   || (state.IsSingleColor() && (state.GetSingleColor() >> 24) == 0)) {
                    continue;
                }
                const DrawingBound stateArea { state.GetX(), state.GetY(), state.GetX() + state.GetWidth(),
                                               state.GetY() + state.GetHeight() };
                if(empty) {
                    area = stateArea;
                    empty = false;
                } else {
                    area = { std::min(area.startX, stateArea.startX), std::min(area.startY, stateArea.startY),
                             std::max(area.endX, stateArea.endX), std::max(area.endY, stateArea.endY) };
                }
            }
        }
        return area;
    }

    void SoftwareCompositor::StartOpacityLayer(const DrawingBound& bound)
    {
        boundsStack.push(BoundsStackTop().intersection(bound));

        if(layers.size() <= openLayers) {
            layers.resize(openLayers + 1);
        }
        OpacityLayer& layer = layers[openLayers++];
        // Nothing changes outside of what the layer's states draw on, so it only needs to be blended there. Often
        // a much smaller area, e.g. for a container larger than its content.
        layer.bound = BoundsStackTop().intersection(OpacityLayerDrawnArea());
        if(!layer.bound.Valid()) {
            layer.background.clear();
            return;
        }

        // keep what is under the layer, to blend the layer with it at its end
        const uint32_t stride = GetFormatStride(format);
        const size_t lineBytes = layer.bound.Width() * stride;
        layer.background.resize(lineBytes * layer.bound.Height());
        const uint8_t* buffer = GetDrawBuffer();
        for(int32_t line = 0; line < layer.bound.Height(); ++line) {
            memcpy(layer.background.data() + line * lineBytes,
                   buffer + ((layer.bound.startY + line) * width + layer.bound.startX) * stride, lineBytes);
        }
    }

    void SoftwareCompositor::EndOpacityLayer(float opacity)
    {
        if(openLayers == 0) {
            Log(ERROR, "An opacity layer ended without starting.");
            return;
        }

        const OpacityLayer& layer = layers[--openLayers];
        // opacity as a 0 - 256 fraction, with 256 meaning opaque
        const uint32_t alpha = static_cast<uint32_t>(std::lround(std::clamp(opacity, 0.0f, 1.0f) * 256.0f));

        if(alpha < 256 && layer.bound.Valid() && !layer.background.empty()) {
            const uint32_t stride = GetFormatStride(format);
            const size_t lineBytes = layer.bound.Width() * stride;
            uint8_t* buffer = GetDrawBuffer();
            // in these formats each byte is a separate 8-bit channel
            const bool byteChannels = format == Format::ARGB8888 || format == Format::XRGB8888
                || format == Format::AXXX8888 || format == Format::RGB888;

            for(int32_t line = 0; line < layer.bound.Height(); ++line) {
                const uint8_t* under = layer.background.data() + line * lineBytes;
                uint8_t* drawn = buffer + ((layer.bound.startY + line) * width + layer.bound.startX) * stride;

                if(byteChannels && stride == 4) {
                    // Two channels at a time: each of them gets 16 bits, enough for a channel times the alpha
                    // (at most 255 * 256). The same results as a byte at a time.
                    for(int32_t pixel = 0; pixel < layer.bound.Width(); ++pixel) {
                        uint32_t top;
                        uint32_t bottom;
                        memcpy(&top, drawn + pixel * 4, 4);
                        memcpy(&bottom, under + pixel * 4, 4);
                        if(top == bottom) {
                            continue;
                        }
                        const uint32_t redBlue
                            = (((top & 0x00FF00FF) * alpha + (bottom & 0x00FF00FF) * (256 - alpha)) >> 8) & 0x00FF00FF;
                        const uint32_t alphaGreen
                            = ((((top >> 8) & 0x00FF00FF) * alpha + ((bottom >> 8) & 0x00FF00FF) * (256 - alpha)) >> 8)
                            & 0x00FF00FF;
                        const uint32_t mixed = redBlue | (alphaGreen << 8);
                        memcpy(drawn + pixel * 4, &mixed, 4);
                    }
                    continue;
                }

                if(byteChannels) {
                    for(size_t i = 0; i < lineBytes; ++i) {
                        drawn[i] = (drawn[i] * alpha + under[i] * (256 - alpha)) >> 8;
                    }
                    continue;
                }

                for(int32_t pixel = 0; pixel < layer.bound.Width(); ++pixel) {
                    const uint32_t top = ConvertPixel(drawn + pixel * stride, format, Format::ARGB8888);
                    const uint32_t bottom = ConvertPixel(under + pixel * stride, format, Format::ARGB8888);
                    uint32_t mixed = 0;
                    for(int shift = 0; shift < 32; shift += 8) {
                        const uint32_t channel
                            = (((top >> shift) & 0xFF) * alpha + ((bottom >> shift) & 0xFF) * (256 - alpha)) >> 8;
                        mixed |= channel << shift;
                    }
                    ConvertPixel(reinterpret_cast<const uint8_t*>(&mixed), drawn + pixel * stride, Format::ARGB8888,
                                 format);
                }
            }
        }

        if(!boundsStack.empty()) {
            boundsStack.pop();
        }
    }

    void SoftwareCompositor::ResetBoundsStack()
    {
        while(!boundsStack.empty()) {
            boundsStack.pop();
        }
        boundsStack.push({ 0, 0, width, height });
    }

    [[nodiscard]] const SoftwareCompositor::DrawingBound& SoftwareCompositor::BoundsStackTop() const
    {
        if(boundsStack.empty()) {
            Log(ERROR, "Tried to retrieve the top of an empty bounds stack.");
            std::abort();
        }

        return boundsStack.top();
    }
} // namespace grvl
