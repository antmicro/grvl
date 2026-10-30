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
#include <grvl/component/ProgressBar.h>
#include <grvl/grvl.h>

namespace grvl {

    static constexpr auto progressMax = 100;

    ProgressBar::ProgressBar()
        : Component()
    {
    }

    ProgressBar::ProgressBar(int32_t x, int32_t y, int32_t width, int32_t height)
        : Component(x, y, width, height)
    {
    }

    ProgressBar::~ProgressBar() = default;

    void ProgressBar::SetProgressValue(float value)
    {
        if(value < 0) {
            value = 0;
        } else if(value > progressMax) {
            value = progressMax;
        }
        ProgressValue = value;
        InvalidateState();
    }

    int32_t ProgressBar::GetProgressValue() const
    {
        return ProgressValue;
    }

    ProgressBar* ProgressBar::BuildFromXML(XmlElement xml)
    {
        ProgressBar* result = new ProgressBar();
        result->InitFromXML(xml);

        result->SetForegroundColor(xml.Attribute("progressBarColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_WHITE));

        return result;
    }

    void ProgressBar::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        if(rastState == nullptr) {
            rastState = compositor.CreateState(ParentRenderX + X, ParentRenderY + Y, Width, Height,
                                               compositor.GetMainFormat());
            Redraw(rastState->GetRasterizer(), 0, 0);
        }

        rastState->SetPosition(ParentRenderX + X, ParentRenderY + Y);
        compositor.Enqueue(*rastState);
    }

    void ProgressBar::Redraw(Painter& rasterizer, int32_t x, int32_t y)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        if(BorderArcRadius > 0 && BorderType == BorderTypeBits::BOX) {
            rasterizer.FillRoundRectangle(x, y, Width, Height, BackgroundColor, BorderArcRadius);
        } else {
            rasterizer.FillRectangle(x, y, Width, Height, BackgroundColor);
        }
        DrawBorderIfNecessary(rasterizer, x, y, Width, Height);

        int barWidth = (Width) * ((ProgressValue) / 100.0f);
        if(barWidth > 0) {
            rasterizer.FillRectangle(x, y, barWidth, Height, ForegroundColor);
        }
    }

    void ProgressBar::PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder)
    {
        Component::PopulateJavaScriptObject(jsObjectBuilder);
        jsObjectBuilder.AddProperty("progressValue", ProgressBar::JSGetProgressValueWrapper,
                                    ProgressBar::JSSetProgressValueWrapper);
    }

    void ProgressBar::InvalidateState()
    {
        rastState = nullptr;
    }

} /* namespace grvl */
