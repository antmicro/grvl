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
#include <grvl/component/SwitchButton.h>
#include <grvl/render/Compositor.h>
#include <grvl/render/RasterizerState.h>

#include <cmath>

namespace grvl {

    SwitchButton::SwitchButton(const SwitchButton& other)
        : Button(other)
        , switchState { other.switchState }
        , previousSwitchState { other.previousSwitchState }
        , indicatorPosition { other.indicatorPosition }
        , transitionTime { other.transitionTime }
        , onSwitchON { other.onSwitchON }
        , onSwitchOFF { other.onSwitchOFF }
        , stateIndicatorWidth { other.stateIndicatorWidth }
        , stateIndicatorHeight { other.stateIndicatorHeight }
        , stateIndicatorArcRadius { other.stateIndicatorArcRadius }
        , showStateIndicator { other.showStateIndicator }
        , switchOnBackgroundColor { other.switchOnBackgroundColor }
        , switchOnTextColor { other.switchOnTextColor }
        , switchOnIcoColor { other.switchOnIcoColor }
    {
        onSwitchON.SetSenderPointer(this);
        onSwitchOFF.SetSenderPointer(this);
    }

    SwitchButton& SwitchButton::operator=(const SwitchButton& other)
    {
        if(this == &other) {
            return *this;
        }

        Button::operator=(other);

        switchState = other.switchState;
        previousSwitchState = other.previousSwitchState;
        onSwitchON = other.onSwitchON;
        onSwitchOFF = other.onSwitchOFF;
        stateIndicatorWidth = other.stateIndicatorWidth;
        stateIndicatorHeight = other.stateIndicatorHeight;
        stateIndicatorArcRadius = other.stateIndicatorArcRadius;
        showStateIndicator = other.showStateIndicator;
        switchOnBackgroundColor = other.switchOnBackgroundColor;
        switchOnTextColor = other.switchOnTextColor;
        switchOnIcoColor = other.switchOnIcoColor;
        indicatorPosition = other.indicatorPosition;
        transitionTime = other.transitionTime;
        drawnIndicatorPosition = -1.0f;

        onSwitchON.SetSenderPointer(this);
        onSwitchOFF.SetSenderPointer(this);

        return *this;
    }

    Component* SwitchButton::Clone() const
    {
        return new SwitchButton(*this);
    }

    void SwitchButton::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!showStateIndicator) {
            Button::Draw(compositor, ParentRenderX, ParentRenderY);
            return;
        }

        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        if(indicatorPosition.IsRunning()) {
            compositor.InhibitInactivityThrottling();
        }
        const float position = indicatorPosition.Get();
        if(rastState == nullptr || position != drawnIndicatorPosition) {
            rastState = compositor.CreateState(ParentRenderX + X, ParentRenderY + Y, Width, Height,
                                               Format::ARGB8888);
            Redraw(rastState->GetRasterizer(), 0, 0);
            drawnIndicatorPosition = position;
        }

        rastState->SetPosition(ParentRenderX + X, ParentRenderY + Y);
        compositor.Enqueue(*rastState);
    }

    void SwitchButton::Redraw(Painter& rasterizer, int32_t x, int32_t y)
    {
        // Button::Draw() calls this for a toggle too
        if(!showStateIndicator) {
            Button::Redraw(rasterizer, x, y);
            return;
        }

        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        // Late image assignment
        if(Height + Width <= 0 && !ButtonImage.IsEmpty()) {
            Height = ButtonImage.GetHeight();
            Width = ButtonImage.GetWidth();
        }

        // sliding from one side to the other, unless it is an image
        const float position = indicatorPosition.Get();
        if(ButtonImage.IsEmpty() && position > 0.0f && position < 1.0f) {
            DrawSlidingState(rasterizer, x, y, Width, Height, position);
        } else if(ButtonImage.IsEmpty() ? position >= 1.0f : switchState) {
            DrawActiveState(rasterizer, x, y, Width, Height);
        } else {
            DrawInactiveState(rasterizer, x, y, Width, Height);
        }

        DrawBorderIfNecessary(rasterizer, x, y, Width, Height);
    }

    Button::RenderColors SwitchButton::GetRenderColors() const
    {
        if(showStateIndicator) {
            return Button::GetRenderColors();
        }
        // Pressed: the usual press feedback
        if(State == On || State == Pressed || State == OnAndSelected) {
            return { ActiveBackgroundColor, ActiveTextColor, ActiveIcoColor };
        }
        // Otherwise the switch state, also when focused: unlike a Button, a
        // toggle can't show focus with its active colors, an OFF toggle would
        // look ON (see GetBorderRenderColor())
        if(switchState) {
            return { GetSwitchOnBackgroundColor(), GetSwitchOnTextColor(), GetSwitchOnIcoColor() };
        }
        return { BackgroundColor, TextColor, IcoColor };
    }

    uint32_t SwitchButton::GetBorderRenderColor() const
    {
        // A focused toggle shows its focus with the active border instead
        if(!showStateIndicator && isFocused) {
            return ActiveBorderColor;
        }
        return Button::GetBorderRenderColor();
    }

    void SwitchButton::DrawActiveState(Painter& painter, int32_t RenderX, int32_t RenderY, int32_t RenderWidth, int32_t RenderHeight)
    {
        if(!ButtonImage.IsEmpty()) {
            ButtonImage.SetActiveFrame(1);
            ButtonImage.Redraw(painter, RenderX, RenderY);
        }

        uint32_t padding = (RenderHeight - stateIndicatorHeight) / 2;
        painter.FillRoundRectangle(RenderX, RenderY, RenderWidth, RenderHeight, ActiveBackgroundColor, BorderArcRadius);
        painter.FillRoundRectangle(
            RenderX + RenderWidth - stateIndicatorWidth - padding,
            RenderY + padding,
            stateIndicatorWidth,
            stateIndicatorHeight,
            ActiveForegroundColor, stateIndicatorArcRadius);
    }

    void SwitchButton::DrawInactiveState(Painter& painter, int32_t RenderX, int32_t RenderY, int32_t RenderWidth, int32_t RenderHeight)
    {
        if(!ButtonImage.IsEmpty()) {
            ButtonImage.SetActiveFrame(0);
            ButtonImage.Redraw(painter, RenderX, RenderY);
            return;
        }

        uint32_t padding = (RenderHeight - stateIndicatorHeight) / 2;
        painter.FillRoundRectangle(RenderX, RenderY, RenderWidth, RenderHeight, BackgroundColor, BorderArcRadius);
        painter.FillRoundRectangle(
            RenderX + padding,
            RenderY + padding,
            stateIndicatorWidth,
            stateIndicatorHeight,
            ForegroundColor, stateIndicatorArcRadius);
    }

    void SwitchButton::DrawSlidingState(Painter& painter, int32_t RenderX, int32_t RenderY, int32_t RenderWidth, int32_t RenderHeight, float on)
    {
        // between DrawInactiveState() and DrawActiveState()
        const int32_t padding = (RenderHeight - static_cast<int32_t>(stateIndicatorHeight)) / 2;
        const int32_t travel = RenderWidth - static_cast<int32_t>(stateIndicatorWidth) - 2 * padding;
        painter.FillRoundRectangle(RenderX, RenderY, RenderWidth, RenderHeight,
                                   Painter::InterpolateColors(BackgroundColor, ActiveBackgroundColor, on), BorderArcRadius);
        painter.FillRoundRectangle(
            RenderX + padding + static_cast<int32_t>(std::lround(travel * on)),
            RenderY + padding,
            stateIndicatorWidth,
            stateIndicatorHeight,
            Painter::InterpolateColors(ForegroundColor, ActiveForegroundColor, on), stateIndicatorArcRadius);
    }

    void SwitchButton::OnPress()
    {
        previousSwitchState = switchState;
        Component::OnPress();
    }

    void SwitchButton::OnRelease()
    {
        if(showStateIndicator && previousSwitchState != switchState) {
            if(switchState) {
                Manager::GetInstance().GetEventsQueueInstance().push(&onSwitchON);
            } else {
                Manager::GetInstance().GetEventsQueueInstance().push(&onSwitchOFF);
            }
        }
        Component::OnRelease();
    }

    void SwitchButton::OnClick()
    {

        if(!showStateIndicator || previousSwitchState == switchState) {
            if(!switchState) {
                SetSwitchState(true);
                Manager::GetInstance().GetEventsQueueInstance().push(&onSwitchON);
            } else if(switchState) {
                SetSwitchState(false);
                Manager::GetInstance().GetEventsQueueInstance().push(&onSwitchOFF);
            }
        }
        Component::OnClick();
    }

    void SwitchButton::SetSwitchState(bool state)
    {
        if(switchState != state) {
            switchState = state;
            if(transitionTime > 0 && showStateIndicator && ButtonImage.IsEmpty()) {
                indicatorPosition.To(state ? 1.0f : 0.0f, transitionTime);
            } else {
                indicatorPosition.Set(state ? 1.0f : 0.0f);
            }
            InvalidateState();
        }
    }

    bool SwitchButton::GetSwitchState() const
    {
        return switchState;
    }

    void SwitchButton::SetStateIndicatorWidth(uint32_t value)
    {
        stateIndicatorWidth = value;
        InvalidateState();
    }

    void SwitchButton::SetStateIndicatorHeight(uint32_t value)
    {
        stateIndicatorHeight = value;
        InvalidateState();
    }

    void SwitchButton::SetStateIndicatorArcRadius(uint32_t value)
    {
        stateIndicatorArcRadius = value;
        InvalidateState();
    }

    SwitchButton* SwitchButton::BuildFromXML(XmlElement xml)
    {
        Manager& man = Manager::GetInstance();
        SwitchButton* result = new SwitchButton();

        result->SetShowStateIndicator(xml.Attribute("showStateIndicator").ElseStyle().Parse<bool>().GetOr(true));
        if(result->GetShowStateIndicator()) {
            // Preserve the original switch's image and indicator semantics.
            result->AbstractButton::InitFromXML(xml);
            if(auto image = xml.Attribute("image").ElseStyle()) {
                const std::string id = image.Get();
                result->SetImage(Image());
                man.BindImageContentToImage(id.c_str(), result->GetImagePointer());
            }

            if((result->GetWidth() + result->GetHeight()) <= 0 && !result->GetImagePointer()->IsEmpty()) {
                result->SetSize(result->GetImagePointer()->GetWidth(), result->GetImagePointer()->GetHeight());
            }

            result->SetOnLongPressEvent(man.GetOrCreateCallback(xml.Attribute("onLongPress").ParseCallback().GetOr({})));
            result->SetOnLongPressRepeatEvent(man.GetOrCreateCallback(xml.Attribute("onLongPressRepeat").ParseCallback().GetOr({})));
        } else {
            result->InitFromXML(xml);
        }

        if(auto color = xml.Attribute("switchOnBackgroundColor").ElseStyle().ParseColor()) {
            result->SetSwitchOnBackgroundColor(color.Get());
        }
        if(auto color = xml.Attribute("switchOnTextColor").ElseStyle().ParseColor()) {
            result->SetSwitchOnTextColor(color.Get());
        }
        if(auto color = xml.Attribute("switchOnIcoColor").ElseStyle().ParseColor()) {
            result->SetSwitchOnIcoColor(color.Get());
        }

        result->SetOnSwitchONEvent(man.GetOrCreateCallback(xml.Attribute("onSwitchON").ParseCallback().GetOr({})));
        result->SetOnSwitchOFFEvent(man.GetOrCreateCallback(xml.Attribute("onSwitchOFF").ParseCallback().GetOr({})));
        result->SetStateIndicatorWidth(xml.Attribute("stateIndicatorWidth").ElseStyle().Parse<int32_t>().GetOr(result->GetHeight()));
        result->SetStateIndicatorHeight(xml.Attribute("stateIndicatorHeight").ElseStyle().Parse<int32_t>().GetOr(result->GetHeight()));
        result->SetStateIndicatorArcRadius(xml.Attribute("stateIndicatorArcRadius").ElseStyle().Parse<int32_t>().GetOr(result->GetBorderArcRadius()));

        result->SetSwitchState(xml.Attribute("state").ElseStyle().Parse<bool>().GetOr(false));
        // after the state, which is set at once
        result->SetTransitionTime(xml.Attribute("transitionTime").ElseStyle().Parse<uint32_t>().GetOr(0));

        return result;
    }

    Touch::TouchResponse SwitchButton::ProcessMove(int32_t StartX, int32_t StartY, int32_t DeltaX, int32_t DeltaY)
    {
        if(!showStateIndicator) {
            return Button::ProcessMove(StartX, StartY, DeltaX, DeltaY);
        }

        Touch::TouchResponse res = Touch::TouchHandled;

        if(!previousSwitchState) {
            if(StartX < Width / 2 && DeltaX > Width / 2) {
                SetSwitchState(true); // NOLINT
            } // Slide detected
            else {
                SetSwitchState(false);
            }

            if(StartX > Width / 2 && DeltaX < -Width / 3) {
                res = Touch::TouchReleased;
            } // Ignore slide
        } else if(previousSwitchState) {
            if(StartX > Width / 2 && DeltaX < -Width / 2) {
                SetSwitchState(false); // NOLINT
            } // Slide detected
            else {
                SetSwitchState(true);
            }

            if(StartX < Width / 2 && DeltaX > Width / 3) {
                res = Touch::TouchReleased;
            } // Ignore slide
        }

        return res;
    }

    void SwitchButton::SetOnSwitchONEvent(const Event& event)
    {
        onSwitchON = event;
        onSwitchON.SetSenderPointer(this);
    }

    void SwitchButton::SetOnSwitchOFFEvent(const Event& event)
    {
        onSwitchOFF = event;
        onSwitchOFF.SetSenderPointer(this);
    }

    void SwitchButton::PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder)
    {
        Button::PopulateJavaScriptObject(jsObjectBuilder);
        jsObjectBuilder.AddProperty("switchOnBackgroundColor", SwitchButton::JSGetSwitchOnBackgroundColorWrapper, SwitchButton::JSSetSwitchOnBackgroundColorWrapper);
        jsObjectBuilder.AddProperty("switchOnTextColor", SwitchButton::JSGetSwitchOnTextColorWrapper, SwitchButton::JSSetSwitchOnTextColorWrapper);
        jsObjectBuilder.AddProperty("switchOnIcoColor", SwitchButton::JSGetSwitchOnIcoColorWrapper, SwitchButton::JSSetSwitchOnIcoColorWrapper);
        jsObjectBuilder.AddProperty("switchState", SwitchButton::JSGetSwitchStateWrapper, SwitchButton::JSSetSwitchStateWrapper);
    }

    void SwitchButton::CollectColorProperties(std::vector<ColorProperty>& properties) const
    {
        Button::CollectColorProperties(properties);
        properties.insert(properties.end(),
                          {
                              { "switchOnBackgroundColor", nullptr, CallSetter<SwitchButton, &SwitchButton::SetSwitchOnBackgroundColor> },
                              { "switchOnTextColor", nullptr, CallSetter<SwitchButton, &SwitchButton::SetSwitchOnTextColor> },
                              { "switchOnIcoColor", nullptr, CallSetter<SwitchButton, &SwitchButton::SetSwitchOnIcoColor> },
                          });
    }

} /* namespace grvl */
