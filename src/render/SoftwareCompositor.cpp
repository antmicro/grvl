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

#include <grvl/grvl.h>
#include <grvl/render/SoftwareCompositor.h>
#include <grvl/render/SoftwareRasterizer.h>
#include <grvl/render/SoftwareRasterizerState.h>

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
        queue.push(state);
    }

    void SoftwareCompositor::EnqueueDrawingBound(const DrawingBound& bound)
    {
        queue.push(bound);
    }

    void SoftwareCompositor::EnqueueDrawingBoundPop()
    {
        queue.push(DrawingBoundPop {});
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
        }

        queue.pop();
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
