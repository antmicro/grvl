// Copyright 2026 Antmicro <antmicro.com>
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

#include "../render/SoftwareCompositor.h"
#include <SDL2/SDL_blendmode.h>
#include <grvl/Manager.h>
#include <grvl/platform/KeyMappings.h>
#include <grvl/platform/LinuxDesktopApp.h>
#include <grvl/render/SoftwareRasterizer.h>

#include <SDL2/SDL.h>

namespace grvl {

    static int GetEnvInt(const char* name, int fallback)
    {
        const char* value = getenv(name);
        if(value == nullptr)
            return fallback;
        return atoi(value);
    }

    LinuxDesktopApp::LinuxDesktopApp(int width, int height, bool rotate_sideways)
        : PosixApp(width, height, rotate_sideways)
    {
    }

    LinuxDesktopApp::~LinuxDesktopApp()
    {
        if(texture)
            SDL_DestroyTexture(texture);
        if(renderer)
            SDL_DestroyRenderer(renderer);

        if(context)
            SDL_GL_DeleteContext(context);
        if(window)
            SDL_DestroyWindow(window);

        SDL_Quit();
        grvl::grvl::Destroy();
    }

    bool LinuxDesktopApp::SetupLegacy()
    {
        window = SDL_CreateWindow(title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, width, height, SDL_WINDOW_SHOWN);
        renderer = SDL_GetRenderer(window);

        if(!renderer) {
            renderer = SDL_CreateRenderer(window, -1, 0);
        }

        if(!renderer) {
            Log(ERROR, "SDL_CreateRenderer() Failed: %s", SDL_GetError());
            return false;
        }

        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);

        auto compositor = std::make_unique<SoftwareCompositor>(width, height, Format::ARGB8888);
        compositor->SetRotation(sideways);

        Manager::Initialize(width, height, std::move(compositor));
        InstallLinuxDesktopKeyMappings(Manager::GetInstance());
        Manager::GetInstance().SetIdleThrottle(true);
        return true;
    }

    bool LinuxDesktopApp::Setup()
    {
        if(SDL_Init(SDL_INIT_VIDEO) != 0) {
            Log(ERROR, "SDL_Init() Failed: %s", SDL_GetError());
            return false;
        }

        return SetupLegacy();
    }

    void LinuxDesktopApp::Render()
    {
        Manager& manager = Manager::GetInstance();
        this->frame_drawn = manager.ShouldRedraw();

        manager.MainLoopIteration(frame_drawn);
    }

    void LinuxDesktopApp::Swap()
    {
        Stopwatch watch {};

        if(frame_drawn) {

            void* pixels = 0;
            int pitch;

            if(SDL_LockTexture(texture, nullptr, &pixels, &pitch) == 0) {
                memcpy(pixels, framebuffer, height * width * 4);
                SDL_UnlockTexture(texture);
            }

            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, texture, nullptr, nullptr);
            SDL_RenderPresent(renderer);
        }

        Manager::GetInstance().perf.swap_times.put(watch.stop());
    }

    void LinuxDesktopApp::Poll()
    {
        SDL_Event event;
        SDL_zero(event);

        while(SDL_PollEvent(&event)) {
            switch(event.type) {
                case SDL_MOUSEWHEEL:
                    Manager::GetInstance().MarkUserActivity();
                    break;

                case SDL_TEXTINPUT:
                    Manager::GetInstance().ProcessTextInput(event.text.text);
                    break;

                case SDL_QUIT:
                    should_run = false;
                    break;

                case SDL_KEYDOWN:
                    Manager::GetInstance().ProcessKeyInput(true, event.key.keysym.sym, static_cast<uint16_t>(event.key.keysym.sym));
                    break;

                case SDL_KEYUP:
                    Manager::GetInstance().ProcessKeyInput(false, event.key.keysym.sym, static_cast<uint16_t>(event.key.keysym.sym));
                    break;
            }
        }

        int x, y;
        bool state = SDL_GetMouseState(&x, &y) & SDL_BUTTON(SDL_BUTTON_LEFT);
        Manager::GetInstance().ProcessTouchPoint(state, std::min(x, width), std::min(y, height));
    }

    void LinuxDesktopApp::SetTitle(const char* title)
    {
        this->title = title;
    }

}
