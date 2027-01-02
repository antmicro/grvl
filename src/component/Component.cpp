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
#include <grvl/JSObjectBuilder.h>
#include <grvl/Manager.h>
#include <grvl/Misc.h>
#include <grvl/component/Component.h>
#include <grvl/grvl.h>
#include <grvl/render/Compositor.h>

#include <algorithm>
#include <cassert>
#include <limits>

namespace grvl {

    static std::unordered_map<std::string, ComponentFactory>& get_widget_registry()
    {
        static std::unordered_map<std::string, ComponentFactory> factories {};
        return factories;
    }

    static std::string normalized_widget_name(std::string_view name)
    {
        std::string key { name };
        std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) {
            return std::tolower(c);
        });

        return key;
    }

    void register_component_factory(ComponentFactory factory, const char* name)
    {
        get_widget_registry()[normalized_widget_name(name)] = factory;
    }

    Component* component_from_xml(XmlElement xml)
    {
        return create_named_component(xml.Name(), xml);
    }

    Component* create_named_component(const char* name, XmlElement xml)
    {
        auto& factories = get_widget_registry();
        auto key = normalized_widget_name(name);
        auto it = factories.find(key);

        if(it != factories.end()) {
            return it->second(xml);
        }

        Log(ERROR, "No such component '%s' found in registry! List of known components:", key.c_str());

        for(auto entry : factories) {
            Log(INFO, " -- %s", entry.first.c_str());
        }

        return nullptr;
    }

    uint64_t Component::AssignUniqueID()
    {
        return firstAvailableUniqueID++;
    }

    Component::Component(const Component& other)
        : uniqueID { AssignUniqueID() }
        , ID { other.ID }
        , parentID { other.parentID }
        , X { other.X }
        , Y { other.Y }
        , Height { other.Height }
        , Width { other.Width }
        , ForegroundColor { other.ForegroundColor }
        , ActiveForegroundColor { other.ActiveForegroundColor }
        , BackgroundColor { other.BackgroundColor }
        , ActiveBackgroundColor { other.ActiveBackgroundColor }
        , onPress { other.onPress }
        , onRelease { other.onRelease }
        , onClick { other.onClick }
        , touchActive { other.touchActive }
        , childDroppedTouch { other.childDroppedTouch }
        , previousResponse { other.previousResponse }
        , TouchActivatedTimestamp { other.TouchActivatedTimestamp }
        , longTouchActive { other.longTouchActive }
        , onLongPress { other.onLongPress }
        , onLongPressRepeat { other.onLongPressRepeat }
        , Visible { other.Visible }
        , interactive { other.interactive }
        , opacity { other.opacity }
        , BorderColor { other.BorderColor }
        , ActiveBorderColor { other.ActiveBorderColor }
        , BorderType { other.BorderType }
        , BorderArcRadius { other.BorderArcRadius }
        , shadow { other.shadow ? std::make_unique<Shadow>(*other.shadow) : nullptr }
    {
        onPress.SetSenderPointer(this);
        onRelease.SetSenderPointer(this);
        onClick.SetSenderPointer(this);
        onLongPress.SetSenderPointer(this);
        onLongPressRepeat.SetSenderPointer(this);
        CopyPointerEvents(other);
        CopyDragging(other);
        CopyColorBindings(other);
    }

    Component& Component::operator=(const Component& other)
    {
        if(this == &other) {
            return *this;
        }

        uniqueID = AssignUniqueID();
        parentID = other.parentID;
        ID = other.ID;
        X = other.X;
        Y = other.Y;
        Height = other.Height;
        Width = other.Width;
        ForegroundColor = other.ForegroundColor;
        ActiveForegroundColor = other.ActiveForegroundColor;
        BackgroundColor = other.BackgroundColor;
        ActiveBackgroundColor = other.ActiveBackgroundColor;
        onPress = other.onPress;
        onRelease = other.onRelease;
        onClick = other.onClick;
        touchActive = other.touchActive;
        childDroppedTouch = other.childDroppedTouch;
        previousResponse = other.previousResponse;
        Visible = other.Visible;
        interactive = other.interactive;
        opacity = other.opacity;
        BorderColor = other.BorderColor;
        ActiveBorderColor = other.ActiveBorderColor;
        BorderType = other.BorderType;
        BorderArcRadius = other.BorderArcRadius;
        shadow = other.shadow ? std::make_unique<Shadow>(*other.shadow) : nullptr;
        TouchActivatedTimestamp = other.TouchActivatedTimestamp;
        longTouchActive = other.longTouchActive;
        onLongPress = other.onLongPress;
        onLongPressRepeat = other.onLongPressRepeat;

        onPress.SetSenderPointer(this);
        onRelease.SetSenderPointer(this);
        onClick.SetSenderPointer(this);
        onLongPress.SetSenderPointer(this);
        onLongPressRepeat.SetSenderPointer(this);
        CopyPointerEvents(other);
        CopyDragging(other);
        CopyColorBindings(other);

        return *this;
    }

    Component::~Component()
    {
        StopMoving();
        if(colorBindings) {
            Manager::ForgetBoundComponent(this);
        }
        if(trackedByPointer) {
            Manager::GetInstance().ForgetPointerTarget(this);
        }
        if(JavascriptObject != nullptr) {
            JSEngine::ForgetObject(JavascriptObject);
        }
    }

    Component* Component::Clone() const
    {
        assert(false && "Clone not implemented in derived class");
        return nullptr;
    }

    void Component::BringToFront()
    {
        if(parent) {
            parent->MoveElement(this, parent->GetElements().size() - 1);
        }
    }

    void Component::SendToBack()
    {
        if(parent) {
            parent->MoveElement(this, 0);
        }
    }

    void Component::SetID(const char* id)
    {
        ID = std::string(id);
    }

    void Component::SetParentID(const char* id)
    {
        parentID = std::string(id);
    }

    const char* Component::GetID()
    {
        return ID.c_str();
    }

    const char* Component::GetParentID()
    {
        return parentID.c_str();
    }

    void Component::SetPosition(int32_t x, int32_t y)
    {
        StopMoving();
        if(X != x || Y != y) {
            X = x;
            Y = y;
            InvalidateState();
        }
    }
    void Component::SetX(int32_t x)
    {
        StopMoving();
        X = x;
    }

    void Component::SetY(int32_t y)
    {
        StopMoving();
        Y = y;
    }

    void Component::SetWidth(int32_t width)
    {
        Width = width;
        InvalidateState();
    }

    void Component::SetHeight(int32_t height)
    {
        Height = height;
        InvalidateState();
    }

    uint32_t Component::GetBackgroundColor() const
    {
        return BackgroundColor;
    }

    uint32_t Component::GetForegroundColor() const
    {
        return ForegroundColor;
    }

    void Component::SetForegroundColor(uint32_t color)
    {
        ForegroundColor = color;
        InvalidateState();
    }

    void Component::SetBackgroundColor(uint32_t color)
    {
        BackgroundColor = color;
        InvalidateState();
    }

    void Component::SetActiveBackgroundColor(uint32_t color)
    {
        ActiveBackgroundColor = color;
        InvalidateState();
    }

    void Component::SetActiveForegroundColor(uint32_t color)
    {
        ActiveForegroundColor = color;
        InvalidateState();
    }

    uint32_t Component::GetActiveBackgroundColor() const
    {
        return ActiveBackgroundColor;
    }

    uint32_t Component::GetActiveForegroundColor() const
    {
        return ActiveForegroundColor;
    }

    void Component::SetBorderColor(uint32_t color)
    {
        BorderColor = color;
        InvalidateState();
    }

    void Component::SetActiveBorderColor(uint32_t color)
    {
        ActiveBorderColor = color;
        InvalidateState();
    }

    void Component::SetBorderType(BorderTypeBits type)
    {
        BorderType = type;
        InvalidateState();
    }

    void Component::SetBorderArcRadius(uint32_t radius)
    {
        BorderArcRadius = radius;
        InvalidateState();
    }

    void Component::SetElevation(int32_t elevation)
    {
        if(!shadow) {
            if(elevation <= 0) {
                return;
            }
            shadow = std::make_unique<Shadow>();
        }
        shadow->elevation = std::clamp(elevation, 0, 100);
        InvalidateState();
    }

    void Component::SetShadowColor(uint32_t color)
    {
        if(!shadow) {
            if(color == COLOR_ARGB8888_BLACK) {
                return;
            }
            shadow = std::make_unique<Shadow>();
        }
        shadow->color = color;
        InvalidateState();
    }

    void Component::SetVisible(bool state)
    {
        const bool hidden = Visible && !state;
        Visible = state;
        InvalidateState();
        if(hidden) {
            ReleaseDrawings();
        }
    }
    bool Component::IsVisible() const
    {
        return Visible;
    }

    void Component::Hide()
    {
        Visible = false;
    }

    void Component::Show()
    {
        Visible = true;
    }

    uint32_t Component::GetCurrentBackgroundColor()
    {
        if(State == Released) {
            if(State == Off) {
                return BackgroundColor;
            }
            if(State == On) {
                return ActiveBackgroundColor;
            }
        }

        return BackgroundColor;
    }

    uint32_t Component::GetCurrentForegroundColor()
    {
        if(State == Off) {
            return ForegroundColor;
        }
        if(State == On) {
            return ActiveForegroundColor;
        }
        return ForegroundColor;
    }

    int32_t Component::GetX() const
    {
        return X;
    }

    int32_t Component::GetY() const
    {
        return Y;
    }

    int32_t Component::GetWidth() const
    {
        return Width;
    }

    int32_t Component::GetHeight() const
    {
        return Height;
    }

    void Component::SetSize(int32_t width, int32_t height)
    {
        if(Width != width || Height != height) {
            Width = width;
            Height = height;
            InvalidateState();
        }
    }

    bool Component::IsTouchPointInObject(int32_t x, int32_t y, int32_t modificator)
    {
        if(!Visible || !interactive) {
            return false;
        }

        return (bool)(x > X - modificator && x < (X + Width + modificator) && y > Y - modificator
                      && y < (Y + Height + modificator));
    }

    Touch::TouchResponse Component::ProcessTouch(const Touch& tp, int32_t ParentX, int32_t ParentY, int32_t modificator)
    {
        if(tp.GetState() == Touch::Pressed) { // init state
            childDroppedTouch = false;
            touchActive = false;
        }

        if(!touchActive && IsTouchPointInObject(tp.GetStartX() - ParentX, tp.GetStartY() - ParentY, modificator)) { // Focus activated - element clicked
            touchActive = true;
        }

        if(!touchActive || childDroppedTouch) { // Touch not applicable
            return Touch::TouchNotApplicable;
        }

        if(tp.GetState() == Touch::Pressed) {
            PrepareDrag();
        } else if(const bool wasDragged = IsDragged(); ProcessDrag(tp)) {
            if(!wasDragged) {
                OnRelease(); // it is not a click
            }
            previousResponse = Touch::TouchHandled;
            if(tp.GetState() == Touch::Released) {
                touchActive = false;
                previousResponse = Touch::TouchReleased;
            }
            return previousResponse;
        }

        Touch::TouchResponse response = Touch::TouchHandled;

        // Touch Processing
        switch(tp.GetState()) {
            case Touch::Pressed: // First OnPress() then OnMoveCase()
                OnPress();
                [[fallthrough]];
            case Touch::Moving:
                response = OnMoveCase(tp, ParentX, ParentY);
                break;
            case Touch::Released:
                touchActive = false;
                OnRelease();
                if(previousResponse != Touch::LongTouchHandled
                   && IsTouchPointInObject(tp.GetCurrentX() - ParentX, tp.GetCurrentY() - ParentY, modificator)) {
                    OnClick();
                }
                break;
            default:
                break;
        }
        if(!touchActive)
            response = Touch::TouchReleased;

        previousResponse = response;

        return response;
    }

    Touch::TouchResponse Component::OnMoveCase(const Touch& tp, int32_t ParentX, int32_t ParentY)
    {

        Touch::TouchResponse response = Touch::TouchHandled;
        // what can be dragged doesn't drop a touch that moves
        const bool draggable = IsDraggable();
        response = ProcessMove(tp.GetStartX() - ParentX - X, tp.GetStartY() - ParentY - Y,
                               draggable ? 0 : tp.GetDeltaX(), draggable ? 0 : tp.GetDeltaY());
        if(response != Touch::TouchHandled && response != Touch::LongTouchHandled) { // Move not handled
            OnRelease();
            childDroppedTouch = true;
            response = Touch::TouchReleased;
        }
        return response;
    }

    Component::Dragging& Component::GetDragging()
    {
        if(!dragging) {
            dragging = std::make_unique<Dragging>();
        }
        return *dragging;
    }

    void Component::CopyDragging(const Component& other)
    {
        if(!other.dragging) {
            dragging = nullptr;
            return;
        }
        dragging = std::make_unique<Dragging>(*other.dragging);
        dragging->prepared = false;
        dragging->active = false;
        for(Event& event : dragging->events) {
            event.SetSenderPointer(this);
        }
    }

    void Component::SetDraggable(bool value)
    {
        if(!value && !dragging) {
            return;
        }
        GetDragging().enabled = value;
        if(!value) {
            dragging->prepared = false;
            dragging->active = false;
        }
    }

    void Component::SetDragLimit(DragLimit limit, std::optional<int32_t> value)
    {
        if(value || dragging) {
            GetDragging().limits[static_cast<size_t>(limit)] = value;
        }
    }

    int32_t Component::GetDragLimit(DragLimit limit) const
    {
        if(dragging) {
            if(const auto& value = dragging->limits[static_cast<size_t>(limit)]) {
                return *value;
            }
        }

        const bool horizontal = limit == DragLimit::MinX || limit == DragLimit::MaxX;
        const bool minimum = limit == DragLimit::MinX || limit == DragLimit::MinY;
        if(!parent) {
            return minimum ? std::numeric_limits<int32_t>::min() : std::numeric_limits<int32_t>::max();
        }
        // negative if the component is larger than its container
        const int32_t space = horizontal ? parent->GetWidth() - Width : parent->GetHeight() - Height;
        return minimum ? std::min(space, 0) : std::max(space, 0);
    }

    void Component::SetDragEvent(DragEvent type, const Event& event)
    {
        if(!event.IsSet() && !dragging) {
            return;
        }
        Event& destination = GetDragging().events[static_cast<size_t>(type)];
        destination = event;
        destination.SetSenderPointer(this);
    }

    void Component::PushDragEvent(DragEvent type)
    {
        Event& event = dragging->events[static_cast<size_t>(type)];
        if(event.IsSet()) {
            Manager::GetInstance().GetEventsQueueInstance().push(&event);
        }
    }

    void Component::PrepareDrag()
    {
        if(dragging) {
            dragging->prepared = dragging->enabled;
            dragging->active = false;
        }
    }

    bool Component::ProcessDrag(const Touch& tp)
    {
        // so that a click with an unsteady hand stays a click
        static constexpr int32_t threshold = 4;

        if(!dragging || !dragging->prepared) {
            return false;
        }

        if(tp.GetState() == Touch::Released) {
            const bool wasActive = dragging->active;
            dragging->prepared = false;
            dragging->active = false;
            if(wasActive) {
                PushDragEvent(DragEvent::End);
            }
            return wasActive;
        }

        if(!dragging->active) {
            if(std::max(std::abs(tp.GetDeltaX()), std::abs(tp.GetDeltaY())) < threshold) {
                return false;
            }
            StopMoving();
            dragging->active = true;
            dragging->originX = X;
            dragging->originY = Y;
            PushDragEvent(DragEvent::Start);
        } else {
            // if something else moved it since, go on from there
            if(X != dragging->x) {
                dragging->originX = X - dragging->deltaX;
            }
            if(Y != dragging->y) {
                dragging->originY = Y - dragging->deltaY;
            }
        }

        const auto limited = [this](int32_t value, DragLimit minimum, DragLimit maximum) {
            return std::max(GetDragLimit(minimum), std::min(GetDragLimit(maximum), value));
        };
        const int32_t x = limited(dragging->originX + tp.GetDeltaX(), DragLimit::MinX, DragLimit::MaxX);
        const int32_t y = limited(dragging->originY + tp.GetDeltaY(), DragLimit::MinY, DragLimit::MaxY);
        const bool moved = x != X || y != Y;
        X = x;
        Y = y;
        dragging->x = x;
        dragging->y = y;
        dragging->deltaX = tp.GetDeltaX();
        dragging->deltaY = tp.GetDeltaY();
        if(moved) {
            PushDragEvent(DragEvent::Move);
        }
        return true;
    }

    bool Component::ShouldCancelTouchOnMove(int32_t StartX, int32_t StartY, int32_t DeltaX, int32_t DeltaY) const
    {
        static constexpr auto moveScale = 10;
        return DeltaX > ceil(Width / moveScale + 1)
            || DeltaX < -ceil(Width / moveScale + 1)
            || DeltaY > ceil(Height / moveScale + 1)
            || DeltaY < -ceil(Height / moveScale + 1);
    }

    Touch::TouchResponse Component::ProcessMove(int32_t StartX, int32_t StartY, int32_t DeltaX, int32_t DeltaY)
    {
        if(ShouldCancelTouchOnMove(StartX, StartY, DeltaX, DeltaY)) {
            return Touch::TouchReleased;
        }

        static constexpr int64_t longpressThreshold = 1000;
        const int64_t now = grvl::Callbacks()->get_timestamp();
        if(!longTouchActive
           && onLongPress.IsSet()
           && TouchActivatedTimestamp < (now - longpressThreshold)) { // Long press
            longTouchActive = true;
            TouchActivatedTimestamp = now;
            Manager::GetInstance().GetEventsQueueInstance().push(&onLongPress);
        }

        static constexpr int64_t longpressRepeatOffset = 500;
        if(longTouchActive && TouchActivatedTimestamp < (now - longpressRepeatOffset)) { // Long press repeat
            TouchActivatedTimestamp = now;
            Manager::GetInstance().GetEventsQueueInstance().push(&onLongPressRepeat);
        }

        if(longTouchActive) {
            return Touch::LongTouchHandled;
        }
        return Touch::TouchHandled;
    }

    void Component::SetState(ComponentState state)
    {
        State = state;
        InvalidateState();
    }

    Component::ComponentState Component::GetState()
    {
        return State;
    }

    void Component::OnPress()
    {
        State = On;
        TouchActivatedTimestamp = grvl::Callbacks()->get_timestamp();
        Manager::GetInstance().GetEventsQueueInstance().push(&onPress);
        InvalidateState();
    }

    void Component::OnRelease()
    {
        State = Off;
        TouchActivatedTimestamp = 0;
        longTouchActive = false;
        Manager::GetInstance().GetEventsQueueInstance().push(&onRelease);
        InvalidateState();
    }

    void Component::OnClick()
    {
        Manager::GetInstance().GetEventsQueueInstance().push(&onClick);
    }

    void Component::SetOnPressEvent(const Event& event)
    {
        onPress = event;
        onPress.SetSenderPointer(this);
    }

    void Component::SetOnReleaseEvent(const Event& event)
    {
        onRelease = event;
        onRelease.SetSenderPointer(this);
    }

    void Component::SetOnClickEvent(const Event& event)
    {
        onClick = event;
        onClick.SetSenderPointer(this);
    }

    void Component::SetOnLongPressEvent(const Event& event)
    {
        onLongPress = event;
        onLongPress.SetSenderPointer(this);
    }

    void Component::SetOnLongPressRepeatEvent(const Event& event)
    {
        onLongPressRepeat = event;
        onLongPressRepeat.SetSenderPointer(this);
    }

    void Component::SetPointerEvent(PointerEventType type, const Event& event)
    {
        if(pointerEvents == nullptr) {
            pointerEvents = std::make_unique<PointerEvents>();
        }
        Event& destination = (*pointerEvents)[static_cast<size_t>(type)];
        destination = event;
        destination.SetSenderPointer(this);
    }

    bool Component::HasPointerEvent(PointerEventType type) const
    {
        return pointerEvents != nullptr && (*pointerEvents)[static_cast<size_t>(type)].IsSet();
    }

    void Component::CopyPointerEvents(const Component& other)
    {
        pointerEvents = nullptr;
        if(other.pointerEvents == nullptr) {
            return;
        }
        pointerEvents = std::make_unique<PointerEvents>(*other.pointerEvents);
        for(Event& event : *pointerEvents) {
            event.SetSenderPointer(this);
        }
    }

    void Component::TriggerPointerEvent(PointerEventType type)
    {
        if(!HasPointerEvent(type)) {
            return;
        }
        // A copy, as the callback can delete the component, and the event with it
        Event event = (*pointerEvents)[static_cast<size_t>(type)];
        event.SetSenderPointer(this);
        event.Trigger();
    }

    void Component::CollectColorProperties(std::vector<ColorProperty>& properties) const
    {
        properties.insert(properties.end(),
                          {
                              { "backgroundColor", nullptr, CallSetter<Component, &Component::SetBackgroundColor> },
                              { "activeBackgroundColor", "backgroundColor", CallSetter<Component, &Component::SetActiveBackgroundColor> },
                              { "foregroundColor", nullptr, CallSetter<Component, &Component::SetForegroundColor> },
                              { "activeForegroundColor", "foregroundColor", CallSetter<Component, &Component::SetActiveForegroundColor> },
                              { "borderColor", "backgroundColor", CallSetter<Component, &Component::SetBorderColor> },
                              { "activeBorderColor", "activeBackgroundColor", CallSetter<Component, &Component::SetActiveBorderColor> },
                              { "shadowColor", nullptr, CallSetter<Component, &Component::SetShadowColor> },
                          });
    }

    bool Component::BindColor(std::string_view property, std::string_view color)
    {
        std::vector<ColorProperty> properties;
        CollectColorProperties(properties);
        const auto found = std::find_if(properties.begin(), properties.end(), [property](const ColorProperty& candidate) { return property == candidate.name; });
        if(found == properties.end()) {
            Log(ERROR, "Component \"%s\" has no color \"%s\"", GetID(), std::string(property).c_str());
            return false;
        }

        UnbindColor(property);
        if(!colorBindings) {
            colorBindings = std::make_unique<std::vector<ColorBinding>>();
            Manager::RememberBoundComponent(this);
        }
        colorBindings->push_back({ std::string(property), std::string(color) });

        if(const auto value = FindPaletteColor(color)) {
            found->set(*this, *value);
        }
        return true;
    }

    void Component::UnbindColor(std::string_view property)
    {
        if(!colorBindings) {
            return;
        }
        colorBindings->erase(std::remove_if(colorBindings->begin(), colorBindings->end(),
                                            [property](const ColorBinding& binding) { return binding.property == property; }),
                             colorBindings->end());
    }

    bool Component::BindColorFromJS(const char* property, const char* value)
    {
        // "BackgroundColor" in the name of the setter, "backgroundColor" everywhere else
        std::string name { property };
        name[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(name[0])));

        if(value && value[0] == '@') {
            return BindColor(name, value + 1);
        }
        UnbindColor(name);
        return false;
    }

    void Component::BindColorsFromXML(XmlElement xml)
    {
        if(!Manager::GetInstance().HasPalettes()) {
            return;
        }

        std::vector<ColorProperty> properties;
        CollectColorProperties(properties);

        // The name of the palette color of each property, empty for none. The values are set by the parsing.
        std::vector<std::string> colors(properties.size());
        for(size_t i = 0; i < properties.size(); ++i) {
            if(auto attribute = xml.Attribute(properties[i].name).ElseStyle()) {
                const std::string value = attribute.Get();
                colors[i] = value[0] == '@' ? value.substr(1) : "";
            } else if(properties[i].fallback) {
                for(size_t j = 0; j < i; ++j) {
                    if(std::string_view(properties[i].fallback) == properties[j].name) {
                        colors[i] = colors[j];
                    }
                }
            }
            if(colors[i].empty()) {
                continue;
            }

            if(!colorBindings) {
                colorBindings = std::make_unique<std::vector<ColorBinding>>();
                Manager::RememberBoundComponent(this);
            }
            colorBindings->push_back({ properties[i].name, colors[i] });
        }
    }

    void Component::CopyColorBindings(const Component& other)
    {
        if(colorBindings) {
            Manager::ForgetBoundComponent(this);
            colorBindings = nullptr;
        }
        if(other.colorBindings) {
            colorBindings = std::make_unique<std::vector<ColorBinding>>(*other.colorBindings);
            Manager::RememberBoundComponent(this);
        }
    }

    void Component::ApplyPalette()
    {
        std::vector<ColorProperty> properties;
        CollectColorProperties(properties);

        for(const ColorBinding& binding : *colorBindings) {
            const auto value = FindPaletteColor(binding.color);
            if(!value) {
                continue;
            }
            for(const ColorProperty& property : properties) {
                if(binding.property == property.name) {
                    property.set(*this, *value);
                }
            }
        }
    }

    bool Component::IsUnderPointer(int32_t x, int32_t y) const
    {
        return Visible && interactive && x >= X && y >= Y && x < X + Width && y < Y + Height;
    }

    bool Component::FindPointerPath(int32_t x, int32_t y, std::vector<Component*>& path)
    {
        if(!IsUnderPointer(x, y)) {
            return false;
        }
        path.push_back(this);
        return true;
    }

    void Component::SetIsFocused(bool value)
    {
        isFocused = value;
        InvalidateState();
    }

    void Component::ClearTouch()
    {
        longTouchActive = false;
        OnRelease();
    }

    void Component::CheckPlacement()
    {
    }

    bool Component::CheckSizeValidity(Component* child) const
    {
        if(!child) {
            return false;
        }
        if(child->GetX() < 0
           || child->GetY() < 0
           || (child->GetX() + child->GetWidth()) > GetWidth()
           || (child->GetY() + child->GetHeight()) > GetHeight()) {
            return false;
        }
        return true;
    }

    void Component::InitFromXML(XmlElement xml)
    {
        Manager* man = &Manager::GetInstance();

        this->X = xml.Attribute("x").ElseStyle().Parse<uint32_t>().GetOr(0);
        this->Y = xml.Attribute("y").ElseStyle().Parse<uint32_t>().GetOr(0);
        this->Width = xml.Attribute("width").ElseStyle().Parse<uint32_t>().GetOr(0);
        this->Height = xml.Attribute("height").ElseStyle().Parse<uint32_t>().GetOr(0);

        if(auto id = xml.Attribute("id")) {
            this->SetID(id.Get());
        }

        this->SetVisible(xml.Attribute("visible").ElseStyle().Parse<bool>().GetOr(true));
        this->SetInteractive(xml.Attribute("interactive").ElseStyle().Parse<bool>().GetOr(true));
        this->SetOpacity(xml.Attribute("opacity").ElseStyle().Parse<float>().GetOr(1.0f));

        SetBackgroundColor(xml.Attribute("backgroundColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_TRANSPARENT));
        SetActiveBackgroundColor(xml.Attribute("activeBackgroundColor").ElseStyle().ParseColor().GetOr(GetBackgroundColor()));
        SetForegroundColor(xml.Attribute("foregroundColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_WHITE));
        SetActiveForegroundColor(xml.Attribute("activeForegroundColor").ElseStyle().ParseColor().GetOr(GetForegroundColor()));

        SetBorderColor(xml.Attribute("borderColor").ElseStyle().ParseColor().GetOr(GetBackgroundColor()));
        SetActiveBorderColor(xml.Attribute("activeBorderColor").ElseStyle().ParseColor().GetOr(GetActiveBackgroundColor()));
        SetShadowColor(xml.Attribute("shadowColor").ElseStyle().ParseColor().GetOr(COLOR_ARGB8888_BLACK));
        SetElevation(xml.Attribute("elevation").ElseStyle().Parse<int32_t>().GetOr(0));
        BindColorsFromXML(xml);
        SetBorderType(xml.Attribute("borderType").ElseStyle().ParseEnum(BORDER_TYPE_BITS_ENUM).GetOr(BorderTypeBits::NONE));
        SetBorderArcRadius(xml.Attribute("borderArcRadius").ElseStyle().Parse<uint32_t>().GetOr(0));

        this->SetOnClickEvent(man->GetOrCreateCallback(xml.Attribute("onClick").ParseCallback().GetOr({})));
        this->SetOnReleaseEvent(man->GetOrCreateCallback(xml.Attribute("onRelease").ParseCallback().GetOr({})));
        this->SetOnPressEvent(man->GetOrCreateCallback(xml.Attribute("onPress").ParseCallback().GetOr({})));

        SetDraggable(xml.Attribute("draggable").ElseStyle().Parse<bool>().GetOr(false));
        static constexpr std::pair<const char*, DragLimit> dragLimitAttributes[] {
            { "dragMinX", DragLimit::MinX },
            { "dragMaxX", DragLimit::MaxX },
            { "dragMinY", DragLimit::MinY },
            { "dragMaxY", DragLimit::MaxY },
        };
        for(const auto& [attribute, limit] : dragLimitAttributes) {
            if(auto value = xml.Attribute(attribute).ElseStyle().Parse<int32_t>()) {
                SetDragLimit(limit, value.Get());
            }
        }
        static constexpr std::pair<const char*, DragEvent> dragEventAttributes[] {
            { "onDragStart", DragEvent::Start },
            { "onDrag", DragEvent::Move },
            { "onDragEnd", DragEvent::End },
        };
        for(const auto& [attribute, type] : dragEventAttributes) {
            if(auto callback = xml.Attribute(attribute).ParseCallback()) {
                SetDragEvent(type, man->GetOrCreateCallback(callback.Get()));
            }
        }

        static constexpr std::pair<const char*, PointerEventType> pointerAttributes[] {
            { "onPointerEnter", PointerEventType::Enter },
            { "onPointerLeave", PointerEventType::Leave },
            { "onPointerMove", PointerEventType::Move },
            { "onRightClick", PointerEventType::RightClick },
            { "onMiddleClick", PointerEventType::MiddleClick },
            { "onWheel", PointerEventType::Wheel },
        };
        for(const auto& [attribute, type] : pointerAttributes) {
            if(auto callback = xml.Attribute(attribute).ParseCallback()) {
                this->SetPointerEvent(type, man->GetOrCreateCallback(callback.Get()));
            }
        }
    }

    void Component::AddMetadata(std::string key, std::string value)
    {
        metadata.emplace(std::move(key), std::move(value));
    }

    const char* Component::GetMetadata(const char* key)
    {
        if(metadata.count(key) == 0) {
            return "";
        }

        return metadata.at(key).c_str();
    }

    void Component::PushJSObjectOnStack(duk_context* ctx)
    {
        if(JavascriptObject != nullptr) {
            duk_push_heapptr(ctx, JavascriptObject);
            return;
        }
        JSObjectBuilder jsObjectBuilder { ctx, this };
        JavascriptObject = duk_get_heapptr(ctx, -1);
        JSEngine::RememberObject(JavascriptObject);
        PopulateJavaScriptObject(jsObjectBuilder);
    }

    template <Component::DragLimit limit>
    duk_ret_t Component::JSGetDragLimitWrapper(duk_context* ctx)
    {
        duk_push_this(ctx);
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);
        if(const auto* component = static_cast<Component*>(duk_to_pointer(ctx, -1))) {
            duk_push_int(ctx, component->GetDragLimit(limit));
            return 1;
        }
        return 0;
    }

    template <Component::DragLimit limit>
    duk_ret_t Component::JSSetDragLimitWrapper(duk_context* ctx)
    {
        duk_push_this(ctx);
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);
        if(auto* component = static_cast<Component*>(duk_to_pointer(ctx, -1))) {
            if(duk_is_null_or_undefined(ctx, 0)) {
                component->SetDragLimit(limit, std::nullopt);
            } else {
                component->SetDragLimit(limit, duk_to_int(ctx, 0));
            }
        }
        return 0;
    }

    void Component::PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder)
    {
        jsObjectBuilder.AddProperty("name", Component::JSGetIDWrapper);
        jsObjectBuilder.AddProperty("parentName", Component::JSGetParentIDWrapper);
        jsObjectBuilder.AddProperty("x", Component::JSGetXWrapper, Component::JSSetXWrapper);
        jsObjectBuilder.AddProperty("y", Component::JSGetYWrapper, Component::JSSetYWrapper);
        jsObjectBuilder.AddProperty("width", Component::JSGetWidthWrapper, Component::JSSetWidthWrapper);
        jsObjectBuilder.AddProperty("height", Component::JSGetHeightWrapper, Component::JSSetHeightWrapper);
        jsObjectBuilder.AddProperty("foregroundColor", Component::JSGetForegroundColorWrapper, Component::JSSetForegroundColorWrapper);
        jsObjectBuilder.AddProperty("activeForegroundColor", Component::JSGetActiveForegroundColorWrapper, Component::JSSetActiveForegroundColorWrapper);
        jsObjectBuilder.AddProperty("backgroundColor", Component::JSGetBackgroundColorWrapper, Component::JSSetBackgroundColorWrapper);
        jsObjectBuilder.AddProperty("activeBackgroundColor", Component::JSGetActiveBackgroundColorWrapper, Component::JSSetActiveBackgroundColorWrapper);
        jsObjectBuilder.AddProperty("borderColor", Component::JSGetBorderColorWrapper, Component::JSSetBorderColorWrapper);
        jsObjectBuilder.AddProperty("activeBorderColor", Component::JSGetActiveBorderColorWrapper, Component::JSSetActiveBorderColorWrapper);
        jsObjectBuilder.AddProperty("draggable", Component::JSGetDraggableWrapper, Component::JSSetDraggableWrapper);
        jsObjectBuilder.AddProperty("dragMinX", Component::JSGetDragLimitWrapper<DragLimit::MinX>, Component::JSSetDragLimitWrapper<DragLimit::MinX>);
        jsObjectBuilder.AddProperty("dragMaxX", Component::JSGetDragLimitWrapper<DragLimit::MaxX>, Component::JSSetDragLimitWrapper<DragLimit::MaxX>);
        jsObjectBuilder.AddProperty("dragMinY", Component::JSGetDragLimitWrapper<DragLimit::MinY>, Component::JSSetDragLimitWrapper<DragLimit::MinY>);
        jsObjectBuilder.AddProperty("dragMaxY", Component::JSGetDragLimitWrapper<DragLimit::MaxY>, Component::JSSetDragLimitWrapper<DragLimit::MaxY>);
        jsObjectBuilder.AddProperty("elevation", Component::JSGetElevationWrapper, Component::JSSetElevationWrapper);
        jsObjectBuilder.AddProperty("shadowColor", Component::JSGetShadowColorWrapper, Component::JSSetShadowColorWrapper);
        jsObjectBuilder.AddProperty("visibility", Component::JSGetVisibleWrapper, Component::JSSetVisibleWrapper);
        jsObjectBuilder.AddProperty("interactive", Component::JSGetInteractiveWrapper, Component::JSSetInteractiveWrapper);
        jsObjectBuilder.AddProperty("opacity", Component::JSGetOpacityWrapper, Component::JSSetOpacityWrapper);
        jsObjectBuilder.AttachMemberFunction("FadeIn", Component::JSFadeInWrapper, 3);
        jsObjectBuilder.AttachMemberFunction("FadeOut", Component::JSFadeOutWrapper, 3);
        jsObjectBuilder.AttachMemberFunction("FadeTo", Component::JSFadeToWrapper, 4);
        jsObjectBuilder.AttachMemberFunction("MoveTo", Component::JSMoveToWrapper, 5);
        jsObjectBuilder.AttachMemberFunction("BringToFront", Component::JSBringToFrontWrapper);
        jsObjectBuilder.AttachMemberFunction("SendToBack", Component::JSSendToBackWrapper);
        jsObjectBuilder.AttachMemberFunction("Clone", Component::JSCloneWrapper);
        jsObjectBuilder.AttachMemberFunction("AddMetadata", Component::JSAddMetadataWrapper, 2);
        jsObjectBuilder.AttachMemberFunction("GetMetadata", Component::JSGetMetadataWrapper, 1);
    }

    void Component::SetOpacity(float value)
    {
        opacity.Set(std::clamp(value, 0.0f, 1.0f));
        Manager::GetInstance().ScheduleRedraw();
    }

    float Component::GetOpacity() const
    {
        return opacity.Get();
    }

    void Component::FadeTo(float value, uint32_t milliseconds, const Event& onEnd, uint32_t delay)
    {
        opacity.To(std::clamp(value, 0.0f, 1.0f), milliseconds, onEnd, delay, this);
    }

    void Component::FadeIn(uint32_t milliseconds, const Event& onEnd, uint32_t delay)
    {
        FadeTo(1.0f, milliseconds, onEnd, delay);
    }

    void Component::FadeOut(uint32_t milliseconds, const Event& onEnd, uint32_t delay)
    {
        FadeTo(0.0f, milliseconds, onEnd, delay);
    }

    /// The components that are moving. Never destroyed, as components can be after it.
    static std::vector<Component*>& MovingComponents()
    {
        static auto* components = new std::vector<Component*>();
        return *components;
    }

    void Component::MoveTo(int32_t x, int32_t y, uint32_t milliseconds, const Event& onEnd, uint32_t delay)
    {
        StopMoving();
        if(!movement) {
            movement = std::make_unique<Movement>();
        }
        movement->startX = X;
        movement->startY = Y;
        movement->targetX = x;
        movement->targetY = y;
        movement->progress.Set(0.0f);
        movement->progress.To(1.0f, milliseconds, onEnd, delay, this);
        MovingComponents().push_back(this);
    }

    void Component::StopMoving()
    {
        if(!movement) {
            return;
        }
        movement->progress.Set(1.0f);
        auto& components = MovingComponents();
        components.erase(std::remove(components.begin(), components.end(), this), components.end());
    }

    void Component::UpdateMovements()
    {
        auto& components = MovingComponents();
        const auto isOver = [](Component* component) {
            const Movement& movement = *component->movement;
            const float progress = movement.progress.Get();
            component->X = movement.startX + static_cast<int32_t>(std::lround((movement.targetX - movement.startX) * progress));
            component->Y = movement.startY + static_cast<int32_t>(std::lround((movement.targetY - movement.startY) * progress));
            return !movement.progress.IsRunning();
        };
        components.erase(std::remove_if(components.begin(), components.end(), isOver), components.end());
    }

    void Component::Render(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible) {
            return;
        }

        if(opacity.IsRunning() || IsMoving()) {
            compositor.InhibitInactivityThrottling();
        }

        const float currentOpacity = GetOpacity();
        if(currentOpacity >= 1.0f) {
            DrawShadow(compositor, ParentRenderX, ParentRenderY);
            Draw(compositor, ParentRenderX, ParentRenderY);
            return;
        }
        if(currentOpacity <= 0.0f) {
            return;
        }

        const int32_t x = ParentRenderX + X;
        const int32_t y = ParentRenderY + Y;
        const int32_t reach = shadow ? shadow->GetReach() : 0;
        compositor.EnqueueOpacityLayer({ x - reach, y - reach, x + Width + reach, y + Height + reach });
        DrawShadow(compositor, ParentRenderX, ParentRenderY);
        Draw(compositor, ParentRenderX, ParentRenderY);
        compositor.EnqueueOpacityLayerEnd(currentOpacity);
    }

    void Component::DrawShadow(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(shadow) {
            const int32_t radius = BorderType == BorderTypeBits::BOX ? BorderArcRadius : 0;
            shadow->Draw(compositor, ParentRenderX + X, ParentRenderY + Y, Width, Height, radius);
        }
    }

    // The last arguments of the JS methods that animate something: milliseconds[, onEnd][, delay]. onEnd is the name
    // of a function called with the component once the animation is over (can be left out, or be null or undefined),
    // delay the time in milliseconds before it starts
    struct AnimationArguments {
        uint32_t milliseconds { 0 };
        Event onEnd {};
        uint32_t delay { 0 };
    };

    static AnimationArguments GetAnimationArguments(duk_context* ctx, duk_idx_t arg)
    {
        AnimationArguments result;
        result.milliseconds = duk_to_uint32(ctx, arg++);
        if(duk_is_string(ctx, arg)) {
            result.onEnd = Manager::GetInstance().GetOrCreateCallback(duk_get_string(ctx, arg), {});
            arg++;
        } else if(duk_is_null_or_undefined(ctx, arg) && duk_is_number(ctx, arg + 1)) {
            arg++;
        }
        result.delay = duk_is_number(ctx, arg) ? duk_to_uint32(ctx, arg) : 0;
        return result;
    }

    // JS: FadeIn(milliseconds[, onEnd][, delay]), FadeOut(milliseconds[, onEnd][, delay]) and
    // FadeTo(opacity, milliseconds[, onEnd][, delay])
    static duk_ret_t JSFade(duk_context* ctx, bool hasTarget, float target)
    {
        duk_idx_t arg = 0;
        if(hasTarget) {
            target = duk_to_number(ctx, arg++);
        }
        const AnimationArguments animation = GetAnimationArguments(ctx, arg);

        duk_push_this(ctx);
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);
        Component* component = static_cast<Component*>(duk_to_pointer(ctx, -1));
        if(component) {
            component->FadeTo(target, animation.milliseconds, animation.onEnd, animation.delay);
        }

        return 0;
    }

    duk_ret_t Component::JSFadeInWrapper(duk_context* ctx)
    {
        return JSFade(ctx, false, 1.0f);
    }

    duk_ret_t Component::JSFadeOutWrapper(duk_context* ctx)
    {
        return JSFade(ctx, false, 0.0f);
    }

    duk_ret_t Component::JSFadeToWrapper(duk_context* ctx)
    {
        return JSFade(ctx, true, 0.0f);
    }

    // JS: MoveTo(x, y, milliseconds[, onEnd][, delay])
    duk_ret_t Component::JSMoveToWrapper(duk_context* ctx)
    {
        const int32_t x = duk_to_int(ctx, 0);
        const int32_t y = duk_to_int(ctx, 1);
        const AnimationArguments animation = GetAnimationArguments(ctx, 2);

        duk_push_this(ctx);
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);
        if(auto* component = static_cast<Component*>(duk_to_pointer(ctx, -1))) {
            component->MoveTo(x, y, animation.milliseconds, animation.onEnd, animation.delay);
        }

        return 0;
    }

    duk_ret_t Component::JSCloneWrapper(duk_context* ctx)
    {
        duk_push_this(ctx);
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);
        Component* component = static_cast<Component*>(duk_to_pointer(ctx, -1));
        if(component) {
            Component* clonedComponent = component->Clone();
            clonedComponent->PushJSObjectOnStack(ctx);

            return 1;
        }

        return 0;
    }

    duk_ret_t Component::JSAddMetadataWrapper(duk_context* ctx)
    {
        duk_push_this(ctx);
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);
        Component* component = static_cast<Component*>(duk_to_pointer(ctx, -1));
        if(!component) {
            return 0;
        }

        const char* keyName = duk_to_string(ctx, 0);
        const char* valueName = duk_to_string(ctx, 1);
        component->AddMetadata(keyName, valueName);

        return 0;
    }

    duk_ret_t Component::JSGetMetadataWrapper(duk_context* ctx)
    {
        duk_push_this(ctx);
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);
        Component* component = static_cast<Component*>(duk_to_pointer(ctx, -1));
        if(!component) {
            return 0;
        }

        const char* keyName = duk_to_string(ctx, 0);
        duk_push_string(ctx, component->GetMetadata(keyName));

        return 1;
    }

    uint32_t Component::GetBorderRenderColor() const
    {
        if(State == On || State == Pressed || State == OnAndSelected) {
            return ActiveBorderColor;
        }
        if(State == Off || State == Released || State == OffAndSelected) {
            return BorderColor;
        }
        return 0;
    }

    bool Component::IsBorderVisible() const
    {
        const uint32_t color = GetBorderRenderColor();

        if(BorderType == BorderTypeBits::NONE || IsColorTransparent(color)) {
            return false;
        }

        // A border has the color of the background if it is given none. Over a translucent background that would be
        // a darker line.
        if(!IsColorOpaque(color)
           && ((color == BorderColor && color == BackgroundColor)
               || (color == ActiveBorderColor && color == ActiveBackgroundColor))) {
            return false;
        }
        return true;
    }

    void Component::DrawBorderIfNecessary(Painter& painter, int32_t StartX, int32_t StartY, int32_t BorderWidth, int32_t BorderHeight)
    {
        if(!IsBorderVisible()) {
            return;
        }
        const uint32_t color = GetBorderRenderColor();

        switch(BorderType) {
            case BorderTypeBits::BOX: {
                if(BorderArcRadius > 0) {
                    painter.DrawRoundRectangle(StartX, StartY, BorderWidth, BorderHeight, color, BorderArcRadius);
                } else {
                    painter.DrawRectangle(StartX, StartY, BorderWidth, BorderHeight, color);
                }
                break;
            }
            case BorderTypeBits::TOP: {
                painter.BlendRectangle(StartX, StartY, BorderWidth, 1, color);
                break;
            }
            case BorderTypeBits::RIGHT: {
                painter.BlendRectangle(StartX + BorderWidth - 1, StartY, 1, BorderHeight, color);
                break;
            }
            case BorderTypeBits::BOTTOM: {
                painter.BlendRectangle(StartX, StartY + BorderHeight - 1, BorderWidth, 1, color);
                break;
            }
            case BorderTypeBits::LEFT: {
                painter.BlendRectangle(StartX, StartY, 1, BorderHeight, color);
                break;
            }
            default:
                break;
        }
    }

} /* namespace grvl */
