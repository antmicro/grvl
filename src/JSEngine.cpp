// Copyright 2014-2026 Antmicro <antmicro.com>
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

#include <grvl/JSEngine.h>
#include <grvl/JSObjectBuilder.h>
#include <grvl/Manager.h>
#include <grvl/component/Component.h>

#include <algorithm>
#include <duktape.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

static void* guarded_realloc(void* udata, void* ptr, duk_size_t size)
{
    if(size == 0) {
        if(ptr) {
            free(ptr);
        }
        return nullptr;
    }
    return realloc(ptr, size);
}

static void* guarded_malloc(void* udata, duk_size_t size)
{
    if(size == 0)
        size = 4;
    return malloc(size);
}

static void guarded_free(void* udata, void* ptr)
{
    free(ptr);
}

namespace grvl {

    void JSEngine::Initialize()
    {
        InitializeDukContext();
        RegisterBasicAPIFunctions();
    }

    void JSEngine::InitializeDukContext()
    {
        ctx = duk_create_heap(guarded_malloc, guarded_realloc, guarded_free, nullptr, nullptr);
        if(!ctx) {
            Log(ERROR, "Failed to create a Duktape heap.");
            exit(1);
        }
        duk_push_heap_stash(ctx);
        duk_push_array(ctx);
        duk_put_prop_literal(ctx, -2, STASH_REMEBERED_OBJECTS_KEY);
        duk_push_bare_object(ctx);
        duk_put_prop_string(ctx, -2, STASH_TIMERS_KEY);
        timers.clear();
    }

    void JSEngine::RegisterBasicAPIFunctions()
    {
        AddGlobalFunction("GetElementById", JSEngine::GetElementById, 1);
        AddGlobalFunction("Print", JSEngine::Print, 1);
        AddGlobalFunction("ShowPopup", JSEngine::ShowPopup, 1);
        AddGlobalFunction("ClosePopup", JSEngine::ClosePopup, 0);
        AddGlobalFunction("SetActiveScreen", JSEngine::SetActiveScreen, 2);
        AddGlobalFunction("SetActiveInput", JSEngine::SetActiveInput, 1);
        AddGlobalFunction("GetTopPanel", JSEngine::GetTopPanel, 0);
        AddGlobalFunction("GetBottomPanel", JSEngine::GetBottomPanel, 0);
        AddGlobalFunction("ScheduleRedraw", JSEngine::ScheduleRedraw, 0);
        AddGlobalFunction("GetPrefabById", JSEngine::GetPrefabById, 1);
        AddGlobalFunction("GetViewport", JSEngine::GetViewport, 0);
        AddGlobalFunction("GetPointer", JSEngine::GetPointer, 0);
        AddGlobalFunction("SetPalette", JSEngine::SetPalette, 1);
        AddGlobalFunction("GetPalette", JSEngine::GetPalette, 0);
        AddGlobalFunction("GetColor", JSEngine::GetColor, 1);
        AddGlobalFunction("setTimeout", JSEngine::SetTimeout, DUK_VARARGS);
        AddGlobalFunction("setInterval", JSEngine::SetInterval, DUK_VARARGS);
        AddGlobalFunction("clearTimeout", JSEngine::ClearTimer, 1);
        AddGlobalFunction("clearInterval", JSEngine::ClearTimer, 1);
    }

    void JSEngine::AddGlobalFunction(const char* functionName, duk_c_function func, duk_idx_t nargs)
    {
        duk_push_c_function(ctx, func, nargs);
        duk_put_global_string(ctx, functionName);
    }

    void JSEngine::AddGlobalObject(const char* name, void* ptr, const std::unordered_map<const char*, duk_c_function>& methods)
    {
        duk_push_object(ctx);

        duk_push_pointer(ctx, ptr);
        duk_put_prop_string(ctx, -2, C_OBJECT_POINTER_KEY);

        for(auto const& [methodName, func] : methods) {
            duk_push_c_function(ctx, func, DUK_VARARGS);
            duk_put_prop_string(ctx, -2, methodName);
        }

        duk_put_global_string(ctx, name);
    }

    void JSEngine::AddGlobalEnum(const std::string& enumName, const std::unordered_map<std::string, int>& values)
    {
        duk_push_object(ctx);

        for(auto const& [key, value] : values) {
            duk_push_string(ctx, key.c_str());
            duk_push_int(ctx, value);
            duk_def_prop(ctx, -3, DUK_DEFPROP_HAVE_VALUE | DUK_DEFPROP_CLEAR_WRITABLE);
        }

        duk_put_global_string(ctx, enumName.c_str());
    }

    void JSEngine::Destroy()
    {
        timers.clear();
        duk_destroy_heap(ctx);
    }

    void JSEngine::SetSourceCodeWorkingDirectory(std::string path)
    {
        Manager::GetInstance().SetWorkingDirectory(path);
        sourceCodeWorkingDirectory = std::move(path);
    }

    bool JSEngine::LoadJavaScriptCode(const std::string& filePath)
    {
        if(filePath.empty()) {
            return true;
        }

        const std::string finalPath = sourceCodeWorkingDirectory + "/" + filePath;
        std::vector<char> source = LoadCodeFromFile(finalPath.c_str());

        return LoadJavaScriptCode(source.data(), source.size());
    }

    std::vector<char> JSEngine::LoadCodeFromFile(const char* path)
    {
        File file { path };
        return file.Read();
    }

    bool JSEngine::LoadJavaScriptCode(const char* code, std::size_t codeSize)
    {
        duk_push_lstring(ctx, code, static_cast<duk_size_t>(codeSize));

        if(duk_peval(ctx) != 0) {
            Log(ERROR, "Error occurred while parsing JavaScript code: %s", duk_safe_to_string(ctx, -1));
            duk_pop(ctx);
            return false;
        }

        return true;
    }

    bool JSEngine::PushExpressionResult(const std::string& expression, std::string& error)
    {
        // The parentheses keep `{a: 1}` an object, not a block.
        const std::string wrapped = "(" + expression + ")";

        if(duk_peval_lstring(ctx, wrapped.c_str(), static_cast<duk_size_t>(wrapped.size())) != 0) {
            error = duk_safe_to_string(ctx, -1);
            duk_pop(ctx);
            return false;
        }

        return true;
    }

    bool JSEngine::EvaluateExpression(const std::string& expression, std::string& result, std::string& error)
    {
        if(!PushExpressionResult(expression, error)) {
            return false;
        }

        result = duk_safe_to_string(ctx, -1);
        duk_pop(ctx);
        return true;
    }

    bool JSEngine::DefineGlobalFromExpression(const char* name, const std::string& expression, std::string& error)
    {
        if(!PushExpressionResult(expression, error)) {
            return false;
        }

        duk_put_global_string(ctx, name);
        return true;
    }

    void JSEngine::DefineGlobalNumber(const char* name, double value)
    {
        duk_push_number(ctx, value);
        duk_put_global_string(ctx, name);
    }

    void JSEngine::MakeJavaScriptFunctionCall(const char* functionName)
    {
        PrepareJavaScriptFunctionCall(functionName);

        constexpr int NO_ARGS { 0 };
        ExecutePreparedJavaScriptFunctionCall(functionName, NO_ARGS);
    }

    void JSEngine::PrepareJavaScriptFunctionCall(const char* functionName)
    {
        duk_get_global_string(ctx, functionName);
    }

    void JSEngine::ExecutePreparedJavaScriptFunctionCall(const char* functionName, int numOfArgs)
    {
        Stopwatch watch {};

        if(duk_pcall(ctx, numOfArgs) != 0) {
            Log(ERROR, "Error while trying to execute JavaScript function call %s: %s", functionName, duk_safe_to_string(ctx, -1));
        }
        duk_pop(ctx);

        Manager::GetInstance().perf.js_time_this_frame += watch.stop();
    }

    void JSEngine::ExecuteJavaScriptCallback(const char* functionName, void* caller, const Event::ArgVector& args)
    {
        PrepareJavaScriptFunctionCall(functionName);

        int numOfArgs = args.size();

        if(auto callerAsComponent = static_cast<Component*>(caller)) {
            numOfArgs += 1;
            callerAsComponent->PushJSObjectOnStack(ctx);
        }

        for(const auto& arg : args) {
            duk_push_string(ctx, arg.c_str());
        }

        ExecutePreparedJavaScriptFunctionCall(functionName, numOfArgs);
    }

    Event JSEngine::CreateJavaScriptFunctionCallEvent(const std::string& functionName, const Event::ArgVector& args)
    {
        if(functionName.empty()) {
            return Event {};
        }

        auto callback = [=](void* caller, const Event::ArgVector&) {
            ExecuteJavaScriptCallback(functionName.c_str(), caller, args);
        };

        return Event { std::move(callback) };
    }

    void JSEngine::PushRemeberedObjectsArray(duk_context* ctx)
    {
        duk_push_heap_stash(ctx);
        duk_get_prop_literal(ctx, -1, STASH_REMEBERED_OBJECTS_KEY);
        duk_remove(ctx, -2);
    }

    void JSEngine::RememberObject(void* objectPtr)
    {
        PushRemeberedObjectsArray(ctx);
        duk_uarridx_t len = duk_get_length(ctx, -1);
        duk_uarridx_t idx = lowestMaybeEmptyRememberedObjectIdx;
        while(idx < len) {
            if(!duk_has_prop_index(ctx, -1, idx))
                break;
            idx += 1;
        }
        lowestMaybeEmptyRememberedObjectIdx = idx + 1;
        duk_push_heapptr(ctx, objectPtr);
        duk_put_prop_index(ctx, -2, idx);
        duk_pop(ctx);
    }

    void JSEngine::ForgetObject(void* objectPtr)
    {
        PushRemeberedObjectsArray(ctx);
        duk_uarridx_t len = duk_get_length(ctx, -1);
        duk_uarridx_t idx = 0;
        for(; idx < len; duk_pop(ctx), idx += 1) {
            if(!duk_get_prop_index(ctx, -1, idx)) {
                continue;
            }
            if(duk_get_heapptr(ctx, -1) != objectPtr) {
                continue;
            }
            duk_pop(ctx);
            break;
        }
        if(idx == len) {
            // Object was already forgotten?
            return;
        }
        duk_del_prop_index(ctx, -1, idx);
        if(idx < lowestMaybeEmptyRememberedObjectIdx) {
            lowestMaybeEmptyRememberedObjectIdx = idx;
        }
        duk_pop(ctx);
    }

    duk_ret_t JSEngine::SetPalette(duk_context* ctx)
    {
        duk_push_boolean(ctx, Manager::GetInstance().SetPalette(duk_to_string(ctx, 0)));
        return RETURN_VALUE_PRESENT;
    }

    duk_ret_t JSEngine::GetPalette(duk_context* ctx)
    {
        duk_push_string(ctx, Manager::GetInstance().GetPalette().c_str());
        return RETURN_VALUE_PRESENT;
    }

    duk_ret_t JSEngine::GetColor(duk_context* ctx)
    {
        if(const auto color = FindPaletteColor(duk_to_string(ctx, 0))) {
            duk_push_uint(ctx, *color);
            return RETURN_VALUE_PRESENT;
        }
        return NO_RETURN_VALUE;
    }

    duk_ret_t JSEngine::StartTimer(duk_context* ctx, bool repeat)
    {
        duk_require_function(ctx, 0);

        // No negative time. An interval of 0 marks a setTimeout(), so the shortest one is 1.
        const double delay = duk_is_undefined(ctx, 1) ? 0.0 : duk_to_number(ctx, 1);
        const uint32_t milliseconds = delay > 0.0 ? static_cast<uint32_t>(std::min(delay, 2147483647.0)) : 0;
        const uint32_t interval = repeat ? std::max(milliseconds, 1u) : 0;
        const uint32_t id = ++lastTimerId;

        // keep [function, arguments...] in the stash
        const duk_idx_t count = duk_get_top(ctx);
        duk_push_heap_stash(ctx);
        duk_get_prop_string(ctx, -1, STASH_TIMERS_KEY);
        const duk_idx_t call = duk_push_array(ctx);
        duk_uarridx_t length = 0;
        for(duk_idx_t argument = 0; argument < count; ++argument) {
            if(argument != 1) {
                duk_dup(ctx, argument);
                duk_put_prop_index(ctx, call, length++);
            }
        }
        duk_put_prop_index(ctx, -2, id);

        timers.push_back({ id, grvl::Callbacks()->get_timestamp() + std::max(milliseconds, interval), interval });
        duk_push_uint(ctx, id);
        return RETURN_VALUE_PRESENT;
    }

    duk_ret_t JSEngine::SetTimeout(duk_context* ctx)
    {
        return StartTimer(ctx, false);
    }

    duk_ret_t JSEngine::SetInterval(duk_context* ctx)
    {
        return StartTimer(ctx, true);
    }

    duk_ret_t JSEngine::ClearTimer(duk_context* ctx)
    {
        if(duk_is_number(ctx, 0)) {
            RemoveTimer(duk_to_uint32(ctx, 0));
        }
        return NO_RETURN_VALUE;
    }

    void JSEngine::RemoveTimer(uint32_t id)
    {
        timers.erase(std::remove_if(timers.begin(), timers.end(), [id](const Timer& timer) { return timer.id == id; }), timers.end());

        duk_push_heap_stash(ctx);
        duk_get_prop_string(ctx, -1, STASH_TIMERS_KEY);
        duk_del_prop_index(ctx, -1, id);
        duk_pop_2(ctx);
    }

    void JSEngine::CallTimerFunction(uint32_t id)
    {
        Stopwatch watch {};

        const duk_idx_t top = duk_get_top(ctx);
        duk_push_heap_stash(ctx);
        duk_get_prop_string(ctx, -1, STASH_TIMERS_KEY);
        duk_get_prop_index(ctx, -1, id);
        const duk_idx_t call = duk_get_top_index(ctx);
        const duk_uarridx_t length = duk_get_length(ctx, call);
        duk_require_stack(ctx, length);
        for(duk_uarridx_t index = 0; index < length; ++index) {
            duk_get_prop_index(ctx, call, index);
        }
        if(duk_pcall(ctx, length - 1) != 0) {
            Log(ERROR, "Error in a function called by a timer: %s", duk_safe_to_string(ctx, -1));
        }
        duk_set_top(ctx, top);

        Manager::GetInstance().perf.js_time_this_frame += watch.stop();
    }

    bool JSEngine::ProcessTimers()
    {
        if(timers.empty()) {
            return false;
        }

        // Only the timers of this moment, a function can start and clear others
        const uint64_t now = grvl::Callbacks()->get_timestamp();
        std::vector<Timer> due;
        std::copy_if(timers.begin(), timers.end(), std::back_inserter(due), [now](const Timer& timer) { return timer.due <= now; });
        std::stable_sort(due.begin(), due.end(), [](const Timer& a, const Timer& b) { return a.due < b.due; });

        bool called = false;
        for(const Timer& timer : due) {
            const auto running = std::find_if(timers.begin(), timers.end(), [&timer](const Timer& other) { return other.id == timer.id; });
            if(running == timers.end()) {
                continue; // cleared by one of the functions before
            }

            if(timer.interval != 0) {
                // Keep the pace, but don't catch up on what was missed in a longer pause
                running->due = std::max(timer.due + timer.interval, now + 1);
            }
            CallTimerFunction(timer.id);
            if(timer.interval == 0) {
                RemoveTimer(timer.id);
            }
            called = true;
        }
        return called;
    }

    duk_ret_t JSEngine::Print(duk_context* ctx)
    {
        const char* log = duk_to_string(ctx, 0);
        Log(INFO, "[JS] %s", log);

        return NO_RETURN_VALUE;
    }

    duk_ret_t JSEngine::GetElementById(duk_context* ctx)
    {
        const char* componentName = duk_to_string(ctx, 0);
        Manager& managerInstance = Manager::GetInstance();
        if(Component* foundComponent = managerInstance.FindElementInTheActiveScreenById(componentName)) {
            foundComponent->PushJSObjectOnStack(ctx);
            return RETURN_VALUE_PRESENT;
        }

        return NO_RETURN_VALUE;
    }

    duk_ret_t JSEngine::ShowPopup(duk_context* ctx)
    {
        const char* popupText = duk_to_string(ctx, 0);
        Manager& managerInstance = Manager::GetInstance();
        managerInstance.ShowPopup(popupText);

        return NO_RETURN_VALUE;
    }

    duk_ret_t JSEngine::ClosePopup(duk_context* ctx)
    {
        Manager& managerInstance = Manager::GetInstance();
        managerInstance.ClosePopup();

        return NO_RETURN_VALUE;
    }

    duk_ret_t JSEngine::SetActiveScreen(duk_context* ctx)
    {
        const char* screenName = duk_to_string(ctx, 0);
        int animationDirection = duk_to_int(ctx, 1);

        Manager& managerInstance = Manager::GetInstance();
        managerInstance.SetActiveScreen(screenName, animationDirection);

        return NO_RETURN_VALUE;
    }

    duk_ret_t JSEngine::SetActiveInput(duk_context* ctx)
    {
        Manager& managerInstance = Manager::GetInstance();
        if(duk_is_null(ctx, 0)) {
            managerInstance.SetActiveInput(nullptr);
            return NO_RETURN_VALUE;
        }

        const char* inputName = duk_to_string(ctx, 0);
        auto inputField = managerInstance.FindElementInTheActiveScreenById(inputName);
        managerInstance.SetActiveInput(dynamic_cast<TextInput*>(inputField));

        return NO_RETURN_VALUE;
    }

    duk_ret_t JSEngine::GetTopPanel(duk_context* ctx)
    {
        Manager& managerInstance = Manager::GetInstance();
        Panel* topPanel = managerInstance.GetTopPanel();
        topPanel->PushJSObjectOnStack(ctx);

        return RETURN_VALUE_PRESENT;
    }

    duk_ret_t JSEngine::GetBottomPanel(duk_context* ctx)
    {
        Manager& managerInstance = Manager::GetInstance();
        Panel* bottomPanel = managerInstance.GetBottomPanel();
        bottomPanel->PushJSObjectOnStack(ctx);

        return RETURN_VALUE_PRESENT;
    }

    duk_ret_t JSEngine::ScheduleRedraw(duk_context* ctx)
    {
        Manager::GetInstance().ScheduleRedraw();
        return NO_RETURN_VALUE;
    }

    duk_ret_t JSEngine::GetPrefabById(duk_context* ctx)
    {
        const char* prefabId = duk_to_string(ctx, 0);

        Manager& managerInstance = Manager::GetInstance();
        Component* prefab = managerInstance.GetPrefabByID(prefabId);
        prefab->PushJSObjectOnStack(ctx);

        return RETURN_VALUE_PRESENT;
    }

    static duk_ret_t GetViewportWidth(duk_context* ctx)
    {
        duk_push_uint(ctx, Manager::GetInstance().GetWidth());
        return JSEngine::RETURN_VALUE_PRESENT;
    }

    static duk_ret_t GetViewportHeight(duk_context* ctx)
    {
        duk_push_uint(ctx, Manager::GetInstance().GetHeight());
        return JSEngine::RETURN_VALUE_PRESENT;
    }

    duk_ret_t JSEngine::GetViewport(duk_context* ctx)
    {
        duk_push_object(ctx);

        duk_push_string(ctx, "width");
        duk_push_c_function(ctx, GetViewportWidth, 0);
        duk_def_prop(ctx, -3, DUK_DEFPROP_HAVE_GETTER);

        duk_push_string(ctx, "height");
        duk_push_c_function(ctx, GetViewportHeight, 0);
        duk_def_prop(ctx, -3, DUK_DEFPROP_HAVE_GETTER);

        return RETURN_VALUE_PRESENT;
    }

    duk_ret_t JSEngine::GetPointer(duk_context* ctx)
    {
        const Pointer& pointer = Manager::GetInstance().GetPointer();

        duk_push_object(ctx);
        duk_push_int(ctx, pointer.x);
        duk_put_prop_literal(ctx, -2, "x");
        duk_push_int(ctx, pointer.y);
        duk_put_prop_literal(ctx, -2, "y");
        duk_push_number(ctx, pointer.wheelX);
        duk_put_prop_literal(ctx, -2, "wheelX");
        duk_push_number(ctx, pointer.wheelY);
        duk_put_prop_literal(ctx, -2, "wheelY");

        return RETURN_VALUE_PRESENT;
    }

} /* namespace grvl */
