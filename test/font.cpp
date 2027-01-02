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

#include <grvl/Font.h>
#include <grvl/grvl.h>
#include <grvl/render/SoftwareCompositor.h>

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

using namespace grvl;

namespace {

    /// Each character is one pixel in a cell of 10, and "AB" is 4 pixels tighter
    struct KernedFont : public Font {
        Glyph GetGlyph(uint32_t unicode) override
        {
            return Glyph { unicode == ' ' ? nullptr : &pixel, 1, 1, 0, 0, 10 };
        }
        int8_t GetKerning(uint32_t left, uint32_t right) const override { return left == 'A' && right == 'B' ? -4 : 0; }

        uint8_t pixel { 0xFF };
    };

    std::vector<int> DrawnColumns(KernedFont& font, const char* text)
    {
        std::array<uint32_t, 50> pixels {};
        auto* buffer = reinterpret_cast<uint8_t*>(pixels.data());
        SoftwareCompositor compositor { 50, 1, Format::XRGB8888, { buffer, buffer } };
        Painter& painter = compositor.GetFramebufferPainter();
        painter.PushDrawingBound(0, 0, 50, 1);
        painter.DisplayAntialiasedString(&font, 0, 0, text, 0xFFFFFFFF);
        painter.PopDrawingBound();

        std::vector<int> columns;
        for(int x = 0; x < 50; x++) {
            if((pixels[x] & 0xFFFFFF) == 0xFFFFFF) {
                columns.push_back(x);
            }
        }
        return columns;
    }

} // namespace

TEST_CASE("Kerning is between neighbors only", "[font]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);

    KernedFont font;

    CHECK(font.GetWidth("AB") == 16);
    CHECK(DrawnColumns(font, "AB") == std::vector<int> { 0, 6 });

    // the space parts the pair
    CHECK(font.GetWidth("A B") == 30);
    CHECK(DrawnColumns(font, "A B") == std::vector<int> { 0, 20 });
}

TEST_CASE("Size of a TrueType font", "[font]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);

    // Inter: em 2048, ascent 1984, descent 494, H is 1490 high and 1522 wide with its margins
    const auto data = std::make_shared<TrueTypeData>(GRVL_TEST_TTF);

    TrueTypeFont em { data, 100, FontSizeUnit::Em };
    CHECK(em.GetGlyph('H').height == 73);
    CHECK(em.GetCharWidth('H') == 74);

    TrueTypeFont line { data, 100 };
    CHECK(line.GetGlyph('H').height == 61);

    TrueTypeFont same { data, 100, FontSizeUnit::LineHeight };
    CHECK(same.GetGlyph('H').height == line.GetGlyph('H').height);
    CHECK(same.GetFontHeight() == line.GetFontHeight());

    TrueTypeFont fraction { data, 100.9f, FontSizeUnit::Em };
    CHECK(fraction.GetGlyph('H').height == 74);
}
