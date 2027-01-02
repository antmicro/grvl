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

#ifndef GRVL_COMPONENT_H_
#define GRVL_COMPONENT_H_

#include <grvl/Border.h>
#include <grvl/Definitions.h>
#include <grvl/Event.h>
#include <grvl/JSObjectBuilder.h>
#include <grvl/Painter.h>
#include <grvl/Pointer.h>
#include <grvl/Touch.h>
#include <grvl/Transition.h>
#include <grvl/impl/Element.h>
#include <grvl/impl/Shadow.h>

#include <duktape.h>

#include <array>
#include <memory>
#include <optional>
#include <stdint.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace grvl {
    class Compositor;

#define GENERATE_DUK_GETTER(class, property_name, getter_func_name, duk_push_func_name) \
    static duk_ret_t JSGet##property_name##Wrapper(duk_context* ctx)                    \
    {                                                                                   \
        duk_push_this(ctx);                                                             \
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);                   \
        class* component = static_cast<class*>(duk_to_pointer(ctx, -1));                \
        if(component) {                                                                 \
            duk_push_func_name(ctx, component->getter_func_name());                     \
            return 1;                                                                   \
        }                                                                               \
                                                                                        \
        return 0;                                                                       \
    }

#define GENERATE_DUK_SETTER(class, property_name, setter_func_name, duk_get_func_name) \
    static duk_ret_t JSSet##property_name##Wrapper(duk_context* ctx)                   \
    {                                                                                  \
        duk_push_this(ctx);                                                            \
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);                  \
        class* component = static_cast<class*>(duk_to_pointer(ctx, -1));               \
        if(component) {                                                                \
            component->setter_func_name(duk_get_func_name(ctx, 0));                    \
        }                                                                              \
                                                                                       \
        return 0;                                                                      \
    }

#define GENERATE_DUK_STRING_GETTER(class, property_name, getter_func_name) GENERATE_DUK_GETTER(class, property_name, getter_func_name, duk_push_string)
#define GENERATE_DUK_STRING_SETTER(class, property_name, setter_func_name) GENERATE_DUK_SETTER(class, property_name, setter_func_name, duk_to_string)
#define GENERATE_DUK_INT_GETTER(class, property_name, getter_func_name) GENERATE_DUK_GETTER(class, property_name, getter_func_name, duk_push_int)
#define GENERATE_DUK_INT_SETTER(class, property_name, setter_func_name) GENERATE_DUK_SETTER(class, property_name, setter_func_name, duk_to_int)
#define GENERATE_DUK_UNSIGNED_INT_GETTER(class, property_name, getter_func_name) GENERATE_DUK_GETTER(class, property_name, getter_func_name, duk_push_uint)
#define GENERATE_DUK_UNSIGNED_INT_SETTER(class, property_name, setter_func_name) GENERATE_DUK_SETTER(class, property_name, setter_func_name, duk_to_uint)
/// Setter of a color, that also takes the name of a palette color: "@<name>". The property has to be one of
/// CollectColorProperties().
#define GENERATE_DUK_COLOR_SETTER(class, property_name, setter_func_name)                      \
    static duk_ret_t JSSet##property_name##Wrapper(duk_context* ctx)                           \
    {                                                                                          \
        duk_push_this(ctx);                                                                    \
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);                          \
        class* component = static_cast<class*>(duk_to_pointer(ctx, -1));                       \
        if(component && !component->BindColorFromJS(#property_name, duk_get_string(ctx, 0))) { \
            component->setter_func_name(duk_to_uint(ctx, 0));                                  \
        }                                                                                      \
                                                                                               \
        return 0;                                                                              \
    }
#define GENERATE_DUK_BOOLEAN_GETTER(class, property_name, getter_func_name) GENERATE_DUK_GETTER(class, property_name, getter_func_name, duk_push_boolean)
#define GENERATE_DUK_BOOLEAN_SETTER(class, property_name, setter_func_name) GENERATE_DUK_SETTER(class, property_name, setter_func_name, duk_to_boolean)
#define GENERATE_DUK_FLOAT_GETTER(class, property_name, getter_func_name) GENERATE_DUK_GETTER(class, property_name, getter_func_name, duk_push_number)
#define GENERATE_DUK_FLOAT_SETTER(class, property_name, setter_func_name) GENERATE_DUK_SETTER(class, property_name, setter_func_name, duk_to_number)

#define GENERATE_DUK_MEMBER_FUNCTION(class, func_name)                   \
    static duk_ret_t JS##func_name##Wrapper(duk_context* ctx)            \
    {                                                                    \
        duk_push_this(ctx);                                              \
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);    \
        class* component = static_cast<class*>(duk_to_pointer(ctx, -1)); \
        if(component) {                                                  \
            component->func_name();                                      \
        }                                                                \
                                                                         \
        return 0;                                                        \
    }

    class Component;
    class Container;
    using ComponentFactory = Component* (*)(XmlElement xml);

    void register_component_factory(ComponentFactory factory, const char* name);

    template <typename T>
    void register_widget()
    {
        // needed to safely adapt the return type
        static constexpr ComponentFactory factory = [](XmlElement xml) -> Component* {
            return static_cast<Component*>(T::BuildFromXML(xml));
        };

        register_component_factory(factory, T::name);
    }

    Component* component_from_xml(XmlElement xml);
    Component* create_named_component(const char* name, XmlElement xml);

    /// Represents base class for all widgets.
    class Component {
    public:
        enum ComponentState {
            Off = 0,
            On,
            Pressed,
            Released,
            OnAndSelected,
            OffAndSelected
        };

        Component()
            : uniqueID { AssignUniqueID() }
        {
        }

        Component(int32_t x, int32_t y, int32_t width, int32_t height)
            : uniqueID { AssignUniqueID() }
            , X(x)
            , Y(y)
            , Height(height)
            , Width(width)
        {
        }

        Component(const Component& other);
        Component& operator=(const Component& other);

        virtual ~Component();

        virtual Component* Clone() const;

        /// @return The container the component was added to, or NULL.
        Container* GetParent() const { return parent; }

        /// Draws the component above the other ones in its container, it also gets touches before them.
        ///
        /// @remark
        /// For containers that place their children by x and y. In a GridRow the order is the position.
        void BringToFront();
        /// Draws the component below the other ones in its container.
        void SendToBack();

        void SetID(const char* id);
        void SetParentID(const char* id);
        virtual void SetPosition(int32_t x, int32_t y);
        virtual void SetX(int32_t x);
        virtual void SetY(int32_t y);
        virtual void SetSize(int32_t width, int32_t height);
        virtual void SetWidth(int32_t height);
        virtual void SetHeight(int32_t width);

        /// Makes a color follow the palettes of the Manager: it is set now, and again each time the palette changes.
        ///
        /// @param property Name of the color, as in XML, e.g. "backgroundColor".
        /// @param color Name of the color in the palette.
        /// @return Whether the component has such a color.
        bool BindColor(std::string_view property, std::string_view color);

        /// Makes a color keep its value when the palette changes.
        ///
        /// @remark
        /// Setters like SetBackgroundColor() don't do this themselves, the next change of the palette replaces what
        /// they set.
        void UnbindColor(std::string_view property);

        /// Sets component's background color.
        ///
        /// @param color Desired color in ARGB8888 format.
        virtual void SetBackgroundColor(uint32_t color);
        virtual void SetForegroundColor(uint32_t color);

        /// Sets component's border color.
        ///
        /// @param color Desired color in ARGB8888 format.
        virtual void SetBorderColor(uint32_t color);
        virtual void SetActiveBorderColor(uint32_t color);

        uint32_t GetBorderColor() const { return BorderColor; }
        uint32_t GetActiveBorderColor() const { return ActiveBorderColor; }

        virtual void SetBorderType(BorderTypeBits type);
        BorderTypeBits GetBorderType() const { return BorderType; }

        virtual void SetBorderArcRadius(uint32_t radius);
        uint32_t GetBorderArcRadius() const { return BorderArcRadius; }

        /// Sets how high the component is above what is under it, which gives it a shadow, 0 for none and at
        /// most 100. Material Design uses 1 for a card and 3 to 5 for menus and dialogs.
        ///
        /// @remark
        /// The shadow has the corners of the border (borderType "box" and borderArcRadius), and is around the
        /// component: a container clips that of its children to its own area. It gets no touches, and is not a
        /// part of the size.
        void SetElevation(int32_t elevation);
        int32_t GetElevation() const { return shadow ? shadow->elevation : 0; }

        /// Sets the color of the shadow in ARGB8888 format, black by default.
        void SetShadowColor(uint32_t color);
        uint32_t GetShadowColor() const { return shadow ? shadow->color : COLOR_ARGB8888_BLACK; }

        /// Sets component's background color when pressed.
        ///
        /// @param color Desired color in ARGB8888 format.
        virtual void SetActiveBackgroundColor(uint32_t color);
        virtual void SetActiveForegroundColor(uint32_t color);
        void SetState(ComponentState state);
        virtual void SetVisible(bool state);

        /// Frees what is kept of the drawn component, and of those inside of it. The next frame draws them again
        /// if they are visible. Called when a component gets hidden.
        virtual void ReleaseDrawings() { InvalidateState(); }

        const char* GetID();
        const char* GetParentID();
        int32_t GetX() const;
        int32_t GetY() const;
        int32_t GetWidth() const;
        int32_t GetHeight() const;
        uint32_t GetBackgroundColor() const;
        uint32_t GetForegroundColor() const;
        uint32_t GetActiveBackgroundColor() const;
        uint32_t GetActiveForegroundColor() const;
        virtual uint32_t GetCurrentBackgroundColor();
        virtual uint32_t GetCurrentForegroundColor();
        ComponentState GetState();
        bool IsVisible() const;

        virtual void Hide();
        virtual void Show();

        virtual void PrepareContent(ContentManager* contentManager) { }
        virtual void CancelPreparingContent(ContentManager* contentManager) { }

        virtual void OnPress();
        virtual void OnRelease();
        virtual void OnClick();

        /// Called when the pointer comes over the component, or leaves it. Don't delete components in it.
        virtual void OnHoverChange(bool hovered) { }

        void SetOnPressEvent(const Event& event);
        void SetOnReleaseEvent(const Event& event);
        void SetOnClickEvent(const Event& event);
        void SetOnLongPressEvent(const Event& event);
        void SetOnLongPressRepeatEvent(const Event& event);

        /// Sets the event triggered when the pointer does something with the component.
        ///
        /// Enter and Leave are sent to each component under the pointer, also to the containers of the topmost one.
        /// The other ones only to the topmost component that has an event of the type.
        void SetPointerEvent(PointerEventType type, const Event& event);
        bool HasPointerEvent(PointerEventType type) const;

        /// Sets whether the component gets touches and pointer events.
        ///
        /// @remark
        /// If not, what is below it gets them, as if the component and everything in it was not there. Use it for a
        /// label or an image on top of a button.
        void SetInteractive(bool value) { interactive = value; }
        bool IsInteractive() const { return interactive; }

        /// Sets whether the component can be dragged: it follows a touch that starts on it, or the left button of a
        /// mouse. Setting its position while it is dragged moves it there, and it follows from there on.
        ///
        /// @remark
        /// A container is dragged by the parts where no child takes the touch, e.g. by labels that are not
        /// interactive. A component that was dragged gets no click. For containers that place their children by x
        /// and y. Scroll views and custom views can not be dragged.
        void SetDraggable(bool value);
        bool IsDraggable() const { return dragging && dragging->enabled; }
        /// @return Whether the component is being dragged now.
        bool IsDragged() const { return dragging && dragging->active; }

        /// Limits of the position of a component while it is dragged.
        enum class DragLimit {
            MinX,
            MaxX,
            MinY,
            MaxY,
            Count
        };

        /// Sets a limit of the position in the container, e.g. the same minimum and maximum of x to drag only up and
        /// down. Without a limit the component stays inside of its container. If it is larger than that, its edges
        /// can't come inside, which is for panning.
        void SetDragLimit(DragLimit limit, std::optional<int32_t> value);
        int32_t GetDragLimit(DragLimit limit) const;

        enum class DragEvent {
            Start,
            Move,
            End,
            Count
        };

        void SetDragEvent(DragEvent type, const Event& event);

        /// Finds what is under the pointer, by the same rules as for a touch: a container without a child at the
        /// point lets the pointer through to what is below it, unless it has a pointer event itself.
        ///
        /// @param x, y Position in the coordinates of the parent.
        /// @param path Gets this component and the ones inside of it, the innermost one last.
        /// @return Whether the pointer is over the component. If not, the path is left as it was.
        virtual bool FindPointerPath(int32_t x, int32_t y, std::vector<Component*>& path);

        /// Called when the wheel is rotated over the component and nothing inside of it took the rotation.
        ///
        /// @param deltaX, deltaY Rotation, see Pointer.
        /// @return Whether the component scrolled. If not, its container gets the rotation.
        virtual bool ScrollByWheel(float deltaX, float deltaY) { return false; }

        virtual void SetIsFocused(bool value);
        bool IsFocused() const { return isFocused; }

        virtual Touch::TouchResponse ProcessTouch(const Touch& tp, int32_t ParentX, int32_t ParentY, int32_t modificator = 0);
        virtual bool IsTouchPointInObject(int32_t x, int32_t y, int32_t modificator = 0);

        virtual void CheckPlacement();
        virtual void ClearTouch();

        /// Enqueue the component's states to the compositor. Pure, so that a component still written for the
        /// old Draw(Painter&) fails to build instead of silently not being drawn.
        virtual void Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY) = 0;
        virtual void Redraw(Painter& painter, int32_t x, int32_t y) { }

        /// Draws the component with its opacity applied. Containers use this
        /// to draw their children, instead of calling Draw() directly.
        void Render(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY);

        /// Sets the opacity of the component and its children (0.0 -
        /// transparent, 1.0 - opaque), stopping any fade in progress.
        ///
        /// @remark
        /// A component that is not opaque is drawn into a layer as big as the
        /// component and its shadow, blended with what is under it, anything it
        /// draws outside of that is clipped. A transparent component is not drawn at
        /// all, but it is still visible: it gets touch input, set its
        /// visibility to hide it.
        void SetOpacity(float opacity);

        /// @return Current opacity of the component, changing during a fade.
        float GetOpacity() const;

        /// Gradually changes the opacity of the component from its current
        /// opacity to the given one, replacing any fade in progress.
        ///
        /// @param opacity Opacity at the end of the fade.
        /// @param milliseconds Duration of the fade, 0 sets the opacity at once.
        /// @param onEnd Event triggered once the fade is over (not when it is
        ///              replaced by another one or stopped with SetOpacity()).
        /// @param delay Time in milliseconds before the fade starts, the
        ///              opacity stays as it is until then.
        void FadeTo(float opacity, uint32_t milliseconds, const Event& onEnd = {}, uint32_t delay = 0);

        /// Fades the component in, to opaque. See FadeTo().
        void FadeIn(uint32_t milliseconds, const Event& onEnd = {}, uint32_t delay = 0);

        /// Fades the component out, to transparent. See FadeTo().
        void FadeOut(uint32_t milliseconds, const Event& onEnd = {}, uint32_t delay = 0);

        bool IsFading() const { return opacity.IsRunning(); }

        /// Gradually moves the component from its current position to the given one, replacing any move in progress.
        ///
        /// @remark
        /// The position itself changes, so the component gets touches where it is seen. Setting the position stops
        /// the move. For containers that place their children by x and y.
        ///
        /// @param x, y Position at the end.
        /// @param milliseconds Duration of the move, 0 sets the position in the next iteration of the main loop.
        /// @param onEnd Event triggered once the move is over (not when it is replaced by another one or stopped).
        /// @param delay Time in milliseconds before the move starts.
        void MoveTo(int32_t x, int32_t y, uint32_t milliseconds, const Event& onEnd = {}, uint32_t delay = 0);

        bool IsMoving() const { return movement && movement->progress.IsRunning(); }

        void AddMetadata(std::string key, std::string value);
        const char* GetMetadata(const char* key);

        bool CheckSizeValidity(Component* child) const;

        virtual void PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder);

        void PushJSObjectOnStack(duk_context* ctx);

        GENERATE_DUK_MEMBER_FUNCTION(Component, BringToFront)
        GENERATE_DUK_MEMBER_FUNCTION(Component, SendToBack)

        GENERATE_DUK_STRING_GETTER(Component, ID, GetID)
        GENERATE_DUK_STRING_GETTER(Component, ParentID, GetParentID)

        GENERATE_DUK_INT_GETTER(Component, X, GetX)
        GENERATE_DUK_INT_SETTER(Component, X, SetX)

        GENERATE_DUK_INT_GETTER(Component, Y, GetY)
        GENERATE_DUK_INT_SETTER(Component, Y, SetY)

        GENERATE_DUK_INT_GETTER(Component, Width, GetWidth)
        GENERATE_DUK_INT_SETTER(Component, Width, SetWidth)

        GENERATE_DUK_INT_GETTER(Component, Height, GetHeight)
        GENERATE_DUK_INT_SETTER(Component, Height, SetHeight)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Component, ForegroundColor, GetForegroundColor)
        GENERATE_DUK_COLOR_SETTER(Component, ForegroundColor, SetForegroundColor)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Component, ActiveForegroundColor, GetActiveForegroundColor)
        GENERATE_DUK_COLOR_SETTER(Component, ActiveForegroundColor, SetActiveForegroundColor)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Component, BackgroundColor, GetBackgroundColor)
        GENERATE_DUK_COLOR_SETTER(Component, BackgroundColor, SetBackgroundColor)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Component, ActiveBackgroundColor, GetActiveBackgroundColor)
        GENERATE_DUK_COLOR_SETTER(Component, ActiveBackgroundColor, SetActiveBackgroundColor)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Component, BorderColor, GetBorderColor)
        GENERATE_DUK_COLOR_SETTER(Component, BorderColor, SetBorderColor)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Component, ActiveBorderColor, GetActiveBorderColor)
        GENERATE_DUK_COLOR_SETTER(Component, ActiveBorderColor, SetActiveBorderColor)

        GENERATE_DUK_INT_GETTER(Component, Elevation, GetElevation)
        GENERATE_DUK_INT_SETTER(Component, Elevation, SetElevation)

        GENERATE_DUK_UNSIGNED_INT_GETTER(Component, ShadowColor, GetShadowColor)
        GENERATE_DUK_COLOR_SETTER(Component, ShadowColor, SetShadowColor)

        GENERATE_DUK_BOOLEAN_GETTER(Component, Visible, IsVisible)
        GENERATE_DUK_BOOLEAN_SETTER(Component, Visible, SetVisible)

        GENERATE_DUK_BOOLEAN_GETTER(Component, Interactive, IsInteractive)
        GENERATE_DUK_BOOLEAN_SETTER(Component, Interactive, SetInteractive)

        GENERATE_DUK_FLOAT_GETTER(Component, Opacity, GetOpacity)
        GENERATE_DUK_FLOAT_SETTER(Component, Opacity, SetOpacity)

        GENERATE_DUK_BOOLEAN_GETTER(Component, Draggable, IsDraggable)
        GENERATE_DUK_BOOLEAN_SETTER(Component, Draggable, SetDraggable)

        template <DragLimit limit>
        static duk_ret_t JSGetDragLimitWrapper(duk_context* ctx);
        template <DragLimit limit>
        static duk_ret_t JSSetDragLimitWrapper(duk_context* ctx);

        static duk_ret_t JSFadeInWrapper(duk_context* ctx);
        static duk_ret_t JSFadeOutWrapper(duk_context* ctx);
        static duk_ret_t JSFadeToWrapper(duk_context* ctx);
        static duk_ret_t JSMoveToWrapper(duk_context* ctx);

        /// Binds a color if the value is "@<name>", otherwise unbinds it.
        bool BindColorFromJS(const char* property, const char* value);

        static duk_ret_t JSCloneWrapper(duk_context* ctx);
        static duk_ret_t JSAddMetadataWrapper(duk_context* ctx);
        static duk_ret_t JSGetMetadataWrapper(duk_context* ctx);

        std::string_view GetId() const
        {
            return ID;
        }

    protected:
        uint64_t AssignUniqueID();

        inline static uint64_t firstAvailableUniqueID { 0 };
        uint64_t uniqueID { 0 };

        std::string ID {};
        std::string parentID {};

        int32_t X { 0 };
        int32_t Y { 0 };
        int32_t Height { 0 };
        int32_t Width { 0 };

        uint32_t ForegroundColor { COLOR_ARGB8888_GRAY };
        uint32_t ActiveForegroundColor { COLOR_ARGB8888_GRAY };
        uint32_t BackgroundColor { COLOR_ARGB8888_TRANSPARENT };
        uint32_t ActiveBackgroundColor { COLOR_ARGB8888_TRANSPARENT };

        ComponentState State { ComponentState::Off };
        bool isFocused { false };
        Event onPress {};
        Event onRelease {};
        Event onClick {};
        bool touchActive { false };
        bool childDroppedTouch { false };
        Touch::TouchResponse previousResponse { Touch::TouchNotApplicable };
        int64_t TouchActivatedTimestamp { 0 };
        bool longTouchActive { false };
        Event onLongPress {};
        Event onLongPressRepeat {};

        bool Visible { true };
        bool interactive { true };

        Transition opacity { 1.0f };

        std::unordered_map<std::string, std::string> metadata;

        /// Draws the shadow, before Draw(). Override it if Draw() draws the component at another position.
        virtual void DrawShadow(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY);

        virtual void DrawBorderIfNecessary(Painter& painter, int32_t StartX, int32_t StartY, int32_t BorderWidth, int32_t BorderHeight);
        /// @return If DrawBorderIfNecessary() draws something.
        bool IsBorderVisible() const;

        /// @return Color DrawBorderIfNecessary() draws the border in, for the current state.
        virtual uint32_t GetBorderRenderColor() const;

        uint32_t BorderColor { COLOR_ARGB8888_TRANSPARENT };
        uint32_t ActiveBorderColor { COLOR_ARGB8888_TRANSPARENT };
        BorderTypeBits BorderType { BorderTypeBits::NONE };
        uint32_t BorderArcRadius { 0 };

        /// For ProcessTouch(): prepares for a drag, on a press that the component itself takes.
        void PrepareDrag();
        /// For ProcessTouch(): moves the component if it is dragged.
        ///
        /// @return Whether the touch is a drag. If not, it is for something else.
        bool ProcessDrag(const Touch& tp);

        virtual bool ShouldCancelTouchOnMove(int32_t StartX, int32_t StartY, int32_t DeltaX, int32_t DeltaY) const;
        virtual Touch::TouchResponse ProcessMove(int32_t StartX, int32_t StartY, int32_t DeltaX, int32_t DeltaY);
        Touch::TouchResponse OnMoveCase(const Touch& tp, int32_t ParentX, int32_t ParentY);
        /// A color that can be set in XML.
        struct ColorProperty {
            const char* name;
            /// Color used in place of this one if the XML doesn't have it. Has to be before this one in the list.
            const char* fallback;
            void (*set)(Component& component, uint32_t color);
        };

        /// Adds the colors of the component to the list. A component with colors of its own has to override it, or
        /// they won't follow the palette.
        virtual void CollectColorProperties(std::vector<ColorProperty>& properties) const;

        /// For ColorProperty::set, e.g. CallSetter<Label, &Label::SetTextColor>
        template <typename T, void (T::*Setter)(uint32_t)>
        static void CallSetter(Component& component, uint32_t color)
        {
            (static_cast<T&>(component).*Setter)(color);
        }

        virtual void InvalidateState() { }

        bool IsUnderPointer(int32_t x, int32_t y) const;
        bool HasPointerEvents() const { return pointerEvents != nullptr; }

        virtual void InitFromXML(XmlElement xml);

        void* JavascriptObject { nullptr };

    private:
        friend class Manager;
        friend class Container;

        using PointerEvents = std::array<Event, static_cast<size_t>(PointerEventType::Count)>;

        struct ColorBinding {
            std::string property;
            std::string color;
        };

        /// A move in progress, see MoveTo().
        struct Movement {
            int32_t startX { 0 };
            int32_t startY { 0 };
            int32_t targetX { 0 };
            int32_t targetY { 0 };
            Transition progress { 0.0f, Transition::EaseOut };
        };

        struct Dragging {
            bool enabled { false };
            std::array<std::optional<int32_t>, static_cast<size_t>(DragLimit::Count)> limits {};
            std::array<Event, static_cast<size_t>(DragEvent::Count)> events {};

            // of the touch in progress
            bool prepared { false };
            bool active { false };
            // where the component would be without the limits and the touch
            int32_t originX { 0 };
            int32_t originY { 0 };
            // where the last move put it, and how far the touch was then
            int32_t x { 0 };
            int32_t y { 0 };
            int32_t deltaX { 0 };
            int32_t deltaY { 0 };
        };

        Dragging& GetDragging();
        void CopyDragging(const Component& other);
        void PushDragEvent(DragEvent type);

        void StopMoving();
        /// Sets the positions of the components that are moving, called by the Manager on every main loop iteration.
        static void UpdateMovements();

        void BindColorsFromXML(XmlElement xml);
        void CopyColorBindings(const Component& other);
        void ApplyPalette();

        void CopyPointerEvents(const Component& other);
        void TriggerPointerEvent(PointerEventType type);

        // Most components have none of these, so they only pay for a pointer
        std::unique_ptr<Shadow> shadow {};
        std::unique_ptr<Movement> movement {};
        std::unique_ptr<Dragging> dragging {};
        std::unique_ptr<PointerEvents> pointerEvents {};
        std::unique_ptr<std::vector<ColorBinding>> colorBindings {};
        Container* parent { nullptr };
        // The Manager may keep a pointer to this component
        bool trackedByPointer { false };
    };

} /* namespace grvl */

#endif /* GRVL_COMPONENT_H_ */
