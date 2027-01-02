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

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "helpers.h"

#include <grvl/ImageContent.h>
#include <grvl/Manager.h>
#include <grvl/container/Division.h>
#include <grvl/grvl.h>

#include <algorithm>
#include <vector>

using namespace grvl;

namespace {

    constexpr int SIZE = 80;

    /// Draws its background as one picture, as a reference
    class WholeBox : public Division {
    public:
        using Division::Division;

        void Draw(Compositor& compositor, int32_t parentX, int32_t parentY) override
        {
            picture = compositor.CreateState(parentX + X, parentY + Y, Width, Height, Format::ARGB8888);
            if(BorderArcRadius > 0) {
                picture->GetRasterizer().FillRoundRectangle(0, 0, Width, Height, BackgroundColor, BorderArcRadius);
            } else {
                picture->GetRasterizer().FillRectangle(0, 0, Width, Height, BackgroundColor);
            }
            DrawBorderIfNecessary(picture->GetRasterizer(), 0, 0, Width, Height);
            compositor.Enqueue(*picture);
        }

    private:
        std::unique_ptr<RasterizerState> picture;
    };

    template <typename Box>
    std::vector<uint32_t> Draw(int y, int height, int radius, uint32_t background, uint32_t border)
    {
        gui_callbacks_t callbacks {};
        callbacks.get_timestamp = [] { return uint64_t { 1000 }; };
        grvl::grvl::Init(&callbacks);
        SoftwareCompositor* compositor = test::InitializeManager(SIZE, SIZE);

        Division screen { 0, 0, SIZE, SIZE };
        screen.SetBackgroundColor(0xFF3060A0);
        auto* box = new Box(7, y, 60, height);
        box->SetBorderType(BorderTypeBits::BOX);
        box->SetBorderArcRadius(radius);
        box->SetBackgroundColor(background);
        box->SetBorderColor(border);
        screen.AddElement(box);

        for(int frame = 0; frame < 2; frame++) { // the second one uses what the first one kept
            screen.Render(*compositor, 0, 0);
            compositor->WaitForQueue();
        }
        const auto* pixels = reinterpret_cast<const uint32_t*>(compositor->GetFramebufferPointer(0));
        return { pixels, pixels + SIZE * SIZE };
    }

}

TEST_CASE("The parts of the background of a division are the same as one picture", "[division_background]")
{
    const int y = GENERATE(5, -20, 30); // also cut at the edges of the screen
    const int height = GENERATE(8, 27, 41, 52, 53, 60, 66, 71);
    const int radius = GENERATE(0, 1, 2, 4, 10, 12, 24);
    const uint32_t background = GENERATE(0xFFF0F4F9, 0x80F0F4F9, 0x00000000);
    const uint32_t border = GENERATE(0xFF102030, 0x16000000, 0x00000000);
    CAPTURE(y, height, radius, background, border);

    const auto parts = Draw<Division>(y, height, radius, background, border);
    const auto whole = Draw<WholeBox>(y, height, radius, background, border);
    const auto different = std::mismatch(parts.begin(), parts.end(), whole.begin()).first - parts.begin();
    CAPTURE(different % SIZE, different / SIZE);
    REQUIRE((parts == whole));
}
