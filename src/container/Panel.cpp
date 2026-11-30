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
#include <grvl/container/Panel.h>

namespace grvl {

    Panel::Panel() = default;

    Panel::Panel(int32_t x, int32_t y, int32_t width, int32_t height)
        : Container(x, y, width, height)
    {
    }

    Panel::Panel(const Panel& other) = default;

    Panel& Panel::operator=(const Panel& other) = default;

    Panel::~Panel() = default;

    Component* Panel::Clone() const
    {
        return new Panel(*this);
    }

    Panel* Panel::BuildFromXML(XmlElement xml)
    {
        Panel* parent = new Panel(0, 0, 0, 0);
        Manager* man = &Manager::GetInstance();

        parent->InitFromXML(xml);

        parent->SetSize(
            (int32_t)man->GetWidth(),
            xml.Attribute("height").ElseStyle().Parse<int32_t>().GetOr(30));

        for(XmlElement child : xml) {
            if(Component* element = component_from_xml(child)) {
                parent->AddElement(element);
            }
        }

        return parent;
    }

    void Panel::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        const int32_t drawX = ParentRenderX + X;
        const int32_t drawY = ParentRenderY + Y;
        compositor.EnqueueDrawingBound({ drawX, drawY, drawX + Width, drawY + Height });

        DrawBackground(compositor, drawX, drawY);
        if(BackgroundImage != nullptr) {
            BackgroundImage->Draw(compositor, drawX, drawY);
        }

        for(uint32_t i = 0; i < Elements.size(); i++) {
            Elements[i]->Draw(compositor, drawX, drawY);
        }

        compositor.EnqueueDrawingBoundPop();
    }

    void Panel::Redraw(Painter& painter, int32_t x, int32_t y)
    {
        Log(ERROR, "Panel::Redraw is not implemented. You probably wanted to use ::Draw instead.");
    }

    void Panel::InvalidateState()
    {
        Container::InvalidateState();
        bgRastState = nullptr;
    }

    void Panel::DrawBackground(Compositor& compositor, int32_t x, int32_t y)
    {
        if(bgRastState != nullptr) {
            bgRastState->SetPosition(x, y);
            compositor.Enqueue(*bgRastState);
            return;
        }

        if((BackgroundColor & 0xFF000000u) != 0 && BorderType == BorderTypeBits::NONE) {
            // Background rasterizer state can be made from a single color.
            bgRastState = compositor.CreateState(x, y, Width, Height, BackgroundColor);

            compositor.Enqueue(*bgRastState);
        } else if(BorderType != BorderTypeBits::NONE) {
            // Background rasterizer state needs to be created with its own buffer.
            // TODO: This part is optimizable, we don't really need to save every byte of the center
            // of the background rectangle.
            // With an alpha channel, so the rounded corners stay transparent even when the
            // framebuffer has none (e.g. RGB888).
            bgRastState = compositor.CreateState(
                x, y, Width, Height, Format::ARGB8888);

            if(BorderArcRadius > 0 && BorderType == BorderTypeBits::BOX) {
                bgRastState->GetRasterizer().FillRoundRectangle(
                    0, 0, Width, Height, BackgroundColor, BorderArcRadius);
            } else {
                bgRastState->GetRasterizer().FillRectangle(
                    0, 0, Width, Height, BackgroundColor);
            }
            DrawBorderIfNecessary(bgRastState->GetRasterizer(), 0, 0, Width, Height);

            compositor.Enqueue(*bgRastState);
        }
    }

} /* namespace grvl */
