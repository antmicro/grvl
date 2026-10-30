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

#include "../render/Compositor.h"
#include "../render/RasterizerState.h"
#include <grvl/Manager.h>
#include <grvl/component/SwitchButton.h>

namespace grvl {

    SwitchButton::SwitchButton()
        : AbstractButton()
    {
        BackgroundColor = COLOR_ARGB8888_LIGHTGRAY;
    }

    SwitchButton::SwitchButton(int32_t x, int32_t y, int32_t width, int32_t height)
        : AbstractButton(x, y, width, height)
    {
        BackgroundColor = COLOR_ARGB8888_LIGHTGRAY;
    }

    SwitchButton::SwitchButton(const SwitchButton& other)
        : AbstractButton(other)
        , switchState { other.switchState }
        , previousSwitchState { other.previousSwitchState }
        , onSwitchON { other.onSwitchON }
        , onSwitchOFF { other.onSwitchOFF }
        , stateIndicatorWidth { other.stateIndicatorWidth }
        , stateIndicatorHeight { other.stateIndicatorHeight }
        , stateIndicatorArcRadius { other.stateIndicatorArcRadius }
    {
        onSwitchON.SetSenderPointer(this);
        onSwitchOFF.SetSenderPointer(this);
    }

    SwitchButton& SwitchButton::operator=(const SwitchButton& other)
    {
        if(this == &other) {
            return *this;
        }

        AbstractButton::operator=(other);

        switchState = other.switchState;
        previousSwitchState = other.previousSwitchState;
        onSwitchON = other.onSwitchON;
        onSwitchOFF = other.onSwitchOFF;
        stateIndicatorWidth = other.stateIndicatorWidth;
        stateIndicatorHeight = other.stateIndicatorHeight;
        stateIndicatorArcRadius = other.stateIndicatorArcRadius;

        onSwitchON.SetSenderPointer(this);
        onSwitchOFF.SetSenderPointer(this);

        return *this;
    }

    SwitchButton::~SwitchButton() { };

    Component* SwitchButton::Clone() const
    {
        return new SwitchButton(*this);
    }

    void SwitchButton::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        if(rastState == nullptr) {
            rastState = compositor.CreateState(ParentRenderX + X, ParentRenderY + Y, Width, Height,
                                               compositor.GetMainFormat());
            Redraw(rastState->GetRasterizer(), 0, 0);
        }

        rastState->SetPosition(ParentRenderX + X, ParentRenderY + Y);
        compositor.Enqueue(*rastState);
    }

    void SwitchButton::Redraw(Painter& rasterizer, int32_t x, int32_t y)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        // Late image assignment
        if(Height + Width <= 0 && !ButtonImage.IsEmpty()) {
            Height = ButtonImage.GetHeight();
            Width = ButtonImage.GetWidth();
        }

        if(switchState) {
            DrawActiveState(rasterizer, x, y, Width, Height);
        } else {
            DrawInactiveState(rasterizer, x, y, Width, Height);
        }

        DrawBorderIfNecessary(rasterizer, x, y, Width, Height);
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

    void SwitchButton::OnPress()
    {
        previousSwitchState = switchState;
        Component::OnPress();
    }

    void SwitchButton::OnRelease()
    {
        if(previousSwitchState != switchState) {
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

        if(previousSwitchState == switchState) {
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

        result->InitFromXML(xml);
        static constexpr auto defaultTextColor = 0xFFFFFFFF;

        if(auto image = xml.Attribute("image").ElseStyle()) {
            const std::string id = image.Get();
            result->SetImage(Image());
            man.BindImageContentToImage(id.c_str(), result->GetImagePointer());
        }

        if((result->GetWidth() + result->GetHeight()) <= 0 && !result->GetImagePointer()->IsEmpty()) {
            result->SetSize(result->GetImagePointer()->GetWidth(), result->GetImagePointer()->GetHeight());
        }

        result->SetOnSwitchONEvent(man.GetOrCreateCallback(xml.Attribute("onSwitchON").ParseCallback().GetOr({})));
        result->SetOnSwitchOFFEvent(man.GetOrCreateCallback(xml.Attribute("onSwitchOFF").ParseCallback().GetOr({})));
        result->SetOnLongPressEvent(man.GetOrCreateCallback(xml.Attribute("onLongPress").ParseCallback().GetOr({})));
        result->SetOnLongPressRepeatEvent(man.GetOrCreateCallback(xml.Attribute("onLongPressRepeat").ParseCallback().GetOr({})));

        result->SetStateIndicatorWidth(xml.Attribute("stateIndicatorWidth").ElseStyle().Parse<int32_t>().GetOr(result->GetHeight()));
        result->SetStateIndicatorHeight(xml.Attribute("stateIndicatorHeight").ElseStyle().Parse<int32_t>().GetOr(result->GetHeight()));
        result->SetStateIndicatorArcRadius(xml.Attribute("stateIndicatorArcRadius").ElseStyle().Parse<int32_t>().GetOr(result->GetBorderArcRadius()));

        result->SetSwitchState(xml.Attribute("state").ElseStyle().Parse<bool>().GetOr(false));

        return result;
    }

    Touch::TouchResponse SwitchButton::ProcessMove(int32_t StartX, int32_t StartY, int32_t DeltaX, int32_t DeltaY)
    {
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
        AbstractButton::PopulateJavaScriptObject(jsObjectBuilder);
        jsObjectBuilder.AddProperty("switchState", SwitchButton::JSGetSwitchStateWrapper, SwitchButton::JSSetSwitchStateWrapper);
    }

} /* namespace grvl */
