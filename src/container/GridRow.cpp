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
#include <grvl/component/Button.h>
#include <grvl/container/GridRow.h>

namespace grvl {

    GridRow::GridRow()
        : Container()
        , ElementWidth(0)
        , ignoreTouchModificator(false)
    {
    }

    GridRow::GridRow(int32_t x, int32_t y, int32_t width, int32_t height)
        : Container(x, y, width, height)
        , ElementWidth(0)
        , ignoreTouchModificator(false)
    {
    }

    GridRow::GridRow(const GridRow& other)
        : Container(other)
        , ElementWidth { other.ElementWidth }
        , HorizontalOffset { other.HorizontalOffset }
    {
    }

    GridRow& GridRow::operator=(const GridRow& other)
    {
        if(this == &other) {
            return *this;
        }

        Container::operator=(other);
        ElementWidth = other.ElementWidth;
        HorizontalOffset = other.HorizontalOffset;

        childDropped = false;
        ignoreTouchModificator = false;
        lastActiveChild = nullptr;

        return *this;
    }

    GridRow::~GridRow() = default;

    Component* GridRow::Clone() const
    {
        return new GridRow(*this);
    }

    void GridRow::SetSize(int32_t width, int32_t height)
    {
        Width = width;
        Height = height;
        for(uint32_t i = 0; i < Elements.size(); i++) {
            Elements[i]->SetSize(Elements[i]->GetWidth(), height);
        }
        ReorderElements();
    }

    void GridRow::ReorderElements()
    {
        if(Elements.empty()) {
            return;
        }

        // The first algorithm
        int32_t distance = Width - Elements.size() * ElementWidth - (Elements.size() - 1) * HorizontalOffset;

        ignoreTouchModificator = distance < 0; // Distance between buttons allow to use touch area modificator

        for(uint32_t i = 0; i < Elements.size(); ++i) {
            int32_t XOffset = (ElementWidth + HorizontalOffset) * i;
            Elements[i]->SetPosition(XOffset, 0);
        }
    }

    void GridRow::AddElement(Component* item)
    {
        Container::AddElement(item);
        ReorderElements();
    }

    void GridRow::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        int32_t RenderX = ParentRenderX + X;
        int32_t RenderY = ParentRenderY + Y;

        compositor.EnqueueDrawingBound({ RenderX, RenderY, RenderX + Width, RenderY + Height });

        if((BackgroundColor & 0xFF000000U) != 0) {
            if(backgroundState == nullptr) {
                backgroundState = compositor.CreateState(RenderX, RenderY, Width, Height, BackgroundColor);
            }
            backgroundState->SetPosition(RenderX, RenderY);
            compositor.Enqueue(*backgroundState);
        }

        for(uint32_t i = 0; i < Elements.size(); i++) {
            Elements[i]->Draw(compositor, RenderX, RenderY);
        }

        compositor.EnqueueDrawingBoundPop();
    }

    void GridRow::Redraw(Painter& rasterizer, int32_t x, int32_t y)
    {
        Log(ERROR, "GridRow::Redraw is not implemented. You probably wanted to use ::Draw instead.");
    }

    void GridRow::SetElementWidth(int32_t elementWidth)
    {
        ElementWidth = elementWidth;
        for(uint32_t i = 0; i < Elements.size(); i++) {
            Elements[i]->SetSize(ElementWidth, Height);
        }
        ReorderElements();
    }

    void GridRow::SetHorizontalOffset(int32_t horizontalOffset)
    {
        HorizontalOffset = horizontalOffset;
        ReorderElements();
    }

    GridRow* GridRow::BuildFromXML(XmlElement xml)
    {
        GridRow* parent = new GridRow();
        parent->InitFromXML(xml);

        for(XmlElement child : xml) {
            // TODO: we should verify right class
            if(Component* element = component_from_xml(child)) {
                parent->AddElement(element);
            }
        }

        return parent;
    }

} /* namespace grvl */
