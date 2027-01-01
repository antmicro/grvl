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
#include <grvl/component/Image.h>
#include <grvl/container/VerticalScrollView.h>
#include <grvl/render/Compositor.h>
#include <grvl/render/RasterizerState.h>

// NOLINTBEGIN
#define min(x, y) (x < y ? x : y)
#define max(x, y) (x < y ? y : x)
// NOLINTEND
namespace grvl {

    void VerticalScrollView::AddElement(Component* item)
    {
        AdjustScrollViewHeight(item);
        item->SetParentID(GetID());
        SetAsParentOf(item);
        Elements.push_back(item);
    }

    void VerticalScrollView::AdjustScrollViewHeight(Component* child)
    {
        itemsHeight += child->GetHeight();
        if(Height < itemsHeight) {
            ScrollMax = itemsHeight - Height;
        } else {
            ScrollMax = 0;
        }
    }

    void VerticalScrollView::RemoveElement(const char* elementId)
    {
        Component* foundComponent { nullptr };
        for(size_t index = 0; index < Elements.size(); ++index) {
            if(strcmp(Elements[index]->GetID(), elementId) == 0) {
                foundComponent = Elements[index];
                Elements.erase(Elements.begin() + index);
                break;
            }
        }

        if(!foundComponent) {
            return;
        }

        itemsHeight -= foundComponent->GetHeight();
        if(Height < itemsHeight) {
            ScrollMax = itemsHeight - Height;
        }

        delete foundComponent;
    }

    void VerticalScrollView::SetScrolling(bool enable)
    {
        scrollingEnabled = enable;
    }
    int32_t VerticalScrollView::GetScrollingValue() const
    {
        return Scroll;
    }

    void VerticalScrollView::SetScrollingValue(int32_t scrollVal)
    {
        int32_t indicatorSizeDiff = 0;
        int32_t previousOverscrollBarSize = currentOverscrollBarSize;
        if(overscrollBarEnabled && ScrollMax > 0) {
            if(Scroll == 0) {
                int tempScrollVal = scrollVal;
                if(tempScrollVal < 0)
                    tempScrollVal /= 2;
                currentOverscrollBarSize += tempScrollVal;
            } else if(Scroll == ScrollMax) {
                int tempScrollVal = scrollVal - ScrollMax;
                if(tempScrollVal > 0) {
                    tempScrollVal /= 2;
                }
                currentOverscrollBarSize += tempScrollVal;
            } else {
                currentOverscrollBarSize = 0;
            }

            if(currentOverscrollBarSize > 0) {
                currentOverscrollBarSize = Clamp(currentOverscrollBarSize, 0, overscrollBarSize);
            } else {
                currentOverscrollBarSize = Clamp(currentOverscrollBarSize, -overscrollBarSize, 0);
            }

            indicatorSizeDiff = currentOverscrollBarSize - previousOverscrollBarSize;
        }
        scrollVal = Clamp(scrollVal + currentOverscrollBarSize, 0, ScrollMax);
        ScrollChange += scrollVal - Scroll + indicatorSizeDiff;
        Scroll = scrollVal;
    }

    void VerticalScrollView::SetSize(int32_t width, int32_t height)
    {
        if(Width != width || Height != height) {
            Component::SetSize(width, height);
            for(uint32_t i = 0; i < Elements.size(); i++) {
                Elements[i]->SetSize(width, Elements[i]->GetHeight());
            }

            if(Height < itemsHeight) {
                ScrollMax = itemsHeight - Height;
            } else {
                ScrollMax = 0;
            }

            if(ScrollMax < Scroll)
                Scroll = ScrollMax;
        }
    }

    void VerticalScrollView::SetScrollIndicatorColor(uint32_t color)
    {
        scrollIndicatorColor = color;
    }

    Component* VerticalScrollView::GetElement(uint32_t index)
    {
        if(index < Elements.size()) {
            return Elements[index];
        }
        return 0;
    }

    Component* VerticalScrollView::GetElement(const char* id)
    {
        for(auto& CurrentElement : Elements) {
            if(Component* component = TryToGetElementFromChildContainer(CurrentElement, id)) {
                return component;
            }

            if(strcmp(CurrentElement->GetID(), id) == 0) {
                return CurrentElement;
            }
        }
        return nullptr;
    }

    Component* VerticalScrollView::TryToGetElementFromChildContainer(Component* possible_container, const char* searched_component_id)
    {
        if(Container* container = dynamic_cast<Container*>(possible_container)) {
            return container->GetElement(searched_component_id);
        }

        return nullptr;
    }

    Component* VerticalScrollView::GetLastElement()
    {
        if(!Elements.empty()) {
            return Elements.back();
        }
        return 0;
    }

    uint32_t VerticalScrollView::GetItemsCount()
    {
        return Elements.size();
    }

    void VerticalScrollView::Draw(Compositor& compositor, int32_t ParentRenderX, int32_t ParentRenderY)
    {
        if(!Visible || Width <= 0 || Height <= 0) {
            return;
        }

        compositor.EnqueueDrawingBound({ ParentRenderX + X, ParentRenderY + Y,
                                         ParentRenderX + X + Width, ParentRenderY + Y + Height });

        static constexpr auto speedMultipler = 30;
        static constexpr auto speedScale = 1000;
        if(animation < 0) {
            dSpeed += speedMultipler * ((float)(grvl::Callbacks()->get_timestamp() - scrollingTimestamp) / speedScale);
            if(dSpeed > 0 || Scroll == 0) {
                dSpeed = 0;
                animation = 0;
            }
            scrollingTimestamp = grvl::Callbacks()->get_timestamp();
            SetScrollingValue(Scroll + dSpeed);
        } else if(animation > 0) {
            dSpeed -= speedMultipler * ((float)(grvl::Callbacks()->get_timestamp() - scrollingTimestamp) / speedScale);
            if(dSpeed < 0 || Scroll == ScrollMax) {
                dSpeed = 0;
                animation = 0;
            }
            scrollingTimestamp = grvl::Callbacks()->get_timestamp();
            SetScrollingValue(Scroll + dSpeed);
        }

        int tempScrollChange = ScrollChange; // Store current values
        ScrollChange = 0; // Start collecting new position changes
        int tempCurrentOverscrollSize = currentOverscrollBarSize;
        int tempScroll = Scroll + tempCurrentOverscrollSize;

        bool DrawHLine = true;

        const int ScrollChangeMultiplicator = 2; // predicting a required image content

        {
            Guard lock { ClearWhileDrawMutex };

            for(uint32_t i = 0; i < Elements.size(); i++) {
                if(!Elements[i]->IsVisible()) {
                    continue;
                }
                // Element to high - not visible
                if(Elements[i]->GetY() + Elements[i]->GetHeight() < tempScroll) {
                    if(Elements[i]->GetY() + Elements[i]->GetHeight()
                       < tempScroll - abs(tempScrollChange) * ScrollChangeMultiplicator) {
                        continue;
                    }

                    // Request new images - scrolling up
                    if(tempScrollChange < 0) {
                        Elements[i]->PrepareContent(nullptr); // TODO: Retrieve a ContentManager.
                    }

                    // Cancel request for passed images - scrolling down
                    if(tempScrollChange > 0) {
                        Elements[i]->CancelPreparingContent(nullptr); // TODO: Retrieve a ContentManager.
                    }
                }

                // Element to low - not visible
                else if(Elements[i]->GetY() > tempScroll + Height) {
                    if(Elements[i]->GetY() > tempScroll + Height + abs(tempScrollChange) * ScrollChangeMultiplicator) {
                        continue; // No need to check more elements
                    }

                    // Request new images - scrolling down
                    if(tempScrollChange > 0) {
                        Elements[i]->PrepareContent(nullptr); // TODO: Retrieve a ContentManager.
                    }

                    // Cancel request for passed images - scrolling up
                    if(tempScrollChange < 0) {
                        Elements[i]->CancelPreparingContent(nullptr); // TODO: Retrieve a ContentManager.
                    }

                    continue;
                }

                // Visible elements
                else {
                    // Redraw new elements
                    // top part of element invisible
                    if(Elements[i]->GetY() < tempScroll) {
                        DrawHLine = true;
                    }

                    // bottom part of element invisible
                    else if(Elements[i]->GetY() + Elements[i]->GetHeight() > tempScroll + Height) {
                        DrawHLine = false;
                    }

                    // center element - visible
                    else {
                        DrawHLine = true;
                    }

                    Elements[i]->Render(compositor, ParentRenderX + X, ParentRenderY + Y - tempScroll);

                    if(i == Elements.size() - 1) {
                        DrawHLine = false;
                    }

                    if(DrawHLine && SplitLineColor > 0) {
                        DrawSplitLine(compositor, i, ParentRenderX + X,
                                      ParentRenderY + Y + Elements[i]->GetY() + Elements[i]->GetHeight() - tempScroll - 1);
                    }
                }
            }
        }

        if(overscrollBarEnabled && tempCurrentOverscrollSize > 0 && tempScroll - tempCurrentOverscrollSize == ScrollMax) {
            DrawOverscrollBar(compositor, ParentRenderX + X, ParentRenderY + Y + Height - tempCurrentOverscrollSize,
                              tempCurrentOverscrollSize);
        } else if(overscrollBarEnabled && tempCurrentOverscrollSize < 0 && tempScroll - tempCurrentOverscrollSize == 0) {
            DrawOverscrollBar(compositor, ParentRenderX + X, ParentRenderY + Y, -tempCurrentOverscrollSize);
        }

        // Scroll bar
        if(scrollingEnabled && ScrollMax > 0 && scrollIndicatorColor != 0 && scrollIndicatorWidth != 0 && scrollIndicatorHeight != 0) {
            uint64_t now = grvl::Callbacks()->get_timestamp();
            if((animation != 0 || touchActive) && (itemsHeight > Height)) {
                scrollIndicatorOpacity = (0xFF000000 & scrollIndicatorColor) >> 24; // NOLINT
                scrollIndicatorTimestamp = now;
            }

            if(scrollIndicatorOpacity > 0) {
                int scrollIndicatorY = (float)tempScroll / ((float)itemsHeight - (float)Height)
                    * (Height - scrollIndicatorHeight);
                // bound value to be sure
                scrollIndicatorY = max(0, min(scrollIndicatorY, Height - (int32_t)scrollIndicatorHeight));
                // fade out
                uint32_t tempColor = (scrollIndicatorColor & 0x00FFFFFF) | (scrollIndicatorOpacity << 24); // NOLINT
                static constexpr auto scrollXOffset = 16;
                int scrollX = ParentRenderX + X + Width - scrollXOffset;
                int scrollY = ParentRenderY + Y + scrollIndicatorY;

                DrawScrollIndicator(compositor, scrollX, scrollY, tempColor);

                static constexpr auto scrollDelay = 800;

                if(now > scrollIndicatorTimestamp + scrollDelay) { // TODO: Introduce parameter
                    float tempValue = speedMultipler * ((float)(now - scrollIndicatorTimestamp) / speedScale);
                    if((int)scrollIndicatorOpacity - tempValue > 0) { // Overflow check
                        scrollIndicatorOpacity -= tempValue;
                    } else {
                        scrollIndicatorOpacity = 0;
                    }
                }
            }
        }

        if(animation != 0 || touchActive || scrollIndicatorOpacity > 0) {
            compositor.InhibitInactivityThrottling();
        }

        // Clear empty space over a list.
        if(ScrollMax == 0 && itemsHeight < Height) {
            DrawBackground(compositor, ParentRenderX + X, ParentRenderY + Y + itemsHeight, Height - itemsHeight);
        }

        compositor.EnqueueDrawingBoundPop();
    }

    void VerticalScrollView::Redraw(Painter& rasterizer, int32_t x, int32_t y)
    {
        Log(ERROR, "VerticalScrollView::Redraw is not implemented. You probably wanted to use ::Draw instead.");
    }

    void VerticalScrollView::DrawSplitLine(Compositor& compositor, size_t index, int32_t x, int32_t y)
    {
        if(splitLines.size() <= index) {
            splitLines.resize(index + 1, nullptr);
        }

        if(splitLines[index] == nullptr) {
            splitLines[index] = compositor.CreateState(x, y, Width, 1U, SplitLineColor);
        } else {
            splitLines[index]->SetPosition(x, y);
        }

        compositor.Enqueue(*splitLines[index]);
    }

    void VerticalScrollView::DrawOverscrollBar(Compositor& compositor, int32_t x, int32_t y, int32_t height)
    {
        overscrollBar = compositor.CreateState(x, y, Width, height, overscrollBarColor);
        compositor.Enqueue(*overscrollBar);
    }

    void VerticalScrollView::DrawScrollIndicator(Compositor& compositor, int32_t x, int32_t y, uint32_t color)
    {
        scrollIndicator = compositor.CreateState(x, y, scrollIndicatorWidth, scrollIndicatorHeight, color);
        compositor.Enqueue(*scrollIndicator);
    }

    void VerticalScrollView::DrawBackground(Compositor& compositor, int32_t x, int32_t y, int32_t height)
    {
        background = compositor.CreateState(x, y, Width, height, BackgroundColor);
        compositor.Enqueue(*background);
    }

    void VerticalScrollView::PrepareToOpen()
    {
        Scroll = 0;
    }

    void VerticalScrollView::PrepareToClose()
    {
        scrollIndicatorOpacity = 0;
    }

    int32_t VerticalScrollView::GetScrollMaxValue() const
    {
        return ScrollMax;
    }

    void VerticalScrollView::SetSplitLineColor(uint32_t color)
    {
        SplitLineColor = color;
        splitLines.clear();
    }

    Touch::TouchResponse VerticalScrollView::ProcessTouch(const Touch& tp, int32_t ParentRenderX, int32_t ParentRenderY,
                                                          int32_t modificator)
    {
        if(tp.GetState() == Touch::Pressed) {
            if(!animation) { // still scrolling
                touchActive = false;
                childDropped = false;
                prevDeltaY = 0;
                prevDeltaX = 0;
                animation = 0;
                dSpeed = 0;
                ClearSelection();
                currentOverscrollBarSize = 0;

                bool ownCheck = IsTouchPointInObject(tp.GetCurrentX() - ParentRenderX, tp.GetCurrentY() - ParentRenderY);

                if(ownCheck) { // Container selected
                    touchActive = true;
                    Guard lock { ClearWhileTouchMutex };

                    for(uint32_t i = 0; i < Elements.size(); i++) {
                        Touch::TouchResponse touch = Elements[i]->ProcessTouch(tp, ParentRenderX + X, ParentRenderY + Y - Scroll);
                        if(Touch::TouchHandled == touch || Touch::LongTouchHandled == touch) {
                            SetCurrentlySelectedComponent(Elements[i]);
                            return Touch::TouchHandled; // Child took control
                        }
                    }

                    childDropped = true;
                    return Touch::TouchHandled;
                }
                return Touch::TouchNotApplicable;
            }
            animation = 0;
            touchActive = true; // Continue scrolling
            prevDeltaY = tp.GetDeltaY();
        }

        if(!touchActive) {
            return Touch::TouchNotApplicable;
        }

        if(lastActiveChild && !childDropped) { // push data to the child

            Touch::TouchResponse res = lastActiveChild->ProcessTouch(tp, ParentRenderX + X, ParentRenderY + Y - Scroll);

            if(res == Touch::TouchReleased || res == Touch::TouchNotApplicable) {
                childDropped = true;

                // Skip already scrolled distance - avoid glitchy adjustment
                prevDeltaY = tp.GetDeltaY();
            }
        }

        if(childDropped) {
            int deltaY = prevDeltaY - tp.GetDeltaY();
            prevDeltaY = tp.GetDeltaY();
            int deltaX = tp.GetDeltaX() - prevDeltaX;
            prevDeltaX = tp.GetDeltaX();

            // Lock list while scrolling by finger
            static constexpr auto scrollingByFingerInertiaScale = 10;
            if(abs(tp.GetDeltaY()) >= Height / scrollingByFingerInertiaScale && !scrollingByFinger) {
                scrollingByFinger = true;
            }

            // Slide Event
            if(abs(deltaY) < Height / scrollingByFingerInertiaScale && abs(deltaX) > Width / scrollingByFingerInertiaScale && !scrollingByFinger) {
                if(deltaX > 0) {
                    Manager::GetInstance().GetEventsQueueInstance().push(&onSlideToLeft);
                } else if(deltaX < 0) {
                    Manager::GetInstance().GetEventsQueueInstance().push(&onSlideToRight);
                }

                touchActive = false;
                prevDeltaY = 0;
                prevDeltaX = 0;
                currentOverscrollBarSize = 0;
                scrollIndicatorOpacity = 0;
                scrollIndicatorTimestamp = 0;
                return Touch::TouchReleased;
            }

            int avg = 0;
            // NOLINTBEGIN
            if(scrollingEnabled) {
                if(deltaY != 0) {
                    // calculate scrolling speed by sampling 3 Touch::Moving Events
                    const int SAMPLES = 3;
                    speedSamples[++currentSample % SAMPLES] = deltaY;
                    int validSamples = 0;
                    for(int i = 0; i < SAMPLES; i++) {
                        if(speedSamples[i] != 0) {
                            avg += speedSamples[i];
                            ++validSamples;
                        }
                    }
                    if(validSamples < 3 && abs(avg) > 2) {
                        // undersampling, assume high acceleration due to a very short touch
                        avg = 45 * (avg < 0 ? -1 : 1);
                    } else {
                        avg /= validSamples;
                        // acceleration factor (experimental)
                        avg *= 1.2f;
                        if(abs(avg) < 25) {
                            // increase slow speeds, to force a user feedback
                            avg *= 2.f;
                        }
                        // set speed directly
                        dSpeed = avg;
                    }
                }
                if(tp.GetState() == Touch::Moving) {
                    // hold and drag scrolling
                    //            redrawList = true;
                    SetScrollingValue(Scroll + deltaY);
                }
            }

            if(tp.GetState() == Touch::Released) {
                if(!tp.GetDeltaY() && !avg) {
                    // stop the list, if there is no movement in the last few samples
                    dSpeed = 0;
                    animation = 0;
                } else {
                    if(dSpeed > 0.1f) {
                        animation = 1;
                    } else if(dSpeed < -0.1f) {
                        animation = -1;
                    } else {
                        animation = 0;
                    }
                }

                scrollingTimestamp = grvl::Callbacks()->get_timestamp();
                currentOverscrollBarSize = 0;
                touchActive = false;
                scrollingByFinger = false;
                prevDeltaY = 0;
                prevDeltaX = 0;
            }
        }

        // NOLINTEND

        return Touch::TouchHandled;
    }

    bool VerticalScrollView::FindPointerPath(int32_t x, int32_t y, std::vector<Component*>& path)
    {
        // also where it has no child: as for a touch, the whole view scrolls
        if(!IsUnderPointer(x, y)) {
            return false;
        }
        path.push_back(this);
        FindPointerPathInChildren(x - X, y - Y + Scroll, path);
        return true;
    }

    bool VerticalScrollView::ScrollByWheel(float deltaX, float deltaY)
    {
        if(!scrollingEnabled || deltaY == 0.0f) {
            return false;
        }

        // Keep what is less than a pixel, or a slow move on a touchpad would not scroll at all
        const float distance = deltaY * WheelStep + wheelRemainder;
        const int32_t pixels = static_cast<int32_t>(distance);
        const int32_t target = Clamp(Scroll + pixels, 0, ScrollMax);

        if(pixels != 0 && target == Scroll) {
            wheelRemainder = 0.0f;
            return false; // at the end, let the container scroll
        }
        wheelRemainder = distance - static_cast<float>(pixels);

        // stop scrolling started by a finger
        animation = 0;
        dSpeed = 0;
        currentOverscrollBarSize = 0;

        ScrollChange += target - Scroll;
        Scroll = target;

        scrollIndicatorOpacity = scrollIndicatorColor >> 24; // NOLINT
        scrollIndicatorTimestamp = grvl::Callbacks()->get_timestamp();
        return true;
    }

    void VerticalScrollView::CheckPlacement()
    {
        if(header) {
            header->CheckPlacement();
        }
    }

    void VerticalScrollView::EnableScrolling()
    {
        scrollingEnabled = true;
    }

    void VerticalScrollView::DisableScrolling()
    {
        scrollingEnabled = false;
    }

    void VerticalScrollView::EnableOverscrollBar()
    {
        overscrollBarEnabled = true;
    }

    void VerticalScrollView::DisableOverscrollBar()
    {
        overscrollBarEnabled = false;
    }

    void VerticalScrollView::SetOverscrollBar(bool enable)
    {
        overscrollBarEnabled = enable;
    }

    void VerticalScrollView::SetOverscrollBarColor(uint32_t color)
    {
        overscrollBarColor = color;
    }

    void VerticalScrollView::SetOverscrollBarSize(int32_t size)
    {
        if(size >= 0) {
            overscrollBarSize = size;
        }
    }

    void VerticalScrollView::InitFromXML(XmlElement xml)
    {
        this->SetOverscrollBar(xml.Attribute("overscrollEnabled").ElseStyle().Parse<bool>().GetOr(true));
        this->SetOverscrollBarSize(xml.Attribute("overscrollHeight").ElseStyle().Parse<uint32_t>().GetOr(50));
        this->SetVisible(xml.Attribute("visible").ElseStyle().Parse<bool>().GetOr(true));

        AbstractView::InitFromXML(xml);
    }

    void VerticalScrollView::Refresh()
    {
        itemsHeight = 0;
        for(auto& child : Elements) {
            if(child->IsVisible()) {
                AdjustScrollViewHeight(child);
            }
        }
        ScrollMax = max(itemsHeight - Height, 0);
    }

    void VerticalScrollView::PopulateJavaScriptObject(JSObjectBuilder& jsObjectBuilder)
    {
        AbstractView::PopulateJavaScriptObject(jsObjectBuilder);
        jsObjectBuilder.AttachMemberFunction("Refresh", VerticalScrollView::JSRefreshWrapper, 0);
        jsObjectBuilder.AddProperty("scroll", VerticalScrollView::JSGetScrollWrapper, VerticalScrollView::JSSetScrollWrapper);
    }

    duk_ret_t VerticalScrollView::JSRefreshWrapper(duk_context* ctx)
    {
        duk_push_this(ctx);
        duk_get_prop_string(ctx, -1, JSEngine::C_OBJECT_POINTER_KEY);
        VerticalScrollView* verticalScrollView = static_cast<VerticalScrollView*>(duk_to_pointer(ctx, -1));
        if(!verticalScrollView) {
            return 0;
        }

        verticalScrollView->Refresh();

        return 0;
    }

    void VerticalScrollView::CollectColorProperties(std::vector<ColorProperty>& properties) const
    {
        AbstractView::CollectColorProperties(properties);
        properties.insert(properties.end(),
                          {
                              { "splitLineColor", nullptr, CallSetter<VerticalScrollView, &VerticalScrollView::SetSplitLineColor> },
                              { "overscrollColor", nullptr, CallSetter<VerticalScrollView, &VerticalScrollView::SetOverscrollBarColor> },
                              { "scrollIndicatorColor", nullptr, CallSetter<VerticalScrollView, &VerticalScrollView::SetScrollIndicatorColor> },
                          });
    }

} /* namespace grvl */
