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
#include "../render/RasterizerState.h" // IWYU pragma: keep
#include <grvl/JSObjectBuilder.h>
#include <grvl/Manager.h>
#include <grvl/component/Component.h>
#include <grvl/component/Label.h>

namespace grvl {

    Label::Label() = default;

    Label::Label(int32_t x, int32_t y, int32_t width, int32_t height)
        : Component(x, y, width, height)
    {
    }

    Label::Label(int32_t x, int32_t y, int32_t width, int32_t height, const char* text, HorizontalAlignment alignment)
        : Component(x, y, width, height)
        , Text(text)
        , TextHorizontalAlignment(alignment)
    {
    }

    Label::Label(const Label& other) = default;
    Label& Label::operator=(const Label& Obj) = default;
    Label::~Label() = default;

    void Label::SetTextColor(uint32_t color)
    {
        TextColor = color;
        InvalidateState();
    }

    Component* Label::Clone() const
    {
        return new Label(*this);
    }

    void Label::SetText(const char* text)
    {
        Text = std::string(text);
        InvalidateState();
    }

    void Label::SetHorizontalAlignment(HorizontalAlignment alignment)
    {
        TextHorizontalAlignment = alignment;
        InvalidateState();
    }

    HorizontalAlignment Label::GetMode()
    {
        return TextHorizontalAlignment;
    }

    Label* Label::BuildFromXML(XmlElement xml)
    {
        Manager& man = Manager::GetInstance();
        Label* result = new Label();
        result->InitFromXML(xml);

        result->SetTextColor(xml.Attribute("textColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_WHITE));
        result->SetText(xml.Attribute("text").ElseStyle().GetOr(""));

        result->SetTextFont(man.GetFontPointer(xml.Attribute("font").ElseStyle().GetOr("normal")));
        result->SetHorizontalAlignment(xml.Attribute("alignment").ElseStyle().ParseEnum(HORIZONTAL_ALIGNMENT_ENUM).GetOr(HorizontalAlignment::Center));

        return result;
    }

    void Label::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(rastState == nullptr) {
            rastState = compositor.CreateState(
                ParentRenderX + X, ParentRenderY + Y, Width, Height, Format::ARGB8888);

            Redraw(rastState->GetRasterizer(), 0, 0);
        }

        rastState->SetPosition(ParentRenderX + X, ParentRenderY + Y);
        compositor.Enqueue(*rastState);
    }

    void Label::Redraw(Painter& painter, int32_t x, int32_t y)
    {
        static constexpr auto alpha = 0xff000000;

        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        painter.PushDrawingBound(x, y, x + Width, y + Height);

        if(BackgroundColor & alpha) {
            painter.FillRectangle(x, y, Width, Height, BackgroundColor);
        }
        if(!TextFont)
            return;
        int32_t TextWidth = TextFont->GetWidth(Text.c_str());
        uint16_t BeginX = 0;
        uint16_t BeginY = (Height / 2) + (TextFont->GetFontHeight() / 2);
        switch(TextHorizontalAlignment) {
            case HorizontalAlignment::Left:
                BeginX = 3;
                break;
            case HorizontalAlignment::Right:
                BeginX = Width - TextWidth - 3;
                break;
            case HorizontalAlignment::Center:
            default:
                BeginX = (Width / 2) - (TextWidth / 2);
                break;
        }

        painter.DisplayAntialiasedString(TextFont, x + BeginX, y + BeginY, Text.c_str(), TextColor);

        DrawBorderIfNecessary(painter, x, y, Width, Height);

        painter.PopDrawingBound();
    }

    void Label::InvalidateState()
    {
        Component::InvalidateState();
        rastState = nullptr;
    }

    void Label::SetTextFont(Font* font)
    {
        TextFont = font;
    }

    Font* Label::GetTextFont()
    {
        return TextFont;
    }

    const char* Label::GetText()
    {
        return Text.c_str();
    }

    int32_t Label::GetTextWidth()
    {
        if(!TextFont)
            return 0;

        return TextFont->GetWidth(Text.c_str());
    }

    void Label::PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder)
    {
        Component::PopulateJavaScriptObject(jsObjectBuilder);
        jsObjectBuilder.AddProperty("text", Label::JSGetTextWrapper, Label::JSSetTextWrapper);
        jsObjectBuilder.AddProperty("textColor", Label::JSGetTextColorWrapper, Label::JSSetTextColorWrapper);
        jsObjectBuilder.AddProperty("textWidth", Label::JSGetTextWidthWrapper);
    }

} /* namespace grvl */
