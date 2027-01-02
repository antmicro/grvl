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

    struct PaletteFixture {
        Manager& manager;
        SoftwareCompositor* compositor;

        PaletteFixture()
            : manager(Initialize(compositor))
        {
        }

        static Manager& Initialize(SoftwareCompositor*& compositor)
        {
            gui_callbacks_t callbacks {};
            grvl::grvl::Init(&callbacks);
            compositor = grvl::test::InitializeManager(40, 40, Format::ARGB8888);
            return Manager::GetInstance();
        }

        void Show(const std::string& body)
        {
            REQUIRE(manager.BuildFromXMLString(R"XML(<doc>
                <palette id="light">
                    <color name="one" value="#FF000001"/>
                    <color name="two" value="#FF000002"/>
                    <color name="three" value="#FF000003"/>
                </palette>
                <palette id="dark">
                    <color name="one" value="#FF000011"/>
                    <color name="two" value="#FF000012"/>
                </palette>)XML"
                                               + body + "</doc>")
                    != -1);
            manager.InitializationFinished();
            manager.SetActiveScreen("home", 0);
        }

        template <typename T = Component>
        T* Get(const char* id)
        {
            auto* component = dynamic_cast<T*>(manager.FindElementInTheActiveScreenById(id));
            REQUIRE(component != nullptr);
            return component;
        }

        static std::string Evaluate(const std::string& expression)
        {
            std::string result;
            std::string error;
            REQUIRE(JSEngine::EvaluateExpression(expression, result, error));
            return result;
        }

        uint32_t Pixel(int x, int y)
        {
            manager.MainLoopIteration();
            // FinishFrame() swapped the buffers
            return reinterpret_cast<const uint32_t*>(compositor->GetFramebufferPointer(1))[y * 40 + x] & 0x00FFFFFF;
        }
    };

} // namespace

TEST_CASE_METHOD(PaletteFixture, "Colors of a palette are drawn, and change with it", "[palette]")
{
    Show(R"XML(<customView id="home" backgroundColor="@one">
        <division id="box" x="0" y="0" width="20" height="20" backgroundColor="@two"/>
        <button id="button" x="0" y="20" width="20" height="20" backgroundColor="@three"/>
    </customView>)XML");

    REQUIRE(Pixel(30, 30) == 0x01);
    REQUIRE(Pixel(10, 10) == 0x02);
    REQUIRE(Pixel(10, 30) == 0x03);

    REQUIRE(manager.SetPalette("dark"));
    REQUIRE(manager.GetPalette() == "dark");
    REQUIRE(Pixel(30, 30) == 0x11);
    REQUIRE(Pixel(10, 10) == 0x12);
    // the dark one doesn't have it, so it comes from the first one
    REQUIRE(Pixel(10, 30) == 0x03);

    REQUIRE(!manager.SetPalette("missing"));
    REQUIRE(manager.GetPalette() == "dark");
    REQUIRE(Pixel(30, 30) == 0x11);

    REQUIRE(manager.SetPalette("light"));
    REQUIRE(Pixel(30, 30) == 0x01);
}

TEST_CASE_METHOD(PaletteFixture, "Colors that default to another one follow the palette with it", "[palette]")
{
    Show(R"XML(<customView id="home">
        <button id="button" width="20" height="20" backgroundColor="@one" activeBackgroundColor="#FF0000AA" textColor="@two" activeIcoColor="#FF0000BB"/>
        <textInput id="input" width="20" height="20" textColor="@two"/>
        <slider id="slider" width="20" height="20" barColor="@one" scrollColor="@two"/>
    </customView>)XML");

    for(const char* palette : { "light", "dark", "light" }) {
        INFO(palette);
        REQUIRE(manager.SetPalette(palette));
        const uint32_t base = palette == std::string("light") ? 0xFF000000 : 0xFF000010;

        auto* button = Get<Button>("button");
        REQUIRE(button->GetBackgroundColor() == base + 1);
        REQUIRE(button->GetBorderColor() == base + 1);
        REQUIRE(button->GetActiveBackgroundColor() == 0xFF0000AA);
        REQUIRE(button->GetActiveBorderColor() == 0xFF0000AA);
        REQUIRE(button->GetTextColor() == base + 2);
        REQUIRE(button->GetActiveTextColor() == base + 2);
        REQUIRE(button->GetIcoColor() == base + 2);
        REQUIRE(button->GetActiveIcoColor() == 0xFF0000BB);

        REQUIRE(Get<TextInput>("input")->GetCursorColor() == base + 2);
        REQUIRE(Get<Slider>("slider")->GetActiveBarColor() == base + 1);
        REQUIRE(Get<Slider>("slider")->GetActiveScrollColor() == base + 2);
    }
}

TEST_CASE_METHOD(PaletteFixture, "Every component with colors of its own follows the palette", "[palette]")
{
    Show(R"XML(<customView id="home">
        <label id="label" textColor="@one"/>
        <clock id="clock" foregroundColor="@one"/>
        <CircleProgressBar id="circle" startColor="@one" endColor="@two"/>
        <ProgressBar id="progress" progressBarColor="@one"/>
        <SwitchButton id="switch" switchOnBackgroundColor="@one" switchOnTextColor="@two"/>
        <ListView id="list" width="20" height="20"><ListItem id="item" height="10" textColor="@one" descriptionColor="@two"/></ListView>
    </customView>)XML");

    manager.SetPalette("dark");
    REQUIRE(Get<Label>("label")->GetTextColor() == 0xFF000011);
    REQUIRE(Get<Clock>("clock")->GetTextColor() == 0xFF000011);
    REQUIRE(Get<CircleProgressBar>("circle")->GetStartColor() == 0xFF000011);
    REQUIRE(Get<CircleProgressBar>("circle")->GetEndColor() == 0xFF000012);
    REQUIRE(Get<ProgressBar>("progress")->GetForegroundColor() == 0xFF000011);
    REQUIRE(Get<SwitchButton>("switch")->GetSwitchOnBackgroundColor() == 0xFF000011);
    REQUIRE(Get<SwitchButton>("switch")->GetSwitchOnTextColor() == 0xFF000012);
    REQUIRE(Get<ListItem>("item")->GetForegroundColor() == 0xFF000011);
    REQUIRE(Get<ListItem>("item")->GetActiveDescriptionColor() == 0xFF000012);
}

TEST_CASE_METHOD(PaletteFixture, "JavaScript can use the palette", "[palette][js]")
{
    Show(R"XML(<customView id="home">
        <button id="button" width="20" height="20" backgroundColor="@one" textColor="#FF0000AA"/>
    </customView>)XML");
    Evaluate("button = GetElementById('button')");

    Evaluate("button.textColor = '@two'");
    REQUIRE(Get<Button>("button")->GetTextColor() == 0xFF000002);
    REQUIRE(Evaluate("SetPalette('dark') + GetPalette()") == "truedark");
    REQUIRE(Get<Button>("button")->GetTextColor() == 0xFF000012);
    REQUIRE(Evaluate("GetColor('one') == 0xFF000011") == "true");
    REQUIRE(Evaluate("GetColor('missing')") == "undefined");

    // A number is fixed
    Evaluate("button.backgroundColor = 0xFF0000CC");
    REQUIRE(Evaluate("SetPalette('light')") == "true");
    REQUIRE(Get<Button>("button")->GetBackgroundColor() == 0xFF0000CC);
    REQUIRE(Get<Button>("button")->GetTextColor() == 0xFF000002);

    // A name that is not in the palette changes nothing
    Evaluate("button.textColor = '@missing'");
    REQUIRE(Get<Button>("button")->GetTextColor() == 0xFF000002);
}

TEST_CASE_METHOD(PaletteFixture, "Prefabs, popups and their copies follow the palette", "[palette]")
{
    Show(R"XML(
        <prefab id="prefab" width="20" height="20" backgroundColor="@one"><label id="label" textColor="@two"/></prefab>
        <popup id="popup" width="20" height="20" backgroundColor="@two"/>
        <customView id="home"/>
    )XML");

    std::unique_ptr<Component> before { manager.GetPrefabByID("prefab")->Clone() };
    Division assigned;
    assigned = *manager.GetPrefabByID("prefab");

    manager.SetPalette("dark");
    std::unique_ptr<Component> after { manager.GetPrefabByID("prefab")->Clone() };

    for(Component* clone : { before.get(), after.get(), static_cast<Component*>(&assigned) }) {
        REQUIRE(clone->GetBackgroundColor() == 0xFF000011);
        auto* label = dynamic_cast<Label*>(dynamic_cast<Container*>(clone)->GetElementByIndex(0));
        REQUIRE(label->GetTextColor() == 0xFF000012);
    }
    REQUIRE(manager.GetPopupFromContainer("popup")->GetBackgroundColor() == 0xFF000012);

    // deleted components are forgotten
    before = nullptr;
    REQUIRE(manager.SetPalette("light"));
    REQUIRE(after->GetBackgroundColor() == 0xFF000001);
}

TEST_CASE_METHOD(PaletteFixture, "Colors can be bound from C++", "[palette]")
{
    Show(R"XML(<customView id="home"><label id="label" textColor="#FF0000AA"/></customView>)XML");
    auto* label = Get<Label>("label");

    REQUIRE(label->BindColor("textColor", "one"));
    REQUIRE(label->GetTextColor() == 0xFF000001);
    REQUIRE(label->BindColor("textColor", "two"));
    manager.SetPalette("dark");
    REQUIRE(label->GetTextColor() == 0xFF000012);

    label->UnbindColor("textColor");
    manager.SetPalette("light");
    REQUIRE(label->GetTextColor() == 0xFF000012);

    REQUIRE(!label->BindColor("scrollColor", "one"));
}
