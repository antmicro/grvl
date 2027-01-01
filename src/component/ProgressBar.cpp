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

#include <cstdint>
#include <grvl/Manager.h>
#include <grvl/component/ProgressBar.h>
#include <grvl/grvl.h>
#include <grvl/render/Compositor.h>
#include <grvl/render/RasterizerState.h>

#include <algorithm>

namespace grvl {

    static constexpr auto progressMax = 100;

    void ProgressBar::SetProgressValue(float value)
    {
        value = std::clamp(value, 0.0f, static_cast<float>(progressMax));
        if(TransitionTime == 0) {
            ProgressValue.Set(value);
        } else if(value != ProgressValue.GetTarget()) {
            ProgressValue.To(value, TransitionTime);
        }
    }

    float ProgressBar::GetProgressValue() const
    {
        return ProgressValue.GetTarget();
    }

    ProgressBar* ProgressBar::BuildFromXML(XmlElement xml)
    {
        ProgressBar* result = new ProgressBar();
        result->InitFromXML(xml);

        result->SetForegroundColor(xml.Attribute("progressBarColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_WHITE));
        result->SetTransitionTime(xml.Attribute("transitionTime").ElseStyle().Parse<uint32_t>().GetOr(0));

        return result;
    }

    void ProgressBar::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        if(ProgressValue.IsRunning()) {
            compositor.InhibitInactivityThrottling();
        }
        const float shown = ProgressValue.Get();
        if(rastState == nullptr || shown != drawnProgress) {
            rastState = compositor.CreateState(ParentRenderX + X, ParentRenderY + Y, Width, Height,
                                               Format::ARGB8888);
            Redraw(rastState->GetRasterizer(), 0, 0);
            drawnProgress = shown;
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

        const int32_t barWidth = Width * (ProgressValue.Get() / progressMax);
        if(barWidth > 0) {
            if(BorderArcRadius > 0 && BorderType == BorderTypeBits::BOX) {
                const uint32_t radius = std::min({ BorderArcRadius,
                                                   static_cast<uint32_t>(barWidth / 2),
                                                   static_cast<uint32_t>(Height / 2) });
                rasterizer.FillRoundRectangle(x, y, barWidth, Height, ForegroundColor, radius);
            } else {
                rasterizer.FillRectangle(x, y, barWidth, Height, ForegroundColor);
            }
        }

        DrawBorderIfNecessary(rasterizer, x, y, Width, Height);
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

    void ProgressBar::CollectColorProperties(std::vector<ColorProperty>& properties) const
    {
        Component::CollectColorProperties(properties);
        properties.insert(properties.end(),
                          {
                              { "progressBarColor", nullptr, CallSetter<Component, &Component::SetForegroundColor> },
                          });
    }

} /* namespace grvl */
