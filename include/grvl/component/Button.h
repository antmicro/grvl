// Copyright 2014-2024 Antmicro <antmicro.com>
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

#ifndef GRVL_BUTTON_H_
#define GRVL_BUTTON_H_

#include <grvl/Alignment.h>
#include <grvl/Font.h>
#include <grvl/Painter.h>
#include <grvl/component/AbstractButton.h>
#include <grvl/impl/StateLayer.h>
#include <grvl/render/RasterizerState.h>

namespace grvl {
    class Manager;

    enum class ButtonContentLayoutMode {
        Overlay,
        Inline,
    };

    static inline std::unordered_map<std::string_view, ButtonContentLayoutMode> BUTTON_CONTENT_LAYOUT_ENUM = {
        { "Overlay", ButtonContentLayoutMode::Overlay },
        { "Inline", ButtonContentLayoutMode::Inline }
    };

    struct ButtonContentLayout {
        int32_t imageX { 0 };
        int32_t imageY { 0 };
        bool hasImage { false };
        int32_t textX { 0 };
        int32_t textY { 0 };
        bool hasText { 0 };
        int32_t icoX { 0 };
        int32_t icoY { 0 };
        bool hasIco { false };

        bool operator==(const ButtonContentLayout& other) const
        {
            return imageX == other.imageX
                && imageY == other.imageY
                && hasImage == other.hasImage
                && textX == other.textX
                && textY == other.textY
                && hasText == other.hasText
                && icoX == other.icoX
                && icoY == other.icoY
                && hasIco == other.hasIco;
        }

        bool operator!=(const ButtonContentLayout& other) const
        {
            return !(*this == other);
        }
    };

    /// Represents rectangle button.
    ///
    /// XML parameters:
    /// * id                      - widget identifier
    /// * x                       - widget position on x axis in pixels
    /// * y                       - widget position on y axis in pixels
    /// * width                   - widget width in pixels
    /// * height                  - widget height in pixels
    /// * visible                 - indicates if the widget is visible
    ///
    /// * text                    - caption text to display on the widget (default: "")
    /// * font                    - caption text font (default: "normal")
    /// * textColor               - caption text color (default: black)
    /// * activeTextColor         - caption text color while pressed (default: textColor)
    ///
    /// * icoChar                 - single-character icon for the button (default: none)
    /// * icoFont                 - single-character icon font (default: "normal")
    /// * icoColor                - single-character icon color (default: textColor)
    /// * activeIcoColor          - single-character icon color while pressed (default: textColor)
    ///
    /// * backgroundColor         - button background color (default: transparent)
    /// * activeBackgroundColor   - button background color while pressed (default: backgroundColor)
    ///
    /// * rippleColor             - color of a ripple that grows from the pressed point (default: transparent, for none)
    /// * hoverColor              - tint while the pointer is over the button (default: transparent). Both are drawn
    ///                             over the content, so they should be translucent. A SwitchButton with an
    ///                             indicator has none
    ///
    /// * frameColor              - button frame color (default: transparent)
    /// * text_top_offset         - caption text top position offset
    ///
    /// * image                   - identifier of image content to display
    /// * image_x                 - image position on x axis in pixels (setting to -1 will center the image)
    /// * image_y                 - image position on y axis in pixels (setting to -1 will center the image)
    ///
    /// XML events:
    /// * onClick                 - event invoked when touch is released, but only when it has not left widget boundaries
    ///                             since pressing and long press was not reported
    /// * onPress                 - event invoked when touch is detected within widget boundaries
    /// * onRelease               - event invoked when touch is released within widget boundaries
    ///                             or when it leaves the boundaries
    /// * onLongPress             - event invoked when the widget is pressed for longer than a second
    /// * onLongPressRepeat       - event invoked periodically (every half a second) while the widget is being pressed
    ///
    class Button : public AbstractButton {
    public:
        static constexpr const char* name = "Button";
        Button()
            : AbstractButton()
            , IcoColor(COLOR_ARGB8888_BLACK)
            , ActiveIcoColor(COLOR_ARGB8888_BLACK)
            , TextTopOffset(0)
            , IcoChar(-1)
            , IcoFont(nullptr)
            , imageCentered(false)
        {
            BackgroundColor = COLOR_ARGB8888_LIGHTGRAY;
        }

        Button(int32_t x, int32_t y, int32_t width, int32_t height)
            : AbstractButton(x, y, width, height)
            , IcoColor(COLOR_ARGB8888_BLACK)
            , ActiveIcoColor(COLOR_ARGB8888_BLACK)
            , TextTopOffset(0)
            , IcoChar(-1)
            , IcoFont(nullptr)
            , imageCentered(false)
        {
            BackgroundColor = COLOR_ARGB8888_LIGHTGRAY;
        }

        Button(const Button& other) = default;
        Button& operator=(const Button& other) = default;

        Component* Clone() const override;

        void SetTextColor(uint32_t color);
        void SetActiveTextColor(uint32_t color);
        void SetIcoColor(uint32_t color);
        void SetActiveIcoColor(uint32_t color);
        void SetRippleColor(uint32_t color);
        void SetHoverColor(uint32_t color);
        void SetIcoFont(Font* font);
        /// Sets the font of the icon by the name that it was added to the Manager with, as the attribute "icoFont".
        void SetIcoFontName(const char* name);
        const char* GetIcoFontName() const;
        void SetIcoChar(int32_t textIco);
        void SetImagePosition(int32_t x, int32_t y);
        void SetTextTopOffset(int32_t value);
        void SetImageCentered(bool isCentered);
        virtual void SetSize(int32_t width, int32_t height);
        void SetContentAlignment(HorizontalAlignment alignment);
        void SetContentLayoutMode(ButtonContentLayoutMode mode);
        void SetImageTextGap(int32_t gap);
        void SetHorizontalPadding(int32_t padding);

        void ClearIcoFont();
        void ClearIcoChar();

        uint32_t GetTextColor();
        int32_t GetTextTopOffset() const;
        uint32_t GetIcoColor() const;
        uint32_t GetActiveTextColor();
        uint32_t GetActiveIcoColor() const;
        uint32_t GetRippleColor() const { return RippleColor; }
        uint32_t GetHoverColor() const { return HoverColor; }
        Font* GetIcoFont();
        HorizontalAlignment GetContentAlignment() const;
        ButtonContentLayoutMode GetContentLayoutMode() const;
        int32_t GetImageTextGap() const;
        int32_t GetHorizontalPadding() const;

        virtual void InitFromXML(XmlElement xml) override;
        static Button* BuildFromXML(XmlElement xml);

        void Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY) override;
        void Redraw(Painter& rasterizer, int32_t x, int32_t y) override;

        Touch::TouchResponse ProcessTouch(const Touch& tp, int32_t ParentX, int32_t ParentY, int32_t modificator = 0) override;
        void OnPress() override;
        void OnRelease() override;
        void OnHoverChange(bool hovered) override;

        void PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder) override;

        GENERATE_DUK_STRING_GETTER(Button, IcoFontName, GetIcoFontName)
        GENERATE_DUK_STRING_SETTER(Button, IcoFontName, SetIcoFontName)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Button, IcoColor, GetIcoColor)
        GENERATE_DUK_COLOR_SETTER(Button, IcoColor, SetIcoColor)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Button, ActiveIcoColor, GetActiveIcoColor)
        GENERATE_DUK_COLOR_SETTER(Button, ActiveIcoColor, SetActiveIcoColor)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Button, TextColor, GetTextColor)
        GENERATE_DUK_COLOR_SETTER(Button, TextColor, SetTextColor)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Button, ActiveTextColor, GetActiveTextColor)
        GENERATE_DUK_COLOR_SETTER(Button, ActiveTextColor, SetActiveTextColor)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Button, RippleColor, GetRippleColor)
        GENERATE_DUK_COLOR_SETTER(Button, RippleColor, SetRippleColor)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Button, HoverColor, GetHoverColor)
        GENERATE_DUK_COLOR_SETTER(Button, HoverColor, SetHoverColor)

    protected:
        uint32_t TextColor { COLOR_ARGB8888_BLACK };
        uint32_t ActiveTextColor { COLOR_ARGB8888_BLACK };
        uint32_t IcoColor { COLOR_ARGB8888_BLACK };
        uint32_t ActiveIcoColor { COLOR_ARGB8888_BLACK };
        uint32_t RippleColor { COLOR_ARGB8888_TRANSPARENT };
        uint32_t HoverColor { COLOR_ARGB8888_TRANSPARENT };
        int32_t TextTopOffset { 0 };
        int32_t IcoChar;
        Font* IcoFont;
        bool imageCentered;
        HorizontalAlignment ContentAlignment { HorizontalAlignment::Center };
        ButtonContentLayoutMode ContentLayoutMode { ButtonContentLayoutMode::Overlay };
        int32_t ImageTextGap { 0 };
        int32_t HorizontalPadding { 0 };
        ButtonContentLayout layout;

        virtual void DrawBackgroundItems(Painter& painter, int32_t RenderX, int32_t RenderY, int32_t RenderWidth, int32_t RenderHeight);
        virtual void DrawText(Painter& painter, int32_t RenderX, int32_t RenderY, int32_t RenderWidth, int32_t RenderHeight);

        struct RenderColors {
            uint32_t background;
            uint32_t text;
            uint32_t ico;
        };

        virtual RenderColors GetRenderColors() const;

        void CalculateContentLayout();

        bool ShouldCancelTouchOnMove(int32_t StartX, int32_t StartY, int32_t DeltaX, int32_t DeltaY) const override;

        void CollectColorProperties(std::vector<ColorProperty>& properties) const override;

    private:
        /// Draws the ripple and the hover tint.
        void DrawStateLayer(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY);

        // only for a button that has one of its colors
        DelOnCopy<StateLayer> stateLayer;
        int32_t pressX { 0 };
        int32_t pressY { 0 };
    };

} /* namespace grvl */

#endif /* GRVL_BUTTON_H_ */
