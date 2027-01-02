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
#include <grvl/Manager.h>
#include <grvl/component/KeyboardKey.h>
#include <grvl/grvl.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>

using namespace grvl;

namespace {

    constexpr int SIZE = 60;

    /// @return the first and the last row with a part of the text
    std::pair<int, int> FindText(const std::string& attributes)
    {
        gui_callbacks_t callbacks {};
        grvl::grvl::Init(&callbacks);

        SoftwareCompositor* compositor = grvl::test::InitializeManager(SIZE, SIZE);
        Manager& manager = Manager::GetInstance();
        manager.AddFontToFontContainer("normal", new GrvlBakedFont(GRVL_TEST_FONT));
        REQUIRE(manager.BuildFromXMLString(R"(<doc><customView id="home" backgroundColor="#FF000000">
            <KeyboardKey id="key" width="60" height="60" text="H" textColor="#FFFFFFFF" backgroundColor="#FF000000" )"
                                           + attributes + "/></customView></doc>")
                != -1);
        manager.InitializationFinished();
        manager.SetActiveScreen("home", 0);
        static_cast<KeyboardKey*>(manager.FindElementInTheActiveScreenById("key"))->SwitchKeyValue();
        manager.MainLoopIteration();

        int first = SIZE;
        int last = -1;
        const auto* pixels = reinterpret_cast<const uint32_t*>(compositor->GetFramebufferPointer(1));
        for(int i = 0; i < SIZE * SIZE; ++i) {
            if((pixels[i] & 0xFFFFFF) != 0) {
                first = std::min(first, i / SIZE);
                last = i / SIZE;
            }
        }
        return { first, last };
    }

} // namespace

TEST_CASE("KeyboardKey: a single text is in the center", "[component][keyboard]")
{
    const auto [first, last] = FindText("");
    REQUIRE(last >= first);
    REQUIRE(std::abs((first + last) / 2 - SIZE / 2) <= 2);
}

TEST_CASE("KeyboardKey: two texts are above each other", "[component][keyboard]")
{
    const auto [first, last] = FindText(R"(secondaryText="H" secondaryTextColor="#FFFFFFFF")");
    REQUIRE(first < SIZE / 2 - 5);
    REQUIRE(last > SIZE / 2 + 5);
}
