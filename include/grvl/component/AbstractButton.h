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

#ifndef GRVL_ABSTRACTBUTTON_H_
#define GRVL_ABSTRACTBUTTON_H_

#include "duk_config.h"
#include <grvl/Font.h>
#include <grvl/Painter.h>
#include <grvl/component/Component.h>
#include <grvl/component/Image.h>
#include <grvl/grvl.h>

namespace grvl {

    /// Represents base class for all buttons.
    class AbstractButton : public Component {
    public:
        AbstractButton() = default;

        AbstractButton(int32_t x, int32_t y, int32_t width, int32_t height)
            : Component(x, y, width, height)
        {
        }

        AbstractButton(const AbstractButton& Obj);
        AbstractButton& operator=(const AbstractButton& Obj);

        bool IsEmpty() const;

        void SetText(const char* text);
        void SetImage(const Image& image);
        void SetTextFont(Font* font);
        /// Sets the font by the name that it was added to the Manager with, as the attribute "font".
        void SetTextFontName(const char* name);
        const char* GetTextFontName() const;

        void ClearButtonFont();

        const char* GetText();
        Font* GetButtonFont();
        Image* GetImagePointer();

        void InvalidateState() override;

        void PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder) override;

        GENERATE_DUK_STRING_GETTER(AbstractButton, Text, GetText)
        GENERATE_DUK_STRING_SETTER(AbstractButton, Text, SetText)

        GENERATE_DUK_STRING_GETTER(AbstractButton, TextFontName, GetTextFontName)
        GENERATE_DUK_STRING_SETTER(AbstractButton, TextFontName, SetTextFontName)

        static duk_ret_t JSSetImageWrapper(duk_context* ctx);

    protected:
        std::string Text {};
        Image ButtonImage {};
        Font* ButtonFont { nullptr };
        DelOnCopy<RasterizerState> rastState;

        virtual void InitFromXML(XmlElement xml) override;
    };

} /* namespace grvl */

#endif /* GRVL_ABSTRACTBUTTON_H_ */
