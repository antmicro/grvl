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

#ifndef GRVL_WEBBLITTER_H_
#define GRVL_WEBBLITTER_H_

#include <grvl/grvl.h>

namespace grvl {

    /// Sets the blitting callbacks to ones with the SIMD instructions of WebAssembly.
    ///
    /// They replace the default blitter, which would be half of the size of the .wasm file, as it has a function for
    /// each combination of formats. These draw only on ARGB8888, with the same colors.
    void InstallWebBlitter(gui_callbacks_t& callbacks);

}

#endif /* GRVL_WEBBLITTER_H_ */
