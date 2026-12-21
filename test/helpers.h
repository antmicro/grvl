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

#ifndef GRVL_TEST_HELPERS_H_
#define GRVL_TEST_HELPERS_H_

#include <grvl/Format.h>
#include <grvl/Manager.h>
#include <grvl/render/SoftwareCompositor.h>

#include <array>
#include <cstdint>
#include <memory>

namespace grvl::test {

    /// Initializes the Manager with a SoftwareCompositor of the given size and format.
    /// Uses the given framebuffers when both are set, otherwise the compositor allocates its own.
    /// Returns the compositor, owned by the Manager, so a test can read its framebuffers.
    inline SoftwareCompositor* InitializeManager(uint32_t width, uint32_t height, Format format = Format::XRGB8888,
                                                 bool rotate = false, std::array<uint8_t*, 2> framebuffers = {})
    {
        std::unique_ptr<SoftwareCompositor> compositor;
        if(framebuffers[0] != nullptr && framebuffers[1] != nullptr) {
            compositor = std::make_unique<SoftwareCompositor>(width, height, format, framebuffers);
        } else {
            compositor = std::make_unique<SoftwareCompositor>(width, height, format);
        }
        compositor->SetRotation(rotate);

        SoftwareCompositor* raw = compositor.get();
        Manager::Initialize(width, height, std::move(compositor));
        return raw;
    }

} // namespace grvl::test

#endif // GRVL_TEST_HELPERS_H_
