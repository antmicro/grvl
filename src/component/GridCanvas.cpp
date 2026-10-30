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
#include <grvl/component/GridCanvas.h>

namespace grvl {

    GridCanvas::GridCanvas() = default;

    GridCanvas::GridCanvas(int32_t x, int32_t y, int32_t width, int32_t height)
        : Canvas { x, y, width, height }
    {
    }

    GridCanvas::~GridCanvas() = default;

    GridCanvas* GridCanvas::BuildFromXML(XmlElement xml)
    {
        Manager& manager = Manager::GetInstance();
        GridCanvas* gridCanvas = new GridCanvas();

        gridCanvas->InitFromXML(xml);

        gridCanvas->SetHorizontalGridElementWidth(xml.Attribute("horizontalGridElementWidth").ElseStyle().Parse<int32_t>().GetOr(0));
        gridCanvas->SetHorizontalGridElementHeight(xml.Attribute("horizontalGridElementHeight").ElseStyle().Parse<int32_t>().GetOr(0));

        return gridCanvas;
    }

    void GridCanvas::SetHorizontalGridElementWidth(int32_t width)
    {
        horizontalGridElementWidth = width;
        InvalidateState();
    }

    void GridCanvas::SetHorizontalGridElementHeight(int32_t height)
    {
        horizontalGridElementHeight = height;
        InvalidateState();
    }

    void GridCanvas::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        if(rastState == nullptr) {
            rastState = compositor.CreateState(
                ParentRenderX + X, ParentRenderY + Y, Width, Height, compositor.GetMainFormat());
            Redraw(rastState->GetRasterizer(), 0, 0);
        }

        rastState->SetPosition(ParentRenderX + X, ParentRenderY + Y);
        compositor.Enqueue(*rastState);
    }

    void GridCanvas::Redraw(Painter& rasterizer, int32_t x, int32_t y)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        DrawBackgroundItems(rasterizer, x, y, Width, Height);
        DrawForegroundItems(rasterizer, x, y, Width, Height);
    }

    void GridCanvas::InvalidateState()
    {
        Canvas::InvalidateState();
        rastState = nullptr;
    }

    void GridCanvas::DrawBackgroundItems(Painter& painter, int32_t renderX, int32_t renderY, int32_t renderWidth, int32_t renderHeight)
    {
        if((BackgroundColor & 0xFF000000) == 0) {
            return;
        }

        painter.FillRectangle(renderX, renderY, renderWidth, renderHeight, BackgroundColor);
        DrawBorderIfNecessary(painter, renderX, renderY, renderWidth, renderHeight);
    }

    void GridCanvas::DrawForegroundItems(Painter& painter, int32_t renderX, int32_t renderY, int32_t renderWidth, int32_t renderHeight)
    {
        if((ForegroundColor & 0xFF000000) == 0) {
            return;
        }

        DrawHorizontalLines(painter, renderX, renderY, renderWidth, renderHeight);
        DrawVerticalLines(painter, renderX, renderY, renderWidth, renderHeight);
    }

    void GridCanvas::DrawHorizontalLines(Painter& painter, int32_t renderX, int32_t renderY, int32_t renderWidth, int32_t renderHeight)
    {
        if(horizontalGridElementHeight <= 0) {
            return;
        }

        for(int32_t currentY = renderY; currentY <= renderY + renderHeight; currentY += horizontalGridElementHeight) {
            painter.DrawHLine(renderX, currentY, renderWidth, ForegroundColor);
        }
    }

    void GridCanvas::DrawVerticalLines(Painter& painter, int32_t renderX, int32_t renderY, int32_t renderWidth, int32_t renderHeight)
    {
        if(horizontalGridElementWidth <= 0) {
            return;
        }

        for(int32_t currentX = renderX; currentX <= renderX + renderWidth; currentX += horizontalGridElementWidth) {
            painter.DrawVLine(currentX, renderY, renderHeight, ForegroundColor);
        }
    }

} /* namespace grvl */
