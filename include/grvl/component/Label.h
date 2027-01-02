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

#ifndef GRVL_LABEL_H_
#define GRVL_LABEL_H_

#include <grvl/Alignment.h>
#include <grvl/Font.h>
#include <grvl/Misc.h>
#include <grvl/Painter.h>
#include <grvl/component/Component.h>
#include <grvl/render/RasterizerState.h>

#include <duktape.h>

#include <string_view>
#include <vector>

namespace grvl {
    class Manager;

    /// Widget displaying static text.
    ///
    /// XML parameters:
    /// * id                      - widget identifier
    /// * x                       - widget position on x axis in pixels
    /// * y                       - widget position on y axis in pixels
    /// * width                   - widget width in pixels
    /// * height                  - widget height in pixels
    /// * visible                 - indicates if the widget is visible (default: true)
    ///
    /// * text                    - text to display on the label (default: none)
    /// * font                    - text font (default: normal)
    /// * textColor               - text color (default: black)
    /// * backgroundColor         - widget background color (default: transparent)
    /// * frameColor              - widget frame color (default: transparent)
    /// * alignment               - horizontal alignment of the text (default: center)
    /// * wrapping                - wrap text on whitespace (default: false)
    /// * lineHeight              - distance between the baselines of lines in pixels (default: 0, twice the height
    ///                             of the font)
    ///
    class Label : public Component {
    public:
        static constexpr const char* name = "Label";

    protected:
        std::string Text;
        HorizontalAlignment TextHorizontalAlignment { HorizontalAlignment::Center };
        Font* TextFont { nullptr };
        uint32_t TextColor { COLOR_ARGB8888_BLACK };
        bool Wrapping { false };
        int32_t LineHeight { 0 };

    public:
        Label() = default;

        Label(int32_t x, int32_t y, int32_t width, int32_t height)
            : Component(x, y, width, height)
        {
        }

        Label(int32_t x, int32_t y, int32_t width, int32_t height, const char* text, HorizontalAlignment alignment)
            : Component(x, y, width, height)
            , Text(text)
            , TextHorizontalAlignment(alignment)
        {
        }

        Label(const Label& other) = default;
        Label& operator=(const Label& Obj) = default;

        Component* Clone() const override;

        void SetTextColor(uint32_t color);
        void SetText(const char* text);
        void SetHorizontalAlignment(HorizontalAlignment alignment);
        void SetTextFont(Font* font);
        /// Sets the font by the name that it was added to the Manager with, as the attribute "font".
        void SetTextFontName(const char* name);
        const char* GetTextFontName() const;
        void SetWrapping(bool wrapping);
        /// Distance between the baselines of lines in pixels, or 0 for twice the height of the font
        void SetLineHeight(int32_t lineHeight);

        /// @return Label's text.
        const char* GetText();

        /// @return Width of the label's text in pixels.
        int32_t GetTextWidth();

        uint32_t GetTextColor() const { return TextColor; }
        bool IsWrapping() const { return Wrapping; }
        int32_t GetLineHeight() const { return LineHeight; }

        HorizontalAlignment GetMode();
        Font* GetTextFont();

        static Label* BuildFromXML(XmlElement xml);

        void Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY) override;
        void Redraw(Painter& rasterizer, int32_t x, int32_t y) override;
        void InvalidateState() override;

        void PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder) override;

        GENERATE_DUK_STRING_GETTER(Label, Text, GetText)
        GENERATE_DUK_INT_GETTER(Label, TextWidth, GetTextWidth)
        GENERATE_DUK_STRING_SETTER(Label, Text, SetText)

        GENERATE_DUK_STRING_GETTER(Label, TextFontName, GetTextFontName)
        GENERATE_DUK_STRING_SETTER(Label, TextFontName, SetTextFontName)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Label, TextColor, GetTextColor)
        GENERATE_DUK_COLOR_SETTER(Label, TextColor, SetTextColor)

        GENERATE_DUK_BOOLEAN_GETTER(Label, Wrapping, IsWrapping)
        GENERATE_DUK_BOOLEAN_SETTER(Label, Wrapping, SetWrapping)

        GENERATE_DUK_INT_GETTER(Label, LineHeight, GetLineHeight)
        GENERATE_DUK_INT_SETTER(Label, LineHeight, SetLineHeight)

    private:
        DelOnCopy<RasterizerState> rastState;
        std::vector<std::string> SplitIntoLines(std::string_view text) const;

    protected:
        void CollectColorProperties(std::vector<ColorProperty>& properties) const override;
    };

} /* namespace grvl */

#endif /* GRVL_LABEL_H_ */
