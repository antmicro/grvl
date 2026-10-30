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

#include "../render/Compositor.h"
#include "../render/RasterizerState.h"
#include <grvl/Manager.h>
#include <grvl/component/Separator.h>

#include <cassert>

namespace grvl {

    Separator::Separator()
        : Component {}
    {
    }

    Separator::Separator(int32_t x, int32_t y, int32_t width, int32_t height)
        : Component { x, y, width, height }
    {
    }

    Separator::Separator(const Separator& Other)
        : Component { Other }
    {
    }

    Separator* Separator::BuildFromXML(XmlElement xml)
    {
        Manager& man = Manager::GetInstance();
        Separator* result = new Separator();

        result->InitFromXML(xml);

        const uint32_t foreground = xml.Attribute("foregroundColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_TRANSPARENT);
        result->SetForegroundColor(foreground);

        return result;
    }

    void Separator::Draw(Compositor& compositor, int32_t ParentX, int32_t ParentY)
    {
        if(rastState == nullptr) {
            rastState = compositor.CreateState(ParentX + X, ParentY + Y, Width, 1, ForegroundColor);
        }

        rastState->SetPosition(ParentX + X, ParentY + Y);
        compositor.Enqueue(*rastState);
    }

    void Separator::Redraw(Painter& rasterizer, int32_t x, int32_t y)
    {
        rasterizer.DrawHLine(x, y, Width, ForegroundColor);
    }

} /* namespace grvl */
