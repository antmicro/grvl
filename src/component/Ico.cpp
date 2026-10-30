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
#include <grvl/component/Ico.h>

namespace grvl {

    Ico::Ico() = default;

    Ico::Ico(uint32_t width, uint32_t height, int32_t charCode, Font* IcoFont)
        : Component(0, 0, width, height)
        , IcoChar(charCode)
        , IcoFont(IcoFont)
    {
    }

    Ico::Ico(int32_t charCode, Font* IcoFont)
        : IcoChar(charCode)
        , IcoFont(IcoFont)
    {
        if(IcoFont) {
            AdjustSize();
        }
    }

    Ico::~Ico() = default;

    int32_t Ico::GetIcoChar() const
    {
        return IcoChar;
    }

    void Ico::SetIcoChar(int32_t icoChar)
    {
        IcoChar = icoChar;
        if(IcoFont) {
            AdjustSize();
        }
        InvalidateState();
    }

    Font* Ico::GetIcoFont() const
    {
        return IcoFont;
    }

    void Ico::SetIcoFont(Font* icoFont)
    {
        IcoFont = icoFont;
        if(IcoChar) {
            AdjustSize();
        }
        InvalidateState();
    }

    void Ico::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible) {
            return;
        }

        const int32_t drawX = ParentRenderX + X;
        const int32_t drawY = ParentRenderY + Y;

        if(rastState == nullptr) {
            rastState = compositor.CreateState(
                drawX, drawY, Width, Height, compositor.GetMainFormat());
            Redraw(rastState->GetRasterizer(), 0, 0);
        } else {
            rastState->SetPosition(drawX, drawY);
        }

        compositor.Enqueue(*rastState);
    }

    void Ico::Redraw(Painter& painter, int32_t x, int32_t y)
    {
        if(IcoChar != -1 && IcoFont != NULL) {
            if(BorderArcRadius > 0 && BorderType == BorderTypeBits::BOX) {
                painter.FillRoundRectangle(x, y, Width, Height, BackgroundColor, BorderArcRadius);
            } else {
                painter.FillRectangle(x, y, Width, Height, BackgroundColor);
            }

            const uint16_t BeginX = (Width / 2) - (IcoFont->GetCharWidth((uint32_t)IcoChar) / 2);
            const uint16_t BeginY = (Height / 2) + (IcoFont->GetFontHeight() / 2);

            painter.DisplayAntialiasedChar(IcoFont, BeginX + x, BeginY + y, IcoChar, ForegroundColor);

            DrawBorderIfNecessary(painter, x, y, Width, Height);
        }
    }

    void Ico::InvalidateState()
    {
        Component::InvalidateState();
        rastState = nullptr;
    }

    void Ico::AdjustSize()
    {
        int32_t tWidth = IcoFont->GetCharWidth(IcoChar);
        if(tWidth > Width) {
            Width = tWidth;
        }
        int32_t tHeight = IcoFont->GetFontHeight();
        if(tHeight > Height) {
            Height = tHeight;
        }
    }

} /* namespace grvl */
