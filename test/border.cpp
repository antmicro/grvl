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
#include <catch2/generators/catch_generators.hpp>

#include "helpers.h"

#include <grvl/Manager.h>
#include <grvl/grvl.h>

#include <cstdlib>
#include <string>

using namespace grvl;

namespace {

    /// A component of 40x40 at (10, 10), on a red screen of 60x60
    struct BorderFixture {
        Manager& manager;
        SoftwareCompositor* compositor;

        BorderFixture()
            : manager(Initialize(compositor))
        {
        }

        static Manager& Initialize(SoftwareCompositor*& compositor)
        {
            gui_callbacks_t callbacks {};
            grvl::grvl::Init(&callbacks);
            compositor = test::InitializeManager(60, 60);
            return Manager::GetInstance();
        }

        void Show(const std::string& element, const std::string& attributes)
        {
            REQUIRE(manager.BuildFromXMLString(R"XML(<doc><customView id="home" backgroundColor="#FFFF0000"><)XML" + element
                                               + R"XML( id="box" x="10" y="10" width="40" height="40" )XML" + attributes
                                               + "/></customView></doc>")
                    != -1);
            manager.InitializationFinished();
            manager.SetActiveScreen("home", 0);
            manager.MainLoopIteration();
        }

        uint32_t Pixel(int x, int y)
        {
            // FinishFrame() swapped the buffers
            return reinterpret_cast<const uint32_t*>(compositor->GetFramebufferPointer(1))[y * 60 + x] & 0x00FFFFFF;
        }

        int CountOf(uint32_t color)
        {
            int count = 0;
            for(int y = 0; y < 60; y++) {
                for(int x = 0; x < 60; x++) {
                    count += Pixel(x, y) == color;
                }
            }
            return count;
        }
    };

    constexpr uint32_t RED = 0xFF0000;
    constexpr uint32_t WHITE = 0xFFFFFF;
    constexpr uint32_t GRAY = 0x7F7F7F; // half transparent black on white

} // namespace

TEST_CASE_METHOD(BorderFixture, "A translucent border is over the background", "[border]")
{
    const std::string element = GENERATE("division", "button");
    Show(element, R"(borderType="box" backgroundColor="#FFFFFFFF" borderColor="#80000000")");

    // no red from below the component
    CHECK(Pixel(10, 30) == GRAY);
    CHECK(Pixel(49, 30) == GRAY);
    CHECK(Pixel(30, 10) == GRAY);
    CHECK(Pixel(30, 49) == GRAY);
    // and no darker corners
    CHECK(CountOf(GRAY) == 4 * 39);
    CHECK(CountOf(WHITE) == 38 * 38);
}

TEST_CASE_METHOD(BorderFixture, "A translucent border is over the background in round corners", "[border]")
{
    const std::string element = GENERATE("division", "button");
    Show(element, R"(borderType="box" borderArcRadius="12" backgroundColor="#FFFFFFFF" borderColor="#80000000")");

    CHECK(Pixel(10, 30) == GRAY);
    CHECK(Pixel(49, 30) == GRAY);
    CHECK(Pixel(30, 10) == GRAY);
    CHECK(Pixel(30, 49) == GRAY);
    CHECK(Pixel(10, 10) == RED);

    for(int y = 10; y < 50; y++) {
        for(int x = 10; x < 50; x++) {
            INFO(x << ", " << y);
            // nothing is darker than the border, where its pixels would overlap
            CHECK((Pixel(x, y) >> 16) >= 0x7E);
            // the same in all corners
            CHECK(std::abs(static_cast<int>(Pixel(x, y) >> 16) - static_cast<int>(Pixel(59 - x, 59 - y) >> 16)) <= 2);
        }
    }
    CHECK(Pixel(13, 13) != WHITE);
    CHECK(Pixel(17, 17) == WHITE);
}

TEST_CASE_METHOD(BorderFixture, "A translucent border on one side", "[border]")
{
    SECTION("top")
    {
        Show("division", R"(borderType="top" backgroundColor="#FFFFFFFF" borderColor="#80000000")");
        CHECK(Pixel(10, 10) == GRAY);
        CHECK(Pixel(49, 10) == GRAY);
    }
    SECTION("right")
    {
        Show("division", R"(borderType="right" backgroundColor="#FFFFFFFF" borderColor="#80000000")");
        CHECK(Pixel(49, 10) == GRAY);
        CHECK(Pixel(49, 49) == GRAY);
    }
    SECTION("bottom")
    {
        Show("division", R"(borderType="bottom" backgroundColor="#FFFFFFFF" borderColor="#80000000")");
        CHECK(Pixel(10, 49) == GRAY);
        CHECK(Pixel(49, 49) == GRAY);
    }
    SECTION("left")
    {
        Show("division", R"(borderType="left" backgroundColor="#FFFFFFFF" borderColor="#80000000")");
        CHECK(Pixel(10, 10) == GRAY);
        CHECK(Pixel(10, 49) == GRAY);
    }
    CHECK(CountOf(GRAY) == 40);
    CHECK(CountOf(WHITE) == 39 * 40);
}

TEST_CASE_METHOD(BorderFixture, "A translucent background without a border color has no line around it", "[border]")
{
    SECTION("Rectangle")
    {
        Show("division", R"(borderType="box" backgroundColor="#80000000")");
        CHECK(CountOf(Pixel(30, 30)) == 40 * 40);
    }
    SECTION("Round corners")
    {
        Show("division", R"(borderType="box" borderArcRadius="12" backgroundColor="#80000000")");
        for(int i = 10; i < 50; i++) {
            CHECK(Pixel(10, i) >= Pixel(30, 30));
            CHECK(Pixel(i, i) >= Pixel(30, 30));
        }
        CHECK(Pixel(10, 30) == Pixel(30, 30));
    }
}

TEST_CASE_METHOD(BorderFixture, "An opaque border", "[border]")
{
    Show("division", R"(borderType="box" backgroundColor="#FFFFFFFF" borderColor="#FF0000FF")");
    CHECK(CountOf(0x0000FF) == 4 * 39);
    CHECK(CountOf(WHITE) == 38 * 38);
}
