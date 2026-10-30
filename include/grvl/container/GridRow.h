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

#ifndef GRVL_GRIDROW_H_
#define GRVL_GRIDROW_H_

#include <grvl/Misc.h>
#include <grvl/Painter.h>
#include <grvl/container/Container.h>

namespace grvl {
    class RasterizerState;
    class Compositor;

    /// Widget representing single row of a grid displayed by GridRow.
    /// The widget can contain buttons only.
    class GridRow : public Container {
    public:
        static constexpr const char* name = "GridRow";
        GridRow();
        GridRow(int32_t x, int32_t y, int32_t width, int32_t height);
        GridRow(const GridRow& other);
        GridRow& operator=(const GridRow& other);
        ~GridRow();

        Component* Clone() const override;

        void AddElement(Component* item) override;

        void SetSize(int32_t width, int32_t height) override;

        void Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY) override;
        void Redraw(Painter& painter, int32_t x, int32_t y) override;

        static GridRow* BuildFromXML(XmlElement xml);

        void SetElementWidth(int32_t elementWidth);
        void SetHorizontalOffset(int32_t horizontalOffset);

    protected:
        int32_t ElementWidth { 0 };
        int32_t HorizontalOffset { 0 };
        bool ignoreTouchModificator { false };
        DelOnCopy<RasterizerState> backgroundState;

        void ReorderElements();
    };

} /* namespace grvl */

#endif /* GRVL_GRIDROW_H_ */
