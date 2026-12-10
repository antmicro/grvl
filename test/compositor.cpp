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

#include <catch2/catch_test_macros.hpp>

#include <grvl/Format.h>
#include <grvl/grvl.h>
#include <grvl/render/SoftwareCompositor.h>
#include <grvl/render/SoftwareRasterizer.h>

#include <cstdint>
#include <cstring>
#include <memory>

using namespace grvl;

namespace {
    struct CompositorEnvironment {
        CompositorEnvironment()
        {
            grvl::grvl::Init(nullptr);
        }

        ~CompositorEnvironment()
        {
            grvl::grvl::Destroy();
        }
    };

    uint32_t ReadPixel(const SoftwareCompositor& compositor, Format format, int width, int x, int y)
    {
        const uint32_t stride = GetFormatStride(format);
        uint32_t value = 0;
        std::memcpy(&value, compositor.GetFramebufferPointer(0) + (y * width + x) * stride, stride);
        return value;
    }
}

TEST_CASE("Compositor clips states in a different format than the framebuffer", "[compositor]")
{
    CompositorEnvironment environment;
    constexpr int width = 4;
    constexpr int height = 1;
    SoftwareCompositor compositor(width, height, Format::RGB565);

    constexpr uint32_t colors[] = { 0xFFFF0000, 0xFF00FF00, 0xFF0000FF, 0xFFFFFFFF };
    auto state = compositor.CreateState(0, 0, 4, 1, Format::ARGB8888);
    for(int x = 0; x < 4; ++x) {
        state->GetRasterizer().FillRectangle(x, 0, 1, 1, colors[x]);
    }

    // Two pixels hang off the left edge, so the blit starts at the state's third pixel
    state->SetPosition(-2, 0);
    compositor.Enqueue(*state);
    compositor.WaitForQueue();

    REQUIRE(ReadPixel(compositor, Format::RGB565, width, 0, 0) == ConvertColorFormat(colors[2], Format::ARGB8888, Format::RGB565));
    REQUIRE(ReadPixel(compositor, Format::RGB565, width, 1, 0) == ConvertColorFormat(colors[3], Format::ARGB8888, Format::RGB565));
}

TEST_CASE("Compositor blends semi-transparent single color states", "[compositor]")
{
    CompositorEnvironment environment;
    constexpr int width = 4;
    constexpr int height = 3;
    SoftwareCompositor compositor(width, height, Format::XRGB8888);

    auto background = compositor.CreateState(0, 0, width, height, 0xFFFFFFFFu);
    auto transparent = compositor.CreateState(0, 0, width, height, 0x00000000u);
    auto shade = compositor.CreateState(1, 1, 2, 1, 0x80000000u);
    compositor.Enqueue(*background);
    compositor.Enqueue(*transparent);
    compositor.Enqueue(*shade);
    compositor.WaitForQueue();

    for(int y = 0; y < height; ++y) {
        for(int x = 0; x < width; ++x) {
            INFO("pixel " << x << "," << y);
            const uint32_t pixel = ReadPixel(compositor, Format::XRGB8888, width, x, y) & 0x00FFFFFF;
            if(y == 1 && (x == 1 || x == 2)) {
                // Half white, half black
                REQUIRE(pixel == 0x007F7F7F);
            } else {
                REQUIRE(pixel == 0x00FFFFFF);
            }
        }
    }
}
