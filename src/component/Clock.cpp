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
#include <grvl/component/Clock.h>

namespace grvl {

    void Clock::Start()
    {
        isRunning = true;
    }

    void Clock::Stop()
    {
        isRunning = false;
    }

    bool Clock::IsRunning() const
    {
        return isRunning;
    }

    Clock* Clock::BuildFromXML(XmlElement xml)
    {
        Manager& man = Manager::GetInstance();

        Clock* result = new Clock();
        result->InitFromXML(xml);

        result->SetText("");

        result->SetTextColor(result->GetForegroundColor());
        result->SetTextFont(man.GetFontPointer(xml.Attribute("font").ElseStyle().GetOr("normal")));
        result->SetHorizontalAlignment(xml.Attribute("alignment").ElseStyle().ParseEnum(HORIZONTAL_ALIGNMENT_ENUM).GetOr(HorizontalAlignment::Center));
        result->SetVisible(xml.Attribute("visible").ElseStyle().Parse<bool>().GetOr(true));

        if(auto format = xml.Attribute("format").ElseStyle()) {
            result->SetTimeFormat(format.Get());
        }

        result->SetOnClickEvent(man.GetOrCreateCallback(xml.Attribute("onClick").ParseCallback().GetOr({})));
        result->SetOnReleaseEvent(man.GetOrCreateCallback(xml.Attribute("onRelease").ParseCallback().GetOr({})));
        result->SetOnPressEvent(man.GetOrCreateCallback(xml.Attribute("onPress").ParseCallback().GetOr({})));

        result->Start();

        return result;
    }

    void Clock::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        UpdateTime();
        Label::Draw(compositor, ParentRenderX, ParentRenderY);
    }

    void Clock::Redraw(Painter& rasterizer, int32_t x, int32_t y)
    {
        UpdateTime();
        Label::Redraw(rasterizer, x, y);
    }

    void Clock::SetTimeFormat(const char* fmt)
    {
        if(!fmt) {
            fmt = "%H:%M";
        }

        format = fmt;
    }

    void Clock::PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder)
    {
        Label::PopulateJavaScriptObject(jsObjectBuilder);
        jsObjectBuilder.AddProperty("isRunning", Clock::JSGetIsRunningWrapper);
        jsObjectBuilder.AttachMemberFunction("Start", Clock::JSStartWrapper);
        jsObjectBuilder.AttachMemberFunction("Stop", Clock::JSStopWrapper);
    }

    void Clock::CollectColorProperties(std::vector<ColorProperty>& properties) const
    {
        Label::CollectColorProperties(properties);
        // see BuildFromXML()
        for(ColorProperty& property : properties) {
            if(std::string_view { property.name } == "textColor") {
                property.fallback = "foregroundColor";
            }
        }
    }

    void Clock::UpdateTime()
    {
        if(isRunning) {
            time_t current_time;
            current_time = time(NULL);
            if(lastCurrentTime != current_time) {
                char buf[bufferSize];
                strftime(buf, bufferSize, format.c_str(), localtime(&current_time));
                SetText(buf);
                lastCurrentTime = current_time;
            }
        }
    }

} /* namespace grvl */
