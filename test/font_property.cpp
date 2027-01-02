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
#include <grvl/component/Button.h>
#include <grvl/component/Label.h>
#include <grvl/grvl.h>

#include <string>

using namespace grvl;

namespace {

    uint64_t now = 0;

    struct WideFont : public Font {
        explicit WideFont(int16_t advance)
            : advance { advance }
        {
        }
        Glyph GetGlyph(uint32_t) override { return Glyph { nullptr, 0, 0, 0, 0, advance }; }
        int8_t GetKerning(uint32_t, uint32_t) const override { return 0; }

        int16_t advance;
    };

    struct FontFixture {
        Manager& manager;
        SoftwareCompositor* compositor;

        FontFixture()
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
            Manager& manager = Manager::GetInstance();
            manager.AddFontToFontContainer("normal", new WideFont(5));
            manager.AddFontToFontContainer("wide", new WideFont(9));
            return manager;
        }

        /// Shows components on a screen of 100x100.
        void Show(const std::string& body)
        {
            REQUIRE(manager.BuildFromXMLString(R"XML(<doc><customView id="home" backgroundColor="#FF000000">)XML"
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
    };

} // namespace

TEST_CASE_METHOD(FontFixture, "The font is a property", "[font]")
{
    Show(R"XML(
        <label id="label" width="100" height="20" text="ab"/>
        <button id="button" y="20" width="100" height="20" text="ab" font="wide"/>
        <textInput id="input" y="40" width="100" height="20"/>
        <ListItem id="item" y="60" width="100" height="20" type="StdListField" text="ab"/>)XML");

    CHECK(Evaluate("GetElementById('label').font") == "normal");
    CHECK(Evaluate("GetElementById('button').font") == "wide");

    CHECK(Evaluate("GetElementById('label').textWidth") == "10");
    Evaluate("GetElementById('label').font = 'wide'");
    CHECK(Evaluate("GetElementById('label').textWidth") == "18");
    CHECK(Evaluate("GetElementById('label').font") == "wide");

    for(const std::string id : { "button", "input", "item" }) {
        INFO(id);
        Evaluate("GetElementById('" + id + "').font = 'normal'");
        CHECK(Evaluate("GetElementById('" + id + "').font") == "normal");
        Evaluate("GetElementById('" + id + "').font = 'wide'");
        CHECK(Evaluate("GetElementById('" + id + "').font") == "wide");
    }
    CHECK(dynamic_cast<Button&>(Get("button")).GetButtonFont() == manager.GetFontPointer("wide"));

    Evaluate("GetElementById('button').icoFont = 'wide'");
    CHECK(Evaluate("GetElementById('button').icoFont") == "wide");
    CHECK(dynamic_cast<Button&>(Get("button")).GetIcoFont() == manager.GetFontPointer("wide"));
    After(10);
}

TEST_CASE_METHOD(FontFixture, "Names of fonts", "[font]")
{
    Show(R"XML(<label id="label" width="100" height="20" text="ab" font="wide"/>)XML");

    // as in XML
    Evaluate("GetElementById('label').font = 'missing'");
    CHECK(Evaluate("GetElementById('label').font") == "normal");

    manager.AddFontToFontContainer("another", manager.GetFontPointer("normal"));
    CHECK(Evaluate("GetElementById('label').font") == "another");

    WideFont unknown { 3 };
    dynamic_cast<Label&>(Get("label")).SetTextFont(&unknown);
    CHECK(Evaluate("GetElementById('label').font").empty());
    dynamic_cast<Label&>(Get("label")).SetTextFont(nullptr);
    CHECK(Evaluate("GetElementById('label').font").empty());
}
