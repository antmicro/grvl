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

#ifndef GRVL_SWITCHBUTTON_H_
#define GRVL_SWITCHBUTTON_H_

#include <grvl/Event.h>
#include <grvl/JSObjectBuilder.h>
#include <grvl/Misc.h>
#include <grvl/Painter.h>
#include <grvl/Transition.h>
#include <grvl/component/AbstractButton.h>
#include <grvl/component/Button.h>
#include <grvl/render/RasterizerState.h>
#include <optional>

namespace grvl {
    class Manager;

    /// Represents switch (flip-flop) button.
    ///
    /// XML parameters:
    /// * id                      - widget identifier
    /// * x                       - widget position on x axis in pixels
    /// * y                       - widget position on y axis in pixels
    /// * width                   - widget width in pixels
    /// * height                  - widget height in pixels
    /// * visible                 - indicates if the widget is visible
    /// * state                   - initial switch state, OFF by default
    /// * showStateIndicator      - true (default): a slide switch with a state indicator;
    ///                             false: a toggle button, laid out and drawn like a Button
    /// * switchOnBackgroundColor - toggle button background while ON, activeBackgroundColor by default
    /// * switchOnTextColor       - toggle button text color while ON, activeTextColor by default
    /// * switchOnIcoColor        - toggle button icon color while ON, activeIcoColor by default
    ///
    /// A toggle button shows its focus with activeBorderColor.
    ///
    /// XML events:
    /// * onClick                 - event invoked when touch is released, but only when it has not left the boundaries
    ///                             of widget since pressing and long press was not reported
    /// * onPress                 - event invoked when touch is detected in the boundaries of the widget
    /// * onRelease               - event invoked when touch is released in the boundaries of the widget
    /// * onLongPress             - event invoked when the widget is pressed for longer than a second
    /// * onLongPressRepeat       - event invoked periodically (every half a second) while the widget is being pressed
    /// * onSwitchON              - event invoked when switch button is switched to ON mode
    /// * onSwitchOFF             - event invoked when switch button is switched to OFF mode
    ///
    class SwitchButton : public Button {
    public:
        static constexpr const char* name = "SwitchButton";
        SwitchButton()
            : Button()
        {
            BackgroundColor = COLOR_ARGB8888_LIGHTGRAY;
        }

        SwitchButton(int32_t x, int32_t y, int32_t width, int32_t height)
            : Button(x, y, width, height)
        {
            BackgroundColor = COLOR_ARGB8888_LIGHTGRAY;
        }

        SwitchButton(const SwitchButton& other);
        SwitchButton& operator=(const SwitchButton& other);

        Component* Clone() const override;

        virtual void OnPress();
        virtual void OnRelease();
        virtual void OnClick();

        void SetSwitchState(bool state);
        bool GetSwitchState() const;

        void SetOnSwitchONEvent(const Event& event);
        void SetOnSwitchOFFEvent(const Event& event);
        void SetStateIndicatorWidth(uint32_t value);
        void SetStateIndicatorHeight(uint32_t value);
        void SetStateIndicatorArcRadius(uint32_t value);

        // Configure the rendering mode before initializing the button's content.
        void SetShowStateIndicator(bool show) { showStateIndicator = show; }
        bool GetShowStateIndicator() const { return showStateIndicator; }

        void SetSwitchOnBackgroundColor(uint32_t color)
        {
            switchOnBackgroundColor = color;
            InvalidateState();
        }
        void SetSwitchOnTextColor(uint32_t color)
        {
            switchOnTextColor = color;
            InvalidateState();
        }
        void SetSwitchOnIcoColor(uint32_t color)
        {
            switchOnIcoColor = color;
            InvalidateState();
        }
        uint32_t GetSwitchOnBackgroundColor() const { return switchOnBackgroundColor.value_or(ActiveBackgroundColor); }
        uint32_t GetSwitchOnTextColor() const { return switchOnTextColor.value_or(ActiveTextColor); }
        uint32_t GetSwitchOnIcoColor() const { return switchOnIcoColor.value_or(ActiveIcoColor); }

        /// With a transition time (the transitionTime attribute, in milliseconds), the state indicator of a switch
        /// slides from one side to the other when its state changes, its colors changing along. Not for a switch
        /// drawn with an image, or for a toggle.
        void SetTransitionTime(uint32_t milliseconds) { transitionTime = milliseconds; }
        uint32_t GetTransitionTime() const { return transitionTime; }

        static SwitchButton* BuildFromXML(XmlElement xml);

        void Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY) override;
        void Redraw(Painter& rasterizer, int32_t x, int32_t y) override;

        void PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder) override;

        GENERATE_DUK_BOOLEAN_GETTER(SwitchButton, SwitchState, GetSwitchState)
        GENERATE_DUK_BOOLEAN_SETTER(SwitchButton, SwitchState, SetSwitchState)

        GENERATE_DUK_UNSIGNED_INT_GETTER(SwitchButton, SwitchOnBackgroundColor, GetSwitchOnBackgroundColor)
        GENERATE_DUK_COLOR_SETTER(SwitchButton, SwitchOnBackgroundColor, SetSwitchOnBackgroundColor)
        GENERATE_DUK_UNSIGNED_INT_GETTER(SwitchButton, SwitchOnTextColor, GetSwitchOnTextColor)
        GENERATE_DUK_COLOR_SETTER(SwitchButton, SwitchOnTextColor, SetSwitchOnTextColor)
        GENERATE_DUK_UNSIGNED_INT_GETTER(SwitchButton, SwitchOnIcoColor, GetSwitchOnIcoColor)
        GENERATE_DUK_COLOR_SETTER(SwitchButton, SwitchOnIcoColor, SetSwitchOnIcoColor)

    protected:
        RenderColors GetRenderColors() const override;
        uint32_t GetBorderRenderColor() const override;
        virtual void DrawActiveState(Painter& painter, int32_t ParentRenderX, int32_t ParentRenderY, int32_t RenderWidth, int32_t RenderHeight);
        virtual void DrawInactiveState(Painter& painter, int32_t ParentRenderX, int32_t ParentRenderY, int32_t RenderWidth, int32_t RenderHeight);

        // Draws the switch with its indicator on the way from off (0.0) to on (1.0)
        void DrawSlidingState(Painter& painter, int32_t RenderX, int32_t RenderY, int32_t RenderWidth, int32_t RenderHeight, float on);

        bool switchState { false };
        bool previousSwitchState { false };
        // where the indicator is, from off (0.0) to on (1.0), sliding with a transition time
        Transition indicatorPosition { 0.0f, Transition::EaseOut };
        uint32_t transitionTime { 0 };
        // the indicatorPosition drawn on rastState: it is drawn again when it changes
        float drawnIndicatorPosition { -1.0f };
        Event onSwitchON {};
        Event onSwitchOFF {};

        uint32_t stateIndicatorWidth { 0 };
        uint32_t stateIndicatorHeight { 0 };
        uint32_t stateIndicatorArcRadius { 0 };
        bool showStateIndicator { true };
        std::optional<uint32_t> switchOnBackgroundColor;
        std::optional<uint32_t> switchOnTextColor;
        std::optional<uint32_t> switchOnIcoColor;

        Touch::TouchResponse ProcessMove(int32_t StartX, int32_t StartY, int32_t DeltaX, int32_t DeltaY) override;

        void CollectColorProperties(std::vector<ColorProperty>& properties) const override;
    };

} /* namespace grvl */

#endif /* GRVL_SWITCHBUTTON_H_ */
