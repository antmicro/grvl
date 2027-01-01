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

#include <string>

using namespace grvl;

namespace {

    uint64_t now = 0;

    struct TimerFixture {
        Manager& manager;

        TimerFixture()
            : manager(Initialize())
        {
            REQUIRE(manager.BuildFromXMLString("<doc><customView id='home'/></doc>") != -1);
            manager.InitializationFinished();
            manager.SetActiveScreen("home", 0);
            Run("var log = ''; function Note(text) { log += text + ' '; }");
        }

        static Manager& Initialize()
        {
            now = 1000;
            gui_callbacks_t callbacks {};
            callbacks.get_timestamp = []() { return now; };
            grvl::grvl::Init(&callbacks);
            grvl::test::InitializeManager(50, 50);
            return Manager::GetInstance();
        }

        static void Run(const std::string& code)
        {
            REQUIRE(JSEngine::LoadJavaScriptCode(code.data(), code.size()));
        }

        /// Lets the time pass, then returns what was noted in one iteration of the main loop.
        std::string After(uint64_t milliseconds)
        {
            now += milliseconds;
            manager.MainLoopIteration();

            std::string log;
            std::string error;
            REQUIRE(JSEngine::EvaluateExpression("log", log, error));
            Run("log = ''");
            return log;
        }
    };

} // namespace

TEST_CASE_METHOD(TimerFixture, "setTimeout calls a function once, with its arguments", "[js][timer]")
{
    Run("setTimeout(Note, 100, 'later'); setTimeout(function (a, b) { Note(a + b); }, 50, 1, 2); setTimeout(Note, undefined, 'now');");

    REQUIRE(After(0) == "now ");
    REQUIRE(After(49) == "");
    REQUIRE(After(1) == "3 ");
    REQUIRE(After(50) == "later ");
    REQUIRE(After(1000) == "");
}

TEST_CASE_METHOD(TimerFixture, "Timers due in the same iteration are called in the order of their time", "[js][timer]")
{
    Run("setTimeout(Note, 30, 'c'); setTimeout(Note, 10, 'a'); setTimeout(Note, 20, 'b1'); setTimeout(Note, 20, 'b2');");
    REQUIRE(After(100) == "a b1 b2 c ");
}

TEST_CASE_METHOD(TimerFixture, "setInterval keeps its pace", "[js][timer]")
{
    Run("setInterval(Note, 100, 'tick');");

    REQUIRE(After(100) == "tick ");
    REQUIRE(After(30) == "");
    // 20 ms late, which does not move the next one
    REQUIRE(After(90) == "tick ");
    REQUIRE(After(80) == "tick ");
    // after a long pause it does not catch up
    REQUIRE(After(1000) == "tick ");

    Run("setInterval(Note, 0, 'fast');");
    REQUIRE(After(1).find("fast fast") == std::string::npos);
}

TEST_CASE_METHOD(TimerFixture, "Timers can be cleared", "[js][timer]")
{
    SECTION("before they are due")
    {
        Run("var id = setTimeout(Note, 10, 'no'); setTimeout(Note, 10, 'yes'); clearTimeout(id); clearTimeout(id); clearTimeout(); clearTimeout(12345);");
        REQUIRE(After(10) == "yes ");
    }

    SECTION("by a function called in the same iteration")
    {
        Run("setTimeout(function () { clearTimeout(second); }, 10); var second = setTimeout(Note, 20, 'no');");
        REQUIRE(After(50) == "");
    }

    SECTION("by their own function")
    {
        Run("var count = 0; var id = setInterval(function () { Note(++count); if(count == 2) clearInterval(id); }, 10);");
        REQUIRE(After(10) == "1 ");
        REQUIRE(After(10) == "2 ");
        REQUIRE(After(10) == "");
    }
}

TEST_CASE_METHOD(TimerFixture, "A timer started by a timer waits for the next iteration", "[js][timer]")
{
    Run("function Again() { Note('again'); setTimeout(Again, 0); } setTimeout(Again, 0);");
    REQUIRE(After(0) == "again ");
    REQUIRE(After(0) == "again ");
}

TEST_CASE_METHOD(TimerFixture, "An error in a timer does not stop the others", "[js][timer]")
{
    Run("setInterval(function () { Note('bad'); missing(); }, 10); setTimeout(Note, 10, 'good');");
    REQUIRE(After(10) == "bad good ");
    REQUIRE(After(10) == "bad ");

    std::string result;
    std::string error;
    REQUIRE(!JSEngine::EvaluateExpression("setTimeout('Note()', 10)", result, error));
}

TEST_CASE_METHOD(TimerFixture, "A timer redraws an idle screen once", "[js][timer]")
{
    manager.SetIdleThrottle(true);
    now += 10000;
    manager.MainLoopIteration(true);
    REQUIRE(!manager.ShouldRedraw());

    Run("setTimeout(Note, 10, 'x')");
    now += 10;
    manager.MainLoopIteration(false);
    REQUIRE(manager.ShouldRedraw());
    manager.MainLoopIteration(true);
    REQUIRE(!manager.ShouldRedraw());
}
