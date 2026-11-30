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

#include "Compositor.h"
#include "SoftwareRasterizerState.h"
#include <memory>
#include <stack>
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
        void Invalidate(const DrawingBound& bound) override;
        void InvalidateAll() override;

        [[nodiscard]] std::string GetDebugString() const override;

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
        using QueueItem = std::variant<
            std::reference_wrapper<const RasterizerState>,
            DrawingBound,
            DrawingBoundPop>;

        // What a queued state puts on the screen, compared between frames to find
        // the damaged areas.
        struct DrawRecord {
            DrawingBound bound; // on-screen area, after clipping
            int32_t x, y; // position of the state
            uint64_t content; // color, pointer to read-only pixels or ID of the state
            uint32_t version;
            uint8_t kind;

            bool operator==(const DrawRecord& r) const
            {
                return bound == r.bound && x == r.x && y == r.y && content == r.content
                    && version == r.version && kind == r.kind;
            }
        };

        void ProcessQueueItem(const QueueItem& item);
        [[nodiscard]] size_t FindLastOpaqueCover(const DrawingBound& area);
        [[nodiscard]] static bool IsOpaque(const RasterizerState& state);
        void ProcessRasterizerState(const RasterizerState& state);
        void ResetBoundsStack(const DrawingBound& bound);
        void ResetBoundsStack();
        [[nodiscard]] const DrawingBound& BoundsStackTop() const;
        [[nodiscard]] DrawingBound Screen() const { return { 0, 0, width, height }; }

        void CollectRecords();
        bool FindDamage(std::vector<DrawingBound>& damage) const;
        static void MergeBounds(std::vector<DrawingBound>& bounds);

        std::vector<QueueItem> queue;
        std::stack<DrawingBound> boundsStack;

        std::vector<DrawRecord> records, previousRecords;
        // Damage of the previous frame (vs. the one before it). The buffer being drawn
        // holds the frame before the previous one, so it needs to be redrawn too.
        std::vector<DrawingBound> previousDamage;
        // Damage reported with Invalidate() for the current frame.
        std::vector<DrawingBound> externalDamage;
        // Frames to fully redraw, while the contents of the buffers are unknown.
        int fullRedraws { 2 };
        // Statistics of the last frame, for the debug string.
        size_t redrawnPixels { 0 };
        size_t redrawnAreas { 0 };
        int32_t width {}, height {};
        Format format {};
        std::variant< // The framebuffers are either
            std::array<std::unique_ptr<uint8_t[]>, 2>, // owned
            std::array<uint8_t*, 2>> // or not owned.
            framebuffers { std::array<uint8_t*, 2> {} };
        std::unique_ptr<SoftwareRasterizer> framebufferPainter { nullptr };
    };
} // namespace grvl

#endif // GRVL_SOFTWARE_COMPOSITOR_H_
