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
#include <grvl/container/Popup.h>
#include <grvl/render/Compositor.h>
#include <grvl/render/RasterizerState.h>

namespace grvl {

    Popup::~Popup()
    {
        delete Message;
    }

    Popup& Popup::operator=(const Popup& Obj)
    {
        if(this == &Obj) {
            return *this;
        }

        Container::operator=(Obj);

        if(Message != NULL) {
            delete Message;
        }
        Message = new Label(*Obj.Message);

        PopupTimestamp = Obj.PopupTimestamp;

        return *this;
    }

    void Popup::SetMessage(const char* message)
    {
        if(Message) {
            Message->SetText(message);
        }
    }

    Label* Popup::GetMessagePointer()
    {
        return Message;
    }

    // TODO: shouldn't popup be just a screen? i see duplicate code here
    Popup* Popup::BuildFromXML(XmlElement xml)
    {
        Popup* parent = new Popup();

        parent->InitFromXML(xml);

        if(parent->GetMessagePointer()) {
            parent->GetMessagePointer()->SetBackgroundColor(parent->GetBackgroundColor());
        }

        for(XmlElement child : xml) {
            if(Component* element = component_from_xml(child)) {
                parent->AddElement(element);
            }
        }

        return parent;
    }

    void Popup::InvalidateState()
    {
        Container::InvalidateState();
        backgroundState = nullptr;
    }

    void Popup::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        int32_t renderX = ParentRenderX + X;
        int32_t renderY = ParentRenderY + Y;

        compositor.EnqueueDrawingBound({ renderX, renderY, renderX + Width, renderY + Height });

        if(BackgroundImage) {
            BackgroundImage->Draw(compositor, renderX, renderY);
        } else if((BackgroundColor & 0xFF000000U) != 0) {
            if(backgroundState == nullptr) {
                backgroundState = compositor.CreateState(renderX, renderY, Width, Height, BackgroundColor);
            }
            backgroundState->SetPosition(renderX, renderY);
            compositor.Enqueue(*backgroundState);
        }

        for(uint32_t i = 0; i < Elements.size(); i++) {
            Elements[i]->Render(compositor, renderX, renderY);
        }

        if(Message) {
            Message->Render(compositor, renderX, renderY);
        }

        compositor.EnqueueDrawingBoundPop();
    }

    void Popup::Redraw(Painter& painter, int32_t x, int32_t y)
    {
        Log(ERROR, "Popup::Redraw is not implemented. You probably wanted to use ::Draw instead.");
    }

    void Popup::SetMessagePointer(Label* message)
    {
        Message = message;
    }

    void Popup::SetTimestamp(uint64_t currentTimestamp)
    {
        PopupTimestamp = currentTimestamp;
    }

    uint64_t Popup::GetTimetamp() const
    {
        return PopupTimestamp;
    }

} /* namespace grvl */
