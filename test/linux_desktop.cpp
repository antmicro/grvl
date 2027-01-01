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

#if defined(GRVL_LINUX_DESKTOP_SUPPORT)

#include <catch2/catch_test_macros.hpp>

#include <grvl/JSEngine.h>
#include <grvl/Manager.h>
#include <grvl/platform/LinuxDesktopApp.h>

#include <SDL2/SDL.h>

#include <memory>
#include <string>

using namespace grvl;

namespace {

    void PushButton(uint32_t type, int32_t x, int32_t y)
    {
        SDL_Event event {};
        event.type = type;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
        event.button.x = x;
        event.button.y = y;
        REQUIRE(SDL_PushEvent(&event) == 1);
    }

} // namespace

TEST_CASE("Clicks shorter than a frame are not lost", "[sdl]")
{
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");

    LinuxDesktopApp app { 100, 50 };
    Application::Init(&app);

    Manager& manager = Manager::GetInstance();
    REQUIRE(manager.BuildFromXMLString(R"XML(
        <doc>
            <script>
                var log = "";
                function Note(component, text) { log += component.name + ":" + text + " "; }
            </script>
            <customView id="home">
                <button id="a" x="0" y="0" width="50" height="50" onPress="Note('press')" onRelease="Note('release')" onClick="Note('click')"/>
                <button id="b" x="50" y="0" width="50" height="50" onClick="Note('click')"/>
            </customView>
        </doc>
    )XML") != -1);
    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);

    // All of this happens between two frames
    PushButton(SDL_MOUSEBUTTONDOWN, 10, 10);
    PushButton(SDL_MOUSEBUTTONUP, 10, 10);
    PushButton(SDL_MOUSEBUTTONDOWN, 60, 10);
    PushButton(SDL_MOUSEBUTTONUP, 60, 10);
    PushButton(SDL_MOUSEBUTTONDOWN, 10, 10);
    PushButton(SDL_MOUSEBUTTONUP, 60, 10);

    app.Poll();
    app.Render();

    std::string log;
    std::string error;
    REQUIRE(JSEngine::EvaluateExpression("log", log, error));
    REQUIRE(log == "a:press a:release a:click b:click a:press a:release ");
}

#endif // defined(GRVL_LINUX_DESKTOP_SUPPORT)
