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
#include <grvl/component/Component.h>
#include <grvl/grvl.h>

#include <memory>
#include <string>

using namespace grvl;

namespace {

    uint64_t now = 0;

    struct DragFixture {
        Manager& manager;
        SoftwareCompositor* compositor;

        DragFixture()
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
                function Started(c) { Note('start'); }
                function Moved(c) { Note(c.x + ',' + c.y); }
                function Ended(c) { Note('end'); }
                function Clicked(c) { Note('click'); }
                function Shrink(c) { c.width = 20; c.x = 60; }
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

        void Touch(bool touched, int x, int y)
        {
            manager.ProcessTouchPoint(touched, x, y);
            After(10);
        }

        std::string Position(const char* id)
        {
            return std::to_string(Get(id).GetX()) + "," + std::to_string(Get(id).GetY());
        }
    };

} // namespace

TEST_CASE_METHOD(DragFixture, "A button is dragged", "[drag]")
{
    Show(R"XML(<button id="box" x="20" y="20" width="20" height="20" draggable="true"
        onDragStart="Started" onDrag="Moved" onDragEnd="Ended" onClick="Clicked"/>)XML");

    SECTION("Follows the touch")
    {
        Touch(true, 30, 30);
        CHECK(!Get("box").IsDragged());
        Touch(true, 40, 35);
        CHECK(Get("box").IsDragged());
        CHECK(Position("box") == "30,25");
        Touch(true, 15, 70);
        CHECK(Position("box") == "5,60");
        Touch(true, 15, 70);
        Touch(false, 15, 70);
        CHECK(!Get("box").IsDragged());
        CHECK(Position("box") == "5,60");
        CHECK(Notes() == "start 30,25 5,60 end ");

        // and from its new place
        Touch(true, 10, 65);
        Touch(true, 50, 65);
        Touch(false, 50, 65);
        CHECK(Position("box") == "45,60");
    }

    SECTION("A small move is a click")
    {
        Touch(true, 30, 30);
        Touch(true, 33, 27);
        Touch(false, 33, 27);
        CHECK(Position("box") == "20,20");
        CHECK(Notes() == "click ");
    }

    SECTION("Stays in its container")
    {
        Touch(true, 30, 30);
        Touch(true, 500, 1);
        CHECK(Position("box") == "80,0");
        // the same point of it is under the touch again
        Touch(true, 50, 50);
        CHECK(Position("box") == "40,40");
        Touch(false, 50, 50);
    }

    SECTION("Limits")
    {
        Evaluate("GetElementById('box').dragMinX = -10");
        Evaluate("GetElementById('box').dragMaxX = 50");
        Evaluate("GetElementById('box').dragMinY = 20");
        Evaluate("GetElementById('box').dragMaxY = 20");
        Touch(true, 30, 30);
        Touch(true, 0, 60);
        CHECK(Position("box") == "-10,20");
        Touch(true, 99, 0);
        CHECK(Position("box") == "50,20");
        Evaluate("GetElementById('box').dragMaxX = null");
        CHECK(Evaluate("GetElementById('box').dragMaxX") == "80");
        Touch(true, 98, 0);
        CHECK(Position("box") == "80,20");
        Touch(false, 98, 0);
    }

    SECTION("A move in progress stops")
    {
        Get("box").MoveTo(80, 80, 1000);
        Touch(true, 30, 30);
        Touch(true, 40, 30);
        const std::string position = Position("box");
        After(500);
        CHECK(Position("box") == position);
        Touch(false, 40, 30);
    }

    SECTION("Turned off")
    {
        Evaluate("GetElementById('box').draggable = false");
        Touch(true, 30, 30);
        Touch(true, 60, 60);
        Touch(false, 60, 60);
        CHECK(Position("box") == "20,20");
        CHECK(Notes().empty());
    }

    SECTION("Turned off during a drag")
    {
        Touch(true, 30, 30);
        Touch(true, 40, 30);
        Evaluate("GetElementById('box').draggable = false");
        Touch(true, 60, 30);
        Touch(false, 60, 30);
        CHECK(Position("box") == "30,20");
    }

    SECTION("Cloned")
    {
        Evaluate("GetElementById('box').dragMaxX = 7");
        const std::unique_ptr<Component> clone { Get("box").Clone() };
        CHECK(clone->IsDraggable());
        CHECK(clone->GetDragLimit(Component::DragLimit::MaxX) == 7);
    }
}

TEST_CASE_METHOD(DragFixture, "A container is dragged by its empty parts", "[drag]")
{
    Show(R"XML(
        <button id="below" width="100" height="100" onClick="Clicked"/>
        <division id="window" x="10" y="10" width="60" height="60" draggable="true" onDragStart="Started" onDragEnd="Ended">
            <label id="title" width="40" height="20" text="title" interactive="false"/>
            <button id="close" x="40" width="20" height="20" onClick="Clicked"/>
            <division id="content" y="20" width="60" height="40" blocksTouch="true"/>
        </division>)XML");

    SECTION("By a label")
    {
        Touch(true, 20, 20);
        Touch(true, 30, 25);
        CHECK(Position("window") == "20,15");
        Touch(false, 30, 25);
        CHECK(Notes() == "start end ");
    }

    SECTION("Not by a button")
    {
        Touch(true, 60, 20);
        Touch(true, 90, 50);
        Touch(false, 90, 50);
        CHECK(Position("window") == "10,10");
        Touch(true, 60, 20);
        Touch(false, 60, 20);
        CHECK(Notes() == "click ");
    }

    SECTION("Not by content that blocks touches")
    {
        Touch(true, 30, 50);
        Touch(true, 60, 60);
        Touch(false, 60, 60);
        CHECK(Position("window") == "10,10");
        CHECK(Notes().empty());
    }

    SECTION("A click on it does not go through")
    {
        Touch(true, 20, 20);
        Touch(false, 20, 20);
        CHECK(Notes().empty());
    }

    SECTION("After a touch of a child")
    {
        Touch(true, 60, 20);
        Touch(false, 60, 20);
        Touch(true, 20, 20);
        Touch(true, 30, 20);
        Touch(false, 30, 20);
        CHECK(Position("window") == "20,10");
    }
}

TEST_CASE_METHOD(DragFixture, "A component larger than its container is panned", "[drag]")
{
    Show(R"XML(<division id="map" width="250" height="100" draggable="true"/>)XML");

    Touch(true, 50, 50);
    Touch(true, 70, 50);
    CHECK(Position("map") == "0,0");
    Touch(true, 10, 20);
    CHECK(Position("map") == "-40,0");
    Touch(false, 10, 20);
    for(int i = 0; i < 4; i++) {
        Touch(true, 90, 50);
        Touch(true, 10, 50);
        Touch(false, 10, 50);
    }
    CHECK(Position("map") == "-150,0");
}

TEST_CASE_METHOD(DragFixture, "A callback places what is dragged", "[drag]")
{
    Show(R"XML(<division id="window" width="100" height="40" draggable="true" onDragStart="Shrink"/>)XML");

    Touch(true, 70, 10);
    Touch(true, 70, 20);
    CHECK(Position("window") == "60,10");
    CHECK(Get("window").GetWidth() == 20);
    Touch(true, 60, 30);
    CHECK(Position("window") == "50,20");
    Touch(false, 60, 30);
}

TEST_CASE_METHOD(DragFixture, "A drag in a scroll view does not scroll it", "[drag]")
{
    Show(R"XML(<ListView id="list" width="100" height="100">
        <division width="100" height="300"><button id="box" x="20" y="20" width="20" height="20" draggable="true"/></division>
    </ListView>)XML");

    Touch(true, 30, 30);
    Touch(true, 40, 60);
    Touch(true, 50, 70);
    CHECK(Position("box") == "40,60");
    Touch(false, 50, 70);
    Touch(true, 50, 70);
    Touch(false, 50, 70);
    CHECK(Position("box") == "40,60");
}
