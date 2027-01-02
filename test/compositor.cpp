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
#include <catch2/generators/catch_generators.hpp>

#include "helpers.h"

#include <grvl/Font.h>
#include <grvl/Format.h>
#include <grvl/Manager.h>
#include <grvl/component/CircleProgressBar.h>
#include <grvl/component/Label.h>
#include <grvl/component/ProgressBar.h>
#include <grvl/component/SwitchButton.h>
#include <grvl/container/GridRow.h>
#include <grvl/grvl.h>
#include <grvl/render/SoftwareCompositor.h>
#include <grvl/render/SoftwareRasterizer.h>

#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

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

    uintptr_t shownFramebuffer = 0;

    void SetLayerPointer(uintptr_t address)
    {
        shownFramebuffer = address;
    }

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

TEST_CASE("Popup shadow dims the screen on a framebuffer without alpha", "[compositor]")
{
    gui_callbacks_t callbacks {};
    callbacks.set_layer_pointer = SetLayerPointer;
    grvl::grvl::Init(&callbacks);

    constexpr int width = 4;
    constexpr int height = 4;
    grvl::test::InitializeManager(width, height);
    Manager& manager = Manager::GetInstance();

    REQUIRE(manager.BuildFromXMLString(R"XML(
        <doc>
            <stylesheet></stylesheet>
            <customView id="home" backgroundColor="#FFFFFFFF" />
            <popup id="popup" x="0" y="0" width="1" height="1" backgroundColor="#FF000000" />
        </doc>
    )XML") != -1);
    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);

    const auto shownPixel = [&](int x, int y) {
        REQUIRE(shownFramebuffer != 0);
        return reinterpret_cast<const uint32_t*>(shownFramebuffer)[y * width + x] & 0x00FFFFFF;
    };

    manager.MainLoopIteration();
    REQUIRE(shownPixel(3, 3) == 0x00FFFFFF);

    manager.ShowPopup("popup");
    manager.MainLoopIteration();
    REQUIRE(shownPixel(0, 0) == 0x00000000);
    // Half of the white screen shows through the 0x7F shadow
    REQUIRE(shownPixel(3, 3) == 0x00808080);

    grvl::grvl::Destroy();
}

TEST_CASE("Rounded components keep their corners transparent on a framebuffer without alpha", "[compositor]")
{
    CompositorEnvironment environment;
    constexpr int width = 20;
    constexpr int height = 10;
    SoftwareCompositor compositor(width, height, Format::XRGB8888);

    ProgressBar bar;
    bar.SetPosition(0, 0);
    bar.SetSize(width, height);
    bar.SetBackgroundColor(0xFF00FF00);
    bar.SetBorderType(BorderTypeBits::BOX);
    bar.SetBorderArcRadius(5);

    auto background = compositor.CreateState(0, 0, width, height, 0xFFFFFFFFu);
    compositor.Enqueue(*background);
    bar.Draw(compositor, 0, 0);
    compositor.WaitForQueue();

    // The corner is outside the rounding, the center is inside it
    REQUIRE((ReadPixel(compositor, Format::XRGB8888, width, 0, 0) & 0x00FFFFFF) == 0x00FFFFFF);
    REQUIRE((ReadPixel(compositor, Format::XRGB8888, width, width / 2, height / 2) & 0x00FFFFFF) == 0x0000FF00);
}

TEST_CASE("Circle progress bar uses the upper-left corner as its position", "[compositor]")
{
    CompositorEnvironment environment;
    constexpr int width = 40;
    constexpr int height = 36;
    SoftwareCompositor compositor(width, height, Format::XRGB8888);

    CircleProgressBar bar(12, 10, 6, 3, 0, 360);
    bar.SetSize(21, 17);
    bar.SetColor(0xFF00FF00);
    bar.SetBackgroundColor(0xFF0000FF);
    bar.SetBorderColor(0xFF000000);
    bar.SetBorderType(BorderTypeBits::TOP);
    bar.SetProgressValue(50);

    auto background = compositor.CreateState(0, 0, width, height, 0xFFFFFFFFu);
    compositor.Enqueue(*background);
    bar.Draw(compositor, 3, 4);
    compositor.WaitForQueue();

    // The widget starts at (15, 14), and its ring is centered at (25, 22).
    REQUIRE((ReadPixel(compositor, Format::XRGB8888, width, 17, 14) & 0x00FFFFFF) == 0x00000000);
    REQUIRE((ReadPixel(compositor, Format::XRGB8888, width, 14, 14) & 0x00FFFFFF) == 0x00FFFFFF);
    REQUIRE((ReadPixel(compositor, Format::XRGB8888, width, 25, 22) & 0x00FFFFFF) == 0x00FFFFFF);
    REQUIRE((ReadPixel(compositor, Format::XRGB8888, width, 29, 22) & 0x00FFFFFF) == 0x0000FF00);
    REQUIRE((ReadPixel(compositor, Format::XRGB8888, width, 21, 22) & 0x00FFFFFF) == 0x000000FF);
}

TEST_CASE("Circle progress bar draws the parts of its ring", "[compositor]")
{
    CompositorEnvironment environment;
    constexpr int size = 60;
    constexpr uint32_t green = 0xFF00FF00;
    constexpr uint32_t blue = 0xFF0000FF;
    SoftwareCompositor compositor(size, size, Format::ARGB8888);

    // from the lower left over the top to the lower right, the middle of the ring is 25 pixels from the center
    CircleProgressBar bar(0, 0, 30, 10, 225, 135);
    bar.SetSize(size, size);
    bar.SetColor(green);
    bar.SetBackgroundColor(blue);
    bar.SetProgressValue(50);
    bar.SetRoundedEnds(GENERATE(false, true));

    auto background = compositor.CreateState(0, 0, size, size, 0xFFFFFFFFu);
    compositor.Enqueue(*background);
    bar.Draw(compositor, 0, 0);
    compositor.WaitForQueue();

    const auto pixel = [&](int x, int y) { return ReadPixel(compositor, Format::ARGB8888, size, x, y); };
    REQUIRE(pixel(5, 30) == green);
    REQUIRE(pixel(20, 7) == green);
    REQUIRE(pixel(40, 7) == blue);
    REQUIRE(pixel(55, 30) == blue);
    REQUIRE(pixel(30, 55) == 0xFFFFFFFF);
    REQUIRE(pixel(30, 30) == 0xFFFFFFFF);

    // The inner edge is smooth: besides the colors of the parts there are mixed ones
    int mixed = 0;
    for(int x = 0; x < size; ++x) {
        mixed += pixel(x, 15) != green && pixel(x, 15) != blue && pixel(x, 15) != 0xFFFFFFFF;
    }
    REQUIRE(mixed > 0);
}

TEST_CASE("Antialiased edges drawn on a transparent state keep their color", "[compositor]")
{
    CompositorEnvironment environment;
    constexpr int width = 24;
    constexpr int height = 24;
    SoftwareCompositor compositor(width, height, Format::XRGB8888);

    // a red disc and a red slanted line, both antialiased, on a transparent state shown over white
    auto background = compositor.CreateState(0, 0, width, height, 0xFFFFFFFFu);
    auto shapes = compositor.CreateState(0, 0, width, height, Format::ARGB8888);
    shapes->GetRasterizer().FillCircle(8, 8, 5, 0xFFFF0000);
    shapes->GetRasterizer().DrawLine(3.0f, 20.0f, 21.0f, 14.0f, 0xFFFF0000, 3.0f);
    compositor.Enqueue(*background);
    compositor.Enqueue(*shapes);
    compositor.WaitForQueue();

    // Red over white keeps the red channel full everywhere: the edges fade to white, not through a darker red
    int edges = 0;
    for(int y = 0; y < height; ++y) {
        for(int x = 0; x < width; ++x) {
            const uint32_t pixel = ReadPixel(compositor, Format::XRGB8888, width, x, y);
            INFO("pixel " << x << "," << y << ": " << std::hex << pixel);
            REQUIRE((pixel & 0x00FF0000) == 0x00FF0000);
            const uint32_t green = (pixel >> 8) & 0xFF;
            edges += green > 0 && green < 0xFF;
        }
    }
    // there were antialiased edges to check
    REQUIRE(edges > 10);
}

TEST_CASE("Rotated compositor shows the frame turned by 90 degrees", "[compositor]")
{
    CompositorEnvironment environment;
    constexpr int width = 5;
    constexpr int height = 3;

    // The same scene: a background, an opaque and a semi-transparent rectangle, and a clipped state
    const auto drawScene = [&](SoftwareCompositor& compositor) {
        auto background = compositor.CreateState(0, 0, width, height, 0xFF102030u);
        auto opaque = compositor.CreateState(1, 0, 2, 2, 0xFFFF0000u);
        auto shade = compositor.CreateState(2, 1, 3, 2, 0x8000FF00u);
        auto pattern = compositor.CreateState(0, 0, 3, 1, Format::ARGB8888);
        pattern->GetRasterizer().FillRectangle(0, 0, 1, 1, 0xFF0000FF);
        pattern->GetRasterizer().FillRectangle(2, 0, 1, 1, 0xFFFFFFFF);
        pattern->SetPosition(-1, 2);
        for(const auto* state : { background.get(), opaque.get(), shade.get(), pattern.get() }) {
            compositor.Enqueue(*state);
        }
        compositor.WaitForQueue();
        compositor.FinishFrame();
    };

    SoftwareCompositor plain(width, height, Format::XRGB8888);
    SoftwareCompositor rotated(width, height, Format::XRGB8888);
    rotated.SetRotation(true);
    REQUIRE(rotated.IsRotated());
    drawScene(plain);
    drawScene(rotated);

    // The finished frame is in framebuffer 1 after the swap; the rotated one is `height` pixels wide
    const auto* expected = reinterpret_cast<const uint32_t*>(plain.GetFramebufferPointer(1));
    const auto* shown = reinterpret_cast<const uint32_t*>(rotated.GetFramebufferPointer(1));
    for(int y = 0; y < height; ++y) {
        for(int x = 0; x < width; ++x) {
            INFO("pixel " << x << "," << y);
            REQUIRE(shown[(width - 1 - x) * height + y] == expected[y * width + x]);
        }
    }
}

TEST_CASE("Manager shows a rotated frame in the framebuffers given to its compositor", "[compositor]")
{
    gui_callbacks_t callbacks {};
    callbacks.set_layer_pointer = SetLayerPointer;
    grvl::grvl::Init(&callbacks);

    constexpr int width = 4;
    constexpr int height = 2;
    std::vector<uint32_t> framebuffers(width * height * 2, 0);
    auto* buffers = reinterpret_cast<uint8_t*>(framebuffers.data());
    grvl::test::InitializeManager(width, height, Format::XRGB8888, true,
                                  { buffers, buffers + width * height * sizeof(uint32_t) });
    Manager& manager = Manager::GetInstance();

    REQUIRE(manager.BuildFromXMLString(R"XML(
        <doc>
            <stylesheet></stylesheet>
            <customView id="home" backgroundColor="#FFFFFFFF">
                <division x="0" y="0" width="1" height="1" backgroundColor="#FFFF0000" />
            </customView>
        </doc>
    )XML") != -1);
    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);
    manager.MainLoopIteration();

    // The shown frame is one of the given framebuffers
    const auto* first = framebuffers.data();
    const auto* second = framebuffers.data() + width * height;
    const auto* shown = reinterpret_cast<const uint32_t*>(shownFramebuffer);
    REQUIRE((shown == first || shown == second));

    // Rotated: logical (x, y) is at (width - 1 - x) * height + y
    REQUIRE((shown[(width - 1) * height] & 0x00FFFFFF) == 0x00FF0000);
    REQUIRE((shown[0] & 0x00FFFFFF) == 0x00FFFFFF);

    grvl::grvl::Destroy();
}

TEST_CASE("Components redraw their state after a visual setter", "[compositor]")
{
    CompositorEnvironment environment;
    constexpr int width = 40;
    constexpr int height = 20;
    SoftwareCompositor compositor(width, height, Format::ARGB8888);

    const auto drawFrame = [&](Component& component) {
        auto background = compositor.CreateState(0, 0, width, height, 0xFF000000u);
        compositor.Enqueue(*background);
        component.Draw(compositor, 0, 0);
        compositor.WaitForQueue();
    };
    const auto countPixels = [&](uint32_t color) {
        int count = 0;
        for(int y = 0; y < height; ++y) {
            for(int x = 0; x < width; ++x) {
                count += ReadPixel(compositor, Format::ARGB8888, width, x, y) == color;
            }
        }
        return count;
    };

    SECTION("GridRow background color")
    {
        GridRow row;
        row.SetSize(width, height);
        row.SetBackgroundColor(0xFFFF0000);
        drawFrame(row);
        REQUIRE(countPixels(0xFFFF0000) == width * height);

        row.SetBackgroundColor(0xFF0000FF);
        drawFrame(row);
        REQUIRE(countPixels(0xFF0000FF) == width * height);
    }

    SECTION("SwitchButton ON color")
    {
        SwitchButton toggle;
        toggle.SetShowStateIndicator(false);
        toggle.SetSize(width, height);
        toggle.SetSwitchState(true);
        toggle.SetSwitchOnBackgroundColor(0xFFFF0000);
        drawFrame(toggle);
        REQUIRE(countPixels(0xFFFF0000) == width * height);

        toggle.SetSwitchOnBackgroundColor(0xFF0000FF);
        drawFrame(toggle);
        REQUIRE(countPixels(0xFF0000FF) == width * height);
    }

    SECTION("Label font")
    {
        GrvlBakedFont font(GRVL_TEST_FONT);
        Label label;
        label.SetSize(width, height);
        label.SetText("ab");
        label.SetTextColor(0xFFFFFFFF);
        drawFrame(label);
        REQUIRE(countPixels(0xFF000000) == width * height);

        label.SetTextFont(&font);
        drawFrame(label);
        REQUIRE(countPixels(0xFF000000) < width * height);
    }
}

TEST_CASE("Components redraw what they cache when a color changes", "[compositor]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);
    auto* compositor = grvl::test::InitializeManager(40, 40, Format::ARGB8888);
    Manager& manager = Manager::GetInstance();
    REQUIRE(manager.BuildFromXMLString(R"XML(
        <doc>
            <customView id="home" backgroundColor="#FF000001">
                <separator id="separator" x="0" y="5" width="20" foregroundColor="#FF000002"/>
                <ListView id="list" x="0" y="10" width="20" height="30" splitLineColor="#FF000003">
                    <ListItem id="first" height="10" backgroundColor="#FF000009"/>
                    <ListItem id="second" height="10" backgroundColor="#FF000009"/>
                </ListView>
            </customView>
            <popup id="popup" x="30" y="30" width="10" height="10" backgroundColor="#FF000004"/>
        </doc>
    )XML") != -1);
    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);

    const auto pixel = [&](int x, int y) {
        manager.MainLoopIteration();
        // FinishFrame() swapped the buffers
        return reinterpret_cast<const uint32_t*>(compositor->GetFramebufferPointer(1))[y * 40 + x] & 0x00FFFFFF;
    };

    REQUIRE(pixel(30, 2) == 1);
    REQUIRE(pixel(5, 5) == 2);
    REQUIRE(pixel(5, 19) == 3);

    manager.GetActiveScreen()->SetBackgroundColor(0xFF000011);
    manager.FindElementInTheActiveScreenById("separator")->SetForegroundColor(0xFF000012);
    dynamic_cast<ListView*>(manager.FindElementInTheActiveScreenById("list"))->SetSplitLineColor(0xFF000013);
    REQUIRE(pixel(30, 2) == 0x11);
    REQUIRE(pixel(5, 5) == 0x12);
    REQUIRE(pixel(5, 19) == 0x13);

    manager.ShowPopup("popup");
    REQUIRE(pixel(35, 35) == 4);
    manager.GetPopupFromContainer("popup")->SetBackgroundColor(0xFF000014);
    REQUIRE(pixel(35, 35) == 0x14);
}
