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
#include <grvl/component/CircleProgressBar.h>
#include <grvl/grvl.h>

namespace grvl {

    CircleProgressBar* CircleProgressBar::BuildFromXML(XmlElement xml)
    {
        int32_t startAngle = xml.Attribute("startAngle").ElseStyle().Parse<int32_t>().GetOr(0);
        int32_t endAngle = xml.Attribute("endAngle").ElseStyle().Parse<int32_t>().GetOr(360);
        int32_t radius = xml.Attribute("radius").ElseStyle().Parse<int32_t>().GetOr(0);
        int32_t thickness = xml.Attribute("thickness").ElseStyle().Parse<int32_t>().GetOr(0);
        bool staticGradient = xml.Attribute("staticGradient").ElseStyle().Parse<bool>().GetOr(true);

        CircleProgressBar* result = new CircleProgressBar(0, 0, radius, thickness, startAngle, endAngle);

        result->InitFromXML(xml);

        result->SetColors(
            xml.Attribute("startColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_TRANSPARENT),
            xml.Attribute("endColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_TRANSPARENT));

        if(!staticGradient) {
            result->UseProportionalGradient();
        }

        result->SetTransitionTime(xml.Attribute("transitionTime").ElseStyle().Parse<uint32_t>().GetOr(0));

        return result;
    }

    void CircleProgressBar::Redraw(Painter& rasterizer, int32_t x, int32_t y)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        const float progress = ProgressValue.Get();

        int middleAngle = (EndAngle - StartAngle);
        static constexpr auto progressFull = 100;
        middleAngle = StartAngle + (float)middleAngle * (progress / progressFull);

        uint32_t endColor = 0;

        if(StaticGradient) {
            static constexpr auto alpha = 0xFF000000;
            static constexpr auto red = 0x00FF0000;
            static constexpr auto green = 0x0000FF00;
            static constexpr auto blue = 0x000000FF;
            // NOLINTBEGIN
            float alphaEnd = (float)(((int32_t)(EndColor & alpha) >> 24) - ((int32_t)(StartColor & alpha) >> 24))
                    * (progress / progressFull)
                + ((int32_t)(StartColor & alpha) >> 24);
            float redEnd = (float)(((int32_t)(EndColor & red) >> 16) - ((int32_t)(StartColor & red) >> 16))
                    * (progress / progressFull)
                + ((int32_t)(StartColor & red) >> 16);
            float greenEnd = (float)(((int32_t)(EndColor & green) >> 8) - ((int32_t)(StartColor & green) >> 8))
                    * (progress / progressFull)
                + ((int32_t)(StartColor & green) >> 8);
            float blueEnd = (float)(((int32_t)(EndColor & blue) >> 0) - ((int32_t)(StartColor & blue) >> 0))
                    * (progress / progressFull)
                + ((int32_t)(StartColor & blue) >> 0);

            endColor = (uint32_t)(alphaEnd) << 24 | (uint32_t)(redEnd) << 16 | (uint32_t)(greenEnd) << 8
                | (uint32_t)(blueEnd);
            // NOLINTEND
        } else {
            endColor = EndColor;
        }

        const int32_t centerX = x + Width / 2;
        const int32_t centerY = y + Height / 2;

        rasterizer.DrawArc(centerX, centerY, Radius, StartAngle, middleAngle, Thickness, StartColor, endColor);
        if(BackgroundColor) { // Do not draw when background is transparent
            rasterizer.DrawArc(centerX, centerY, Radius, middleAngle, EndAngle, Thickness, BackgroundColor, BackgroundColor);
        }

        DrawBorderIfNecessary(rasterizer, x, y, Width, Height);
    }

    void CircleProgressBar::SetStartAngle(float angle)
    {
        StartAngle = ConstrainAngle(angle);
        InvalidateState();
    }

    void CircleProgressBar::SetEndAngle(float angle)
    {
        EndAngle = ConstrainAngle(angle);
        InvalidateState();
    }

    float CircleProgressBar::GetStartAngle() const
    {
        return StartAngle;
    }

    float CircleProgressBar::GetEndAngle() const
    {
        return EndAngle;
    }

    void CircleProgressBar::SetRadius(int32_t radius)
    {
        Radius = radius;
        InvalidateState();
    }

    void CircleProgressBar::SetThickness(int32_t thickness)
    {
        Thickness = thickness;
        InvalidateState();
    }

    void CircleProgressBar::SetColors(uint32_t start, uint32_t end)
    {
        StartColor = start;
        EndColor = end;
        InvalidateState();
    }

    void CircleProgressBar::SetColor(uint32_t color)
    {
        StartColor = color;
        EndColor = color;
        InvalidateState();
    }

    int32_t CircleProgressBar::GetRadius() const
    {
        return Radius;
    }

    int32_t CircleProgressBar::GetThickness() const
    {
        return Thickness;
    }

    uint32_t CircleProgressBar::GetStartColor() const
    {
        return StartColor;
    }

    uint32_t CircleProgressBar::GetEndColor() const
    {
        return EndColor;
    }

    void CircleProgressBar::UseStaticGradient()
    {
        StaticGradient = true;
    }

    void CircleProgressBar::UseProportionalGradient()
    {
        StaticGradient = false;
    }

    void CircleProgressBar::CollectColorProperties(std::vector<ColorProperty>& properties) const
    {
        Component::CollectColorProperties(properties);
        properties.insert(properties.end(),
                          {
                              { "startColor", nullptr, [](Component& component, uint32_t color) {
                                   auto& bar = static_cast<CircleProgressBar&>(component);
                                   bar.SetColors(color, bar.GetEndColor());
                               } },
                              { "endColor", nullptr, [](Component& component, uint32_t color) {
                                   auto& bar = static_cast<CircleProgressBar&>(component);
                                   bar.SetColors(bar.GetStartColor(), color);
                               } },
                          });
    }

} /* namespace grvl */
