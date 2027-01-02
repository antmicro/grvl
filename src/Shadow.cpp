// Copyright 2027 Antmicro <antmicro.com>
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

#include <grvl/impl/RoundRect.h>
#include <grvl/impl/Shadow.h>
#include <grvl/render/Compositor.h>

namespace grvl {

    void Shadow::Draw(Compositor& compositor, int32_t x, int32_t y, int32_t width, int32_t height, int32_t radius)
    {
        if(elevation <= 0 || width <= 0 || height <= 0 || IsColorTransparent(color)) {
            return;
        }

        const int32_t reach = GetReach();
        // the corners are in the upper and the lower part
        const int32_t upper = std::min(radius, height / 2);
        const int32_t lower = std::min(radius, height - upper);
        const int32_t middle = height - upper - lower;

        struct Part {
            int32_t x, y, width, height;
        };
        const std::array<Part, 4> areas { {
            { -reach, -reach, width + 2 * reach, reach + upper },
            { -reach, height - lower, width + 2 * reach, lower + reach },
            { -reach, upper, reach, middle },
            { width, upper, reach, middle },
        } };

        const Shape shape { width, height, radius, elevation, color };
        const bool outdated = parts[0] == nullptr || !(shape == drawn);
        drawn = shape;

        // Two lights: a soft one from everywhere, and a stronger one from above
        const auto corner = static_cast<float>(radius);
        const RoundRect rectangle { 0, 0, static_cast<float>(width), static_cast<float>(height), corner };
        const RoundRect below { 0, 1.0f + elevation, rectangle.width, rectangle.height, corner };
        const auto light = [](const RoundRect& caster, float blur, float strength, int32_t px, int32_t py) {
            const float depth = std::clamp(1.0f - (caster.Distance(px, py) + blur / 2) / (1.5f * blur), 0.0f, 1.0f);
            return strength * depth * depth;
        };

        for(size_t i = 0; i < parts.size(); ++i) {
            const Part& area = areas[i];
            if(area.width <= 0 || area.height <= 0) {
                parts[i] = nullptr;
                continue;
            }
            if(outdated) {
                parts[i] = compositor.CreateState(x + area.x, y + area.y, area.width, area.height, Format::ARGB8888);
                ShadePixels(parts[i]->GetRasterizer(), area.width, area.height, [&](int32_t column, int32_t row) -> uint32_t {
                    const int32_t px = column + area.x;
                    const int32_t py = row + area.y;
                    // most of the upper and the lower part, without the math
                    if(px >= radius && px < width - radius && py >= 0 && py < height) {
                        return COLOR_ARGB8888_TRANSPARENT;
                    }
                    const float outside = 1.0f - rectangle.Coverage(px, py);
                    const float ambient = outside * light(rectangle, 3.0f + 3.0f * elevation, 0.16f, px, py);
                    const float key = outside * light(below, 2.0f + 1.5f * elevation, 0.24f, px, py);
                    return MultiplyAlpha(color, 1.0f - (1.0f - ambient) * (1.0f - key));
                });
            }
            parts[i]->SetPosition(x + area.x, y + area.y);
            compositor.Enqueue(*parts[i]);
        }
    }

} /* namespace grvl */
