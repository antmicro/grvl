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

#include <grvl/impl/RoundRect.h>
#include <grvl/impl/StateLayer.h>
#include <grvl/render/Compositor.h>

namespace grvl {

    static constexpr uint32_t GROW_TIME = 350;
    static constexpr uint32_t RELEASE_TIME = 250;
    // so that a short click still shows most of the ripple
    static constexpr uint32_t RELEASE_DELAY = 100;
    static constexpr uint32_t HOVER_TIME = 120;

    /// Color between two ones, 0.0 is the first one. A transparent color adds no hue to the other one.
    static uint32_t MixColors(uint32_t from, uint32_t to, float amount)
    {
        const float fromAlpha = (from >> 24) * (1.0f - amount);
        const float toAlpha = (to >> 24) * amount;
        const float alpha = fromAlpha + toAlpha;
        if(alpha <= 0.0f) {
            return COLOR_ARGB8888_TRANSPARENT;
        }

        uint32_t result = static_cast<uint32_t>(std::lround(alpha)) << 24;
        for(int shift = 0; shift < 24; shift += 8) {
            const float channel = (((from >> shift) & 0xFF) * fromAlpha + ((to >> shift) & 0xFF) * toAlpha) / alpha;
            result |= static_cast<uint32_t>(std::lround(channel)) << shift;
        }
        return result;
    }

    void StateLayer::Press(int32_t x, int32_t y)
    {
        pressX = x;
        pressY = y;
        growth.Set(0.0f);
        growth.To(1.0f, GROW_TIME);
        strength.Set(1.0f);
    }

    void StateLayer::Release()
    {
        if(strength.GetTarget() > 0.0f) {
            strength.To(0.0f, RELEASE_TIME, {}, RELEASE_DELAY);
        }
    }

    void StateLayer::SetHovered(bool hovered)
    {
        hover.To(hovered ? 1.0f : 0.0f, HOVER_TIME);
    }

    void StateLayer::Draw(Compositor& compositor, const Area& area, uint32_t rippleColor, uint32_t hoverColor)
    {
        if(growth.IsRunning() || strength.IsRunning() || hover.IsRunning()) {
            compositor.InhibitInactivityThrottling();
        }

        const Look look {
            area.width, area.height, area.radius,
            rippleColor, hoverColor,
            growth.Get(),
            IsColorTransparent(rippleColor) ? 0.0f : strength.Get(),
            IsColorTransparent(hoverColor) ? 0.0f : hover.Get()
        };
        if(area.width <= 0 || area.height <= 0 || (look.strength <= 0.0f && look.hover <= 0.0f)) {
            state = nullptr;
            return;
        }

        if(state == nullptr || !(look == drawn)) {
            drawn = look;

            const RoundRect shape { 0, 0, static_cast<float>(area.width), static_cast<float>(area.height), static_cast<float>(area.radius) };
            // far enough to reach the furthest corner
            const float reach = std::hypot(std::max(pressX, area.width - pressX), std::max(pressY, area.height - pressY));
            const float radius = 4.0f + reach * look.growth;
            const RoundRect circle { pressX - radius, pressY - radius, 2 * radius, 2 * radius, radius };
            const uint32_t tint = MultiplyAlpha(hoverColor, look.hover);

            state = compositor.CreateState(area.x, area.y, area.width, area.height, Format::ARGB8888);
            ShadePixels(state->GetRasterizer(), area.width, area.height, [&](int32_t x, int32_t y) {
                // the ripple replaces the tint
                const float pressed = look.strength > 0.0f ? look.strength * circle.Coverage(x, y) : 0.0f;
                const uint32_t color = pressed > 0.0f ? MixColors(tint, rippleColor, pressed) : tint;
                return MultiplyAlpha(color, shape.Coverage(x, y));
            });
        }

        state->SetPosition(area.x, area.y);
        compositor.Enqueue(*state);
    }

} /* namespace grvl */
