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

#include <grvl/Manager.h>
#include <grvl/grvl.h>

#include <string>

using namespace grvl;

namespace {

    uint64_t now = 0;
    int longPresses = 0;

    /// A view of 100x100 with a button in its upper left quarter
    struct LongPressFixture {
        Manager& manager;

        LongPressFixture()
            : manager(Initialize())
        {
            longPresses = 0;
            manager.AddCallbackToContainer("Held", [](void*, const Event::ArgVector&) { ++longPresses; });
            REQUIRE(manager.BuildFromXMLString(R"XML(<doc><customView id="home" onLongPress="Held">
                <button id="button" width="50" height="50" text="" font="normal"/></customView></doc>)XML")
                    != -1);
            manager.InitializationFinished();
            manager.SetActiveScreen("home", 0);
            manager.MainLoopIteration();
        }

        static Manager& Initialize()
        {
            now = 10000;
            gui_callbacks_t callbacks {};
            callbacks.get_timestamp = [] { return now; };
            grvl::grvl::Init(&callbacks);
            test::InitializeManager(100, 100);
            return Manager::GetInstance();
        }

        void Touch(bool pressed, int x, int y, int milliseconds)
        {
            for(int passed = 0; passed < milliseconds; passed += 20) {
                manager.ProcessTouchPoint(pressed, x, y);
                manager.MainLoopIteration();
                now += 20;
            }
        }
    };

}

TEST_CASE_METHOD(LongPressFixture, "A view gets the long presses that no component took", "[view_long_press]")
{
    SECTION("held")
    {
        Touch(true, 80, 80, 900);
        REQUIRE(longPresses == 0);
        Touch(true, 82, 81, 600);
        REQUIRE(longPresses == 1);
        Touch(false, 82, 81, 100);
        Touch(true, 80, 80, 1200);
        REQUIRE(longPresses == 2);
    }

    SECTION("two short presses")
    {
        Touch(true, 80, 80, 700);
        Touch(false, 80, 80, 20);
        Touch(true, 80, 80, 700);
        Touch(false, 80, 80, 1500);
        REQUIRE(longPresses == 0);
    }

    SECTION("moved")
    {
        Touch(true, 80, 60, 100);
        Touch(true, 80, 90, 1500);
        REQUIRE(longPresses == 0);
    }

    SECTION("on a component")
    {
        Touch(true, 20, 20, 1500);
        REQUIRE(longPresses == 0);
    }
}
