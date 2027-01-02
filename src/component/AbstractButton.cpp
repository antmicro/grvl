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

#include "duk_config.h"
#include "grvl/JSEngine.h"
#include <grvl/Manager.h>
#include <grvl/component/AbstractButton.h>

namespace grvl {

    AbstractButton::AbstractButton(const AbstractButton& other)
        : Component { other }
        , Text { other.Text }
        , ButtonImage { other.ButtonImage }
        , ButtonFont { other.ButtonFont }
    {
    }

    AbstractButton& AbstractButton::operator=(const AbstractButton& other)
    {
        if(this == &other) {
            return *this;
        }

        Component::operator=(other);

        Text = other.Text;
        ButtonImage = other.ButtonImage;
        ButtonFont = other.ButtonFont;

        return *this;
    }

    void AbstractButton::SetText(const char* text)
    {
        Text = std::string(text);
        InvalidateState();
    }

    void AbstractButton::SetImage(const Image& image)
    {
        ButtonImage = image;
        InvalidateState();
    }

    Font* AbstractButton::GetButtonFont()
    {
        return ButtonFont;
    }

    void AbstractButton::SetTextFontName(const char* name)
    {
        SetTextFont(Manager::GetInstance().GetFontPointer(name));
    }

    const char* AbstractButton::GetTextFontName() const
    {
        return Manager::GetInstance().GetFontName(ButtonFont);
    }

    void AbstractButton::SetTextFont(Font* font)
    {
        ButtonFont = font;
        InvalidateState();
    }

    void AbstractButton::ClearButtonFont()
    {
        ButtonFont = 0;
    }

    bool AbstractButton::IsEmpty() const
    {
        return Text.empty() && ButtonImage.IsEmpty();
    }

    const char* AbstractButton::GetText()
    {
        return Text.c_str();
    }

    Image* AbstractButton::GetImagePointer()
    {
        return &ButtonImage;
    }

    void AbstractButton::InitFromXML(XmlElement xml)
    {
        Manager* man = &Manager::GetInstance();
        Component::InitFromXML(xml);

        const std::string text = xml.Attribute("text").ElseStyle().GetOr("");
        this->SetText(text.c_str());

        const std::string font = xml.Attribute("font").ElseStyle().GetOr("normal");
        this->SetTextFont(man->GetFontPointer(font.c_str()));
    }

    void AbstractButton::InvalidateState()
    {
        Component::InvalidateState();
        rastState = nullptr;
    }

    void AbstractButton::PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder)
    {
        Component::PopulateJavaScriptObject(jsObjectBuilder);
        jsObjectBuilder.AddProperty("text", AbstractButton::JSGetTextWrapper, AbstractButton::JSSetTextWrapper);
        jsObjectBuilder.AddProperty("font", AbstractButton::JSGetTextFontNameWrapper, AbstractButton::JSSetTextFontNameWrapper);
        jsObjectBuilder.AttachMemberFunction("SetImage", AbstractButton::JSSetImageWrapper, 1);
    }

    duk_ret_t AbstractButton::JSSetImageWrapper(duk_context* ctx)
    {
        const char* contentId = duk_require_string(ctx, 0);

        duk_push_this(ctx);
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);

        auto* button = static_cast<AbstractButton*>(duk_to_pointer(ctx, -1));

        if(button) {
            Image image {};

            if(contentId[0] != '\0') {
                Manager::GetInstance().BindImageContentToImage(contentId, &image);
            }

            button->SetImage(image);
        }

        return JSEngine::NO_RETURN_VALUE;
    }
} /* namespace grvl */
