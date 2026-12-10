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

#ifndef GRVL_SOFTWARE_COMPOSITOR_H_
#define GRVL_SOFTWARE_COMPOSITOR_H_

#include <deque>
#include <grvl/render/Compositor.h>
#include <grvl/render/SoftwareRasterizerState.h>
#include <memory>
#include <variant>
#include <vector>

namespace grvl {
    class SoftwareCompositor final : public Compositor {
    public:
        SoftwareCompositor(uint32_t width, uint32_t height, Format format);
        SoftwareCompositor(uint32_t width, uint32_t height, Format format, std::array<uint8_t*, 2> framebuffers);

        [[nodiscard]] std::unique_ptr<RasterizerState> CreateState(
            uint32_t x, uint32_t y, uint32_t width, uint32_t height, Format format) override
        {
            return std::make_unique<SoftwareRasterizerState>(x, y, width, height, format);
        }

        [[nodiscard]] std::unique_ptr<RasterizerState> CreateState(
            uint32_t x, uint32_t y, const ImageContent& image, uint32_t frame) override
        {
            return std::make_unique<SoftwareRasterizerState>(x, y, image, frame);
        }

        [[nodiscard]] std::unique_ptr<RasterizerState> CreateState(
            uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color) override
        {
            return std::make_unique<SoftwareRasterizerState>(x, y, width, height, color);
        }

        void Enqueue(const RasterizerState& state) override;
        void EnqueueDrawingBound(const DrawingBound& bound) override;
        void EnqueueDrawingBoundPop() override;
        void EnqueueOpacityLayer(const DrawingBound& bound) override;
        void EnqueueOpacityLayerEnd(float opacity) override;
        void WaitForQueue() override;
        [[nodiscard]] Painter& GetFramebufferPainter() override;

        Format GetMainFormat() const override
        {
            return format;
        }

        Vec2i32 GetSize() const override
        {
            return { width, height };
        }

        void FinishFrame() override;

        [[nodiscard]] std::string GetDebugString() const override;

        /// Rotate the displayed frame by 90 degrees. The frame is drawn unrotated, at the size the compositor was
        /// made with, and rotated into the framebuffer at the end of the frame: logical (x, y) is stored at
        /// (width - 1 - x) * height + y, so the framebuffer is `height` pixels wide.
        void SetRotation(bool rot) override;
        [[nodiscard]] bool IsRotated() const override
        {
            return rotated;
        }

        [[nodiscard]] uint8_t* GetFramebufferPointer(size_t index = 0) const
        {
            if(auto* ptr_arr = std::get_if<std::array<uint8_t*, 2>>(&framebuffers)) {
                return ptr_arr->at(index);
            } else if(auto* uptr_arr = std::get_if<std::array<std::unique_ptr<uint8_t[]>, 2>>(&framebuffers)) {
                return uptr_arr->at(index).get();
            } else {
                return nullptr;
            }
        }

    private:
        using DrawingBoundPop = std::monostate;
        struct OpacityLayerStart {
            DrawingBound bound;
        };
        struct OpacityLayerEnd {
            float opacity;
        };
        using QueueItem = std::variant<
            std::reference_wrapper<const RasterizerState>,
            DrawingBound,
            DrawingBoundPop,
            OpacityLayerStart,
            OpacityLayerEnd>;

        [[nodiscard]] uint8_t* GetDrawBuffer() const;
        void RotateIntoFramebuffer();

        void ProcessQueueItem();
        void ProcessRasterizerState(const RasterizerState& state);
        void StartOpacityLayer(const DrawingBound& bound);
        void EndOpacityLayer(float opacity);
        void ResetBoundsStack();
        [[nodiscard]] const DrawingBound& BoundsStackTop() const;

        std::deque<QueueItem> queue;
        std::stack<DrawingBound> boundsStack;
        int32_t width {}, height {};
        Format format {};
        std::variant< // The framebuffers are either
            std::array<std::unique_ptr<uint8_t[]>, 2>, // owned
            std::array<uint8_t*, 2>> // or not owned.
            framebuffers { std::array<uint8_t*, 2> {} };
        std::unique_ptr<SoftwareRasterizer> framebufferPainter { nullptr };
        std::vector<uint32_t> blendRow; // A row of a semi-transparent single color state
        bool rotated { false };
        std::unique_ptr<uint8_t[]> unrotatedBuffer; // What is drawn when rotated

        // Area that the states queued in the opacity layer starting at the front of the queue can draw on
        DrawingBound OpacityLayerDrawnArea() const;

        struct OpacityLayer {
            DrawingBound bound; // the part of the screen it covers that anything is drawn on
            std::vector<uint8_t> background; // What was drawn under the layer before it
        };
        // The open layers come first. Kept (not freed) when layers end, to not allocate on every frame of a fade.
        std::vector<OpacityLayer> layers;
        size_t openLayers { 0 };
    };
} // namespace grvl

#endif // GRVL_SOFTWARE_COMPOSITOR_H_
