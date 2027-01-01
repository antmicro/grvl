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

#ifndef GRVL_POINTER_H_
#define GRVL_POINTER_H_

#include <cstddef>
#include <stdint.h>

namespace grvl {

    /// Mouse buttons other than the left one, which acts as a touch.
    enum class PointerButton : uint8_t {
        Right = 0,
        Middle,
        Count
    };

    /// What a mouse can do that a touch can't. See Component::SetPointerEvent().
    enum class PointerEventType : uint8_t {
        Enter = 0,
        Leave,
        Move,
        RightClick,
        MiddleClick,
        Wheel,
        Count
    };

    /// State of the pointer, see Manager::GetPointer().
    struct Pointer {
        /// Position on the display, in pixels.
        int32_t x { 0 };
        int32_t y { 0 };

        /// Rotation of the wheel, in notches. Fractional for touchpads and high resolution wheels. Positive when
        /// scrolling to the right and down, i.e. when the content should move to the left and up.
        float wheelX { 0.0f };
        float wheelY { 0.0f };
    };

} /* namespace grvl */

#endif /* GRVL_POINTER_H_ */
