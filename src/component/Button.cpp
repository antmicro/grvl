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
#include <grvl/JSEngine.h>
#include <grvl/JSObjectBuilder.h>
#include <grvl/Manager.h>
#include <grvl/component/Button.h>
#include <grvl/component/Component.h>
#include <grvl/grvl.h>
#include <grvl/render/Compositor.h>
#include <grvl/render/RasterizerState.h>

namespace grvl {

    Component* Button::Clone() const
    {
        return new Button(*this);
    }

    void Button::SetIcoFontName(const char* name)
    {
        SetIcoFont(Manager::GetInstance().GetFontPointer(name));
    }

    const char* Button::GetIcoFontName() const
    {
        return Manager::GetInstance().GetFontName(IcoFont);
    }

    void Button::SetIcoFont(Font* font)
    {
        IcoFont = font;
        InvalidateState();
    }

    void Button::ClearIcoFont()
    {
        IcoFont = NULL;
        InvalidateState();
    }

    Font* Button::GetIcoFont()
    {
        return IcoFont;
    }

    HorizontalAlignment Button::GetContentAlignment() const
    {
        return ContentAlignment;
    }

    ButtonContentLayoutMode Button::GetContentLayoutMode() const
    {
        return ContentLayoutMode;
    }

    int32_t Button::GetImageTextGap() const
    {
        return ImageTextGap;
    }

    int32_t Button::GetHorizontalPadding() const
    {
        return HorizontalPadding;
    }

    void Button::SetIcoChar(int32_t textIco)
    {
        IcoChar = textIco;
        InvalidateState();
    }

    void Button::ClearIcoChar()
    {
        IcoChar = -1;
        InvalidateState();
    }

    void Button::InitFromXML(XmlElement xml)
    {
        AbstractButton::InitFromXML(xml);
        Manager* man = &Manager::GetInstance();

        SetIcoChar(xml.Attribute("icoChar").ElseStyle().Parse<uint32_t>().GetOr(0xFFFFFFFF));

        const std::string font = xml.Attribute("icoFont").ElseStyle().GetOr("normal");
        SetIcoFont(man->GetFontPointer(font.c_str()));

        SetTextColor(xml.Attribute("textColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_WHITE));
        SetActiveTextColor(xml.Attribute("activeTextColor").ElseStyle().ParseColor().GetOr(GetTextColor()));
        SetIcoColor(xml.Attribute("icoColor").ElseStyle().ParseColor().GetOr(GetTextColor()));
        SetActiveIcoColor(xml.Attribute("activeIcoColor").ElseStyle().ParseColor().GetOr(GetIcoColor()));
        SetRippleColor(xml.Attribute("rippleColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_TRANSPARENT));
        SetHoverColor(xml.Attribute("hoverColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_TRANSPARENT));

        SetTextTopOffset(xml.AnyAttribute("text_top_offset", "textTopOffset").ElseStyle().Parse<uint32_t>().GetOr(0));

        if(auto image = xml.Attribute("image").ElseStyle()) {
            std::string id = image.Get();

            Image buttonImg {};
            man->BindImageContentToImage(id, &buttonImg);
            SetImage(buttonImg);
            int32_t imgX = xml.AnyAttribute("image_x", "imageX").ElseStyle().Parse<int32_t>().GetOr(-1);
            int32_t imgY = xml.AnyAttribute("image_y", "imageY").ElseStyle().Parse<int32_t>().GetOr(-1);
            if(imgX == -1 || imgY == -1) {
                SetImageCentered(true);
                imgX = GetWidth() / 2 - buttonImg.GetWidth() / 2;
                imgY = GetHeight() / 2 - buttonImg.GetHeight() / 2;
            }
            SetImagePosition(imgX, imgY);
        }

        SetOnLongPressEvent(man->GetOrCreateCallback(xml.Attribute("onLongPress").ParseCallback().GetOr({})));
        SetOnLongPressRepeatEvent(man->GetOrCreateCallback(xml.Attribute("onLongPressRepeat").ParseCallback().GetOr({})));

        SetContentAlignment(xml.Attribute("alignment").ElseStyle().ParseEnum(HORIZONTAL_ALIGNMENT_ENUM).GetOr(HorizontalAlignment::Center));
        SetContentLayoutMode(xml.Attribute("contentLayout").ElseStyle().ParseEnum(BUTTON_CONTENT_LAYOUT_ENUM).GetOr(ButtonContentLayoutMode::Overlay));

        if(ButtonFont) {
            SetImageTextGap(xml.Attribute("imageTextGap").ElseStyle().Parse<int32_t>().GetOr(ButtonFont->GetCharWidth(' ')));
        }

        SetHorizontalPadding(xml.Attribute("padding").ElseStyle().Parse<int32_t>().GetOr(0));
    }

    Button* Button::BuildFromXML(XmlElement xml)
    {
        Button* result = new Button();
        result->InitFromXML(xml);
        return result;
    }

    void Button::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible) {
            return;
        }

        // TODO: there must be a better way to detect layout changes.
        const ButtonContentLayout prevLayout = layout;
        CalculateContentLayout();
        if(rastState == nullptr || prevLayout != layout) {
            rastState = compositor.CreateState(ParentRenderX + X, ParentRenderY + Y, Width, Height, Format::ARGB8888);
            Redraw(rastState->GetRasterizer(), 0, 0);
        }

        rastState->SetPosition(ParentRenderX + X, ParentRenderY + Y);
        compositor.Enqueue(*rastState);
        DrawStateLayer(compositor, ParentRenderX, ParentRenderY);
    }

    void Button::DrawStateLayer(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(stateLayer) {
            const int32_t radius = BorderType == BorderTypeBits::BOX ? BorderArcRadius : 0;
            stateLayer->Draw(compositor, { ParentRenderX + X, ParentRenderY + Y, Width, Height, radius }, RippleColor, HoverColor);
        }
    }

    Touch::TouchResponse Button::ProcessTouch(const Touch& tp, int32_t ParentX, int32_t ParentY, int32_t modificator)
    {
        if(tp.GetState() == Touch::Pressed) {
            pressX = tp.GetStartX() - ParentX - X;
            pressY = tp.GetStartY() - ParentY - Y;
        }
        return AbstractButton::ProcessTouch(tp, ParentX, ParentY, modificator);
    }

    void Button::OnPress()
    {
        AbstractButton::OnPress();
        if(!IsColorTransparent(RippleColor)) {
            if(!stateLayer) {
                stateLayer = std::make_unique<StateLayer>();
            }
            stateLayer->Press(pressX, pressY);
        }
    }

    void Button::OnRelease()
    {
        AbstractButton::OnRelease();
        if(stateLayer) {
            stateLayer->Release();
        }
    }

    void Button::OnHoverChange(bool hovered)
    {
        AbstractButton::OnHoverChange(hovered);
        if(!stateLayer) {
            if(!hovered || IsColorTransparent(HoverColor)) {
                return;
            }
            stateLayer = std::make_unique<StateLayer>();
        }
        stateLayer->SetHovered(hovered);
    }

    void Button::SetRippleColor(uint32_t color)
    {
        RippleColor = color;
        InvalidateState();
    }

    void Button::SetHoverColor(uint32_t color)
    {
        HoverColor = color;
        InvalidateState();
    }

    void Button::Redraw(Painter& rasterizer, int32_t x, int32_t y)
    {
        rasterizer.PushDrawingBound(x, y, x + Width, y + Height);

        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        CalculateContentLayout();

        DrawBackgroundItems(rasterizer, x, y, Width, Height);
        DrawText(rasterizer, x, y, Width, Height);

        rasterizer.PopDrawingBound();
    }

    Button::RenderColors Button::GetRenderColors() const
    {
        if(State == On || State == Pressed || State == OnAndSelected || isFocused) {
            return { ActiveBackgroundColor, ActiveTextColor, ActiveIcoColor };
        }
        if(State == Off || State == Released || State == OffAndSelected) {
            return { BackgroundColor, TextColor, IcoColor };
        }
        return { COLOR_ARGB8888_TRANSPARENT, COLOR_ARGB8888_TRANSPARENT, COLOR_ARGB8888_TRANSPARENT };
    }

    void Button::DrawBackgroundItems(Painter& rasterizer, int32_t RenderX, int32_t RenderY, int32_t RenderWidth, int32_t RenderHeight)
    {
        const auto TempBackgroundColor = GetRenderColors().background;

        if(TempBackgroundColor > 0 && TempBackgroundColor & 0xFF000000) {
            if(BorderArcRadius > 0 && BorderType == BorderTypeBits::BOX) {
                rasterizer.FillRoundRectangle(RenderX, RenderY, RenderWidth, RenderHeight, TempBackgroundColor, BorderArcRadius);
            } else {
                rasterizer.FillRectangle(RenderX, RenderY, RenderWidth, RenderHeight, TempBackgroundColor);
            }
        }

        DrawBorderIfNecessary(rasterizer, RenderX, RenderY, RenderWidth, RenderHeight);

        if(layout.hasImage) {
            const int32_t oldImageX = ButtonImage.GetX();
            const int32_t oldImageY = ButtonImage.GetY();

            if(ContentLayoutMode == ButtonContentLayoutMode::Inline) {
                ButtonImage.SetPosition(layout.imageX, layout.imageY);
            }
            ButtonImage.Redraw(rasterizer, RenderX, RenderY);
            if(ContentLayoutMode == ButtonContentLayoutMode::Inline) {
                ButtonImage.SetPosition(oldImageX, oldImageY);
            }
        }
    }

    void Button::DrawText(Painter& painter, int32_t ParentRenderX, int32_t ParentRenderY, int32_t RenderWidth, int32_t RenderHeight)
    {
        const auto colors = GetRenderColors();

        if(layout.hasText) {
            painter.DisplayBoundedAntialiasedString(ButtonFont, ParentRenderX + layout.textX,
                                                    ParentRenderY + layout.textY,
                                                    ParentRenderX, ParentRenderY,
                                                    Width,
                                                    Height,
                                                    Text.c_str(), colors.text);
        }

        if(layout.hasIco) {
            painter.DisplayAntialiasedCharInBound(IcoFont, ParentRenderX + layout.icoX,
                                                  ParentRenderY + layout.icoY,
                                                  ParentRenderX, ParentRenderY,
                                                  Width,
                                                  Height,
                                                  IcoChar, colors.ico);
        }
    }

    void Button::SetTextColor(uint32_t color)
    {
        TextColor = color;
        InvalidateState();
    }

    void Button::SetActiveTextColor(uint32_t color)
    {
        ActiveTextColor = color;
        InvalidateState();
    }

    void Button::SetImagePosition(int32_t x, int32_t y)
    {
        ButtonImage.SetPosition(x, y);
        InvalidateState();
    }

    void Button::SetTextTopOffset(int32_t value)
    {
        TextTopOffset = value;
        InvalidateState();
    }

    uint32_t Button::GetTextColor()
    {
        return TextColor;
    }

    uint32_t Button::GetActiveTextColor()
    {
        return ActiveTextColor;
    }

    int32_t Button::GetTextTopOffset() const
    {
        return TextTopOffset;
    }

    void Button::SetIcoColor(uint32_t color)
    {
        IcoColor = color;
        InvalidateState();
    }

    void Button::SetActiveIcoColor(uint32_t color)
    {
        ActiveIcoColor = color;
        InvalidateState();
    }

    uint32_t Button::GetIcoColor() const
    {
        return IcoColor;
    }

    uint32_t Button::GetActiveIcoColor() const
    {
        return ActiveIcoColor;
    }

    void Button::SetImageCentered(bool isCentered)
    {
        imageCentered = isCentered;
        InvalidateState();
    }

    void Button::SetSize(int32_t width, int32_t height)
    {
        if(Width != width || Height != height) {
            Width = width;
            Height = height;
            InvalidateState();
        }
    }

    void Button::SetContentAlignment(HorizontalAlignment alignment)
    {
        ContentAlignment = alignment;
        InvalidateState();
    }

    void Button::SetContentLayoutMode(ButtonContentLayoutMode mode)
    {
        ContentLayoutMode = mode;
        InvalidateState();
    }

    void Button::SetImageTextGap(int32_t gap)
    {
        ImageTextGap = gap;
        InvalidateState();
    }

    void Button::SetHorizontalPadding(int32_t padding)
    {
        HorizontalPadding = padding;
        InvalidateState();
    }

    void Button::PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder)
    {
        AbstractButton::PopulateJavaScriptObject(jsObjectBuilder);
        jsObjectBuilder.AddProperty("rippleColor", Button::JSGetRippleColorWrapper, Button::JSSetRippleColorWrapper);
        jsObjectBuilder.AddProperty("hoverColor", Button::JSGetHoverColorWrapper, Button::JSSetHoverColorWrapper);
        jsObjectBuilder.AddProperty("icoFont", Button::JSGetIcoFontNameWrapper, Button::JSSetIcoFontNameWrapper);
        jsObjectBuilder.AddProperty("icoColor", Button::JSGetIcoColorWrapper, Button::JSSetIcoColorWrapper);
        jsObjectBuilder.AddProperty("activeIcoColor", Button::JSGetActiveIcoColorWrapper, Button::JSSetActiveIcoColorWrapper);
        jsObjectBuilder.AddProperty("textColor", Button::JSGetTextColorWrapper, Button::JSSetTextColorWrapper);
        jsObjectBuilder.AddProperty("activeTextColor", Button::JSGetActiveTextColorWrapper, Button::JSSetActiveTextColorWrapper);
    }

    void Button::CalculateContentLayout()
    {
        layout.hasImage = !ButtonImage.IsEmpty();
        layout.hasText = ButtonFont != nullptr && !Text.empty();
        layout.hasIco = (IcoChar != -1) && (IcoFont != nullptr);

        const ImageContent* imageContent = layout.hasImage ? ButtonImage.GetContent() : nullptr;
        const int32_t imageWidth = imageContent ? imageContent->GetWidth() : 0;
        const int32_t imageHeight = (imageContent ? imageContent->GetHeight() : 0) + TextTopOffset;
        const int32_t textWidth = layout.hasText ? ButtonFont->GetWidth(Text.c_str()) : 0;
        const int32_t textHeight = (layout.hasText ? ButtonFont->GetFontHeight() : 0) + TextTopOffset;
        const int32_t icoWidth = layout.hasIco ? IcoFont->GetCharWidth((uint32_t)IcoChar) : 0;

        const auto alignedX = [this](int32_t contentWidth) {
            switch(ContentAlignment) {
                case HorizontalAlignment::Left:
                    return HorizontalPadding;
                case HorizontalAlignment::Right:
                    return Width - contentWidth - HorizontalPadding;
                case HorizontalAlignment::Center:
                default:
                    return (Width - contentWidth) / 2;
            }
        };

        if(layout.hasImage && layout.hasText && ContentLayoutMode == ButtonContentLayoutMode::Inline) {
            const int32_t contentWidth = imageWidth + ImageTextGap + textWidth;
            const int32_t contentX = alignedX(contentWidth);

            layout.imageX = contentX;
            layout.textX = contentX + imageWidth + ImageTextGap;
        } else {
            layout.imageX = alignedX(imageWidth);
            layout.textX = alignedX(textWidth);
        }

        if(layout.hasImage) {
            layout.imageY = (Height - imageHeight) / 2;
        }
        if(layout.hasText) {
            layout.textY = (Height + textHeight) / 2;
        }
        if(layout.hasIco) {
            const int32_t icoYOffset = Height / 3;
            layout.imageY += icoYOffset;
            layout.textY += icoYOffset;

            layout.icoX = alignedX(icoWidth);
            layout.icoY = (Height + IcoFont->GetFontHeight()) / 2;
            if(layout.hasText || (layout.hasImage && ContentLayoutMode == ButtonContentLayoutMode::Inline)) {
                static constexpr auto charPositionOffsetScale = 5;
                layout.icoY -= Height / charPositionOffsetScale;
            }
        }

        if(imageCentered) {
            ButtonImage.SetPosition(Width / 2 - imageWidth / 2, Height / 2 - imageHeight / 2);
        }
    }

    bool Button::ShouldCancelTouchOnMove(int32_t StartX, int32_t StartY, int32_t DeltaX, int32_t DeltaY) const
    {
        const int32_t currentX = StartX + DeltaX;
        const int32_t currentY = StartY + DeltaY;
        const int32_t deadband = 2;
        return currentX <= -deadband || currentX >= Width + deadband || currentY <= -deadband || currentY >= Height + deadband;
    }

    void Button::CollectColorProperties(std::vector<ColorProperty>& properties) const
    {
        AbstractButton::CollectColorProperties(properties);
        properties.insert(properties.end(),
                          {
                              { "textColor", nullptr, CallSetter<Button, &Button::SetTextColor> },
                              { "activeTextColor", "textColor", CallSetter<Button, &Button::SetActiveTextColor> },
                              { "icoColor", "textColor", CallSetter<Button, &Button::SetIcoColor> },
                              { "activeIcoColor", "icoColor", CallSetter<Button, &Button::SetActiveIcoColor> },
                              { "rippleColor", nullptr, CallSetter<Button, &Button::SetRippleColor> },
                              { "hoverColor", nullptr, CallSetter<Button, &Button::SetHoverColor> },
                          });
    }

} /* namespace grvl */
