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

#ifndef GRVL_ROUNDRECT_H_
#define GRVL_ROUNDRECT_H_

#include <grvl/Painter.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace grvl {

    /// Rectangle with rounded corners, for shapes with soft edges.
    struct RoundRect {
        float x, y, width, height, radius;

        /// Signed distance of the middle of a pixel from the edge, negative inside.
        float Distance(int32_t px, int32_t py) const
        {
            const float corner = std::min({ radius, width / 2, height / 2 });
            const float dx = std::fabs(px + 0.5f - x - width / 2) - width / 2 + corner;
            const float dy = std::fabs(py + 0.5f - y - height / 2) - height / 2 + corner;
            return std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - corner;
        }

        /// How much of a pixel is inside, 0.0 to 1.0.
        float Coverage(int32_t px, int32_t py) const
        {
            return std::clamp(0.5f - Distance(px, py), 0.0f, 1.0f);
        }
    };

    /// The color with its alpha multiplied by a factor of 0.0 to 1.0.
    inline uint32_t MultiplyAlpha(uint32_t color, float factor)
    {
        return static_cast<uint32_t>(std::lround((color >> 24) * factor)) << 24 | (color & 0x00FFFFFF);
    }

    /// Sets each pixel of a transparent rasterizer state to shader(x, y), an ARGB8888 color. Fills runs of the same
    /// color at once.
    template <typename Shader>
    void ShadePixels(Painter& painter, int32_t width, int32_t height, Shader shader)
    {
        for(int32_t y = 0; y < height; ++y) {
            int32_t start = 0;
            uint32_t color = shader(0, y);
            for(int32_t x = 1; x <= width; ++x) {
                const uint32_t next = x < width ? shader(x, y) : 0;
                if(x < width && next == color) {
                    continue;
                }
                if(!IsColorTransparent(color)) {
                    painter.FillRectangle(start, y, x - start, 1, color);
                }
                start = x;
                color = next;
            }
        }
    }

} /* namespace grvl */

#endif /* GRVL_ROUNDRECT_H_ */
