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

#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

using namespace grvl;

TEST_CASE("Every script with a src is loaded from the working directory", "[js]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);
    grvl::test::InitializeManager(50, 50);

    // Real files: the lookup of File::NoFilesystem() ignores the directory.
    const auto directory = std::filesystem::temp_directory_path() / ("grvl_js_engine_" + std::to_string(getpid()));
    std::filesystem::create_directory(directory);
    std::ofstream(directory / "first.js") << "var first = 1;";
    std::ofstream(directory / "second.js") << "var second = first + 1;";

    JSEngine::SetSourceCodeWorkingDirectory(directory.string());
    const int32_t parsed = Manager::GetInstance().BuildFromXMLString(R"XML(
        <doc>
            <script src="first.js"/>
            <script src="second.js"/>
            <customView id="home"/>
        </doc>
    )XML");

    std::filesystem::remove_all(directory);

    REQUIRE(parsed != -1);

    std::string result;
    std::string error;
    REQUIRE(JSEngine::EvaluateExpression("second", result, error));
    REQUIRE(result == "2");
}
