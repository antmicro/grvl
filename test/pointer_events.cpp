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
#include <grvl/grvl.h>

#include <memory>
#include <string>

using namespace grvl;

namespace {

    struct PointerFixture {
        Manager& manager;

        PointerFixture()
            : manager(Initialize())
        {
        }

        static Manager& Initialize()
        {
            gui_callbacks_t callbacks {};
            grvl::grvl::Init(&callbacks);
            grvl::test::InitializeManager(100, 100);
            return Manager::GetInstance();
        }

        /// Shows a document. Its callbacks can use Note(component, text) to add "<id>:<text> " to the log.
        void Show(const std::string& body)
        {
            REQUIRE(manager.BuildFromXMLString(R"XML(<doc><script>
                var log = "";
                function Note(component, text) { log += component.name + ":" + text + " "; }
                function NotePosition(component) { var p = GetPointer(); Note(component, p.x + "," + p.y); }
                function NoteWheel(component) { var p = GetPointer(); Note(component, p.wheelX + "," + p.wheelY); }
            </script>)XML" + body
                                               + "</doc>")
                    != -1);
            manager.InitializationFinished();
            manager.SetActiveScreen("home", 0);
        }

        static std::string Evaluate(const std::string& expression)
        {
            std::string result;
            std::string error;
            REQUIRE(JSEngine::EvaluateExpression(expression, result, error));
            return result;
        }

        /// Runs the callbacks, returns what they noted since the last time.
        std::string Log()
        {
            manager.MainLoopIteration();
            const std::string log = Evaluate("log");
            Evaluate("log = ''");
            return log;
        }

        void Click(PointerButton button, int32_t x, int32_t y)
        {
            manager.ProcessPointerButton(button, true, x, y);
            manager.ProcessPointerButton(button, false, x, y);
        }
    };

    constexpr const char* HOVER = R"XML( onPointerEnter="Note('enter')" onPointerLeave="Note('leave')" )XML";

} // namespace

TEST_CASE_METHOD(PointerFixture, "Pointer enters and leaves components and their containers", "[pointer]")
{
    Show(std::string(R"XML(<customView id="home">
        <division id="box" x="10" y="10" width="80" height="40" )XML")
         + HOVER + R"XML(>
            <button id="a" x="0" y="0" width="40" height="40" )XML"
         + HOVER + R"XML(/>
            <button id="b" x="40" y="0" width="40" height="40" )XML"
         + HOVER + R"XML(/>
        </division>
    </customView>)XML");

    manager.ProcessPointerMotion(5, 5);
    REQUIRE(Log() == "");

    // The first column and row belong to a component, the ones after its end don't
    manager.ProcessPointerMotion(10, 10);
    REQUIRE(Log() == "box:enter a:enter ");

    manager.ProcessPointerMotion(49, 49);
    REQUIRE(Log() == "");

    // Between children the container is not left
    manager.ProcessPointerMotion(50, 49);
    REQUIRE(Log() == "a:leave b:enter ");

    manager.ProcessPointerMotion(50, 50);
    REQUIRE(Log() == "b:leave box:leave ");

    manager.ProcessPointerMotion(50, 20);
    REQUIRE(Log() == "box:enter b:enter ");

    manager.ProcessPointerLeave();
    REQUIRE(Log() == "b:leave box:leave ");
}

TEST_CASE_METHOD(PointerFixture, "Hover follows changes under a pointer that does not move", "[pointer]")
{
    Show(std::string(R"XML(<customView id="home">
        <button id="below" x="0" y="0" width="100" height="100" )XML")
         + HOVER + R"XML(/>
        <button id="above" x="0" y="0" width="50" height="50" visible="false" )XML"
         + HOVER + R"XML(/>
    </customView>
    <popup id="popup" x="0" y="0" width="30" height="30">
        <button id="close" x="0" y="0" width="30" height="30" )XML"
         + HOVER + R"XML(/>
    </popup>)XML");

    manager.ProcessPointerMotion(20, 20);
    REQUIRE(Log() == "below:enter ");

    manager.FindElementInTheActiveScreenById("above")->SetVisible(true);
    REQUIRE(Log() == "below:leave above:enter ");

    manager.ShowPopup("popup");
    REQUIRE(Log() == "above:leave close:enter ");

    // A popup takes the whole display, as it does for touches
    manager.ProcessPointerMotion(60, 60);
    REQUIRE(Log() == "close:leave ");

    manager.ClosePopup();
    REQUIRE(Log() == "below:enter ");
}

TEST_CASE_METHOD(PointerFixture, "Only containers with pointer events stop the pointer", "[pointer]")
{
    Show(R"XML(<customView id="home">
        <button id="below" x="0" y="0" width="100" height="100" onRightClick="Note('click')"/>
        <division id="plain" x="0" y="0" width="50" height="50"/>
        <division id="handling" x="50" y="0" width="50" height="50" onRightClick="Note('click')"/>
    </customView>)XML");

    Click(PointerButton::Right, 20, 20);
    REQUIRE(Log() == "below:click ");

    Click(PointerButton::Right, 70, 20);
    REQUIRE(Log() == "handling:click ");
}

TEST_CASE_METHOD(PointerFixture, "Right and middle clicks go to the innermost component that handles them", "[pointer]")
{
    Show(R"XML(<customView id="home" onRightClick="Note('right')">
        <division id="box" x="0" y="0" width="50" height="50" onRightClick="Note('right')" onMiddleClick="Note('middle')">
            <label id="label" x="0" y="0" width="20" height="20"/>
            <button id="button" x="20" y="0" width="20" height="20" onClick="Note('left')" onRightClick="Note('right')"/>
        </division>
    </customView>)XML");

    SECTION("bubbling")
    {
        Click(PointerButton::Right, 5, 5);
        REQUIRE(Log() == "box:right ");
        Click(PointerButton::Right, 25, 5);
        REQUIRE(Log() == "button:right ");
        Click(PointerButton::Middle, 25, 5);
        REQUIRE(Log() == "box:middle ");
        Click(PointerButton::Right, 80, 80);
        REQUIRE(Log() == "home:right ");
        Click(PointerButton::Middle, 80, 80);
        REQUIRE(Log() == "");
    }

    SECTION("a release over another component is not a click")
    {
        manager.ProcessPointerButton(PointerButton::Right, true, 25, 5);
        manager.ProcessPointerButton(PointerButton::Right, false, 80, 80);
        REQUIRE(Log() == "");

        // neither is a release without a press
        manager.ProcessPointerButton(PointerButton::Right, false, 25, 5);
        REQUIRE(Log() == "");
    }

    SECTION("the buttons are separate")
    {
        manager.ProcessPointerButton(PointerButton::Right, true, 25, 5);
        Click(PointerButton::Middle, 25, 5);
        manager.ProcessPointerButton(PointerButton::Right, false, 25, 5);
        REQUIRE(Log() == "box:middle button:right ");
    }
}

TEST_CASE_METHOD(PointerFixture, "Callbacks get the position of their event", "[pointer]")
{
    Show(R"XML(<customView id="home">
        <button id="button" x="0" y="0" width="50" height="50" onPointerMove="NotePosition"
                onRightClick="NotePosition" onClick="NotePosition"/>
    </customView>)XML");

    // Moves between two iterations are merged, but not with the ones on the other side of a click
    manager.ProcessPointerMotion(1, 1);
    manager.ProcessPointerMotion(2, 3);
    Click(PointerButton::Right, 2, 3);
    manager.ProcessPointerMotion(4, 5);
    manager.ProcessPointerMotion(6, 7);
    REQUIRE(Log() == "button:2,3 button:2,3 button:6,7 ");

    // A plain touch has a position too
    manager.ProcessPointerLeave();
    manager.ProcessTouchPoint(true, 30, 31);
    manager.ProcessTouchPoint(false, 30, 31);
    REQUIRE(Log() == "button:30,31 ");
    REQUIRE(manager.GetPointer().x == 30);
    REQUIRE(manager.GetPointer().y == 31);
}

TEST_CASE_METHOD(PointerFixture, "Wheel rotations are added up", "[pointer]")
{
    Show(R"XML(<customView id="home" onWheel="NoteWheel">
        <button id="button" x="0" y="0" width="50" height="50"/>
    </customView>)XML");

    manager.ProcessPointerWheel(0.0f, 1.0f, 10, 10);
    manager.ProcessPointerWheel(0.5f, -0.25f, 10, 10);
    REQUIRE(Log() == "home:0.5,0.75 ");

    // Only during the event
    REQUIRE(manager.GetPointer().wheelY == 0.0f);
}

TEST_CASE_METHOD(PointerFixture, "The wheel scrolls a view", "[pointer]")
{
    Show(R"XML(<customView id="home" onWheel="NoteWheel">
        <ScrollPanel id="panel" x="0" y="0" width="50" height="50">
            <button id="first" x="0" y="0" width="50" height="50"/>
            <button id="second" x="0" y="50" width="50" height="50" onWheel="NoteWheel"/>
        </ScrollPanel>
    </customView>)XML");

    auto* panel = dynamic_cast<VerticalScrollView*>(manager.FindElementInTheActiveScreenById("panel"));
    REQUIRE(panel != nullptr);

    SECTION("by a step for each notch, up to the end")
    {
        manager.ProcessPointerWheel(0.0f, 0.5f, 10, 10);
        REQUIRE(panel->GetScrollingValue() == 20);
        manager.ProcessPointerWheel(0.0f, 1.0f, 10, 10);
        REQUIRE(panel->GetScrollingValue() == 50);
        REQUIRE(Log() == "");

        manager.ProcessPointerWheel(0.0f, -5.0f, 10, 49);
        REQUIRE(Log() == "second:0,-5 ");
        REQUIRE(panel->GetScrollingValue() == 50);
    }

    SECTION("by parts of a pixel")
    {
        for(int i = 0; i < 8; ++i) {
            manager.ProcessPointerWheel(0.0f, 1.0f / 128.0f, 10, 10);
        }
        REQUIRE(panel->GetScrollingValue() == 2);
        REQUIRE(Log() == "");
    }

    SECTION("and its container gets what is past the end")
    {
        manager.ProcessPointerWheel(0.0f, -1.0f, 10, 10);
        REQUIRE(panel->GetScrollingValue() == 0);
        REQUIRE(Log() == "home:0,-1 ");

        panel->DisableScrolling();
        manager.ProcessPointerWheel(0.0f, 1.0f, 10, 10);
        REQUIRE(panel->GetScrollingValue() == 0);
        REQUIRE(Log() == "home:0,1 ");
    }
}

TEST_CASE_METHOD(PointerFixture, "Pointer coordinates include scrolling", "[pointer]")
{
    Show(R"XML(<customView id="home">
        <ScrollPanel id="panel" x="10" y="10" width="50" height="50">
            <button id="first" x="0" y="0" width="50" height="50" onRightClick="Note('click')"/>
            <button id="second" x="0" y="50" width="50" height="50" onRightClick="Note('click')"/>
        </ScrollPanel>
    </customView>)XML");

    Click(PointerButton::Right, 20, 50);
    REQUIRE(Log() == "first:click ");

    dynamic_cast<VerticalScrollView*>(manager.FindElementInTheActiveScreenById("panel"))->SetScrollingValue(20);
    Click(PointerButton::Right, 20, 50);
    REQUIRE(Log() == "second:click ");

    // Scrolled out of the panel
    Click(PointerButton::Right, 20, 65);
    REQUIRE(Log() == "");
}

TEST_CASE_METHOD(PointerFixture, "A component can be deleted with pointer events pending or running", "[pointer]")
{
    Show(R"XML(<script>
        function Remove(component) { Note(component, "remove"); GetElementById("box").RemoveElement(component.name); }
    </script>
    <customView id="home">
        <division id="box" x="0" y="0" width="100" height="50">
            <button id="a" x="0" y="0" width="50" height="50" onPointerLeave="Note('leave')" onPointerMove="Note('move')" onRightClick="Remove"/>
            <button id="b" x="50" y="0" width="50" height="50" onPointerEnter="Note('enter')"/>
        </division>
    </customView>)XML");

    SECTION("by its own callback")
    {
        manager.ProcessPointerMotion(10, 10);
        Click(PointerButton::Right, 10, 10);
        manager.ProcessPointerMotion(11, 11);
        REQUIRE(Log() == "a:move a:remove ");
    }

    SECTION("from outside")
    {
        manager.ProcessPointerMotion(10, 10);
        manager.ProcessPointerButton(PointerButton::Right, true, 10, 10);
        dynamic_cast<Container*>(manager.FindElementInTheActiveScreenById("box"))->RemoveElement("a");
        manager.ProcessPointerButton(PointerButton::Right, false, 10, 10);
        REQUIRE(Log() == "");
    }

    manager.ProcessPointerMotion(60, 10);
    REQUIRE(Log() == "b:enter ");
}

TEST_CASE_METHOD(PointerFixture, "A copied component has its own pointer events", "[pointer]")
{
    Show(R"XML(<customView id="home">
        <division id="box" x="0" y="0" width="100" height="50">
            <button id="a" x="0" y="0" width="50" height="50" onRightClick="Note('click')"/>
        </division>
    </customView>)XML");

    auto* box = dynamic_cast<Container*>(manager.FindElementInTheActiveScreenById("box"));
    Component* clone = box->GetElement("a")->Clone();
    clone->SetID("clone");
    clone->SetX(50);
    box->AddElement(clone);
    box->RemoveElement("a");

    Click(PointerButton::Right, 60, 10);
    REQUIRE(Log() == "clone:click ");
    Click(PointerButton::Right, 10, 10);
    REQUIRE(Log() == "");
}

TEST_CASE_METHOD(PointerFixture, "Components that are not interactive let touches and the pointer through", "[pointer]")
{
    Show(R"XML(<customView id="home">
        <button id="button" x="0" y="0" width="100" height="100" onClick="Note('click')" onRightClick="Note('right')"/>
        <label id="label" x="0" y="0" width="50" height="50" interactive="false" onRightClick="Note('right')"/>
        <slider id="slider" x="50" y="0" width="50" height="20" interactive="false"/>
        <division id="box" x="0" y="50" width="50" height="50" interactive="false" onRightClick="Note('right')">
            <button id="inside" x="0" y="0" width="50" height="50" onClick="Note('click')"/>
        </division>
        <ScrollPanel id="panel" x="50" y="50" width="50" height="50" interactive="false"/>
    </customView>)XML");

    const auto touch = [this](int32_t x, int32_t y) {
        manager.ProcessTouchPoint(true, x, y);
        manager.ProcessTouchPoint(false, x, y);
        Click(PointerButton::Right, x, y);
        return Log();
    };

    for(const auto& [x, y] : { std::pair { 10, 10 }, { 75, 10 }, { 10, 75 }, { 75, 75 } }) {
        INFO(x << "," << y);
        REQUIRE(touch(x, y) == "button:right button:click ");
    }

    Evaluate("GetElementById('box').interactive = true");
    REQUIRE(touch(10, 75) == "box:right inside:click ");
    REQUIRE(Evaluate("GetElementById('label').interactive") == "false");

    std::unique_ptr<Component> clone { manager.FindElementInTheActiveScreenById("label")->Clone() };
    REQUIRE(!clone->IsInteractive());
}

TEST_CASE_METHOD(PointerFixture, "Footer gets touches and pointer events", "[pointer]")
{
    Show(R"XML(<footer height="20">
        <button id="tab" x="10" y="0" width="30" height="20" onClick="Note('click')" onPointerEnter="Note('enter')" onRightClick="Note('right')"/>
    </footer>
    <customView id="home">
        <button id="above" x="10" y="0" width="30" height="80" onClick="Note('click')"/>
    </customView>)XML");

    manager.ProcessPointerMotion(20, 90);
    REQUIRE(Log() == "tab:enter ");

    manager.ProcessTouchPoint(true, 20, 90);
    manager.ProcessTouchPoint(false, 20, 90);
    REQUIRE(Log() == "tab:click ");

    Click(PointerButton::Right, 20, 90);
    REQUIRE(Log() == "tab:right ");

    manager.ProcessTouchPoint(false, 20, 70);
    manager.ProcessTouchPoint(true, 20, 70);
    manager.ProcessTouchPoint(false, 20, 70);
    REQUIRE(Log() == "above:click ");
}

TEST_CASE_METHOD(PointerFixture, "JavaScript reads and sets the value of a slider", "[slider]")
{
    Show(R"XML(<customView id="home"><slider id="volume" x="0" y="0" width="100" height="20" minValue="10" maxValue="50"/></customView>)XML");

    REQUIRE(Evaluate("GetElementById('volume').value") == "10");
    REQUIRE(Evaluate("GetElementById('volume').value = 30, GetElementById('volume').value") == "30");
    // out of the range
    REQUIRE(Evaluate("GetElementById('volume').value = 60, GetElementById('volume').value") == "30");
}
