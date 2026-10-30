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

#include <duktape.h>

namespace grvl {
    class Manager;
    class RasterizerState;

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
    ///
    class Label : public Component {
    public:
        static constexpr const char* name = "Label";

    protected:
        std::string Text;
        HorizontalAlignment TextHorizontalAlignment { HorizontalAlignment::Center };
        Font* TextFont { nullptr };
        uint32_t TextColor { 0 };

    public:
        Label();
        Label(int32_t x, int32_t y, int32_t width, int32_t height);
        Label(int32_t x, int32_t y, int32_t width, int32_t height, const char* text, HorizontalAlignment alignment);

        Label(const Label& other);
        Label& operator=(const Label& Obj);
        ~Label();

        Component* Clone() const override;

        void SetTextColor(uint32_t color);
        void SetText(const char* text);
        void SetHorizontalAlignment(HorizontalAlignment alignment);
        void SetTextFont(Font* font);

        /// @return Label's text.
        const char* GetText();

        /// @return Width of the label's text in pixels.
        int32_t GetTextWidth();

        uint32_t GetTextColor() const { return TextColor; }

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

        GENERATE_DUK_UNSIGNED_INT_GETTER(Label, TextColor, GetTextColor)
        GENERATE_DUK_UNSIGNED_INT_SETTER(Label, TextColor, SetTextColor)

    private:
        DelOnCopy<RasterizerState> rastState;
    };

} /* namespace grvl */

#endif /* GRVL_LABEL_H_ */
