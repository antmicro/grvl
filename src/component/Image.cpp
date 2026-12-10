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

#include <grvl/JSEngine.h>
#include <grvl/Manager.h>
#include <grvl/Painter.h>
#include <grvl/component/Image.h>
#include <grvl/grvl.h>
#include <grvl/render/Compositor.h>

namespace grvl {
    Component* Image::Clone() const
    {
        return new Image(*this);
    }

    static uint64_t Now()
    {
        return grvl::Callbacks()->get_timestamp();
    }

    void Image::SetActiveFrame(uint32_t activeFrame)
    {
        ImageContent* content = GetContent();
        if(content && activeFrame < content->GetNumberOfFrames()) {
            ActiveFrame = activeFrame;
            AnimationAnchored = false;
        }
    }

    uint32_t Image::GetActiveFrame() const
    {
        return ActiveFrame;
    }

    void Image::SetAnimationEnabled(bool enabled)
    {
        AnimationEnabled = enabled;
        AnimationAnchored = false;
    }

    bool Image::IsAnimationEnabled() const
    {
        return AnimationEnabled && HasContent() && Delegate->Get()->IsAnimated();
    }

    void Image::SetAnimationLoop(bool loop)
    {
        AnimationLoop = loop;
    }

    bool Image::IsAnimationLoopEnabled() const
    {
        return AnimationLoop;
    }

    void Image::RestartAnimation(uint32_t delay)
    {
        ActiveFrame = 0;
        AnimationEnabled = true;
        AnimationStart = Now() + delay;
        AnimationAnchored = true;
    }

    void Image::updateAnimation()
    {
        if(!IsAnimationEnabled()) {
            return;
        }

        const ImageContent* content = Delegate->Get();
        const uint64_t now = Now();
        if(!AnimationAnchored) {
            AnimationStart = now - content->GetFrameStart(ActiveFrame);
            AnimationAnchored = true;
        }
        if(now < AnimationStart) {
            return; // delayed, not started yet
        }

        bool over = false;
        ActiveFrame = content->GetFrameAt(now - AnimationStart, AnimationLoop, &over);
        if(over) {
            AnimationEnabled = false;
        }
    }

    Image* Image::BuildFromXML(XmlElement xml)
    {
        Manager& man = Manager::GetInstance();
        Image* result = new Image();
        result->InitFromXML(xml);

        if(auto contentId = xml.Attribute("contentId").ElseStyle()) {
            std::string name = contentId.GetOr("");
            man.BindImageContentToImage(name.c_str(), result);
        }
        result->SetAnimationEnabled(xml.Attribute("animationEnabled").Parse<bool>().GetOr(true));
        result->SetAnimationLoop(xml.Attribute("animationLoop").Parse<bool>().GetOr(true));
        return result;
    }

    void Image::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible)
            return;

        ImageContent* content = GetContent();
        if(content == nullptr)
            return;

        int w = content->GetWidth();
        int h = content->GetHeight();
        SetSize(w, h);

        if(w <= 0 || h <= 0) {
            return;
        }

        int32_t RenderX = ParentRenderX + X;
        int32_t RenderY = ParentRenderY + Y;

        updateAnimation();
        if(IsAnimationEnabled()) {
            compositor.InhibitInactivityThrottling();
        }

        rastState = compositor.CreateState(RenderX, RenderY, *content, ActiveFrame);
        compositor.Enqueue(*rastState);
    }

    void Image::Redraw(Painter& painter, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible) {
            return;
        }

        const ImageContent* content = GetContent();
        if(content == nullptr) {
            return;
        }

        SetSize(content->GetWidth(), content->GetHeight());
        if(GetWidth() == 0 || GetHeight() == 0) {
            return;
        }

        painter.DrawImage(ParentRenderX + X, ParentRenderY + Y, content, ActiveFrame);

        updateAnimation();
    }

    bool Image::IsEmpty() const
    {
        const ImageContent* content = GetContent();
        return !content || content->IsEmpty();
    }

    void Image::RemoveDelegate()
    {
        Width = 0;
        Height = 0;
        Delegate = nullptr;
    }

    void Image::ReplaceDelegate(const std::shared_ptr<ImageDelegate>& delegate)
    {
        if(Delegate == delegate) {
            return;
        }

        RemoveDelegate();

        ActiveFrame = 0;
        AnimationAnchored = false;
        Delegate = delegate;
    }

    void Image::PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder)
    {
        Component::PopulateJavaScriptObject(jsObjectBuilder);

        jsObjectBuilder
            .AddProperty("activeFrame", Image::JSGetActiveFrameWrapper, Image::JSSetActiveFrameWrapper)
            .AddProperty("animationEnabled", Image::JSGetAnimationEnabledWrapper, Image::JSSetAnimationEnabledWrapper)
            .AddProperty("animationLoop", Image::JSGetAnimationLoopWrapper, Image::JSSetAnimationLoopWrapper)
            .AttachMemberFunction("RestartAnimation", Image::JSRestartAnimationWrapper, 1);
    }

    duk_ret_t Image::JSRestartAnimationWrapper(duk_context* ctx)
    {
        duk_push_this(ctx);
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);

        auto* image = static_cast<Image*>(duk_to_pointer(ctx, -1));

        if(image) {
            image->RestartAnimation(duk_is_number(ctx, 0) ? duk_to_uint32(ctx, 0) : 0);
        }

        return JSEngine::NO_RETURN_VALUE;
    }

} /* namespace grvl */
