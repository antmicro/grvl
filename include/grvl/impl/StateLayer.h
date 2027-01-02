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

#ifndef GRVL_STATELAYER_H_
#define GRVL_STATELAYER_H_

#include <grvl/Transition.h>
#include <grvl/render/RasterizerState.h>

#include <cstdint>
#include <memory>

namespace grvl {

    class Compositor;

    /// Layer over a component that shows what is done to it, as in Material Design: a tint while the pointer is over
    /// it, and a ripple that grows from the point where it is pressed.
    class StateLayer {
    public:
        /// Starts a ripple at a point, in the coordinates of the component.
        void Press(int32_t x, int32_t y);
        void Release();
        void SetHovered(bool hovered);

        struct Area {
            int32_t x, y, width, height, radius;
        };

        /// Queues the layer, if there is anything to see.
        void Draw(Compositor& compositor, const Area& area, uint32_t rippleColor, uint32_t hoverColor);

    private:
        struct Look {
            int32_t width, height, radius;
            uint32_t rippleColor, hoverColor;
            float growth, strength, hover;

            bool operator==(const Look& other) const
            {
                return width == other.width && height == other.height && radius == other.radius
                    && rippleColor == other.rippleColor && hoverColor == other.hoverColor
                    && growth == other.growth && strength == other.strength && hover == other.hover;
            }
        };

        int32_t pressX { 0 };
        int32_t pressY { 0 };
        // size of the ripple, 1.0 covers the component
        Transition growth { 0.0f, Transition::EaseOut };
        // opacity of the ripple
        Transition strength { 0.0f };
        // opacity of the tint
        Transition hover { 0.0f };

        std::unique_ptr<RasterizerState> state {};
        Look drawn {};
    };

} /* namespace grvl */

#endif /* GRVL_STATELAYER_H_ */
