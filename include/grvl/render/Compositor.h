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

#ifndef GRVL_COMPOSITOR_H_
#define GRVL_COMPOSITOR_H_

#include <algorithm>
#include <grvl/Format.h>
#include <grvl/render/RasterizerState.h>
#include <memory>

namespace grvl {
    /**
     * Compositor has a queue of rasterizer states and composes them. Manages the final buffer(s).
     */
    class Compositor {
    public:
        struct DrawingBound { // TODO: Unify with Painter's DrawingBound structure.
            int32_t startX { 0 };
            int32_t startY { 0 };
            int32_t endX { 0 };
            int32_t endY { 0 };

            int32_t Width() const { return endX - startX; }
            int32_t Height() const { return endY - startY; }
            [[nodiscard]] bool Valid() const { return Width() >= 0 && Height() >= 0; }

            bool operator==(const DrawingBound& r) const
            {
                return (startX == r.startX) && (startY == r.startY) && (endX == r.endX)
                    && (endY == r.endY);
            }

            bool operator!=(const DrawingBound& r) const { return !(*this == r); }

            DrawingBound intersection(const DrawingBound& other) const
            {
                return {
                    .startX = std::max(this->startX, other.startX),
                    .startY = std::max(this->startY, other.startY),
                    .endX = std::min(this->endX, other.endX),
                    .endY = std::min(this->endY, other.endY)
                };
            }
        };

        struct Vec2i32 { // TODO: Unify with Painter's Vec2 structure.
            int32_t x;
            int32_t y;
        };

        virtual ~Compositor() { };

        [[nodiscard]] virtual std::unique_ptr<RasterizerState> CreateState(
            uint32_t x, uint32_t y, uint32_t width, uint32_t height, Format format)
            = 0;
        [[nodiscard]] virtual std::unique_ptr<RasterizerState> CreateState(
            uint32_t x, uint32_t y, const ImageContent& image, uint32_t frame = 0)
            = 0;
        [[nodiscard]] virtual std::unique_ptr<RasterizerState> CreateState(
            uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color)
            = 0;
        /// Queue a state to be drawn by WaitForQueue(). Only a reference is queued: the state is read when the queue
        /// is drawn, so it must stay alive and unchanged until then. Don't destroy or replace a state already queued
        /// this frame, and don't queue one state twice at different positions, as both would be drawn at the last.
        virtual void Enqueue(const RasterizerState& state) = 0;
        virtual void EnqueueDrawingBound(const DrawingBound& bound) = 0;
        virtual void EnqueueDrawingBoundPop() = 0;

        /// Starts a group of the states queued until the matching EnqueueOpacityLayerEnd(), blended as a whole over
        /// what was drawn before it with an opacity: overlapping states of the group don't show through each other.
        /// The group is clipped to the given rectangle (and the current drawing bound). Layers can be nested.
        /// A compositor that doesn't implement layers draws the group opaque.
        virtual void EnqueueOpacityLayer(const DrawingBound& bound)
        {
            EnqueueDrawingBound(bound);
        }

        /// Ends the group started by the last EnqueueOpacityLayer(), blending it with the given opacity (0.0 - nothing
        /// of it shows, 1.0 - opaque).
        virtual void EnqueueOpacityLayerEnd(float opacity)
        {
            EnqueueDrawingBoundPop();
        }

        virtual void WaitForQueue() = 0;
        virtual void FinishFrame() = 0;
        [[nodiscard]] virtual Painter& GetFramebufferPainter() = 0;
        virtual Format GetMainFormat() const = 0;
        virtual Vec2i32 GetSize() const = 0;
        [[nodiscard]] virtual std::string GetDebugString() const = 0;
        [[nodiscard]] virtual bool IsRotated() const { return false; }
        virtual void SetRotation(bool rot) { }

        void InhibitInactivityThrottling()
        {
            inhibitionRequested = true;
        }

        [[nodiscard]] bool InhibitionRequested() const
        {
            return inhibitionRequested;
        }

        void ClearInactivityInhibition()
        {
            inhibitionRequested = false;
        }

    private:
        bool inhibitionRequested { false };
    };
} // namespace grvl

#endif // GRVL_COMPOSITOR_H_
