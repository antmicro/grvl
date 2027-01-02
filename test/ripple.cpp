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
#include <grvl/component/Button.h>
#include <grvl/grvl.h>

#include <memory>
#include <string>

using namespace grvl;

namespace {

    uint64_t now = 0;

    /// Buttons on a white screen of 80x60
    struct RippleFixture {
        Manager& manager;
        SoftwareCompositor* compositor;

        RippleFixture()
            : manager(Initialize(compositor))
        {
        }

        static Manager& Initialize(SoftwareCompositor*& compositor)
        {
            now = 1000;
            gui_callbacks_t callbacks {};
            callbacks.get_timestamp = [] { return now; };
            grvl::grvl::Init(&callbacks);
            compositor = test::InitializeManager(80, 60);
            return Manager::GetInstance();
        }

        /// A white button of 60x40 at (10, 10)
        void Show(const std::string& attributes, const std::string& element = "button")
        {
            REQUIRE(manager.BuildFromXMLString(R"XML(<doc>
                <palette id="light"><color name="ripple" value="#80000000"/></palette>
                <palette id="dark"><color name="ripple" value="#80FF0000"/></palette>
                <customView id="home" backgroundColor="#FFFFFFFF"><)XML"
                                               + element + R"XML( id="button" x="10" y="10" width="60" height="40" backgroundColor="#FFFFFFFF" )XML"
                                               + attributes + "/></customView></doc>")
                    != -1);
            manager.InitializationFinished();
            manager.SetActiveScreen("home", 0);
            After(0);
        }

        void After(uint64_t milliseconds)
        {
            now += milliseconds;
            manager.MainLoopIteration();
        }

        Button& Get()
        {
            auto* button = dynamic_cast<Button*>(manager.FindElementInTheActiveScreenById("button"));
            REQUIRE(button != nullptr);
            return *button;
        }

        uint32_t Pixel(int x, int y)
        {
            // FinishFrame() swapped the buffers
            return reinterpret_cast<const uint32_t*>(compositor->GetFramebufferPointer(1))[y * 80 + x] & 0x00FFFFFF;
        }

        int CountOf(uint32_t color)
        {
            int count = 0;
            for(int y = 0; y < 60; y++) {
                for(int x = 0; x < 80; x++) {
                    count += Pixel(x, y) == color;
                }
            }
            return count;
        }
    };

    constexpr uint32_t WHITE = 0xFFFFFF;
    constexpr uint32_t HALF = 0x7F7F7F; // the ripple on white

} // namespace

TEST_CASE_METHOD(RippleFixture, "No ripple and no tint by default", "[ripple]")
{
    Show("");

    manager.ProcessPointerMotion(20, 20);
    manager.ProcessTouchPoint(true, 20, 20);
    for(int i = 0; i < 10; i++) {
        After(50);
        REQUIRE(CountOf(WHITE) == 80 * 60);
    }
}

TEST_CASE_METHOD(RippleFixture, "A ripple grows from the pressed point, and fades after the release", "[ripple]")
{
    Show(R"(rippleColor="#80000000")");

    manager.ProcessTouchPoint(true, 20, 20);
    After(0);
    CHECK(Pixel(20, 20) == HALF);
    CHECK(Pixel(30, 20) == WHITE);

    int covered = 0;
    for(int time = 50; time <= 200; time += 50) {
        After(50);
        INFO(time);
        CHECK(CountOf(HALF) > covered);
        covered = CountOf(HALF);
    }

    // the whole button and nothing else, as long as it is pressed
    for(int i = 0; i < 20; i++) {
        After(100);
    }
    CHECK(CountOf(HALF) == 60 * 40);
    CHECK(CountOf(WHITE) == 80 * 60 - 60 * 40);

    manager.ProcessTouchPoint(false, 20, 20);
    After(0);
    After(225);
    CHECK(Pixel(40, 30) > HALF);
    CHECK(Pixel(40, 30) < WHITE);
    After(200);
    CHECK(CountOf(WHITE) == 80 * 60);
}

TEST_CASE_METHOD(RippleFixture, "A short click shows its ripple too", "[ripple]")
{
    Show(R"(rippleColor="#80000000")");

    manager.ProcessTouchPoint(true, 20, 20);
    manager.ProcessTouchPoint(false, 20, 20);
    After(0);
    After(90);
    CHECK(Pixel(20, 20) == HALF);
    After(300);
    CHECK(CountOf(WHITE) == 80 * 60);
}

TEST_CASE_METHOD(RippleFixture, "A ripple stays in the round corners", "[ripple]")
{
    Show(R"(rippleColor="#80000000" borderType="box" borderArcRadius="20" borderColor="#FFFFFFFF" activeBorderColor="#FFFFFFFF")");

    manager.ProcessTouchPoint(true, 40, 30);
    After(0);
    After(400);
    CHECK(Pixel(40, 30) == HALF);
    CHECK(Pixel(40, 10) == HALF);
    CHECK(Pixel(12, 30) == HALF);
    CHECK(Pixel(11, 11) == WHITE);
    CHECK(Pixel(68, 48) == WHITE);
}

TEST_CASE_METHOD(RippleFixture, "A tint while the pointer is over the button", "[ripple]")
{
    Show(R"(hoverColor="#40000000" rippleColor="#80000000")");

    manager.ProcessPointerMotion(40, 30);
    After(0);
    After(60);
    CHECK(Pixel(12, 12) < WHITE);
    After(100);
    const uint32_t tinted = 0xBFBFBF;
    CHECK(CountOf(tinted) == 60 * 40);

    // the ripple is in place of the tint, not on top of it
    manager.ProcessTouchPoint(true, 15, 15);
    After(0);
    CHECK(Pixel(15, 15) == HALF);
    CHECK(Pixel(60, 40) == tinted);
    manager.ProcessTouchPoint(false, 15, 15);
    After(0);
    After(400);
    CHECK(CountOf(tinted) == 60 * 40);

    manager.ProcessPointerMotion(75, 55);
    After(0);
    After(200);
    CHECK(CountOf(WHITE) == 80 * 60);
}

TEST_CASE_METHOD(RippleFixture, "Other buttons have ripples too", "[ripple]")
{
    SECTION("SwitchButton as a toggle")
    {
        Show(R"(rippleColor="#80000000" showStateIndicator="false" switchOnBackgroundColor="#FFFFFFFF")", "SwitchButton");
    }
    SECTION("TextInput")
    {
        Show(R"(rippleColor="#80000000")", "textInput");
    }

    const uint32_t before = Pixel(12, 30);
    manager.ProcessTouchPoint(true, 12, 30);
    After(0);
    CHECK(Pixel(12, 30) < before);
}

TEST_CASE_METHOD(RippleFixture, "Colors of a ripple", "[ripple]")
{
    Show(R"(rippleColor="@ripple")");
    CHECK(Get().GetRippleColor() == 0x80000000);
    REQUIRE(manager.SetPalette("dark"));
    CHECK(Get().GetRippleColor() == 0x80FF0000);

    std::string result;
    std::string error;
    REQUIRE(JSEngine::EvaluateExpression("GetElementById('button').hoverColor = 0x20FFFFFF", result, error));
    CHECK(Get().GetHoverColor() == 0x20FFFFFF);

    // a clone of a pressed button is not pressed
    manager.ProcessTouchPoint(true, 20, 20);
    After(0);
    const std::unique_ptr<Component> clone { Get().Clone() };
    Get().SetVisible(false);
    clone->SetPosition(0, 0);
    clone->Render(*compositor, 0, 0);
    compositor->WaitForQueue();
    compositor->FinishFrame();
    CHECK((Pixel(20, 20) & 0xFF) == (Pixel(50, 30) & 0xFF));
    CHECK(dynamic_cast<Button&>(*clone).GetRippleColor() == 0x80FF0000);
}
