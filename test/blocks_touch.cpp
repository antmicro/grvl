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
#include <grvl/container/Container.h>
#include <grvl/grvl.h>

#include <memory>
#include <string>

using namespace grvl;

namespace {

    uint64_t now = 0;

    struct BlockingFixture {
        Manager& manager;
        SoftwareCompositor* compositor;

        BlockingFixture()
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
            return Manager::GetInstance();
        }

        /// Shows components on a screen of 100x100. Note(text) adds to what Notes() gives.
        void Show(const std::string& body)
        {
            REQUIRE(manager.BuildFromXMLString(R"XML(<doc><script>
                var notes = "";
                function Note(text) { notes += text + " "; }
                function Clicked(component) { Note(component.name); }
                function Entered() { Note('enter'); }
                function Left() { Note('leave'); }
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

        /// Clicks at a point, and returns the names of what got it
        std::string Click(int x, int y)
        {
            manager.ProcessTouchPoint(true, x, y);
            After(10);
            manager.ProcessTouchPoint(false, x, y);
            After(10);
            return Notes();
        }

        std::string RightClick(int x, int y)
        {
            manager.ProcessPointerMotion(x, y);
            manager.ProcessPointerButton(PointerButton::Right, true, x, y);
            manager.ProcessPointerButton(PointerButton::Right, false, x, y);
            After(10);
            return Notes();
        }
    };

} // namespace

/// A button, and over it a panel with a button of its own
static std::string PanelOver(const std::string& attributes)
{
    return R"XML(
        <button id="below" width="100" height="100" onClick="Clicked" onRightClick="Clicked"/>
        <division id="panel" x="20" y="20" width="60" height="60" )XML"
        + attributes + R"XML(>
            <button id="inside" x="20" y="20" width="20" height="20" onClick="Clicked" onRightClick="Clicked"/>
        </division>)XML";
}

TEST_CASE_METHOD(BlockingFixture, "Touches go through the empty parts of a container", "[touch]")
{
    Show(PanelOver(""));
    CHECK(Click(25, 25) == "below ");
    CHECK(Click(50, 50) == "inside ");
    CHECK(Click(10, 10) == "below ");
    CHECK(RightClick(25, 25) == "below ");
}

TEST_CASE_METHOD(BlockingFixture, "A container that blocks touches", "[touch]")
{
    Show(PanelOver(R"(blocksTouch="true")"));

    CHECK(Click(25, 25).empty());
    CHECK(RightClick(25, 25).empty());

    // its first and last pixels
    CHECK(Click(20, 20).empty());
    CHECK(Click(79, 79).empty());
    CHECK(Click(19, 50) == "below ");
    CHECK(Click(81, 50) == "below ");

    // its children, also after a touch that it blocked
    CHECK(Click(50, 50) == "inside ");
    CHECK(Click(25, 25).empty());
    CHECK(Click(50, 50) == "inside ");
    CHECK(RightClick(50, 50) == "inside ");

    // a touch that starts on it stays with it
    manager.ProcessTouchPoint(true, 25, 25);
    After(10);
    manager.ProcessTouchPoint(true, 50, 50);
    After(10);
    manager.ProcessTouchPoint(false, 50, 50);
    After(10);
    CHECK(Notes().empty());

    SECTION("Not when it is hidden")
    {
        Get("panel").SetVisible(false);
        CHECK(Click(25, 25) == "below ");
    }

    SECTION("Not when it is not interactive")
    {
        Get("panel").SetInteractive(false);
        CHECK(Click(25, 25) == "below ");
    }

    SECTION("Changed from JavaScript")
    {
        CHECK(Evaluate("GetElementById('panel').blocksTouch") == "true");
        Evaluate("GetElementById('panel').blocksTouch = false");
        CHECK(Click(25, 25) == "below ");
        Evaluate("GetElementById('panel').blocksTouch = true");
        CHECK(Click(25, 25).empty());
    }

    SECTION("Cloned")
    {
        const std::unique_ptr<Component> clone { Get("panel").Clone() };
        CHECK(dynamic_cast<Container&>(*clone).BlocksTouch());
    }
}

TEST_CASE_METHOD(BlockingFixture, "The pointer over a container that blocks touches", "[touch]")
{
    Show(R"XML(
        <button id="below" width="100" height="100" onPointerEnter="Entered" onPointerLeave="Left"/>
        <division id="panel" x="20" y="20" width="60" height="60" blocksTouch="true"/>)XML");

    manager.ProcessPointerMotion(10, 10);
    After(10);
    CHECK(Notes() == "enter ");
    manager.ProcessPointerMotion(30, 30);
    After(10);
    CHECK(Notes() == "leave ");
}
