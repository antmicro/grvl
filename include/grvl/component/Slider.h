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

#ifndef GRVL_SLIDER_H_
#define GRVL_SLIDER_H_

#include <grvl/Misc.h>
#include <grvl/Painter.h>
#include <grvl/component/Component.h>
#include <grvl/component/Image.h>
#include <grvl/render/RasterizerState.h>

#include <string>

namespace grvl {
    class Manager;

    /// Horizontal scroll bar widget.
    ///
    /// XML parameters:
    /// * id                      - widget identifier
    /// * x                       - widget position on x axis in pixels
    /// * y                       - widget position on y axis in pixels
    /// * width                   - widget width in pixels
    /// * height                  - widget height in pixels
    /// * visible                 - indicates if the widget is visible (default: true)
    ///
    /// * backgroundColor         - background color (default: transparent)
    /// * activeBackgroundColor   - background color when pressed (default: backgroundColor)
    /// * frameColor              - frame color (default: transparent)
    /// * selectedFrameColor      - frame color when pressed (default: frameColor)
    /// * barColor                - scroll bar background color (default: white)
    /// * activeBarColor          - scroll bar background color when pressed (default: barColor)
    /// * scrollColor             - scrolling element color (default: blue)
    /// * activeScrollColor       - scrolling element color when pressed (default: scrollColor)
    ///
    /// * minValue                - minimal value (the one on the left) (default: 0)
    /// * maxValue                - maximal value (the one on the right) (default: 100)
    ///
    /// * wheelStep               - change of the value for a step of the mouse wheel, up is more (default: 0, the slider
    ///                             does not take the wheel)
    ///
    /// * image                   - identifier of image content replacing standard scrolling element
    ///
    /// XML events:
    /// * onClick                 - event invoked when touch is released, but only when it has not left the boundaries of widget since pressing
    /// * onPress                 - event invoked when touch is detected in the boundaries of the widget
    /// * onRelease               - event invoked when touch is released
    /// * onValueChange           - event invoked when the scrolling element is moved to another value
    ///
    class Slider : public Component {
    public:
        static constexpr const char* name = "Slider";
        enum struct SliderScaleType {
            CONTINUOUS = 0,
            DISCRETE,
            LIST
        };

        static inline std::unordered_map<std::string_view, SliderScaleType> SLIDER_SCALE_TYPE_ENUM = {
            { "Continuous", SliderScaleType::CONTINUOUS },
            { "Discrete", SliderScaleType::DISCRETE },
            { "Integer", SliderScaleType::LIST }, // ???
        };

        Slider() = default;

        Slider(int32_t x, int32_t y, int32_t width, int32_t height)
            : Component(x, y, width, height)
        {
        }

        Slider(int32_t x, int32_t y, int32_t width, int32_t height, int32_t min, int32_t max)
            : Component(x, y, width, height)
            , MinValue(min)
            , MaxValue(max)
        {
        }

        Slider(const Slider& Obj)
            : Component(Obj)
            , BarColor(Obj.BarColor)
            , ActiveBarColor(COLOR_ARGB8888_GRAY)
            , ScrollColor(Obj.ScrollColor)
            , ActiveScrollColor(Obj.ActiveScrollColor)
            , FrameColor(Obj.FrameColor)
            , SelectedFrameColor(Obj.SelectedFrameColor)
            , ScrollLength(Obj.ScrollLength)
            , MinValue(Obj.MinValue)
            , MaxValue(Obj.MaxValue)
            , Position(Obj.Position)
            , Value(Obj.Value)
            , ReportedValue(Obj.ReportedValue)
            , ScrollImage(Obj.ScrollImage)
            , onValueChange(Obj.onValueChange)
            , PreviousValueUpdateTimestamp(Obj.PreviousValueUpdateTimestamp)
            , KeepBoundaries(Obj.KeepBoundaries)
            , ScaleType(Obj.ScaleType)
            , WheelStep(Obj.WheelStep)
            , division(Obj.division)
            , step(Obj.step)
            , SliderFont(Obj.SliderFont)
        {
            onValueChange.SetSenderPointer(this);
        }

        Slider& operator=(const Slider& other);

        virtual ~Slider();

        void SetScrollImage(const Image& image);
        Image* GetScrollImagePointer();

        void SetBarColor(uint32_t color);
        void SetActiveBarColor(uint32_t color);
        void SetScrollColor(uint32_t color);
        void SetActiveScrollColor(uint32_t color);
        void SetFrameColor(uint32_t color);
        void SetSelectedFrameColor(uint32_t color);
        void SetValueRange(float min, float max);
        void SetMinValue(float value);
        void SetMaxValue(float value);
        void SetValue(float value);
        void SetKeepBoundaries(bool value);
        /// Sets how much the value changes for a step of the mouse wheel. By default 0, so that a slider in a scroll
        /// view doesn't change when the view is scrolled over it. A slider with steps moves at least by one of them.
        void SetWheelStep(float value);
        void SetSliderType(SliderScaleType type);
        void SetDivision(uint8_t value);
        void CalculateStep();
        void SetTextFont(Font* font);
        void SetLimiters(float const array[], uint8_t size);
        static std::string GetValueOnButton(float val);

        uint32_t GetBarColor() const;
        uint32_t GetActiveBarColor() const;
        uint32_t GetScrollColor() const;
        uint32_t GetActiveScrollColor() const;
        uint32_t GetFrameColor() const;
        uint32_t GetSelectedFrameColor() const;
        int32_t GetMinValue() const;
        int32_t GetMaxValue() const;
        /// @return Scroll bar's current position.
        float GetValue() const;
        bool GetKeepBoundaries() const;
        float GetWheelStep() const { return WheelStep; }

        bool ScrollByWheel(float deltaX, float deltaY) override;

        virtual void OnPress();
        virtual void OnRelease();
        virtual void OnClick();

        void SetOnValueChangeEvent(const Event& event);

        virtual Touch::TouchResponse ProcessMove(int32_t StartX, int32_t StartY, int32_t DeltaX, int32_t DeltaY);
        virtual bool IsTouchPointInObject(int32_t x, int32_t y, int32_t modificator);

        static Slider* BuildFromXML(XmlElement xml);

        void Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY) override;
        void Redraw(Painter& rasterizer, int32_t x, int32_t y) override;

        void PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder) override;
        GENERATE_DUK_FLOAT_GETTER(Slider, Value, GetValue)
        GENERATE_DUK_FLOAT_SETTER(Slider, Value, SetValue)

    protected:
        uint32_t BarColor { COLOR_ARGB8888_LIGHTGRAY };
        uint32_t ActiveBarColor { COLOR_ARGB8888_GRAY };
        uint32_t ScrollColor { COLOR_ARGB8888_LIGHTBLUE };
        uint32_t ActiveScrollColor { COLOR_ARGB8888_BLUE };
        uint32_t FrameColor { COLOR_ARGB8888_BLACK };
        uint32_t SelectedFrameColor { COLOR_ARGB8888_BLACK };
        uint32_t ScrollLength { 0 };
        // Min value in buisiness logic domain
        float MinValue { 0 };
        // Max value in buisiness logic domain
        float MaxValue { 0 };
        // Current value normalised to 0..1 scale
        float Position { 0 };
        // Current value in buisiness logic domain
        float Value { 0 };
        // Value reported by onValueChange event
        float ReportedValue { 0 };
        Image ScrollImage {};
        Event onValueChange {};
        uint64_t PreviousValueUpdateTimestamp { 0 };
        bool KeepBoundaries { false };

        SliderScaleType ScaleType { SliderScaleType::CONTINUOUS };
        float WheelStep { 0 };
        // what was rotated, but is less than a step of the slider
        float wheelRemainder { 0 };
        uint8_t division { 1 };
        uint32_t step { 0 };

        Font* SliderFont { nullptr };

        float* limiters { nullptr };
        uint8_t NumberOfLimiters { 0 };

        DelOnCopy<RasterizerState> renderingState;

        float ValueToPosition(float value) const;
        float PositionToValue(float position) const;
        void InvalidateState() override;

        void CollectColorProperties(std::vector<ColorProperty>& properties) const override;
    };

} /* namespace grvl */

#endif /* GRVL_SLIDER_H_ */
