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

#ifndef GRVL_CLOCK_H_
#define GRVL_CLOCK_H_

#include <grvl/Font.h>
#include <grvl/component/Label.h>

#include <time.h>

namespace grvl {
    class Manager;

    /// Widget displaying current time.
    ///
    /// XML parameters:
    /// * id                    - widget identifier
    /// * x                     - widget position on x axis in pixels
    /// * y                     - widget position on y axis in pixels
    /// * width                 - widget width in pixels
    /// * height                - widget height in pixels
    /// * visible               - indicates if the widget is visible
    ///
    /// * foregroundColor       - text color (default: black)
    /// * backgroundColor       - background color (default: transparent)
    /// * font                  - text font (default: normal)
    /// * alignment             - horizontal text alignment (default: centered)
    /// * format                - time format in strftime notation (default: %H:%M)
    ///
    /// XML events:
    /// * onClick               - event invoked when touch is released, but only when it has not left widget boundaries
    ///                           since pressing
    /// * onPress               - event invoked when touch is detected within widget boundaries
    /// * onRelease             - event invoked when touch is released within widget boundaries
    ///                           or when it leaves the boundaries
    ///
    class Clock : public Label {
    public:
        static constexpr const char* name = "Clock";
        Clock()
            : Label()
            , isRunning(false)
            , lastCurrentTime(0)
        {
        }

        Clock(int32_t x, int32_t y, int32_t width, int32_t height)
            : Label(x, y, width, height)
            , isRunning(false)
            , lastCurrentTime(0)
        {
        }

        Clock(int32_t x, int32_t y, int32_t width, int32_t height, HorizontalAlignment alignment)
            : Label(x, y, width, height, "", alignment)
            , isRunning(false)
            , lastCurrentTime(0)
        {
        }

        static Clock* BuildFromXML(XmlElement xml);

        void Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY) override;
        void Redraw(Painter& rasterizer, int32_t x, int32_t y) override;

        void SetTimeFormat(const char* fmt);

        void Start();
        void Stop();
        bool IsRunning() const;

        void PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder) override;

        GENERATE_DUK_MEMBER_FUNCTION(Clock, Start)
        GENERATE_DUK_MEMBER_FUNCTION(Clock, Stop)
        GENERATE_DUK_BOOLEAN_GETTER(Clock, IsRunning, IsRunning)

    private:
        bool isRunning;
        std::string format = "%H:%M";
        time_t lastCurrentTime;
        static const int bufferSize = 80;

        void UpdateTime();

    protected:
        void CollectColorProperties(std::vector<ColorProperty>& properties) const override;
    };

} /* namespace grvl */

#endif /* GRVL_CLOCK_H_ */
