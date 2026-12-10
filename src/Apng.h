// Copyright 2014-2024 Antmicro <antmicro.com>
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

#ifndef GRVL_APNG_H_
#define GRVL_APNG_H_

#include <stddef.h>
#include <stdint.h>
#include <vector>

namespace grvl {

    /// Decodes an animated PNG (APNG) into whole frames, each frame
    /// composited onto the previous ones as the format describes, decoding
    /// the frame images with stb_image.
    ///
    /// @param data PNG file contents.
    /// @param size Size of data in bytes.
    /// @param width Set to the width of the animation.
    /// @param height Set to the height of the animation.
    /// @param frames Set to the number of frames.
    /// @param delays Set to the duration of each frame in milliseconds.
    ///
    /// @return The frames one after another, RGBA (4 bytes per pixel, as
    /// stb_image gives them), allocated with malloc(), or nullptr if data
    /// isn't an animated PNG or can't be decoded.
    uint8_t* LoadApng(const uint8_t* data, size_t size, int* width, int* height, int* frames, std::vector<uint32_t>* delays);

} /* namespace grvl */

#endif /* GRVL_APNG_H_ */
