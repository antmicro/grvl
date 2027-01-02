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

#ifndef GRVL_CONTAINER_H_
#define GRVL_CONTAINER_H_

#include <grvl/Painter.h>
#include <grvl/component/Component.h>
#include <grvl/component/Image.h>

#include <vector>

namespace grvl {
    class Manager;

    /// Represents base container class for panel and pop-up window.
    class Container : public Component {
    public:
        Container() = default;

        Container(int32_t x, int32_t y, int32_t width, int32_t height)
            : Component(x, y, width, height)
        {
        }

        Container(const Container& other);
        Container& operator=(const Container& other);

        virtual ~Container();

        virtual void CheckPlacement();
        void ReleaseDrawings() override;
        void SetBackgroundImage(Image* image);

        std::vector<Component*>& GetElements();
        Component* GetElement(const char* id);
        Component* GetElementByIndex(int index);
        bool HasElement(const char* ComponentID);
        virtual void AddElement(Component* el);
        virtual void RemoveElement(const char* elementId);

        /// Moves a child to another place in the order of drawing, 0 is the bottom one.
        void MoveElement(Component* element, size_t index);

        void SetIsFocused(bool value) override;
        bool IsSelection() const { return isSelection; }
        virtual void SetAsSelection(bool value);
        virtual bool SetCurrentlySelectedItem(const char* elementId);
        virtual void SetCurrentlySelectedComponent(Component* component);
        virtual void ClearSelection();

        /// Sets whether the container keeps touches and pointer events from what is below it, also where it has no child.
        ///
        /// @remark
        /// By default they go through there, so a container can be used only to group its children. Use it for a menu
        /// or a dialog over other components. A scroll view always gets the touches of its area.
        void SetBlocksTouch(bool value) { blocksTouch = value; }
        bool BlocksTouch() const { return blocksTouch; }

        Touch::TouchResponse ProcessTouch(const Touch& tp, int32_t ParentX, int32_t ParentY, int32_t modificator = 0) override;

        bool FindPointerPath(int32_t x, int32_t y, std::vector<Component*>& path) override;

        void PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder) override;
        GENERATE_DUK_BOOLEAN_GETTER(Container, BlocksTouch, BlocksTouch)
        GENERATE_DUK_BOOLEAN_SETTER(Container, BlocksTouch, SetBlocksTouch)

        static duk_ret_t JSGetElementByIdWrapper(duk_context* ctx);
        static duk_ret_t JSGetElementByIndexWrapper(duk_context* ctx);
        static duk_ret_t JSHasElementWrapper(duk_context* ctx);
        static duk_ret_t JSAddElementWrapper(duk_context* ctx);
        static duk_ret_t JSRemoveElementWrapper(duk_context* ctx);
        static duk_ret_t JSSetCurrentlySelectedItemWrapper(duk_context* ctx);
        static duk_ret_t JSGetNumberOfComponentsWrapper(duk_context* ctx);

    protected:
        std::vector<Component*> Elements;
        Image* BackgroundImage { nullptr };
        Component* lastActiveChild { nullptr };
        bool childDropped { false };

        bool isSelection { false };
        bool blocksTouch { false };

        virtual void InitFromXML(XmlElement xml) override;

        virtual Component* TryToGetElementFromChildContainer(Component* possible_container, const char* searched_component_id);

        /// Finds the topmost child under the pointer, x and y are in the coordinates of the children.
        bool FindPointerPathInChildren(int32_t x, int32_t y, std::vector<Component*>& path);

        /// Has to be called for each child added to Elements.
        void SetAsParentOf(Component* element) { element->parent = this; }

        virtual void copyComponents(const std::vector<Component*>& other);
        virtual void deleteContainerComponents();
    };

} /* namespace grvl */

#endif /* GRVL_CONTAINER_H_ */
