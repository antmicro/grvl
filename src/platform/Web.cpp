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

// The WebAssembly side of the web backend. web/grvl.js is the other side: it calls what is exported here and provides
// what is imported from "grvl". All strings are UTF-8. Errors of an application are logged, like on other platforms.

#include <grvl/JSEngine.h>
#include <grvl/Manager.h>
#include <grvl/platform/PosixApp.h>
#include <grvl/platform/WebBlitter.h>
#include <grvl/render/SoftwareCompositor.h>

#include <wasm_simd128.h>

#include <algorithm>
#include <ctime>
#include <memory>
#include <string>
#include <vector>

#define GRVL_IMPORT(name) __attribute__((import_module("grvl"), import_name(#name)))
#define GRVL_EXPORT(name) extern "C" __attribute__((export_name(#name)))

extern "C" {
GRVL_IMPORT(log)
void HostLog(int level, const char* message);
GRVL_IMPORT(loadImage)
void HostLoadImage(const char* name);
/// @return Result of the function as JSON, allocated with malloc().
GRVL_IMPORT(call)
char* HostCall(const char* function, const char* arguments);
/// @return Offset of the local time from UTC in seconds, at the given time.
GRVL_IMPORT(timezone)
int32_t HostTimezone(double time);
}

// WASI has no time zones, so its C library always gives UTC. These replace its functions.
extern "C" struct tm* localtime_r(const time_t* time, struct tm* result)
{
    const time_t local = *time + HostTimezone(static_cast<double>(*time));
    return gmtime_r(&local, result);
}

extern "C" struct tm* localtime(const time_t* time)
{
    static struct tm result;
    return localtime_r(time, &result);
}

namespace grvl {

    class WebApp final : public PosixApp {
    public:
        WebApp(int width, int height)
            : PosixApp(width, height, false)
            , pixels(static_cast<size_t>(width) * height)
        {
        }

        void Render() override
        {
            Manager& manager = Manager::GetInstance();
            frameDrawn = manager.ShouldRedraw();
            manager.MainLoopIteration(frameDrawn);
        }

        void Swap() override
        {
            Stopwatch watch {};
            changedStart = changedEnd = 0;
            if(frameDrawn) {
                ConvertFrame();
            }
            Manager::GetInstance().perf.swap_times.put(watch.stop());
        }

        void Poll() override
        {
            Manager::GetInstance().ProcessTouchPoint(touched, touchX, touchY);
        }

        void Touch(bool pressed, int32_t x, int32_t y)
        {
            touched = pressed;
            touchX = std::clamp(x, 0, width - 1);
            touchY = std::clamp(y, 0, height - 1);
            Poll();
        }

        bool IsNumLockEnabled() const override { return true; }

        const uint32_t* GetPixels() const { return pixels.data(); }

        /// Rows that the last Swap() changed, as start | end << 16. 0 for none.
        uint32_t GetChangedRows() const { return changedStart | changedEnd << 16; }

    private:
        std::vector<uint32_t> pixels;
        uint32_t changedStart = 0;
        uint32_t changedEnd = 0;
        bool frameDrawn = false;
        bool touched = false;
        int32_t touchX = 0;
        int32_t touchY = 0;

        bool Setup() override
        {
            Manager::Initialize(width, height, std::make_unique<SoftwareCompositor>(width, height, Format::ARGB8888));
            Manager::GetInstance().SetIdleThrottle(true);
            return true;
        }

        void SetCallbacks(gui_callbacks_t& callbacks) override
        {
            PosixApp::SetCallbacks(callbacks);
            InstallWebBlitter(callbacks);
            callbacks.logger = [](LogLevel level, const char* message) { HostLog(level, message); };
        }

        /// Converts the frame to the RGBA of a canvas, and finds the rows that are not as they were.
        void ConvertFrame()
        {
            const uint32_t* source = reinterpret_cast<const uint32_t*>(framebuffer);
            uint32_t* target = pixels.data();
            const v128_t opaque = wasm_u32x4_const_splat(0xFF000000);

            for(int y = 0; y < height; ++y) {
                v128_t difference = wasm_i32x4_const_splat(0);
                int x = 0;
                for(; x + 4 <= width; x += 4, source += 4, target += 4) {
                    const v128_t bgra = wasm_v128_load(source);
                    const v128_t rgba = wasm_v128_or(
                        wasm_i8x16_shuffle(bgra, bgra, 2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15), opaque);
                    difference = wasm_v128_or(difference, wasm_v128_xor(rgba, wasm_v128_load(target)));
                    wasm_v128_store(target, rgba);
                }

                uint32_t rest = 0;
                for(; x < width; ++x, ++source, ++target) {
                    const uint32_t rgba = 0xFF000000 | (*source & 0xFF) << 16 | (*source & 0xFF00) | (*source >> 16 & 0xFF);
                    rest |= rgba ^ *target;
                    *target = rgba;
                }

                if(rest != 0 || wasm_v128_any_true(difference)) {
                    if(changedEnd == 0) {
                        changedStart = y;
                    }
                    changedEnd = y + 1;
                }
            }
        }
    };

    static WebApp* app;

    static duk_ret_t CallHost(duk_context* ctx)
    {
        char* result = HostCall(duk_require_string(ctx, 0), duk_require_string(ctx, 1));
        duk_push_string(ctx, result);
        free(result);
        return JSEngine::RETURN_VALUE_PRESENT;
    }

}

using namespace grvl;

GRVL_EXPORT(init)
void WebInit(int width, int height)
{
    app = new WebApp(width, height);
    Application::Init(app);
    JSEngine::SetSourceCodeWorkingDirectory("");
    JSEngine::AddGlobalFunction("__grvlCallHost", CallHost, 2);
    Manager::GetInstance().SetLoaderCallback([](const std::string& name) { HostLoadImage(name.c_str()); });
}

/// @param size In pixels of the ascent and descent, or of the em if it is negative.
GRVL_EXPORT(addFont)
void WebAddFont(const char* name, const char* path, float size, float contrast, float gamma)
{
    Font* font;
    if(File(path).HasExtension(".gbf")) {
        font = new GrvlBakedFont(path);
    } else {
        // one copy of the data for all the sizes
        static std::unordered_map<std::string, std::shared_ptr<TrueTypeData>> files;
        auto& data = files[path];
        if(!data) {
            data = std::make_shared<TrueTypeData>(path);
        }
        font = new TrueTypeFont(data, std::abs(size), size < 0 ? FontSizeUnit::Em : FontSizeUnit::LineHeight);
    }
    if(contrast != 0 || gamma != 0) {
        font->SetTextGamma(contrast, gamma);
    }
    Manager::GetInstance().AddFontToFontContainer(name, font);
}

GRVL_EXPORT(addImage)
void WebAddImage(const char* name, const char* path)
{
    Manager::GetInstance().AddImageContentToContainer(name, new ImageContent(path, Format::ARGB8888));
    Manager::GetInstance().ScheduleRedraw();
}

GRVL_EXPORT(build)
int32_t WebBuild(const char* path)
{
    Manager& manager = Manager::GetInstance();
    const int32_t result = manager.BuildFromXML(path);
    if(!manager.GetActiveScreen() && !manager.GetScreensCollection().empty()) {
        manager.SetActiveScreen(manager.GetScreensCollection().front()->GetID(), 0);
    }
    manager.InitializationFinished();
    return result;
}

/// Runs an iteration of the main loop.
/// @return See WebApp::GetChangedRows().
GRVL_EXPORT(frame)
uint32_t WebFrame()
{
    app->Poll();
    app->Render();
    app->Swap();
    return app->GetChangedRows();
}

GRVL_EXPORT(pixels)
const uint32_t* WebPixels()
{
    return app->GetPixels();
}

GRVL_EXPORT(touch)
void WebTouch(bool pressed, int32_t x, int32_t y)
{
    app->Touch(pressed, x, y);
}

GRVL_EXPORT(pointerMove)
void WebPointerMove(int32_t x, int32_t y)
{
    Manager::GetInstance().ProcessPointerMotion(x, y);
}

GRVL_EXPORT(pointerLeave)
void WebPointerLeave()
{
    Manager::GetInstance().ProcessPointerLeave();
}

GRVL_EXPORT(pointerButton)
void WebPointerButton(bool right, bool pressed, int32_t x, int32_t y)
{
    Manager::GetInstance().ProcessPointerButton(right ? PointerButton::Right : PointerButton::Middle, pressed, x, y);
}

GRVL_EXPORT(wheel)
void WebWheel(float deltaX, float deltaY, int32_t x, int32_t y)
{
    Manager::GetInstance().ProcessPointerWheel(deltaX, deltaY, x, y);
}

/// @param code SDL key symbol, so that a <keypadMapping> for LinuxDesktop works here too.
/// @param id Name of the key, if no <keypadMapping> has another one.
GRVL_EXPORT(key)
void WebKey(bool pressed, uint32_t code, const char* id)
{
    Manager& manager = Manager::GetInstance();
    manager.AddDefaultKeyMappingToContainer(code, id, Manager::DefaultKeyRepeat);
    manager.ProcessKeyInput(pressed, code, static_cast<uint16_t>(code));
}

GRVL_EXPORT(text)
void WebText(const char* text)
{
    Manager::GetInstance().ProcessTextInput(text);
}

/// Evaluates an expression with the JavaScript engine of grvl.
/// @return "=" and the result, or "!" and an error. Valid until the next call.
GRVL_EXPORT(evaluate)
const char* WebEvaluate(const char* expression)
{
    static std::string output;
    std::string result;
    std::string error;
    // not static storage during the call, an expression can call the host which evaluates another one
    output = JSEngine::EvaluateExpression(expression, result, error) ? "=" + result : "!" + error;
    Manager::GetInstance().ScheduleRedraw();
    return output.c_str();
}

GRVL_EXPORT(overlay)
void WebOverlay(int level)
{
    Manager::GetInstance().perf.overlay = static_cast<Performance::Overlay>(level);
    Manager::GetInstance().ScheduleRedraw();
}
