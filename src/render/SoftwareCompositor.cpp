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

#include "SoftwareCompositor.h"
#include "SoftwareRasterizerState.h"
#include <algorithm>
#include <functional>
#include <grvl/grvl.h>
#include <grvl/render/SoftwareRasterizer.h>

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
        queue.emplace_back(std::cref(state));
    }

    void SoftwareCompositor::EnqueueDrawingBound(const DrawingBound& bound)
    {
        queue.emplace_back(bound);
    }

    void SoftwareCompositor::EnqueueDrawingBoundPop()
    {
        queue.emplace_back(DrawingBoundPop {});
    }

    void SoftwareCompositor::Invalidate(const DrawingBound& bound)
    {
        const DrawingBound clipped = Screen().intersection(bound);
        if(clipped.Width() > 0 && clipped.Height() > 0) {
            externalDamage.push_back(clipped);
        }
    }

    void SoftwareCompositor::InvalidateAll()
    {
        fullRedraws = 2;
    }

    // Damage tracking
    //
    // Every frame the whole scene is enqueued, but only the areas where it differs
    // from the contents of the buffer being drawn (two frames old, the buffers are
    // swapped every frame) are composed. The queued states are summarized as
    // DrawRecords and compared with the ones of the previous frame: the areas of
    // records that appeared or disappeared are damaged. The queue is then replayed
    // once per damaged area, clipped to it, so the result is the same as composing
    // the whole frame.

    void SoftwareCompositor::CollectRecords()
    {
        records.clear();
        ResetBoundsStack();

        for(const QueueItem& item : queue) {
            if(const auto* bound = std::get_if<DrawingBound>(&item)) {
                boundsStack.push(boundsStack.top().intersection(*bound));
                continue;
            }

            if(std::holds_alternative<DrawingBoundPop>(item)) {
                if(boundsStack.size() > 1) {
                    boundsStack.pop();
                }
                continue;
            }

            const auto& state = dynamic_cast<const SoftwareRasterizerState&>(
                std::get<std::reference_wrapper<const RasterizerState>>(item).get());
            const DrawingBound bound = boundsStack.top().intersection({
                .startX = state.GetX(),
                .startY = state.GetY(),
                .endX = state.GetX() + state.GetWidth(),
                .endY = state.GetY() + state.GetHeight(),
            });

            if(bound.Width() <= 0 || bound.Height() <= 0) {
                continue;
            }

            DrawRecord record {
                .bound = bound,
                .x = state.GetX(),
                .y = state.GetY(),
                .content = 0,
                .version = 0,
                .kind = 0,
            };

            if(state.IsSingleColor()) {
                record.kind = 1;
                record.content = state.GetSingleColor();
            } else if(state.OwnsPixelData()) {
                record.kind = 2;
                record.content = state.GetContentId();
                record.version = state.GetContentVersion();
            } else {
                // Read-only pixels (e.g. image contents) never change.
                record.kind = 3;
                // The format and the width (stride) tell how the pixels are read.
                record.content = reinterpret_cast<uintptr_t>(state.GetPixelData()) ^ (uint64_t(state.GetFormat()) << 56);
                record.version = state.GetWidth();
            }

            records.push_back(record);
        }
    }

    // Returns false if the damage cannot be determined (the whole frame has to be redrawn).
    bool SoftwareCompositor::FindDamage(std::vector<DrawingBound>& damage) const
    {
        std::vector<bool> matched(previousRecords.size(), false);
        size_t searchFrom = 0;
        int lastMatch = -1;

        for(const DrawRecord& record : records) {
            int match = -1;

            // Usually the scene is the same as before: look from where the last match was first.
            for(size_t n = 0; n < previousRecords.size(); n++) {
                const size_t i = (searchFrom + n) % previousRecords.size();
                if(!matched[i] && previousRecords[i] == record) {
                    match = static_cast<int>(i);
                    break;
                }
            }

            if(match < 0) {
                damage.push_back(record.bound);
                continue;
            }

            // A state that is unchanged but now drawn in a different order relative to
            // the others could change the result where they overlap.
            if(match < lastMatch) {
                return false;
            }

            matched[match] = true;
            lastMatch = match;
            searchFrom = match + 1;
        }

        for(size_t i = 0; i < previousRecords.size(); i++) {
            if(!matched[i]) {
                damage.push_back(previousRecords[i].bound);
            }
        }

        return true;
    }

    // Combines the bounds that are close enough for one pass over the queue to be cheaper than
    // two, the cheapest pairs first. The areas may overlap: each is composed from the bottom,
    // which must be opaque (the back buffer is stale there anyway), so composing a pixel twice
    // gives the same result. Combining every overlapping pair instead could grow a bounding box
    // over most of the screen, e.g. when the cursor touches a changed area far from another one.
    void SoftwareCompositor::MergeBounds(std::vector<DrawingBound>& bounds)
    {
        static constexpr int64_t mergeSlack = 64 * 64; // extra pixels worth saving a pass over the queue
        static constexpr size_t maxBounds = 16;

        auto area = [](const DrawingBound& b) { return int64_t(b.Width()) * b.Height(); };
        auto unite = [](const DrawingBound& a, const DrawingBound& b) {
            return DrawingBound {
                .startX = std::min(a.startX, b.startX),
                .startY = std::min(a.startY, b.startY),
                .endX = std::max(a.endX, b.endX),
                .endY = std::max(a.endY, b.endY),
            };
        };
        // Pixels composed in addition to the two areas (counting their overlap once)
        auto cost = [&](const DrawingBound& a, const DrawingBound& b) {
            const DrawingBound common = a.intersection(b);
            const int64_t shared = common.Width() > 0 && common.Height() > 0 ? area(common) : 0;
            return area(unite(a, b)) - (area(a) + area(b) - shared);
        };

        bounds.erase(std::remove_if(bounds.begin(), bounds.end(),
                                    [](const DrawingBound& b) { return b.Width() <= 0 || b.Height() <= 0; }),
                     bounds.end());

        while(bounds.size() > 1) {
            int64_t bestCost = INT64_MAX;
            size_t bestI = 0, bestJ = 0;
            for(size_t i = 0; i < bounds.size(); i++) {
                for(size_t j = i + 1; j < bounds.size(); j++) {
                    const int64_t c = cost(bounds[i], bounds[j]);
                    if(c < bestCost) {
                        bestCost = c;
                        bestI = i;
                        bestJ = j;
                    }
                }
            }
            if(bestCost > mergeSlack && bounds.size() <= maxBounds) {
                break;
            }
            bounds[bestI] = unite(bounds[bestI], bounds[bestJ]);
            bounds.erase(bounds.begin() + bestJ);
        }
    }

    void SoftwareCompositor::WaitForQueue()
    {
        CollectRecords();

        std::vector<DrawingBound> damage = std::move(externalDamage);
        externalDamage.clear();

        if(fullRedraws > 0 || !FindDamage(damage)) {
            damage = { Screen() };
            fullRedraws = std::max(fullRedraws - 1, 0);
        }

        std::vector<DrawingBound> areas = damage;
        areas.insert(areas.end(), previousDamage.begin(), previousDamage.end());
        MergeBounds(areas);

        redrawnPixels = 0;
        redrawnAreas = areas.size();

        for(const DrawingBound& area : areas) {
            redrawnPixels += size_t(area.Width()) * area.Height();

            // Whatever is below an opaque state covering the whole area would be overwritten.
            const size_t first = FindLastOpaqueCover(area);

            ResetBoundsStack(area);
            for(size_t i = 0; i < queue.size(); i++) {
                const QueueItem& item = queue[i];
                if(i < first && std::holds_alternative<std::reference_wrapper<const RasterizerState>>(item)) {
                    continue;
                }
                ProcessQueueItem(item);
            }
        }

        queue.clear();
        std::swap(records, previousRecords);
        previousDamage = std::move(damage);
        ResetBoundsStack();
    }

    [[nodiscard]] Painter& SoftwareCompositor::GetFramebufferPainter()
    {
        if(framebufferPainter == nullptr) {
            framebufferPainter = std::make_unique<SoftwareRasterizer>();
        }
        framebufferPainter->AssignBuffer(GetFramebufferPointer(0), format);
        framebufferPainter->SetDisplaySize(width, height);
        return *framebufferPainter;
    }

    void SoftwareCompositor::FinishFrame()
    {
        ResetBoundsStack();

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
        return "Software Compositor (redrawn: " + std::to_string(redrawnPixels) + " px in "
            + std::to_string(redrawnAreas) + " areas)";
    }

    bool SoftwareCompositor::IsOpaque(const RasterizerState& state)
    {
        const auto& swState = dynamic_cast<const SoftwareRasterizerState&>(state);

        return swState.IsSingleColor() || !GetFormatAlphaChannel(swState.GetFormat());
    }

    // Index of the last state in the queue that is opaque and covers the whole area
    // (within the drawing bounds active at that point), 0 if there is none.
    size_t SoftwareCompositor::FindLastOpaqueCover(const DrawingBound& area)
    {
        size_t last = 0;

        ResetBoundsStack(area);
        for(size_t i = 0; i < queue.size(); i++) {
            const QueueItem& item = queue[i];

            if(!std::holds_alternative<std::reference_wrapper<const RasterizerState>>(item)) {
                ProcessQueueItem(item);
                continue;
            }

            const auto& state = std::get<std::reference_wrapper<const RasterizerState>>(item).get();
            const auto& swState = dynamic_cast<const SoftwareRasterizerState&>(state);
            if(!IsOpaque(state)) {
                continue;
            }

            const DrawingBound covered = BoundsStackTop().intersection({
                .startX = swState.GetX(),
                .startY = swState.GetY(),
                .endX = swState.GetX() + swState.GetWidth(),
                .endY = swState.GetY() + swState.GetHeight(),
            });
            if(covered.startX == area.startX && covered.startY == area.startY
               && covered.endX == area.endX && covered.endY == area.endY) {
                last = i;
            }
        }

        return last;
    }

    void SoftwareCompositor::ProcessQueueItem(const QueueItem& item)
    {
        if(std::holds_alternative<DrawingBound>(item)) {
            if(boundsStack.empty()) {
                assert(false && "Bounds stack is empty when it should not be.");
                ResetBoundsStack();
            }
            boundsStack.push(boundsStack.top().intersection(std::get<DrawingBound>(item)));
        } else if(std::holds_alternative<DrawingBoundPop>(item)) {
            if(boundsStack.size() > 1) {
                boundsStack.pop();
            } else {
                assert(false && "Tried to pop bounds stack when its empty.");
            }
        } else if(std::holds_alternative<std::reference_wrapper<const RasterizerState>>(item)) {
            ProcessRasterizerState(std::get<std::reference_wrapper<const RasterizerState>>(item));
        }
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
        if(curBounds.Width() <= 0 || curBounds.Height() <= 0) {
            return;
        }

        const uintptr_t outPositionOffset = (curBounds.startY * width + curBounds.startX) * GetFormatStride(format);
        const uintptr_t inPositionOffset = ((curBounds.startY - swState.GetY()) * swState.GetWidth() + curBounds.startX - swState.GetX()) * GetFormatStride(swState.GetFormat());

        if(swState.IsSingleColor()) {
            grvl::Callbacks()->fill(
                reinterpret_cast<uintptr_t>(GetFramebufferPointer(0)) + outPositionOffset,
                curBounds.Width(),
                curBounds.Height(),
                width - curBounds.Width(),
                swState.GetSingleColor(),
                GetMainFormat());
        } else {
            grvl::Callbacks()->blit(
                reinterpret_cast<uintptr_t>(swState.GetPixelData()) + inPositionOffset,
                GetFormatAlphaChannel(swState.GetFormat()) ? reinterpret_cast<uintptr_t>(GetFramebufferPointer(0)) + outPositionOffset : 0,
                reinterpret_cast<uintptr_t>(GetFramebufferPointer(0)) + outPositionOffset,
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

    void SoftwareCompositor::ResetBoundsStack(const DrawingBound& bound)
    {
        while(!boundsStack.empty()) {
            boundsStack.pop();
        }
        boundsStack.push(bound);
    }

    void SoftwareCompositor::ResetBoundsStack()
    {
        ResetBoundsStack(Screen());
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
