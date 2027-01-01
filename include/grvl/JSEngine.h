// Copyright 2014-2024 Antmicro <antmicro.com>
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

#ifndef GRVL_JSENGINE_H_
#define GRVL_JSENGINE_H_

#include <grvl/CallbackDefinition.h>
#include <grvl/Event.h>
#include <grvl/grvl.h>

#include <duktape.h>

#include <string>
#include <unordered_map>

namespace grvl {

    class JSEngine {
    public:
        static void Initialize();
        static void Destroy();

        static void SetSourceCodeWorkingDirectory(std::string path);
        static bool LoadJavaScriptCode(const std::string& filePath);
        static bool LoadJavaScriptCode(const char* code, std::size_t size);
        static void AddGlobalFunction(const char* functionName, duk_c_function func, duk_idx_t nargs);
        static void AddGlobalObject(const char* name, void* ptr, const std::unordered_map<const char*, duk_c_function>& methods);
        static void AddGlobalEnum(const std::string& enumName, const std::unordered_map<std::string, int>& values);

        /// Evaluates a single expression and converts the result to a string.
        static bool EvaluateExpression(const std::string& expression, std::string& result, std::string& error);

        /// Evaluates a single expression and stores the result in a global.
        static bool DefineGlobalFromExpression(const char* name, const std::string& expression, std::string& error);

        /// Stores a number in a global.
        static void DefineGlobalNumber(const char* name, double value);

        static void MakeJavaScriptFunctionCall(const char* functionName);
        static void ExecuteJavaScriptCallback(const char* functionName, void* caller, const Event::ArgVector& args);
        static Event CreateJavaScriptFunctionCallEvent(const std::string& functionName, const Event::ArgVector& args);
        static void RememberObject(void* objectPtr);
        static void ForgetObject(void* objectPtr);

        /// Calls the functions whose setTimeout() or setInterval() is due. Called by the Manager on every main loop
        /// iteration.
        /// @return Whether any was called.
        static bool ProcessTimers();

        static duk_ret_t Print(duk_context* ctx);
        static duk_ret_t GetElementById(duk_context* ctx);
        static duk_ret_t ShowPopup(duk_context* ctx);
        static duk_ret_t ClosePopup(duk_context* ctx);
        static duk_ret_t SetActiveScreen(duk_context* ctx);
        static duk_ret_t SetActiveInput(duk_context* ctx);
        static duk_ret_t GetTopPanel(duk_context* ctx);
        static duk_ret_t GetBottomPanel(duk_context* ctx);
        static duk_ret_t GetPrefabById(duk_context* ctx);
        static duk_ret_t ScheduleRedraw(duk_context* ctx);
        static duk_ret_t GetViewport(duk_context* ctx);
        static duk_ret_t GetPointer(duk_context* ctx);
        static duk_ret_t SetPalette(duk_context* ctx);
        static duk_ret_t GetPalette(duk_context* ctx);
        static duk_ret_t GetColor(duk_context* ctx);
        static duk_ret_t SetTimeout(duk_context* ctx);
        static duk_ret_t SetInterval(duk_context* ctx);
        static duk_ret_t ClearTimer(duk_context* ctx);

        static constexpr duk_ret_t NO_RETURN_VALUE { 0 };
        static constexpr duk_ret_t RETURN_VALUE_PRESENT { 1 };
        static constexpr const char* C_OBJECT_POINTER_KEY { "ptr" };

    private:
        /// Evaluates an expression and leaves the result on the Duktape stack.
        static bool PushExpressionResult(const std::string& expression, std::string& error);

        static void InitializeDukContext(gui_callbacks_t* n_callbacks);
        static void InitializeDukContext();
        static void RegisterBasicAPIFunctions();

        inline static duk_context* ctx;
        inline static duk_uarridx_t lowestMaybeEmptyRememberedObjectIdx;

        static std::vector<char> LoadCodeFromFile(const char* filePath);

        inline static std::string sourceCodeWorkingDirectory;

        static void PrepareJavaScriptFunctionCall(const char* functionName);
        static void ExecutePreparedJavaScriptFunctionCall(const char* functionName, int numOfArgs);

        static void PushRemeberedObjectsArray(duk_context* ctx);
        static constexpr const char* STASH_REMEBERED_OBJECTS_KEY { "rememberedObjects" };

        struct Timer {
            uint32_t id;
            uint64_t due;
            uint32_t interval; // 0 for setTimeout()
        };

        // In the order they were started. The functions and their arguments are in the heap stash, by the id.
        inline static std::vector<Timer> timers;
        inline static uint32_t lastTimerId { 0 };

        static duk_ret_t StartTimer(duk_context* ctx, bool repeat);
        static void RemoveTimer(uint32_t id);
        static void CallTimerFunction(uint32_t id);
        static constexpr const char* STASH_TIMERS_KEY { "timers" };
    };

} /* namespace grvl */

#endif /* GRVL_JSENGINE_H_ */
