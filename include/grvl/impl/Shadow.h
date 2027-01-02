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

#ifndef GRVL_SHADOW_H_
#define GRVL_SHADOW_H_

#include <grvl/Definitions.h>
#include <grvl/render/RasterizerState.h>

#include <array>
#include <cstdint>
#include <memory>

namespace grvl {

    class Compositor;

    /// Shadow around a rectangle with rounded corners, for a light from above: as in Material Design, the higher
    /// the rectangle is, the larger and softer its shadow.
    class Shadow {
    public:
        Shadow() = default;
        /// A copy gets the settings, without what is drawn.
        Shadow(const Shadow& other)
            : elevation { other.elevation }
            , color { other.color }
        {
        }
        Shadow& operator=(const Shadow&) = delete;

        /// How far the shadow can reach out of the rectangle on each side, in pixels.
        int32_t GetReach() const { return elevation > 0 ? 3 + 3 * elevation : 0; }

        /// Draws the shadow of the given rectangle. There is none under it, where a translucent rectangle would show
        /// it.
        void Draw(Compositor& compositor, int32_t x, int32_t y, int32_t width, int32_t height, int32_t radius);

        int32_t elevation { 0 };
        uint32_t color { COLOR_ARGB8888_BLACK };

    private:
        struct Shape {
            int32_t width, height, radius, elevation;
            uint32_t color;

            bool operator==(const Shape& other) const
            {
                return width == other.width && height == other.height && radius == other.radius
                    && elevation == other.elevation && color == other.color;
            }
        };

        // Only what is around the rectangle takes memory: above, below, left and right
        std::array<std::unique_ptr<RasterizerState>, 4> parts {};
        Shape drawn {};
    };

} /* namespace grvl */

#endif /* GRVL_SHADOW_H_ */
