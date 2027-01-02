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

#include <cmath>
#include <memory>
#include <string>

using namespace grvl;

namespace {

    uint64_t now = 0;

    struct MoveFixture {
        Manager& manager;
        SoftwareCompositor* compositor;

        MoveFixture()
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
                function Ended(component) { Note(component.name + component.x); }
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

        uint32_t Pixel(int x, int y)
        {
            // FinishFrame() swapped the buffers
            return reinterpret_cast<const uint32_t*>(compositor->GetFramebufferPointer(1))[y * 100 + x] & 0x00FFFFFF;
        }
    };

} // namespace

static const char* const BOX = R"XML(<division id="box" x="10" y="20" width="20" height="20" backgroundColor="#FFFFFFFF"/>)XML";

TEST_CASE_METHOD(MoveFixture, "A component moves to a position", "[move]")
{
    Show(BOX);
    Component& box = Get("box");
    CHECK(!box.IsMoving());

    box.MoveTo(50, 0, 200);
    CHECK(box.IsMoving());
    After(0);
    CHECK(box.GetX() == 10);
    CHECK(Pixel(10, 20) == 0xFFFFFF);

    int previous = 10;
    for(int i = 0; i < 9; i++) {
        After(20);
        CHECK(box.GetX() >= previous);
        CHECK(std::abs(20 - (box.GetX() - 10) / 2.0 - box.GetY()) <= 1); // on a straight line
        previous = box.GetX();
    }
    CHECK(previous > 40);

    After(20);
    CHECK(box.GetX() == 50);
    CHECK(box.GetY() == 0);
    CHECK(!box.IsMoving());
    CHECK(Pixel(50, 0) == 0xFFFFFF);
    CHECK(Pixel(69, 19) == 0xFFFFFF);
    CHECK(Pixel(10, 20) == 0);
}

TEST_CASE_METHOD(MoveFixture, "Moves from JavaScript", "[move]")
{
    Show(BOX);

    SECTION("End event, with the component in its place")
    {
        Evaluate("GetElementById('box').MoveTo(40, 40, 100, 'Ended')");
        After(50);
        CHECK(Notes().empty());
        After(50);
        CHECK(Notes() == "box40 ");
        After(200);
        CHECK(Notes().empty());
    }

    SECTION("Delay")
    {
        Evaluate("GetElementById('box').MoveTo(40, 40, 100, 50)");
        After(50);
        CHECK(Get("box").GetX() == 10);
        After(100);
        CHECK(Get("box").GetX() == 40);
    }

    SECTION("Both")
    {
        Evaluate("GetElementById('box').MoveTo(40, 40, 100, 'Ended', 50)");
        After(149);
        CHECK(Notes().empty());
        After(1);
        CHECK(Notes() == "box40 ");
    }

    SECTION("At once, and out of the container")
    {
        Evaluate("GetElementById('box').MoveTo(-15, -5, 0)");
        After(0);
        CHECK(Get("box").GetX() == -15);
        CHECK(Get("box").GetY() == -5);
        CHECK(Pixel(4, 14) == 0xFFFFFF);
        CHECK(Pixel(5, 14) == 0);
    }
}

TEST_CASE_METHOD(MoveFixture, "A move can be replaced and stopped", "[move]")
{
    Show(BOX);
    Component& box = Get("box");
    Evaluate("GetElementById('box').MoveTo(90, 20, 200, 'Ended')");
    After(100);
    const int middle = box.GetX();
    REQUIRE(middle > 10);

    SECTION("Replaced, from where it got to")
    {
        box.MoveTo(10, 20, 100);
        After(0);
        CHECK(box.GetX() == middle);
        After(100);
        CHECK(box.GetX() == 10);
    }

    SECTION("Stopped by x")
    {
        Evaluate("GetElementById('box').x = 5");
        CHECK(!box.IsMoving());
        After(300);
        CHECK(box.GetX() == 5);
    }

    SECTION("Stopped by a position")
    {
        box.SetPosition(middle, 20);
        After(300);
        CHECK(box.GetX() == middle);
    }

    After(300);
    CHECK(Notes().empty());
}

TEST_CASE_METHOD(MoveFixture, "A hidden component moves too", "[move]")
{
    Show(BOX);
    Get("box").SetVisible(false);
    Evaluate("GetElementById('box').MoveTo(40, 20, 100, 'Ended')");
    After(100);
    CHECK(Get("box").GetX() == 40);
    CHECK(Notes() == "box40 ");
}

TEST_CASE_METHOD(MoveFixture, "Clones and removed components", "[move]")
{
    Show(std::string("<division id=\"parent\" width=\"100\" height=\"100\">") + BOX + "</division>");
    Get("box").MoveTo(90, 20, 200);
    After(100);

    const std::unique_ptr<Component> clone { Get("box").Clone() };
    const int x = clone->GetX();
    CHECK(x == Get("box").GetX());
    CHECK(!clone->IsMoving());

    Evaluate("GetElementById('parent').RemoveElement('box')");
    After(50);
    After(200);
    CHECK(clone->GetX() == x);
}
