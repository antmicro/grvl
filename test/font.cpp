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

#include "helpers.h"

#include <grvl/Font.h>
#include <grvl/JSEngine.h>
#include <grvl/Manager.h>
#include <grvl/component/Label.h>
#include <grvl/grvl.h>
#include <grvl/impl/GposKerning.h>
#include <grvl/render/SoftwareCompositor.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace grvl;

namespace {

    /// Each character is one pixel in a cell of 10, and "AB" is 4 pixels tighter
    struct KernedFont : public Font {
        KernedFont() { height = 6; }

        Glyph GetGlyph(uint32_t unicode) override
        {
            return Glyph { unicode == ' ' ? nullptr : &pixel, 1, 1, 0, 0, 10 };
        }
        int8_t GetKerning(uint32_t left, uint32_t right) const override { return left == 'A' && right == 'B' ? -4 : 0; }

        uint8_t pixel { 0xFF };
    };

    /// Draws text at (0, 0) of a 50x1 framebuffer filled with one pixel value, and returns the pixels
    template <typename Pixel>
    std::array<Pixel, 50> DrawText(Font& font, const char* text, uint32_t color, Format format, Pixel fill = 0)
    {
        std::array<Pixel, 50> pixels;
        pixels.fill(fill);
        auto* buffer = reinterpret_cast<uint8_t*>(pixels.data());
        SoftwareCompositor compositor { 50, 1, format, { buffer, buffer } };
        Painter& painter = compositor.GetFramebufferPainter();
        painter.PushDrawingBound(0, 0, 50, 1);
        painter.DisplayAntialiasedString(&font, 0, 0, text, color);
        painter.PopDrawingBound();
        return pixels;
    }

    std::vector<int> DrawnColumns(KernedFont& font, const char* text)
    {
        const auto pixels = DrawText<uint32_t>(font, text, 0xFFFFFFFF, Format::XRGB8888);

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

TEST_CASE("Text has the alpha of its color", "[font]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);

    KernedFont font;

    SECTION("Opaque")
    {
        CHECK((DrawText<uint32_t>(font, "A", 0xFFFF0000, Format::XRGB8888)[0] & 0xFFFFFF) == 0xFF0000);
    }

    SECTION("Blended")
    {
        CHECK((DrawText<uint32_t>(font, "A", 0x80FF0000, Format::XRGB8888)[0] & 0xFFFFFF) == 0x800000);
        CHECK(DrawText<uint16_t>(font, "A", 0x80FF0000, Format::RGB565)[0] == 0x8000);
    }

    SECTION("Together with the coverage of the glyph")
    {
        font.pixel = 0x80;
        CHECK((DrawText<uint32_t>(font, "A", 0x80FF0000, Format::XRGB8888)[0] & 0xFFFFFF) == 0x400000);
        CHECK(DrawText<uint16_t>(font, "A", 0x80FF0000, Format::RGB565)[0] == 0x4000);
    }

    SECTION("Onto a transparent layer")
    {
        CHECK(DrawText<uint32_t>(font, "A", 0x80FF0000, Format::ARGB8888)[0] == 0x80FF0000);
    }

    SECTION("Not visible")
    {
        CHECK(DrawText<uint32_t>(font, "A", 0x00FF0000, Format::ARGB8888, 0xFF123456)[0] == 0xFF123456);
    }
}

TEST_CASE("Line height of a label", "[font][label]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);
    test::InitializeManager(20, 100);
    Manager& manager = Manager::GetInstance();

    KernedFont font;
    manager.AddFontToFontContainer("normal", &font);
    REQUIRE(manager.BuildFromXMLString(R"XML(<doc>
        <customView id="home">
            <label id="default" width="20" height="100" text="A&#10;A&#10;A" alignment="Left"/>
            <label id="set" width="20" height="100" text="A&#10;A&#10;A" alignment="Left" lineHeight="20"/>
        </customView></doc>)XML")
            != -1);
    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);

    const auto baselines = [&](const char* id) {
        auto* label = dynamic_cast<Label*>(manager.FindElementInTheActiveScreenById(id));
        REQUIRE(label != nullptr);

        std::array<uint32_t, 20 * 100> pixels {};
        auto* buffer = reinterpret_cast<uint8_t*>(pixels.data());
        SoftwareCompositor compositor { 20, 100, Format::ARGB8888, { buffer, buffer } };
        label->Redraw(compositor.GetFramebufferPainter(), 0, 0);

        std::vector<int> rows;
        for(int y = 0; y < 100; y++) {
            if(pixels[y * 20 + 3] != 0) {
                rows.push_back(y);
            }
        }
        return rows;
    };

    // in the middle, and by default twice the height of the font apart
    CHECK(baselines("default") == std::vector<int> { 41, 53, 65 });
    CHECK(baselines("set") == std::vector<int> { 33, 53, 73 });

    std::string result;
    std::string error;
    REQUIRE(JSEngine::EvaluateExpression("GetElementById('set').lineHeight + ' ' + (GetElementById('set').lineHeight = 10)", result, error));
    CHECK(result == "20 10");
    CHECK(baselines("set") == std::vector<int> { 43, 53, 63 });

    REQUIRE(JSEngine::EvaluateExpression("GetElementById('set').lineHeight = 0", result, error));
    CHECK(baselines("set") == baselines("default"));
}

TEST_CASE("Kerning of a TrueType font", "[font]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);

    // Inter has all of its kerning behind lookups of the Extension type
    const auto data = std::make_shared<TrueTypeData>(GRVL_TEST_TTF);
    TrueTypeFont font { data, 100, FontSizeUnit::Em };

    // what HarfBuzz gives
    CHECK(font.GetKerning('A', 'V') == -7);
    CHECK(font.GetKerning('T', 'o') == -8);
    CHECK(font.GetKerning('L', 'T') == -10);
    CHECK(font.GetKerning('P', '.') == -3);
    CHECK(font.GetKerning('T', 'y') == -6);
    CHECK(font.GetKerning('r', 't') == 2);
    CHECK(font.GetKerning('H', 'H') == 0);
    CHECK(font.GetKerning(' ', ' ') == 0);
}

TEST_CASE("Kerning of a damaged font", "[font]")
{
    std::ifstream file { GRVL_TEST_TTF, std::ios::binary };
    std::vector<uint8_t> font { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };

    size_t gpos = 0;
    for(size_t record = 12; gpos == 0; record += 16) {
        if(std::string(font.begin() + record, font.begin() + record + 4) == "GPOS") {
            gpos = font[record + 8] << 24 | font[record + 9] << 16 | font[record + 10] << 8 | font[record + 11];
        }
    }
    REQUIRE(!GposKerning(font.data(), font.size(), gpos).IsEmpty());
    REQUIRE(GposKerning(font.data(), font.size(), 0).IsEmpty());

    // The sanitizers see a read past the end, as the vector has the exact size
    SECTION("Cut off")
    {
        for(size_t length : { 0, 1, 3, 9, 11, 60, 200, 1000, 5000, 20000 }) {
            const std::vector<uint8_t> part { font.begin(), font.begin() + gpos + length };
            const GposKerning kerning { part.data(), part.size(), gpos };
            for(uint32_t glyph = 0; glyph < 300; glyph++) {
                kerning.GetAdvance(glyph, 299 - glyph);
            }
        }
    }

    SECTION("Random bytes")
    {
        std::minstd_rand random { 1 };
        for(int i = 0; i < 200; i++) {
            std::vector<uint8_t> part { font.begin() + gpos, font.begin() + gpos + 4000 };
            part.insert(part.begin(), 2, 0); // an offset of 0 is for no table
            for(int j = 0; j < 20; j++) {
                part[4 + random() % (i % 2 ? 300 : 3900)] = random();
            }
            const GposKerning kerning { part.data(), part.size(), 2 };
            for(uint32_t glyph = 0; glyph < 300; glyph += 7) {
                kerning.GetAdvance(glyph, 299 - glyph);
            }
        }
    }
}

TEST_CASE("Text gamma", "[font]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);

    KernedFont font;
    const auto coverage = [&](uint8_t of, uint32_t color) {
        // a bitmap is corrected once, so a new font for each
        KernedFont font;
        font.pixel = of;
        font.SetTextGamma(0.2f, 1.1875f);
        return static_cast<int>(*font.GetBitmapForColor(font.GetGlyph('A'), color));
    };

    SECTION("Off by default")
    {
        font.pixel = 0x40;
        CHECK(font.GetBitmapForColor(font.GetGlyph('A'), 0xFFFFFFFF) == &font.pixel);

        font.SetTextGamma(0.2f, 1.2f);
        CHECK(font.GetBitmapForColor(font.GetGlyph('A'), 0xFFFFFFFF) != &font.pixel);
        CHECK(font.GetBitmapForColor(font.GetGlyph(' '), 0xFFFFFFFF) == nullptr);

        font.SetTextGamma(0, 1);
        CHECK(font.GetBitmapForColor(font.GetGlyph('A'), 0xFFFFFFFF) == &font.pixel);
    }

    SECTION("Invalid values change nothing")
    {
        for(const auto& [contrast, gamma] : { std::pair { -0.1f, 1.0f }, { 1.1f, 1.0f }, { 0.0f, 0.0f }, { 0.0f, -1.0f }, { NAN, 1.0f } }) {
            font.SetTextGamma(contrast, gamma);
            CHECK(font.GetBitmapForColor(font.GetGlyph('A'), 0xFFFFFFFF) == &font.pixel);
        }
    }

    SECTION("The values of Skia")
    {
        const int input[] = { 0, 32, 64, 128, 192, 255 };
        const std::pair<uint32_t, std::array<int, 6>> expected[] = {
            { 0xFF000000, { 0, 32, 64, 125, 187, 255 } },
            { 0xFF50555B, { 0, 34, 67, 131, 194, 255 } },
            { 0xFF8080FF, { 0, 35, 69, 134, 197, 255 } },
            { 0xFFB4B9C0, { 0, 36, 71, 136, 198, 255 } },
            { 0xFFFFFFFF, { 0, 44, 80, 143, 201, 255 } },
        };
        for(const auto& [color, values] : expected) {
            for(int i = 0; i < 6; i++) {
                INFO("color " << std::hex << color << ", coverage " << std::dec << input[i]);
                CHECK(coverage(input[i], color) == values[i]);
            }
        }
    }

    SECTION("Text is drawn with it")
    {
        font.pixel = 0x40;
        font.SetTextGamma(0.2f, 1.1875f);
        const int white = coverage(0x40, 0xFFFFFFFF);
        CHECK(static_cast<int>(DrawText<uint32_t>(font, "A", 0xFFFFFFFF, Format::XRGB8888)[0] & 0xFF) == white);
        // and again, from the copy that it has
        CHECK(static_cast<int>(DrawText<uint32_t>(font, "A", 0xFFFFFFFF, Format::XRGB8888)[0] & 0xFF) == white);
        CHECK(font.pixel == 0x40);
    }
}
