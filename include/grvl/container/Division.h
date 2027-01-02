// Copyright 2014-2025 Antmicro <antmicro.com>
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

#ifndef GRVL_DIVISION_H_
#define GRVL_DIVISION_H_

#include <grvl/container/Container.h>
#include <grvl/impl/Element.h>
#include <grvl/render/RasterizerState.h>

namespace grvl {
    class Manager;

    class Division : public Container {

    public:
        static constexpr const char* name = "Division";
        Division() = default;

        Division(int32_t x, int32_t y, int32_t width, int32_t height)
            : Container { x, y, width, height }
        {
        }

        Component* Clone() const override;

        static Division* BuildFromXML(XmlElement xml);

        virtual void Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY) override;
        virtual void Redraw(Painter& painter, int32_t x, int32_t y) override;

    protected:
        void InvalidateState() override;

    private:
        DelOnCopy<RasterizerState> bgRastState;

        /// A tall box in parts: its middle has only two colors, thus it does not need a picture of all of it.
        struct BackgroundParts {
            DelOnCopy<RasterizerState> top, bottom, fill, left, right;
            /// Height of the top and the bottom part, the rest is the middle
            int32_t endHeight { 0 };
            /// Height of the pictures of the ends: both ends, and a line of the middle
            int32_t pictureHeight { 0 };
        };
        DelOnCopy<BackgroundParts> bgParts;

        void CreateBackgroundParts(Compositor& compositor);
        void DrawBackgroundParts(Compositor& compositor, int32_t RenderX, int32_t RenderY);
        std::unique_ptr<RasterizerState> CreateBackgroundPicture(Compositor& compositor, int32_t height);
        void DrawBackgroundItems(Compositor& compositor, int32_t RenderX, int32_t RenderY);
        void DrawChildrenComponents(Compositor& compositor, int32_t RenderX, int32_t RenderY);
        void DrawChildComponent(Component* component, Compositor& compositor, int32_t RenderX, int32_t RenderY);
    };

} /* namespace grvl */

#endif /* GRVL_DIVISION_H_ */
