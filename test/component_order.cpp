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

    Manager& Show(const std::string& content)
    {
        gui_callbacks_t callbacks {};
        grvl::grvl::Init(&callbacks);
        grvl::test::InitializeManager(100, 100);
        Manager& manager = Manager::GetInstance();
        REQUIRE(manager.BuildFromXMLString(R"XML(<doc><script>
            var clicked = "";
            function Clicked(component) { clicked = component.name; }
        </script><customView id="home">)XML"
                                           + content + "</customView></doc>")
                != -1);
        manager.InitializationFinished();
        manager.SetActiveScreen("home", 0);
        return manager;
    }

    std::string Evaluate(const std::string& expression)
    {
        std::string result;
        std::string error;
        REQUIRE(JSEngine::EvaluateExpression(expression, result, error));
        return result;
    }

    std::string Order(Container* container)
    {
        std::string order;
        for(Component* element : container->GetElements()) {
            order += element->GetID();
        }
        return order;
    }

    constexpr const char* BUTTONS = R"XML(
        <button id="a" x="0" y="0" width="50" height="50" onClick="Clicked"/>
        <button id="b" x="0" y="0" width="50" height="50" onClick="Clicked"/>
        <button id="c" x="0" y="0" width="50" height="50" onClick="Clicked"/>
    )XML";

} // namespace

TEST_CASE("Components can be moved to the front and to the back", "[container]")
{
    Manager& manager = Show(std::string("<division id='box' x='0' y='0' width='50' height='50'>") + BUTTONS + "</division>");
    auto* box = dynamic_cast<Container*>(manager.FindElementInTheActiveScreenById("box"));
    REQUIRE(box != nullptr);

    SECTION("from C++")
    {
        box->GetElement("a")->BringToFront();
        REQUIRE(Order(box) == "bca");
        box->GetElement("a")->BringToFront();
        REQUIRE(Order(box) == "bca");
        box->GetElement("c")->SendToBack();
        REQUIRE(Order(box) == "cba");

        box->MoveElement(box->GetElement("c"), 1);
        REQUIRE(Order(box) == "bca");
        box->MoveElement(box->GetElement("a"), 1);
        REQUIRE(Order(box) == "bac");

        // not a child, and not a place
        box->MoveElement(box, 0);
        box->MoveElement(box->GetElement("a"), 3);
        REQUIRE(Order(box) == "bac");
    }

    SECTION("from JavaScript, and touches follow")
    {
        Evaluate("GetElementById('a').BringToFront()");
        manager.ProcessTouchPoint(true, 10, 10);
        manager.ProcessTouchPoint(false, 10, 10);
        manager.MainLoopIteration();
        REQUIRE(Evaluate("clicked") == "a");

        Evaluate("GetElementById('a').SendToBack()");
        REQUIRE(Order(box) == "abc");
    }
}

TEST_CASE("Every kind of container knows its children", "[container]")
{
    Manager& manager = Show(R"XML(
        <division id="division" width="50" height="50"><button id="in_division"/></division>
        <ScrollPanel id="panel" width="50" height="50"><button id="in_panel"/></ScrollPanel>
        <ListView id="list" width="50" height="50"><ListItem id="in_list" height="10"/></ListView>
        <GridView id="grid" width="50" height="50" elementWidth="10" elementHeight="10"><GridRow id="row"><button id="in_row"/></GridRow></GridView>
    )XML");
    const auto parentOf = [&manager](const char* id) -> std::string {
        Component* component = manager.FindElementInTheActiveScreenById(id);
        REQUIRE(component != nullptr);
        REQUIRE(component->GetParent() != nullptr);
        return component->GetParent()->GetID();
    };

    REQUIRE(parentOf("division") == "home");
    REQUIRE(parentOf("in_division") == "division");
    REQUIRE(parentOf("in_panel") == "panel");
    REQUIRE(parentOf("in_list") == "list");
    REQUIRE(parentOf("row") == "grid");
    REQUIRE(parentOf("in_row") == "row");

    // A copy is in no container until it is added to one
    std::unique_ptr<Component> clone { manager.FindElementInTheActiveScreenById("division")->Clone() };
    REQUIRE(clone->GetParent() == nullptr);
    clone->BringToFront();
    auto* button = dynamic_cast<Container*>(clone.get())->GetElementByIndex(0);
    REQUIRE(button->GetParent() == clone.get());
}
