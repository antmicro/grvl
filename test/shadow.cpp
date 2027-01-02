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

#include <grvl/JSEngine.h>
#include <grvl/Manager.h>
#include <grvl/container/Division.h>
#include <grvl/grvl.h>

#include <cstdlib>
#include <memory>
#include <string>

using namespace grvl;

namespace {

    /// Draws components on a white screen of 100x100, a shadow makes it darker
    struct ShadowFixture {
        Manager& manager;
        SoftwareCompositor* compositor;

        ShadowFixture()
            : manager(Initialize(compositor))
        {
        }

        static Manager& Initialize(SoftwareCompositor*& compositor)
        {
            gui_callbacks_t callbacks {};
            grvl::grvl::Init(&callbacks);
            compositor = test::InitializeManager(100, 100);
            return Manager::GetInstance();
        }

        void Show(const std::string& body)
        {
            REQUIRE(manager.BuildFromXMLString(R"XML(<doc>
                <palette id="light"><color name="shadow" value="#FFFF0000"/></palette>
                <palette id="dark"><color name="shadow" value="#FF0000FF"/></palette>
                <customView id="home" backgroundColor="#FFFFFFFF">)XML"
                                               + body + "</customView></doc>")
                    != -1);
            manager.InitializationFinished();
            manager.SetActiveScreen("home", 0);
            manager.MainLoopIteration();
        }

        Component& Get(const char* id)
        {
            Component* component = manager.FindElementInTheActiveScreenById(id);
            REQUIRE(component != nullptr);
            return *component;
        }

        /// As it was drawn last
        uint32_t Pixel(int x, int y)
        {
            // FinishFrame() swapped the buffers
            return reinterpret_cast<const uint32_t*>(compositor->GetFramebufferPointer(1))[y * 100 + x] & 0x00FFFFFF;
        }

        uint32_t Blue(int x, int y) { return Pixel(x, y) & 0xFF; }

        static void Evaluate(const std::string& expression)
        {
            std::string result;
            std::string error;
            INFO(expression);
            REQUIRE(JSEngine::EvaluateExpression(expression, result, error));
        }
    };

    constexpr uint32_t WHITE = 0xFFFFFF;

} // namespace

TEST_CASE_METHOD(ShadowFixture, "No shadow by default", "[shadow]")
{
    Show(R"XML(<division id="box" x="30" y="30" width="40" height="40" backgroundColor="#FF008000"/>)XML");

    CHECK(Get("box").GetElevation() == 0);
    for(int i = 0; i < 100; i++) {
        INFO(i);
        CHECK(Pixel(50, i) == (i >= 30 && i < 70 ? 0x008000u : WHITE));
    }
}

TEST_CASE_METHOD(ShadowFixture, "A shadow is around the component", "[shadow]")
{
    Show(R"XML(<division id="box" x="30" y="30" width="40" height="40" backgroundColor="#FF008000" elevation="3"/>)XML");

    SECTION("Not over it")
    {
        CHECK(Pixel(30, 30) == 0x008000);
        CHECK(Pixel(69, 69) == 0x008000);
    }

    SECTION("Darker below, as the light is above")
    {
        CHECK(Blue(50, 70) < Blue(50, 29));
        CHECK(Blue(50, 29) < 0xFF);
    }

    SECTION("The same on the left and on the right")
    {
        for(int x = 0; x < 30; x++) {
            INFO(x);
            CHECK(Pixel(x, 50) == Pixel(99 - x, 50));
        }
    }

    SECTION("Fades out, up to 3 + 3 * 3 pixels away")
    {
        for(int y = 70; y < 99; y++) {
            INFO(y);
            CHECK(Blue(50, y) <= Blue(50, y + 1));
        }
        CHECK(Blue(50, 75) < 0xFF);
        CHECK(Pixel(50, 82) == WHITE);
        CHECK(Pixel(50, 17) == WHITE);
        CHECK(Pixel(17, 50) == WHITE);
    }

    SECTION("Without seams between its parts")
    {
        for(int y = 20; y < 79; y++) {
            INFO(y);
            CHECK(std::abs(static_cast<int>(Blue(28, y)) - static_cast<int>(Blue(28, y + 1))) < 24);
        }
    }

    SECTION("Moves and resizes with it")
    {
        const uint32_t below = Pixel(50, 72);
        Get("box").SetPosition(30, 20);
        Get("box").SetSize(40, 30);
        manager.MainLoopIteration();
        CHECK(Pixel(50, 52) == below);
        CHECK(Pixel(50, 72) == WHITE);
    }
}

TEST_CASE_METHOD(ShadowFixture, "A shadow follows round corners", "[shadow]")
{
    Show(R"XML(
        <division id="sharp" x="20" y="35" width="24" height="24" backgroundColor="#FF008000" elevation="1"/>
        <division id="round" x="56" y="35" width="24" height="24" backgroundColor="#FF008000" elevation="1" borderType="box" borderArcRadius="12"/>)XML");

    CHECK(Blue(19, 34) < 0xFF);
    CHECK(Pixel(55, 34) == WHITE);
    // inside the rectangle, outside the circle
    CHECK(Pixel(57, 57) != 0x008000);
    CHECK(Blue(58, 57) < 0xFF);
    CHECK(Blue(68, 59) < 0xFF);
}

TEST_CASE_METHOD(ShadowFixture, "A shadow does not show through a translucent component", "[shadow]")
{
    Show(R"XML(<division id="box" x="30" y="30" width="40" height="40" backgroundColor="#80000000" elevation="5"/>)XML");

    const uint32_t middle = Pixel(50, 50);
    for(int y = 30; y < 70; y++) {
        CHECK(Pixel(40, y) == middle);
    }
    Get("box").SetElevation(0);
    manager.MainLoopIteration();
    CHECK(Pixel(50, 50) == middle);
    CHECK(Pixel(50, 72) == WHITE);
}

TEST_CASE_METHOD(ShadowFixture, "A shadow has the opacity of the component", "[shadow]")
{
    Show(R"XML(<division id="box" x="30" y="30" width="40" height="40" backgroundColor="#FF008000" elevation="5"/>)XML");

    const int opaque = 0xFF - Blue(50, 74);
    REQUIRE(opaque > 20);

    Get("box").SetOpacity(0.5f);
    manager.MainLoopIteration();
    CHECK(std::abs(0xFF - static_cast<int>(Blue(50, 74)) - opaque / 2) <= 1);

    Get("box").SetOpacity(0);
    manager.MainLoopIteration();
    CHECK(Pixel(50, 74) == WHITE);

    Get("box").SetOpacity(1);
    Get("box").SetVisible(false);
    manager.MainLoopIteration();
    CHECK(Pixel(50, 74) == WHITE);
}

TEST_CASE_METHOD(ShadowFixture, "A container clips the shadows of its children", "[shadow]")
{
    Show(R"XML(<division x="30" y="0" width="70" height="72">
        <division id="box" x="0" y="30" width="40" height="40" backgroundColor="#FF008000" elevation="5"/>
    </division>)XML");

    CHECK(Blue(72, 50) < 0xFF);
    CHECK(Pixel(28, 50) == WHITE);
    CHECK(Blue(50, 71) < 0xFF);
    CHECK(Pixel(50, 72) == WHITE);
}

TEST_CASE_METHOD(ShadowFixture, "Properties of a shadow", "[shadow]")
{
    Show(R"XML(<division id="box" x="30" y="30" width="40" height="40" backgroundColor="#FF008000" shadowColor="@shadow"/>)XML");

    Evaluate("GetElementById('box').elevation = 2");
    manager.MainLoopIteration();
    CHECK((Pixel(50, 71) >> 16) == 0xFF); // red
    CHECK(Blue(50, 71) < 0xFF);

    REQUIRE(manager.SetPalette("dark"));
    manager.MainLoopIteration();
    CHECK(Blue(50, 71) == 0xFF);
    CHECK((Pixel(50, 71) >> 16) < 0xFF);

    Evaluate("GetElementById('box').shadowColor = 0");
    manager.MainLoopIteration();
    CHECK(Pixel(50, 71) == WHITE);

    Evaluate("GetElementById('box').elevation = -1");
    CHECK(Get("box").GetElevation() == 0);

    Get("box").SetElevation(4);
    const std::unique_ptr<Component> clone { Get("box").Clone() };
    CHECK(clone->GetElevation() == 4);
    CHECK(clone->GetShadowColor() == 0);
}
