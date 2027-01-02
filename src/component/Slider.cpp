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
#include <grvl/component/Slider.h>
#include <grvl/grvl.h>
#include <grvl/render/Compositor.h>
#include <grvl/render/RasterizerState.h>

#include <algorithm>
#include <cmath>

// NOLINTBEGIN(readability-magic-numbers, bugprone-branch-clone, bugprone-integer-division)

namespace grvl {

    Slider::~Slider()
    {
        delete[] limiters;
    }

    void Slider::SetScrollImage(const Image& image)
    {
        ScrollImage = image;
        InvalidateState();
    }

    Image* Slider::GetScrollImagePointer()
    {
        return &ScrollImage;
    }

    void Slider::SetBarColor(uint32_t color)
    {
        BarColor = color;
        InvalidateState();
    }

    void Slider::SetScrollColor(uint32_t color)
    {
        ScrollColor = color;
        InvalidateState();
    }

    void Slider::SetActiveScrollColor(uint32_t color)
    {
        ActiveScrollColor = color;
        InvalidateState();
    }

    void Slider::SetFrameColor(uint32_t color)
    {
        FrameColor = color;
        InvalidateState();
    }

#define EPSILON 2.2204460492503131e-16
    void Slider::SetValueRange(float min, float max)
    {
        if(static_cast<double>(max - min) < EPSILON) {
            Log(WARN, "Ignoring invalid Slider value range (%f..%f)", min, max);
            return;
        }

        SetMinValue(min);
        SetMaxValue(max);
    }

    void Slider::SetMinValue(float value)
    {
        Value = value;
        MinValue = value;
        InvalidateState();
    }

    void Slider::SetMaxValue(float value)
    {
        MaxValue = value;
        InvalidateState();
    }

    void Slider::SetValue(float value)
    {
        if(value >= MinValue && value <= MaxValue) {
            Value = value;
            Position = ValueToPosition(Value);
            InvalidateState();
        }
    }

    void Slider::SetDivision(uint8_t value)
    {
        if(value == 0) {
            Log(WARN, "Ignoring slider division equal 0");
        }
        division = value;
        CalculateStep();
    }

    void Slider::CalculateStep()
    {
        step = (MaxValue - MinValue) / division;
    }

    void Slider::SetTextFont(Font* font)
    {
        SliderFont = font;
        InvalidateState();
    }

    void Slider::SetLimiters(float const array[], uint8_t size)
    {
        NumberOfLimiters = size;
        limiters = new float[NumberOfLimiters];
        for(uint8_t i = 0; i < NumberOfLimiters; i++)
            limiters[i] = array[i];
        MinValue = 0;
        MaxValue = size - 1.0;
        ScaleType = SliderScaleType::LIST;
        InvalidateState();
    }

    uint32_t Slider::GetBarColor() const
    {
        return BarColor;
    }

    uint32_t Slider::GetScrollColor() const
    {
        return ScrollColor;
    }

    uint32_t Slider::GetActiveScrollColor() const
    {
        return ActiveScrollColor;
    }

    uint32_t Slider::GetFrameColor() const
    {
        return FrameColor;
    }

    int32_t Slider::GetMinValue() const
    {
        return MinValue;
    }

    int32_t Slider::GetMaxValue() const
    {
        return MaxValue;
    }

    float Slider::GetValue() const
    {
        return Value;
    }

    bool AreSame(float a, float b)
    {
        return fabs(a - b) < EPSILON;
    }

    std::string GetFriction(float val)
    {
        if(AreSame(4.0, val))
            return "4";
        if(AreSame(3.0, val))
            return "3";
        if(AreSame(2.0, val))
            return "2";
        if(AreSame(1.3, val))
            return "4/3";
        if(AreSame(1.0, val))
            return "1";
        if(AreSame(0.66, val))
            return "2/3";
        if(AreSame(0.33, val))
            return "1/3";
        if(AreSame(16.0, val))
            return "16";
        if(AreSame(14.0, val))
            return "14";
        if(AreSame(12.0, val))
            return "12";
        if(AreSame(10.0, val))
            return "10";
        if(AreSame(8.0, val))
            return "8";
        if(AreSame(6.0, val))
            return "6";
        if(AreSame(4.0, val))
            return "4";
        if(AreSame(3.0, val))
            return "3";
        if(AreSame(2.0, val))
            return "2";
        if(AreSame(0.001, val))
            return "1/1000";
        if(AreSame(0.002, val))
            return "1/500";
        if(AreSame(0.004, val))
            return "1/250";
        if(AreSame(0.008, val))
            return "1/125";
        if(AreSame(0.016, val))
            return "1/60";
        if(AreSame(0.033, val))
            return "1/30";
        if(AreSame(0.066, val))
            return "1/15";
        if(AreSame(0.125, val))
            return "1/8";
        if(AreSame(0.25, val))
            return "1/4";
        if(AreSame(0.5, val))
            return "1/2";
        return "0";
    }

    std::string Slider::GetValueOnButton(float val)
    {
        return GetFriction(val);
    }

    void Slider::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        if(renderingState == nullptr) {
            renderingState = compositor.CreateState(ParentRenderX + X, ParentRenderY + Y, Width, Height, Format::ARGB8888);
            Redraw(renderingState->GetRasterizer(), 0, 0);
        }

        renderingState->SetPosition(ParentRenderX + X, ParentRenderY + Y);
        compositor.Enqueue(*renderingState);
    }

    void Slider::Redraw(Painter& painter, int32_t x, int32_t y)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        if(ScaleType == SliderScaleType::CONTINUOUS) {
            if(BorderArcRadius > 0 && BorderType == BorderTypeBits::BOX) {
                painter.FillRoundRectangle(x, y, Width, Height, BackgroundColor, BorderArcRadius);
            } else {
                painter.FillRectangle(x, y, Width, Height, BackgroundColor);
            }
            DrawBorderIfNecessary(painter, x, y, Width, Height);

            if(ScrollImage.IsEmpty()) {

                if(Width > Height) {
                    const int32_t activeBarWidth = static_cast<int32_t>(Width * Position);
                    painter.FillRectangle(
                        x + activeBarWidth, y, Width - activeBarWidth, Height,
                        BarColor);
                    painter.FillRectangle(x, y, activeBarWidth, Height, ActiveBarColor);

                    ScrollLength = (uint32_t)(Width / 10);
                    painter.FillRectangle(
                        x + ((Width - ScrollLength) * Position), y, ScrollLength, Height, ScrollColor);
                } else {
                    painter.FillRectangle(
                        x, y + Height * (1.0f - Position), Width, ceil(Height * Position),
                        ActiveBarColor);
                    painter.FillRectangle(x, y, Width, Height * (1.0f - Position), BarColor);

                    ScrollLength = (uint32_t)(Height / 10);
                    painter.FillRectangle(
                        x, y + ((Height - ScrollLength) * (1.0f - Position)), Width, ScrollLength,
                        ScrollColor);
                }
                // Frame
                painter.DrawRectangle(x, y, Width, Height, FrameColor);
            } else { // With scroll ico
                if(Width > Height) {
                    painter.FillRectangle(x + (Width * Position), y, Width * (1.0f - Position), Height,
                                          BarColor);
                    painter.FillRectangle(x, y, Width * Position, Height, ActiveBarColor);

                    if(KeepBoundaries) { // image limited to scroll size
                        ScrollImage.SetPosition(
                            (Width - ScrollImage.GetWidth()) * Position, (Height / 2) - (ScrollImage.GetWidth() / 2));
                    } else {
                        ScrollImage.SetPosition(
                            Width * Position - ScrollImage.GetWidth() / 2, (Height / 2) - (ScrollImage.GetWidth() / 2));
                    }
                } else {
                    painter.FillRectangle(
                        x, y + Height * (1.0f - Position), Width, ceil(Height * Position),
                        ActiveBarColor);
                    painter.FillRectangle(x, y, Width, Height * (1.0f - Position), BarColor);

                    if(KeepBoundaries) { // image limited to scroll size
                        ScrollImage.SetPosition(
                            (-ScrollImage.GetHeight() / 2) + (Width / 2),
                            ((Height - ScrollImage.GetHeight())) * (1.0f - Position));
                    } else {
                        ScrollImage.SetPosition(
                            (-ScrollImage.GetHeight() / 2) + (Width / 2),
                            Height * (1.0f - Position) - ScrollImage.GetHeight() / 2);
                    }
                }

                ScrollImage.Redraw(painter, x, y);
            }
        } else if(ScaleType == SliderScaleType::DISCRETE) {
            uint8_t j = 0;
            for(uint32_t i = MinValue; i <= MaxValue; i = i + step) {
                uint16_t curX = x + j * (Width / division);
                uint16_t curY = y;
                painter.DrawLine(curX, y, curX, curY + Height, 0xFFFFFFFF);
                char buffer[4];
                snprintf(buffer, sizeof(buffer), "%d", j * step);
                painter.DisplayAntialiasedString(SliderFont, curX - 3, curY - 35, buffer, 0xFFFFFFFF);
                j++;
            }

            if(KeepBoundaries) { // image limited to scroll size
                ScrollImage.SetPosition(
                    (Width - ScrollImage.GetWidth()) * Position, (Height / 2) - (ScrollImage.GetWidth() / 2));
            } else {
                ScrollImage.SetPosition(
                    Width * Position - ScrollImage.GetWidth() / 2, (Height / 2) - (ScrollImage.GetWidth() / 2));
            }

            ScrollImage.Redraw(painter, x, y);
        } else if(ScaleType == SliderScaleType::LIST) {
            for(uint16_t i = MinValue; i <= MaxValue; i++) {
                float curX = x + (float)i * (float)Width / (float)MaxValue;
                // TODO: Why are we using the relative "Y" here?
                painter.DrawLine(curX, Y, curX, Y + Height, 0xFFFFFFFF);
                // char buffer[10];
                std::string buff;
                if(MaxValue == 10) {
                    if(i % 2 == 0) {
                        buff = GetFriction(limiters[i]);
                        // snprintf(buffer, sizeof(buffer), "%.3f", limiters[i]);
                        // TODO: Why are we using the relative "Y"?
                        painter.DisplayAntialiasedString(SliderFont, curX - buff.size() * 2, Y - 35, buff.c_str(), 0xFFFFFFFF);
                    }

                } else {
                    buff = GetFriction(limiters[i]);

                    // snprintf(buffer, sizeof(buffer), "%c", buff);
                    // TODO: Why are we using the relative "Y" here?
                    painter.DisplayAntialiasedString(SliderFont, curX - buff.size() * 2, Y - 35, buff.c_str(), 0xFFFFFFFF);
                }
            }

            if(KeepBoundaries) { // image limited to scroll size
                ScrollImage.SetPosition(
                    (Width - ScrollImage.GetWidth()) * Position, (Height / 2) - (ScrollImage.GetWidth() / 2));
            } else {
                ScrollImage.SetPosition(
                    Width * Position - ScrollImage.GetWidth() / 2, (Height / 2) - (ScrollImage.GetWidth() / 2));
            }

            ScrollImage.Redraw(painter, x, y);
        }
    }

    void Slider::SetSelectedFrameColor(uint32_t color)
    {
        SelectedFrameColor = color;
        InvalidateState();
    }

    uint32_t Slider::GetSelectedFrameColor() const
    {
        return SelectedFrameColor;
    }

    Slider& Slider::operator=(const Slider& Obj)
    {
        if(this == &Obj) {
            return *this;
        }

        Component::operator=(Obj);

        ScrollImage = Obj.ScrollImage;
        BarColor = Obj.BarColor;
        ScrollColor = Obj.ScrollColor;
        ActiveScrollColor = Obj.ActiveScrollColor;
        FrameColor = Obj.FrameColor;
        SelectedFrameColor = Obj.SelectedFrameColor;
        ScrollLength = Obj.ScrollLength;
        MinValue = Obj.MinValue;
        MaxValue = Obj.MaxValue;
        Position = Obj.Position;
        Value = Obj.Value;
        ScaleType = Obj.ScaleType;
        WheelStep = Obj.WheelStep;
        division = Obj.division;
        step = Obj.step;
        SliderFont = Obj.SliderFont;

        onValueChange = Obj.onValueChange;
        onValueChange.SetSenderPointer(this);

        KeepBoundaries = Obj.KeepBoundaries;

        return *this;
    }

    bool Slider::IsTouchPointInObject(int32_t x, int32_t y, int32_t modificator)
    {

        if(!Visible || !interactive) {
            return false;
        }

        if(ScrollImage.IsEmpty()) {
            return Component::IsTouchPointInObject(x, y, modificator);
        }
        if(Width > Height) { // Horizontal
            int imgModificator = KeepBoundaries ? 0 : (ScrollImage.GetWidth() / 2);
            return (bool)(x > X - modificator - imgModificator
                          && x < (X + Width + modificator + imgModificator)
                          && y > (Y + (Height / 2) - (ScrollImage.GetHeight() / 2) - modificator)
                          && y < (Y + (Height / 2) + (ScrollImage.GetHeight() / 2) + modificator));
        }
        int imgModificator = KeepBoundaries ? 0 : (ScrollImage.GetHeight() / 2);
        return (bool)(x > (X + (Width / 2) - (ScrollImage.GetWidth() / 2) - modificator)
                      && x < (X + (Width / 2) + (ScrollImage.GetWidth() / 2) + modificator)
                      && y > (Y - modificator - imgModificator)
                      && y < (Y + Height + modificator + imgModificator));
    }

    void Slider::OnPress()
    {
        PreviousValueUpdateTimestamp = grvl::Callbacks()->get_timestamp();
        Component::OnPress();
    }

    void Slider::OnRelease()
    {
        PreviousValueUpdateTimestamp = 0;
        if(onValueChange.IsSet() && ReportedValue != Value) {
            ReportedValue = Value;
            Manager::GetInstance().GetEventsQueueInstance().push(&onValueChange);
        }
        Component::OnRelease();
    }

    void Slider::OnClick()
    {
        Component::OnClick();
    }

    Slider* Slider::BuildFromXML(XmlElement xml)
    {
        Manager& man = Manager::GetInstance();

        Slider* result = new Slider();

        result->InitFromXML(xml);

        result->SetFrameColor(xml.Attribute("frameColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_TRANSPARENT));
        result->SetSelectedFrameColor(xml.Attribute("selectedFrameColor").ElseStyle().ParseColor().GetOr(result->GetFrameColor()));
        result->SetBarColor(xml.Attribute("barColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_WHITE));
        result->SetActiveBarColor(xml.Attribute("activeBarColor").ElseStyle().ParseColor().GetOr(result->GetBarColor()));
        result->SetScrollColor(xml.Attribute("scrollColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_BLUE));
        result->SetActiveScrollColor(xml.Attribute("activeScrollColor").ElseStyle().ParseColor().GetOr(result->GetScrollColor()));

        result->SetValueRange(
            xml.Attribute("minValue").ElseStyle().Parse<uint32_t>().GetOr(0),
            xml.Attribute("maxValue").ElseStyle().Parse<uint32_t>().GetOr(100));

        result->SetKeepBoundaries(xml.Attribute("keepBoundaries").ElseStyle().Parse<bool>().GetOr(false));
        result->SetWheelStep(xml.Attribute("wheelStep").ElseStyle().Parse<float>().GetOr(0));

        SliderScaleType type = xml.Attribute("type").ElseStyle().ParseEnum(SLIDER_SCALE_TYPE_ENUM).GetOr(SliderScaleType::CONTINUOUS);
        if(type == SliderScaleType::DISCRETE) {
            result->SetDivision(xml.Attribute("division").ElseStyle().Parse<uint32_t>().GetOr(1));
        }

        result->SetSliderType(type);

        result->SetTextFont(man.GetFontPointer(xml.Attribute("font").ElseStyle().GetOr("normal")));

        if(auto image = xml.Attribute("image").ElseStyle()) {
            const std::string id = image.Get();
            result->SetScrollImage(Image());
            man.BindImageContentToImage(id.c_str(), result->GetScrollImagePointer());
        }

        result->SetOnValueChangeEvent(man.GetOrCreateCallback(xml.Attribute("onValueChange").ParseCallback().GetOr({})));

        return result;
    }

    Touch::TouchResponse Slider::ProcessMove(int32_t StartX, int32_t StartY, int32_t DeltaX, int32_t DeltaY)
    {
        float Offset = 0;
        if(!ScrollImage.IsEmpty()) {
            if(Width > Height) {
                Offset = KeepBoundaries ? (ScrollImage.GetWidth() / 2) : 0;
            } else {
                Offset = KeepBoundaries ? (ScrollImage.GetHeight() / 2) : 0;
            }
        } else
            Offset = ScrollLength;

        float tempVal = 0;

        if(Width > Height) {
            tempVal = PositionToValue(((float)(StartX + DeltaX - Offset)) / ((float)Width - 2 * Offset));
        } else {
            tempVal = PositionToValue((float)((Height - Offset) - (StartY + DeltaY)) / ((float)Height - 2 * Offset));
        }

        if(tempVal > MaxValue) {
            tempVal = MaxValue;
        } else if(tempVal < MinValue) {
            tempVal = MinValue;
        }

        Position = ValueToPosition(tempVal);
        Value = tempVal;

        if(onValueChange.IsSet() && Value != ReportedValue && PreviousValueUpdateTimestamp < (grvl::Callbacks()->get_timestamp() - 400)) { // Report time
            PreviousValueUpdateTimestamp = grvl::Callbacks()->get_timestamp();
            ReportedValue = Value;
            Manager::GetInstance().GetEventsQueueInstance().push(&onValueChange);
        }

        InvalidateState();
        return Touch::TouchHandled;
    }

    void Slider::SetWheelStep(float value)
    {
        WheelStep = std::max(value, 0.0f);
    }

    bool Slider::ScrollByWheel(float deltaX, float deltaY)
    {
        if(WheelStep <= 0 || deltaY == 0 || MaxValue <= MinValue) {
            return false;
        }

        float unit = 0;
        if(ScaleType == SliderScaleType::DISCRETE) {
            unit = step;
        } else if(ScaleType == SliderScaleType::LIST) {
            unit = 1;
        }

        float change = wheelRemainder - deltaY * std::max(WheelStep, unit);
        wheelRemainder = 0;
        if(unit > 0) {
            // keep what is less than a step, or a slow move on a touchpad would do nothing
            const float whole = std::trunc(change / unit) * unit;
            wheelRemainder = change - whole;
            change = whole;
        }

        const float value = std::clamp(Value + change, MinValue, MaxValue);
        if(value != Value) {
            SetValue(value);
            ReportedValue = Value;
            Manager::GetInstance().GetEventsQueueInstance().push(&onValueChange);
        }

        // also at the end of the range, where a view around the slider would start to scroll
        return true;
    }

    float Slider::ValueToPosition(float value) const
    {
        return (value - MinValue) / (MaxValue - MinValue);
    }

    float Slider::PositionToValue(float position) const
    {
        float range = MaxValue - MinValue;

        if(ScaleType == SliderScaleType::DISCRETE) {
            float newValue = range * position;
            int val = newValue / step;
            newValue = val * step;
            return newValue + MinValue;
        }
        if(ScaleType == SliderScaleType::LIST) {
            float newValue = (int)roundf(range * position);
            return newValue + MinValue;
        }

        // Use CONTINUOUS as a safe fallback
        float newValue = range * position;
        return newValue + MinValue;
    }

    void Slider::SetOnValueChangeEvent(const Event& event)
    {
        onValueChange = event;
        onValueChange.SetSenderPointer(this);
    }

    void Slider::SetActiveBarColor(uint32_t color)
    {
        ActiveBarColor = color;
        InvalidateState();
    }

    uint32_t Slider::GetActiveBarColor() const
    {
        return ActiveBarColor;
    }

    void Slider::SetKeepBoundaries(bool value)
    {
        KeepBoundaries = value;
        InvalidateState();
    }

    void Slider::SetSliderType(SliderScaleType value)
    {
        ScaleType = value;
        InvalidateState();
    }

    bool Slider::GetKeepBoundaries() const
    {
        return KeepBoundaries;
    }

    void Slider::PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder)
    {
        Component::PopulateJavaScriptObject(jsObjectBuilder);
        jsObjectBuilder.AddProperty("value", Slider::JSGetValueWrapper, Slider::JSSetValueWrapper);
    }

    void Slider::InvalidateState()
    {
        Component::InvalidateState();
        renderingState = nullptr;
    }

    void Slider::CollectColorProperties(std::vector<ColorProperty>& properties) const
    {
        Component::CollectColorProperties(properties);
        properties.insert(properties.end(),
                          {
                              { "frameColor", nullptr, CallSetter<Slider, &Slider::SetFrameColor> },
                              { "selectedFrameColor", "frameColor", CallSetter<Slider, &Slider::SetSelectedFrameColor> },
                              { "barColor", nullptr, CallSetter<Slider, &Slider::SetBarColor> },
                              { "activeBarColor", "barColor", CallSetter<Slider, &Slider::SetActiveBarColor> },
                              { "scrollColor", nullptr, CallSetter<Slider, &Slider::SetScrollColor> },
                              { "activeScrollColor", "scrollColor", CallSetter<Slider, &Slider::SetActiveScrollColor> },
                          });
    }

} /* namespace grvl */

// NOLINTEND(readability-magic-numbers, bugprone-branch-clone, bugprone-integer-division)
