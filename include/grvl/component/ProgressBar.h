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

#ifndef GRVL_PROGRESSBAR_H_
#define GRVL_PROGRESSBAR_H_

#include <grvl/Misc.h>
#include <grvl/Painter.h>
#include <grvl/Transition.h>
#include <grvl/component/Component.h>
#include <grvl/render/RasterizerState.h>

namespace grvl {
    class Manager;

    /// Rectangle progress bar widget.
    ///
    /// XML parameters:
    /// * id                      - widget identifier
    /// * x                       - widget position on x axis in pixels
    /// * y                       - widget position on y axis in pixels
    /// * width                   - widget width in pixels
    /// * height                  - widget height in pixels
    /// * visible                 - indicates if the widget is visible
    ///
    /// * progressBarColor        - progress bar color (default: transparent)
    /// * backgroundColor         - background color (default: transparent)
    ///
    class ProgressBar : public Component {
    public:
        static constexpr const char* name = "ProgressBar";
        ProgressBar()
            : Component()
        {
        }

        ProgressBar(int32_t x, int32_t y, int32_t width, int32_t height)
            : Component(x, y, width, height)
        {
        }

        /// Sets the progress (0 - 100). With a transition time (the
        /// transitionTime attribute, in milliseconds), the bar glides from
        /// the value shown to the new one.
        void SetProgressValue(float value);

        /// @return Progress set (0 - 100), possibly still gliding to it.
        float GetProgressValue() const;

        void SetTransitionTime(uint32_t milliseconds) { TransitionTime = milliseconds; }
        uint32_t GetTransitionTime() const { return TransitionTime; }

        static ProgressBar* BuildFromXML(XmlElement xml);

        void Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY) override;
        void Redraw(Painter& rasterizer, int32_t x, int32_t y) override;

        void PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder) override;

        GENERATE_DUK_FLOAT_GETTER(ProgressBar, ProgressValue, GetProgressValue)
        GENERATE_DUK_FLOAT_SETTER(ProgressBar, ProgressValue, SetProgressValue)

    protected:
        // value shown, gliding to the one set
        Transition ProgressValue { 0.0f, Transition::EaseOut };
        uint32_t TransitionTime { 0 };
        // the value shown on rastState: it is drawn again when the one shown changes
        float drawnProgress { -1.0f };

        void InvalidateState() override;

        DelOnCopy<RasterizerState> rastState;

        void CollectColorProperties(std::vector<ColorProperty>& properties) const override;
    };

} /* namespace grvl */

#endif /* GRVL_PROGRESSBAR_H_ */
