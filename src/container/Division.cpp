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

#include <grvl/Blitter.h>
#include <grvl/Manager.h>
#include <grvl/container/Division.h>
#include <grvl/render/Compositor.h>

namespace grvl {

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
        bgParts = nullptr;
    }

    void Division::DrawBackgroundItems(Compositor& compositor, int32_t RenderX, int32_t RenderY)
    {
        if(bgParts != nullptr) {
            DrawBackgroundParts(compositor, RenderX, RenderY);
            return;
        }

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
            CreateBackgroundParts(compositor);
            if(bgParts != nullptr) {
                DrawBackgroundParts(compositor, RenderX, RenderY);
                return;
            }
            bgRastState = CreateBackgroundPicture(compositor, Height);
            bgRastState->SetPosition(RenderX, RenderY);
            compositor.Enqueue(*bgRastState);
        }
    }

    std::unique_ptr<RasterizerState> Division::CreateBackgroundPicture(Compositor& compositor, int32_t height)
    {
        std::unique_ptr<RasterizerState> picture = compositor.CreateState(0, 0, Width, height, Format::ARGB8888);

        if((BackgroundColor & 0xFF000000u) != 0 && BorderArcRadius > 0) {
            picture->GetRasterizer().FillRoundRectangle(0, 0, Width, height, BackgroundColor, BorderArcRadius);
        } else if((BackgroundColor & 0xFF000000u) != 0) {
            picture->GetRasterizer().FillRectangle(0, 0, Width, height, BackgroundColor);
        }

        DrawBorderIfNecessary(picture->GetRasterizer(), 0, 0, Width, height);
        return picture;
    }

    void Division::CreateBackgroundParts(Compositor& compositor)
    {
        // the arcs of an opaque border end one line below the corners
        const int32_t endHeight = BorderArcRadius + 1;
        const int32_t pictureHeight = 2 * endHeight + 1;
        // With less height the two pictures need as much memory as one of all of it
        if(BorderType != BorderTypeBits::BOX || Width < 2 * endHeight + 1 || Height <= 2 * pictureHeight) {
            return;
        }
        // Here a few pixels of the corners depend on the height, by rounding
        if(BorderArcRadius > 0 && IsBorderVisible() && IsColorOpaque(GetBorderRenderColor())
           && !IsColorOpaque(BackgroundColor) && !IsColorTransparent(BackgroundColor)) {
            return;
        }

        bgParts = std::make_unique<BackgroundParts>();
        bgParts->endHeight = endHeight;
        bgParts->pictureHeight = pictureHeight;
        bgParts->top = CreateBackgroundPicture(compositor, pictureHeight);
        bgParts->bottom = CreateBackgroundPicture(compositor, pictureHeight);

        const int32_t middleHeight = Height - 2 * endHeight;
        const int32_t border = IsBorderVisible() ? 1 : 0;
        if(!IsColorTransparent(BackgroundColor)) {
            bgParts->fill = compositor.CreateState(0, 0, Width - 2 * border, middleHeight, BackgroundColor);
        }
        if(border) {
            const uint32_t color = IsColorTransparent(BackgroundColor) ? GetBorderRenderColor() : Blend(BackgroundColor, GetBorderRenderColor());
            bgParts->left = compositor.CreateState(0, 0, 1, middleHeight, color);
            bgParts->right = compositor.CreateState(0, 0, 1, middleHeight, color);
        }
    }

    void Division::DrawBackgroundParts(Compositor& compositor, int32_t RenderX, int32_t RenderY)
    {
        const int32_t endHeight = bgParts->endHeight;
        const int32_t bottomY = RenderY + Height - endHeight;

        compositor.EnqueueDrawingBound({ RenderX, RenderY, RenderX + Width, RenderY + endHeight });
        bgParts->top->SetPosition(RenderX, RenderY);
        compositor.Enqueue(*bgParts->top);
        compositor.EnqueueDrawingBoundPop();

        if(bgParts->fill != nullptr) {
            bgParts->fill->SetPosition(RenderX + (bgParts->left != nullptr ? 1 : 0), RenderY + endHeight);
            compositor.Enqueue(*bgParts->fill);
        }
        if(bgParts->left != nullptr) {
            bgParts->left->SetPosition(RenderX, RenderY + endHeight);
            compositor.Enqueue(*bgParts->left);
            bgParts->right->SetPosition(RenderX + Width - 1, RenderY + endHeight);
            compositor.Enqueue(*bgParts->right);
        }

        compositor.EnqueueDrawingBound({ RenderX, bottomY, RenderX + Width, RenderY + Height });
        bgParts->bottom->SetPosition(RenderX, RenderY + Height - bgParts->pictureHeight);
        compositor.Enqueue(*bgParts->bottom);
        compositor.EnqueueDrawingBoundPop();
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
        component->Render(compositor, RenderX, RenderY);
    }

} /* namespace grvl */
