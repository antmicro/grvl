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
#include <grvl/component/Label.h>
#include <grvl/container/Division.h>
#include <grvl/grvl.h>

using namespace grvl;

namespace {

    /// Counts how many times it draws itself, a frame normally uses what it kept
    class CountingLabel : public Label {
    public:
        int drawn = 0;

        CountingLabel()
        {
            SetSize(10, 10);
        }

        void Redraw(Painter& painter, int32_t x, int32_t y) override
        {
            ++drawn;
        }
    };

}

TEST_CASE("A hidden container does not keep what its children drew", "[release_drawings]")
{
    gui_callbacks_t callbacks {};
    callbacks.get_timestamp = [] { return uint64_t { 1000 }; };
    grvl::grvl::Init(&callbacks);
    SoftwareCompositor* compositor = test::InitializeManager(100, 100);

    Division outer { 0, 0, 50, 50 };
    auto* inner = new Division(0, 0, 50, 50);
    auto* label = new CountingLabel();
    inner->AddElement(label);
    outer.AddElement(inner);

    const auto frame = [&] {
        outer.Render(*compositor, 0, 0);
        compositor->WaitForQueue();
    };

    frame();
    frame();
    REQUIRE(label->drawn == 1);

    SECTION("hidden and shown again")
    {
        outer.SetVisible(false);
        frame();
        REQUIRE(label->drawn == 1);
        outer.SetVisible(true);
        frame();
        frame();
        REQUIRE(label->drawn == 2);
    }

    SECTION("shown while it is visible")
    {
        outer.SetVisible(true);
        frame();
        REQUIRE(label->drawn == 1);
    }

    SECTION("hidden while it is hidden")
    {
        inner->SetVisible(false);
        outer.SetVisible(false);
        outer.SetVisible(true);
        inner->SetVisible(true);
        frame();
        REQUIRE(label->drawn == 2);
    }
}
