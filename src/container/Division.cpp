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
#include <grvl/Manager.h>
#include <grvl/container/Division.h>

namespace grvl {
    Division::Division() = default;

    Division::Division(int32_t x, int32_t y, int32_t width, int32_t height)
        : Container { x, y, width, height }
    {
    }

    Division::~Division() = default;

    Component* Division::Clone() const
    {
        return new Division(*this);
    }

    Division* Division::BuildFromXML(XmlElement xml)
    {
        Division* parent = new Division(0, 0, 0, 0);

        parent->InitFromXML(xml);

        for(XmlElement child : xml) {
            if(Component* element = component_from_xml(child)) {
                parent->AddElement(element);
            }
        }

        return parent;
    }

    void Division::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        // TODO: Handle drawing bounds.
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        int32_t RenderX = ParentRenderX + X;
        int32_t RenderY = ParentRenderY + Y;

        compositor.EnqueueDrawingBound({ RenderX, RenderY, RenderX + Width, RenderY + Height });

        DrawBackgroundItems(compositor, RenderX, RenderY);
        DrawChildrenComponents(compositor, RenderX, RenderY);

        compositor.EnqueueDrawingBoundPop();
    }

    void Division::Redraw(Painter& painter, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        Log(ERROR,
            "Division::Redraw is not implemented. You probably wanted to use ::Draw instead.");
    }

    void Division::InvalidateState()
    {
        Component::InvalidateState();
        bgRastState = nullptr;
    }

    void Division::DrawBackgroundItems(Compositor& compositor, int32_t RenderX, int32_t RenderY)
    {
        if(bgRastState != nullptr) {
            bgRastState->SetPosition(RenderX, RenderY);
            compositor.Enqueue(*bgRastState);
            return;
        }

        if((BackgroundColor & 0xFF000000u) != 0 && BorderType == BorderTypeBits::NONE) {
            // No borders and a background color - that means we can base the background rasterizer
            // state on a single color.
            bgRastState = compositor.CreateState(RenderX, RenderY, Width, Height, BackgroundColor);
            compositor.Enqueue(*bgRastState);
        } else if(BorderType != BorderTypeBits::NONE) {
            // The background is more complex than just a chunk of color.
            // TODO: This part is optimizable, we don't really need to save every byte of the center
            // of the background rectangle.
            // With an alpha channel, so the rounded corners stay transparent even when the
            // framebuffer has none (e.g. RGB888).
            bgRastState = compositor.CreateState(
                RenderX, RenderY, Width, Height, Format::ARGB8888);

            if((BackgroundColor & 0xFF000000u) != 0 && BorderArcRadius > 0) {
                bgRastState->GetRasterizer().FillRoundRectangle(
                    0, 0, Width, Height, BackgroundColor, BorderArcRadius);
            } else if((BackgroundColor & 0xFF000000u) != 0) {
                bgRastState->GetRasterizer().FillRectangle(
                    0, 0, Width, Height, BackgroundColor);
            }

            DrawBorderIfNecessary(bgRastState->GetRasterizer(), 0, 0, Width, Height);
            compositor.Enqueue(*bgRastState);
        }
    }

    void Division::DrawChildrenComponents(Compositor& compositor, int32_t RenderX, int32_t RenderY)
    {
        for(std::size_t i = 0; i < Elements.size(); ++i) {
            DrawChildComponent(Elements[i], compositor, RenderX, RenderY);
        }
    }

    void Division::DrawChildComponent(Component* component, Compositor& compositor, int32_t RenderX, int32_t RenderY)
    {
        if(RenderY + component->GetY() + component->GetHeight() < RenderY) {
            return;
        }
        component->Draw(compositor, RenderX, RenderY);
    }

} /* namespace grvl */
