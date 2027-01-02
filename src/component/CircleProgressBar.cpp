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
#include <grvl/impl/RoundRect.h>

#include <algorithm>
#include <cmath>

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

        result->SetRoundedEnds(xml.Attribute("roundedEnds").ElseStyle().Parse<bool>().GetOr(false));
        result->SetTransitionTime(xml.Attribute("transitionTime").ElseStyle().Parse<uint32_t>().GetOr(0));

        return result;
    }

    static float ToDegrees(float radians)
    {
        return radians * 180.0f / 3.14159265f;
    }

    /// Part of a ring around (0, 0), from the top clockwise. Angles are in degrees.
    struct Arc {
        float radius; // of the middle of the ring
        float thickness;
        float length;
        bool rounded;

        /// Distance of a point from the edge, negative inside.
        float Distance(float distance, float angle) const
        {
            static constexpr float radians = 3.14159265f / 180.0f;
            const float side = std::fabs(distance - radius) - thickness / 2;
            if(length >= 360.0f) {
                return side;
            }
            // from the closer end, along the ring
            const float outside = angle > length ? std::min(angle - length, 360.0f - angle) : -std::min(angle, length - angle);
            if(!rounded) {
                return std::max(side, outside * radians * distance);
            }
            if(outside <= 0) {
                return side;
            }
            // from the circle around that end
            return std::sqrt(distance * distance + radius * radius - 2 * distance * radius * std::cos(outside * radians)) - thickness / 2;
        }
    };

    void CircleProgressBar::Redraw(Painter& rasterizer, int32_t x, int32_t y)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        const float progress = ProgressValue.Get();

        static constexpr auto progressFull = 100;

        const uint32_t endColor = StaticGradient ? Painter::InterpolateColors(StartColor, EndColor, progress / progressFull) : EndColor;

        const float length = ConstrainAngle(EndAngle - StartAngle);
        // the round ends are within the length
        const float middle = Radius - Thickness / 2.0f;
        const float cap = RoundedEnds && length < 360.0f && middle > 0 ? ToDegrees(Thickness / 2.0f / middle) : 0;
        const Arc track { middle, static_cast<float>(Thickness), std::max(length - 2 * cap, 0.0f), RoundedEnds };
        const Arc bar { middle, static_cast<float>(Thickness), track.length * progress / progressFull, RoundedEnds };
        const float centerX = x + Width / 2;
        const float centerY = y + Height / 2;

        ShadePixels(rasterizer, x + Width, y + Height, [&](int32_t pixelX, int32_t pixelY) -> uint32_t {
            const float offsetX = pixelX + 0.5f - centerX;
            const float offsetY = pixelY + 0.5f - centerY;
            const float distance = std::hypot(offsetX, offsetY);
            if(std::fabs(distance - middle) > Thickness / 2.0f + 1.0f) {
                return 0;
            }

            const float angle = ConstrainAngle(ToDegrees(std::atan2(offsetX, -offsetY)) - StartAngle - cap);
            const auto coverage = [&](const Arc& arc) { return std::clamp(0.5f - arc.Distance(distance, angle), 0.0f, 1.0f); };
            const float barCoverage = progress > 0 ? coverage(bar) : 0.0f;
            const float trackCoverage = IsColorTransparent(BackgroundColor) ? 0.0f : coverage(track);
            const float covered = std::max(barCoverage, trackCoverage);
            if(covered <= 0) {
                return 0;
            }

            // in the round end before the start the angle is almost 360
            const float position = bar.length > 0 && angle <= (bar.length + 360.0f) / 2 ? std::min(angle / bar.length, 1.0f) : 0.0f;
            const uint32_t barColor = StartColor == endColor ? endColor : Painter::InterpolateColors(StartColor, endColor, position);
            const uint32_t color = trackCoverage > 0 ? Painter::InterpolateColors(BackgroundColor, barColor, barCoverage / covered) : barColor;
            return MultiplyAlpha(color, covered);
        });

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

    void CircleProgressBar::SetRoundedEnds(bool rounded)
    {
        RoundedEnds = rounded;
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
