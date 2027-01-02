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
#include <grvl/component/Slider.h>
#include <grvl/container/VerticalScrollView.h>
#include <grvl/grvl.h>

#include <string>

using namespace grvl;

namespace {

    uint64_t now = 0;

    struct WheelFixture {
        Manager& manager;
        SoftwareCompositor* compositor;

        WheelFixture()
            : manager(Initialize(compositor))
        {
        }

        static Manager& Initialize(SoftwareCompositor*& compositor)
        {
            now = 1000;
            gui_callbacks_t callbacks {};
            callbacks.get_timestamp = [] { return now; };
            grvl::grvl::Init(&callbacks);
            compositor = test::InitializeManager(100, 100);
            Manager::GetInstance().AddFontToFontContainer("normal", new GrvlBakedFont(GRVL_TEST_FONT));
            return Manager::GetInstance();
        }

        /// Shows components on a screen of 100x100. Note(text) adds to what Notes() gives.
        void Show(const std::string& body)
        {
            REQUIRE(manager.BuildFromXMLString(R"XML(<doc><script>
                var notes = "";
                function Note(text) { notes += text + " "; }
                function Changed(c) { Note('changed'); }
                </script><customView id="home" backgroundColor="#FF000000">)XML"
                                               + body + "</customView></doc>")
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

        Component& Get(const char* id)
        {
            Component* component = manager.FindElementInTheActiveScreenById(id);
            REQUIRE(component != nullptr);
            return *component;
        }

        static std::string Evaluate(const std::string& expression)
        {
            std::string result;
            std::string error;
            INFO(expression);
            REQUIRE(JSEngine::EvaluateExpression(expression, result, error));
            return result;
        }

        /// What was noted since the last call
        static std::string Notes()
        {
            const std::string result = Evaluate("notes");
            Evaluate("notes = ''");
            return result;
        }

        Slider& GetSlider() { return dynamic_cast<Slider&>(Get("slider")); }

        /// Rotates the wheel over the slider, and returns its value
        float Wheel(float steps)
        {
            manager.ProcessPointerWheel(0, steps, 50, 10);
            After(10);
            return GetSlider().GetValue();
        }
    };

} // namespace

TEST_CASE_METHOD(WheelFixture, "A slider takes the wheel", "[slider][wheel]")
{
    Show(R"XML(<slider id="slider" width="100" height="20" wheelStep="5" onValueChange="Changed"/>)XML");
    GetSlider().SetValue(50);

    CHECK(Wheel(-1) == 55); // up
    CHECK(Notes() == "changed ");
    CHECK(Wheel(2) == 45);
    CHECK(Wheel(0.5) == 42.5);
    CHECK(Notes() == "changed changed ");

    CHECK(Wheel(-20) == 100);
    Notes();
    CHECK(Wheel(-1) == 100);
    CHECK(Notes().empty());
    CHECK(Wheel(1) == 95);

    const Slider copy { GetSlider() };
    CHECK(copy.GetWheelStep() == 5);
}

TEST_CASE_METHOD(WheelFixture, "A slider with steps keeps to them", "[slider][wheel]")
{
    Show(R"XML(<slider id="slider" width="100" height="20" wheelStep="1" type="Discrete" division="10" onValueChange="Changed"/>)XML");
    GetSlider().SetValue(50);

    CHECK(Wheel(-1) == 60);
    CHECK(Notes() == "changed ");

    // a touchpad reports small parts of a step
    CHECK(Wheel(-0.25) == 60);
    CHECK(Wheel(-0.25) == 60);
    CHECK(Wheel(-0.25) == 60);
    CHECK(Notes().empty());
    CHECK(Wheel(-0.25) == 70);
    CHECK(Notes() == "changed ");
}

TEST_CASE_METHOD(WheelFixture, "A slider leaves the wheel to the view around it by default", "[slider][wheel]")
{
    Show(R"XML(<ListView id="list" width="100" height="100">
        <division width="100" height="300"><slider id="slider" width="100" height="20"/></division>
    </ListView>)XML");
    GetSlider().SetValue(50);
    const auto& list = dynamic_cast<VerticalScrollView&>(Get("list"));

    SECTION("Default")
    {
        CHECK(Wheel(0.1) == 50);
        CHECK(list.GetScrollingValue() > 0);
    }

    SECTION("With a step, also at the end of its range")
    {
        GetSlider().SetWheelStep(50);
        CHECK(Wheel(0.5) == 25);
        CHECK(Wheel(1) == 0);
        CHECK(Wheel(1) == 0);
        CHECK(list.GetScrollingValue() == 0);
    }
}
