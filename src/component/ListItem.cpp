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

#include <grvl/Manager.h>
#include <grvl/component/ListItem.h>
#include <grvl/render/Compositor.h>

namespace grvl {

    static constexpr auto listItemBeginOffset = 20;
    static constexpr auto listItemBeginOffsetSmall = 10;
    static constexpr auto listItemBeginOffsetBig = 40;
    static constexpr auto listItemWidthOffset = 30;

    void ListItem::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        if(rastState == nullptr) {
            rastState = compositor.CreateState(
                ParentRenderX + X, ParentRenderY + Y, Width, Height, Format::ARGB8888);

            Redraw(rastState->GetRasterizer(), 0, 0);
        }

        rastState->SetPosition(ParentRenderX + X, ParentRenderY + Y);
        compositor.Enqueue(*rastState);
    }

    void ListItem::Redraw(Painter& rasterizer, int32_t x, int32_t y)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        int32_t TextWidth;
        int32_t BeginX;
        int32_t BeginY;

        BeginX = X;
        BeginY = Y;

        uint32_t BackColor = 0;
        uint32_t ForeColor = 0;
        uint32_t DescColor = 0;

        if(State == Off) {
            BackColor = BackgroundColor;
            ForeColor = ForegroundColor;
            DescColor = DescriptionColor;
        } else if(State == On) {
            BackColor = ActiveBackgroundColor;
            ForeColor = ActiveForegroundColor;
            DescColor = ActiveDescriptionColor;
        }

        // Fixme This might be moved to the Label or/and Button class.
        if(!roundingImage.IsEmpty()) {

            roundingImage.SetActiveFrame(State == Off ? 0 : 1);

            roundingImage.SetPosition(0, 0);
            roundingImage.Redraw(rasterizer, x, y);

            roundingImage.SetPosition(Width - roundingImage.GetWidth(), 0);
            roundingImage.Redraw(rasterizer, x, y);

            roundingImage.SetPosition(0, Height - roundingImage.GetHeight());
            roundingImage.Redraw(rasterizer, x, y);

            roundingImage.SetPosition(Width - roundingImage.GetWidth(), Height - roundingImage.GetHeight());
            roundingImage.Redraw(rasterizer, x, y);

            rasterizer.FillRectangle(x, y, Width, Height, BackColor);
        } else {
            rasterizer.FillRectangle(x, y, Width, Height, BackColor);
        }

        if(ButtonFont == NULL) {
            return; // font not available
        }

        TextWidth = ButtonFont->GetWidth(Text.c_str());
        if(Text.empty() && ButtonImage.IsEmpty()) {
            return;
        }

        if(!ButtonImage.IsEmpty()) {
            static constexpr auto listButtonPosX = 10;
            ButtonImage.SetPosition(listButtonPosX, Height / 2 - ButtonImage.GetHeight() / 2); // TODO: move to "add image"
            ButtonImage.Redraw(rasterizer, x, y);
            BeginX += ButtonImage.GetWidth() + listItemBeginOffset;
        }

        if(!AdditionalImge.IsEmpty()) {
            static constexpr auto additionalImageOffset = 22;
            AdditionalImge.SetPosition(Width - AdditionalImge.GetWidth() - additionalImageOffset, Height / 2 - AdditionalImge.GetHeight() / 2);
            AdditionalImge.Redraw(rasterizer, x, y);
        }

        if(Description.empty()) {
            if(Type == AlarmField) {
                BeginX = BeginX + listItemBeginOffset;
            } else {
                // TODO: BeginX is initialized with "X" (without ParentRenderX), a component should
                // not care about parent's position or its own local position separately, only about
                // its absolute position. That's why I will subtract X from BeginX before actually
                // using it. This is relevant for BeginY too.
                BeginX = (BeginX / 2) + (Width / 2) - (TextWidth / 2);
            }
            BeginY = BeginY + (Height / 2) + ButtonFont->GetFontHeight() / 2;
            rasterizer.DisplayBoundedAntialiasedString(
                ButtonFont, x + BeginX - X, y + BeginY - Y, x, y, Width, Height,
                Text.c_str(), ForeColor);
        } else {
            int YOffset = (Type == DoubleImageField) ? ButtonFont->GetFontHeight() / 2 : 0;

            if(Type == AlarmField) {
                BeginX = BeginX + listItemBeginOffsetBig;
                BeginY = BeginY + (Height / 2) + ButtonFont->GetFontHeight() / 2;
                rasterizer.DisplayBoundedAntialiasedString(
                    ButtonFont, x + BeginX - X, y + BeginY - Y, x, y, Width, Height,
                    Text.c_str(), ForeColor);
                rasterizer.DisplayBoundedAntialiasedString(
                    DescriptionFont, x + BeginX - X + ButtonFont->GetWidth(Text.c_str()) + listItemBeginOffset,
                    y + BeginY - Y - (ButtonFont->GetFontHeight() - DescriptionFont->GetFontHeight()), x, y,
                    Width, Height, Description.c_str(), DescColor);
            } else if(ButtonFont && DescriptionFont) {
                BeginX = BeginX + listItemBeginOffsetSmall;
                BeginY = BeginY + Height / 2 + (ButtonFont->GetFontHeight() + DescriptionFont->GetFontHeight() / 2) - YOffset;
                rasterizer.DisplayBoundedAntialiasedString(
                    ButtonFont, x + BeginX - X, y + BeginY - Y, x, y, Width, Height,
                    Text.c_str(), ForeColor);
                rasterizer.DisplayBoundedAntialiasedString(
                    DescriptionFont, x + BeginX - X, y + BeginY - Y - ButtonFont->GetFontHeight(), x, y,
                    Width, Height, Description.c_str(), DescColor);
            }
        }

        // TODO: All mentions of "X" and "Y" must be removed from here, the component should not
        // care about its local position.
        if(Type == LeftArrowField) {
            rasterizer.DisplayBoundedAntialiasedString(
                ButtonFont, x - X + listItemBeginOffset, y + BeginY - Y, x, y, Width, Height, "<",
                ForeColor);
        } else if(Type == RightArrowField) {
            rasterizer.DisplayBoundedAntialiasedString(
                ButtonFont, x - X + Width - listItemWidthOffset, y + BeginY - Y, x, y, Width, Height,
                ">", ForeColor);
        } else if(Type == Dots) {
            rasterizer.DisplayBoundedAntialiasedString(
                ButtonFont, x - X + Width + ButtonFont->GetFontHeight(), y + BeginY - Y, x, y,
                Width, Height, "...", ForeColor);
        }
    }

    void ListItem::PrepareContent(ContentManager* contentManager)
    {
        // We can re-load the ButtonImage here
    }

    void ListItem::CancelPreparingContent(ContentManager* contentManager)
    {
        // We can un-load the ButtonImage here
    }

    void ListItem::SetDescription(const char* desc)
    {
        if(!desc) {
            return;
        }
        Description = std::string(desc);
        InvalidateState();
    }

    void ListItem::SetDescriptionFont(Font* font)
    {
        if(!font) {
            return;
        }
        DescriptionFont = font;
        InvalidateState();
    }

    void ListItem::SetType(ItemType type)
    {
        Type = type;
        InvalidateState();
    }

    void ListItem::SetDescriptionColor(uint32_t color)
    {
        DescriptionColor = color;
        InvalidateState();
    }

    void ListItem::SetActiveDescriptionColor(uint32_t color)
    {
        ActiveDescriptionColor = color;
        InvalidateState();
    }

    uint32_t ListItem::GetDescriptionColor() const
    {
        return DescriptionColor;
    }

    uint32_t ListItem::GetActiveDescriptionColor() const
    {
        return ActiveDescriptionColor;
    }

    ListItem* ListItem::BuildFromXML(XmlElement xml)
    {
        Manager& man = Manager::GetInstance();

        const ListItem::ItemType type = xml.Attribute("type").ElseStyle().ParseEnum(ITEM_TYPE_ENUM).GetOr(ListItem::StdListField);
        ListItem* result = new ListItem(0, 0, 0, 0, type);

        result->InitFromXML(xml);

        const std::string description = xml.Attribute("description").ElseStyle().GetOr("");
        result->SetDescription(description.c_str());

        if(auto font = xml.Attribute("descriptionFont").ElseStyle()) {
            result->SetDescriptionFont(man.GetFontPointer(font.Get()));
        }

        result->SetForegroundColor(xml.Attribute("textColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_WHITE));
        result->SetActiveForegroundColor(xml.Attribute("activeTextColor").ElseStyle().ParseColor().GetOr(result->GetForegroundColor()));
        result->SetDescriptionColor(xml.Attribute("descriptionColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_WHITE));
        result->SetActiveDescriptionColor(xml.Attribute("activeDescriptionColor").ElseStyle().ParseColor().GetOr(result->GetDescriptionColor()));

        if(auto image = xml.Attribute("image").ElseStyle()) {
            man.BindImageContentToImage(image.Get(), result->GetImagePointer());
        }

        if(auto image = xml.Attribute("additionalImage").ElseStyle()) {
            man.BindImageContentToImage(image.Get(), result->GetAdditionalImagePointer());
        }

        if(auto image = xml.Attribute("roundingImage").ElseStyle()) {
            man.BindImageContentToImage(image.Get(), result->GetRoundingImagePointer());
        }

        result->SetOnLongPressEvent(man.GetOrCreateCallback(xml.Attribute("onLongPress").ParseCallback().GetOr({})));
        result->SetOnLongPressRepeatEvent(man.GetOrCreateCallback(xml.Attribute("onLongPressRepeat").ParseCallback().GetOr({})));

        return result;
    }

    void ListItem::SetAdditionalImage(const Image& image)
    {
        AdditionalImge = image;
        InvalidateState();
    }

    Image* ListItem::GetAdditionalImagePointer()
    {
        return &AdditionalImge;
    }

    void ListItem::SetParent(Component* NewParent)
    {
        if(NewParent) {
            Parent = NewParent;
        }
    }

    Component* ListItem::GetParent()
    {
        return Parent;
    }

    void ListItem::SetVisible(bool state)
    {
        ListView* parent;

        Visible = state;
        parent = (ListView*)this->GetParent();
        if(parent) {
            parent->Refresh();
        }
    }

    void ListItem::Hide()
    {
        this->SetVisible(false);
    }

    void ListItem::Show()
    {
        this->SetVisible(true);
    }

    void ListItem::SetRoundingImage(const Image& image)
    {
        roundingImage = image;
        InvalidateState();
    }

    Image* ListItem::GetRoundingImagePointer()
    {
        return &roundingImage;
    }

    void ListItem::CollectColorProperties(std::vector<ColorProperty>& properties) const
    {
        Component::CollectColorProperties(properties);
        properties.insert(properties.end(),
                          {
                              { "textColor", nullptr, CallSetter<Component, &Component::SetForegroundColor> },
                              { "activeTextColor", "textColor", CallSetter<Component, &Component::SetActiveForegroundColor> },
                              { "descriptionColor", nullptr, CallSetter<ListItem, &ListItem::SetDescriptionColor> },
                              { "activeDescriptionColor", "descriptionColor", CallSetter<ListItem, &ListItem::SetActiveDescriptionColor> },
                          });
    }

} /* namespace grvl */
