// Copyright 2014-2025 Antmicro <antmicro.com>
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

#ifndef GRVL_KEYBOARD_KEY_H_
#define GRVL_KEYBOARD_KEY_H_

#include <grvl/Event.h>
#include <grvl/JSObjectBuilder.h>
#include <grvl/Painter.h>
#include <grvl/component/Button.h>

namespace grvl {

    class Keyboard;

    class KeyboardKey : public Button {
    public:
        static constexpr const char* name = "KeyboardKey";
        KeyboardKey()
            : Button {}
        {
        }

        KeyboardKey(int32_t x, int32_t y, int32_t width, int32_t height)
            : Button { x, y, width, height }
        {
        }

        void SetParentKeyboard(Keyboard* keyboard);
        Keyboard* GetParentKeyboard() const { return parentKeyboard; }

        void SetSecondaryText(const char* text);
        void SetSecondaryTextFont(Font* font);
        void SetSecondaryTextColor(uint32_t color);
        void SetActiveSecondaryTextColor(uint32_t color);

        const char* GetSecondaryText();
        const char* GetCurrentValue() const { return currentTextValueIndex == 0 ? Text.c_str() : secondaryText.c_str(); }
        inline uint32_t GetSecondaryTextColor() const
        {
            return secondaryTextColor;
        }
        inline uint32_t GetActiveSecondaryTextColor() const
        {
            return activeSecondaryTextColor;
        }

        void SwitchKeyValue();

        Component* Clone() const override;

        static KeyboardKey* BuildFromXML(XmlElement xml);

    protected:
        Keyboard* parentKeyboard { nullptr };
        std::string secondaryText {};
        Font* secondaryTextFont { nullptr };
        uint32_t secondaryTextColor { COLOR_ARGB8888_BLACK };
        uint32_t activeSecondaryTextColor { COLOR_ARGB8888_BLACK };

        unsigned int currentTextValueIndex { 0 };

        void DrawText(Painter& painter, int32_t RenderX, int32_t RenderY, int32_t RenderWidth, int32_t RenderHeight) override;

        void CollectColorProperties(std::vector<ColorProperty>& properties) const override;
    };

} /* namespace grvl */

#endif /* GRVL_SWITCHBUTTON_H_ */
