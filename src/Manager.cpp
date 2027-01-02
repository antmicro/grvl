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
#include <grvl/ParsingUtils.h>
#include <grvl/Transition.h>
#include <grvl/XMLPreprocessor.h>

#include <algorithm>
#include <cassert>
#include <grvl/File.h>
#include <grvl/JSEngine.h>
#include <grvl/render/SoftwareCompositor.h>
#include <grvl/render/SoftwareRasterizer.h>
#include <grvl/render/SoftwareRasterizerState.h>

#include <tinyxml2.h>

#ifndef GRVL_VER
#define GRVL_VER "unknown"
#endif

#ifdef __ZEPHYR__
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(MANAGER, LOG_LEVEL_INF);
#endif

namespace grvl {

    static bool register_core_widgets()
    {
        register_widget<Button>();
        register_widget<Separator>();
        register_widget<Clock>();
        register_widget<Label>();
        register_widget<Image>();
        register_widget<CircleProgressBar>();
        register_widget<GridView>();
        register_widget<CustomView>();
        register_widget<ListView>();
        register_widget<ListItem>();
        register_widget<GridRow>();
        register_widget<Panel>();
        register_widget<ProgressBar>();
        register_widget<Slider>();
        register_widget<SwitchButton>();
        register_widget<ScrollPanel>();
        register_widget<Division>();
        register_widget<Checkbox>();
        register_widget<Graph>();
        register_widget<GridCanvas>();
        register_widget<KeyboardKey>();
        register_widget<TextInput>();

        return true;
    }

    // facilities widget registration
    static bool registry_sentinel = register_core_widgets();

    static std::string DirOf(const std::string& path)
    {
        const size_t pos = path.find_last_of("/\\");
        return (pos == std::string::npos) ? std::string(".") : path.substr(0, pos);
    }

    static int32_t ProcessIncludes(tinyxml2::XMLNode* parent, const std::string& baseDir, int depth)
    {
        using namespace tinyxml2;

        if(depth > 16) {
            return -1; // Include loop
        }

        XMLNode* child = parent->FirstChild();

        while(child != nullptr) {
            XMLNode* next = child->NextSibling();
            XMLElement* elem = child->ToElement();

            if(elem != nullptr && std::strcmp(elem->Name(), "xi:include") == 0) {
                const char* href = elem->Attribute("href");
                if(href == nullptr) {
                    return -1;
                }

                const std::string path = baseDir + "/" + href;

                File file { path.c_str() };
                const std::string raw = file.ReadString();
                if(raw.empty()) {
                    Log(ERROR, "Cannot read included file: %s", path.c_str());
                    return -1;
                }

                std::string source;
                std::string error;
                if(!XMLPreprocessor::EscapeExpressions(raw, source, error)) {
                    Log(ERROR, "%s: %s", path.c_str(), error.c_str());
                    return -1;
                }

                XMLDocument sub;
                if(sub.Parse(source.c_str(), source.length()) != XML_SUCCESS) {
                    Log(ERROR, "Cannot parse included file: %s", path.c_str());
                    return -1;
                }

                if(ProcessIncludes(&sub, DirOf(path), depth + 1) != 0) {
                    return -1;
                }

                // Get the root after the nested includes: the root itself
                // can be an xi:include that was replaced.
                XMLElement* subRoot = sub.RootElement();
                if(subRoot == nullptr) {
                    return -1;
                }

                // A <doc> root is a wrapper for a file with more than one
                // top-level element: insert its children, not the wrapper.
                XMLNode* last = child;
                if(std::strcmp(subRoot->Name(), "doc") == 0) {
                    for(const XMLNode* node = subRoot->FirstChild(); node != nullptr; node = node->NextSibling()) {
                        last = parent->InsertAfterChild(last, node->DeepClone(parent->GetDocument()));
                    }
                } else {
                    parent->InsertAfterChild(last, subRoot->DeepClone(parent->GetDocument()));
                }
                parent->DeleteChild(child);
            } else if(elem != nullptr) {
                if(ProcessIncludes(child, baseDir, depth + 1) != 0) {
                    return -1;
                }
            }

            child = next;
        }

        return 0;
    }

    static inline float MotionFunc(float x)
    {
        return (sin(3.1415f * x - 1.57f) + 1) / 2; // NOLINT(readability-magic-numbers)
    }

    static void ClosePopupCallback(void* sender, const Event::ArgVector& Args)
    {
        Manager* man = &Manager::GetInstance();
        man->ClosePopup();
    }

    static void ShowPopupCallback(void* sender, const Event::ArgVector& Args)
    {
        Manager* man = &Manager::GetInstance();
        man->ShowPopup(Args[0].c_str());
    }

    static void ShowKeyboardCallback(void* sender, const Event::ArgVector& Args)
    {
        Manager* man = &Manager::GetInstance();
        man->ShowKeyboard();
    }

    static void KeyboardAddFromKeyCallback(void* sender, const Event::ArgVector& Args)
    {
        KeyboardKey* keyboardKey = static_cast<KeyboardKey*>(sender);
        if(!keyboardKey) {
            return;
        }
        Keyboard* parentKeyboard = keyboardKey->GetParentKeyboard();
        if(!parentKeyboard) {
            return;
        }
        TextInput* textInput = parentKeyboard->GetCurrentInputDestination();
        if(!textInput) {
            return;
        }
        textInput->Append(keyboardKey->GetCurrentValue());
    }

    static void KeyboardRemoveLastCharacterCallback(void* sender, const Event::ArgVector& Args)
    {
        auto& manager = Manager::GetInstance();
        auto textInput = manager.GetActiveInput();
        if(!textInput) {
            return;
        }
        textInput->RemoveLastCharacter();
    }

    static void ClearCurrentInputCallback(void* sender, const Event::ArgVector& Args)
    {
        auto& manager = Manager::GetInstance();
        auto textInput = manager.GetActiveInput();
        if(!textInput) {
            return;
        }
        textInput->Clear();
    }

    static void SwitchKeyboardKeysCallback(void* sender, const Event::ArgVector& Args)
    {
        Manager* man = &Manager::GetInstance();
        man->SwitchKeyboardKeys();
    }

    static void ChangeScreenCallback(void* sender, const Event::ArgVector& Args)
    {
        int8_t screen_animation = 0;
        Manager* man = &Manager::GetInstance();

        if(Args.size() > 1) {
            std::string arg = Args[1].c_str();
            string_to_lower(arg);

            if(arg == "animate_left")
                screen_animation = -1;
            if(arg == "animate_right")
                screen_animation = 1;
            if(arg == "animate_none")
                screen_animation = 0;
            if(arg == "animate_crossfade")
                screen_animation = 2;
        }
        man->SetActiveScreen(Args[0].c_str(), screen_animation);
    }

    static constexpr auto defaultScrollingDuration = 400;

    Manager::Manager(uint32_t width, uint32_t height, std::unique_ptr<Compositor> compositor)
        : flips(0)
        , TopPanel(nullptr)
        , BottomPanel(nullptr)
        , StartHeader(nullptr)
        , TargetHeader(nullptr)
        , ActiveScreen(nullptr)
        , TargetScreen(nullptr)
        , AnimationWindowOffset(0)
        , CurrentTimestamp(0)
        , BeginTimestamp(0)
        , PointerTimestamp(0)
        , KeyPressTimestamp(0)
        , ManagerState(Loading)
        , LoadingImageVisible(true)
        , CurrentPopup(NULL)
        , ScrollingDuration(defaultScrollingDuration)
        , compositor(std::move(compositor))
        , previousTouchState(false)
        , touchToPopup(false)
        , timeoutedPopupMode(false)
        , longPressActive(false)
        , keyActive(false)
        , touchAreaModificator(0)
        , dotColor(0x00000000)
        , dotActiveColor(0x00000000)
        , dotDistance(0)
        , dotRadius(0)
        , dotYPos(0)
        , debugDot(0)
        , initialTransparency(1.0)
        , desiredTransparency(1.0)
        , currentTransparency(1.0)
        , fadeBeginTimestamp(0)
        , fadeEndTimestamp(0)
    {

        this->width = width;
        this->height = height;

        this->last_input_timestamp.store(grvl::Callbacks()->get_timestamp());
        this->last_redraw_timestamp.store(0);

        AddCallbackToContainer("ChangeScreen", ChangeScreenCallback);
        AddCallbackToContainer("ClosePopup", ClosePopupCallback);
        AddCallbackToContainer("ShowKeyboard", ShowKeyboardCallback);
        AddCallbackToContainer("AppendFromKeyboardKey", KeyboardAddFromKeyCallback);
        AddCallbackToContainer("RemoveLastCharacterFromCurrentInput", KeyboardRemoveLastCharacterCallback);
        AddCallbackToContainer("ClearCurrentInput", ClearCurrentInputCallback);
        AddCallbackToContainer("SwitchKeyboardKeys", SwitchKeyboardKeysCallback);
        AddCallbackToContainer("ShowPopup", ShowPopupCallback);
    }

    Manager::EventQueue& Manager::GetEventsQueueInstance()
    {
        return eventsQueue;
    }

    void Manager::SetWorkingDirectory(std::string path)
    {
        workingDirectory = path;
    }

    std::string Manager::GetWorkingDirectory()
    {
        return workingDirectory;
    }

    Manager& Manager::SetOverlayInfo(const std::string& info)
    {
        overlayInfo = info;
        return *this;
    }

    uint32_t Manager::GetWidth() const
    {
        return width;
    }

    uint32_t Manager::GetHeight() const
    {
        return height;
    }

    Manager& Manager::SetTransparency(float value, uint32_t milliseconds)
    {
        if(value <= 1.0f && value >= 0.0f) {
            desiredTransparency = value;
            initialTransparency = currentTransparency;
            fadeBeginTimestamp = grvl::Callbacks()->get_timestamp();
            if(milliseconds == 0) {
                desiredTransparency = currentTransparency = initialTransparency = value;
            } else {
                fadeEndTimestamp = fadeBeginTimestamp + milliseconds;
            }
        }
        return *this;
    }

    Manager& Manager::SetLoaderCallback(const ContentManager::LoaderCallback& callback)
    {
        contentManager.SetLoaderCallback(callback);
        return *this;
    }

    Manager::~Manager()
    {
        Screens.clear();
        FontContainer.clear();
    }

    Panel* Manager::GetTopPanel()
    {
        return TopPanel;
    }

    Panel* Manager::GetBottomPanel()
    {
        return BottomPanel;
    }

    std::vector<AbstractView*>& Manager::GetScreensCollection()
    {
        return Screens;
    }

    AbstractView* Manager::GetLastScreen()
    {
        return Screens.back();
    }

    Manager& Manager::AddScreen(AbstractView* screen)
    {
        Screens.push_back(screen);
        Screens.back()->SetSize(width, height - GetTopPanelHeight() - GetBottomPanelHeight());
        return *this;
    }

    Manager& Manager::AddPopup(Popup* popup)
    {
        if(popup) {
            PopupsContainer.push_back(popup);
        }
        return *this;
    }

    Manager& Manager::SetActiveScreen(const char* activeScreenId, int8_t direction)
    {
        if(!Screens.empty()) {
            AbstractView* NewScreen;

            for(AbstractView* screen : Screens) {
                if(screen->GetId() == activeScreenId) {
                    if(ActiveScreen) {
                        ActiveScreen->ClearTouch();
                        ActiveScreen->PrepareToClose();
                    }

                    NewScreen = screen;
                    NewScreen->PrepareToOpen();
                    ApplyAutoFocus(NewScreen);

                    screen->CheckPlacement();
                    if(direction != 0 && ScrollingDuration > 0) {
                        Animate(ActiveScreen, NewScreen, direction);
                    } else {
                        ActiveScreen = NewScreen;

                        // In case of animation this happens after the animation ends
                        if(TopPanel) {
                            TopPanel->SetVisible(ActiveScreen->GetGlobalPanelVisibility());
                        }
                    }
                    return *this;
                }
            }
        }
        Log(ERROR, "Screen \"%s\" does not exist!", activeScreenId);
        return *this;
    }

    void Manager::Animate(AbstractView* startScreen, AbstractView* targetScreen, int8_t direction)
    {
        int32_t startHeadersHeight = 0;
        int32_t targetHeadersHeight = 0;
        int32_t headerHeight = 0;

        StartHeader = startScreen->GetHeader();
        TargetHeader = targetScreen->GetHeader();
        TargetScreen = targetScreen;

        if(TopPanel) {
            headerHeight = TopPanel->GetHeight();
        }

        if(StartHeader) {
            startHeadersHeight = StartHeader->GetHeight();
        }
        startHeadersHeight += headerHeight * startScreen->GetGlobalPanelVisibility();

        if(TargetHeader) {
            targetHeadersHeight = TargetHeader->GetHeight();
        }
        targetHeadersHeight += headerHeight * targetScreen->GetGlobalPanelVisibility();

        switch(direction) {
            case 1:
                ManagerState = ToTheRight;
                break;
            case -1:
                ManagerState = ToTheLeft;
                break;
            case 2:
                ManagerState = CrossFade;
                break;
            case 0:
            default:
                ManagerState = Refreshing;
                AnimationWindowOffset = 0;
                return;
        }

        startScreen->SetSize(width, height - GetBottomPanelHeight() - startHeadersHeight);
        targetScreen->SetSize(width, height - GetBottomPanelHeight() - targetHeadersHeight);

        AnimationWindowOffset = width;

        startScreen->Draw(*compositor, 0, startHeadersHeight);

        targetScreen->Draw(
            *compositor, 0, targetHeadersHeight);

        if(targetHeadersHeight) { // Fill space under header
            animateTargetHeaderRastState = compositor->CreateState(
                0, GetTopPanelHeight(), targetScreen->GetWidth(),
                targetHeadersHeight, targetScreen->GetBackgroundColor());
            compositor->Enqueue(*animateTargetHeaderRastState);
        }

        BeginTimestamp = grvl::Callbacks()->get_timestamp();
    }

    Manager& Manager::SetLoadingImage(const Image& image)
    {
        LoadingImage = image;
        return *this;
    }

    void Manager::InitializationFinished()
    {
        ManagerState = Refreshing;
        SetLoadingImageVisibility(0);
        Draw();
    }

    Manager& Manager::SetLoadingImageVisibility(uint8_t visible)
    {
        LoadingImageVisible = visible;
        if(!LoadingImage.IsEmpty()) {
            LoadingImage.SetActiveFrame(0);
        }
        return *this;
    }

    void Manager::DrawNextLoadingFrame()
    {
        if(!LoadingImage.IsEmpty() && LoadingImageVisible) {
            int frames = LoadingImage.GetContent()->GetNumberOfFrames();
            if(frames > 1) {
                static constexpr auto freqTwicePerSecond = 500;
                uint32_t activeFrame = (grvl::Callbacks()->get_timestamp() % freqTwicePerSecond) / ceil((double)freqTwicePerSecond / frames);
                LoadingImage.SetActiveFrame(activeFrame);
            }
            LoadingImage.Draw(*compositor, 0, 0);
            if(!LogoImage.IsEmpty()) {
                LogoImage.Draw(*compositor, 0, 0);
            }
        }
    }

    Manager& Manager::SetCollectionImage(const Image& image)
    {
        CollectionImage = image;
        CollectionImage.SetPosition(0, 0);
        dotRadius = CollectionImage.GetWidth() / 2;
        return *this;
    }

    AbstractView* Manager::GetActiveScreen()
    {
        return ActiveScreen;
    }

    Manager& Manager::AddImageContentToContainer(std::string name, ImageContent* image)
    {
        contentManager.RegisterContent(name, image);

        return *this;
    }

    Manager& Manager::BindImageContentToImage(const std::string& contentName, Image* image)
    {
        image->ReplaceDelegate(contentManager.RequestImage(contentName));
        return *this;
    }

    Manager& Manager::AddCallbackToContainer(const std::string& name, Event::CallbackPointer Callback)
    {
        if(Callback == NULL) {
            return *this;
        }
        EventsContainer[name] = Callback;
        return *this;
    }

    Event::CallbackPointer Manager::GetCallbackFromContainer(const std::string& name) const
    {
        EventsContainerMap::const_iterator searchImage = EventsContainer.find(name);
        if(searchImage != EventsContainer.end()) {
            return searchImage->second;
        }
        return NULL;
    }

    Event Manager::GetOrCreateCallback(const std::string& callbackFunctionName, const Event::ArgVector& callbackArgs)
    {
        if(Event::CallbackPointer foundCallback = GetCallbackFromContainer(callbackFunctionName)) {
            return Event { foundCallback, callbackArgs };
        }

        return JSEngine::CreateJavaScriptFunctionCallEvent(callbackFunctionName, callbackArgs);
    }

    Event Manager::GetOrCreateCallback(const CallbackDefinition& callbackDefinition)
    {
        return GetOrCreateCallback(callbackDefinition.functionName, callbackDefinition.args);
    }

    int8_t Manager::IsInitializationFinished()
    {
        return ManagerState != Loading;
    }

    bool Manager::NeedsFrames() const
    {
        return ManagerState != Refreshing
            || currentTransparency != desiredTransparency
            || keyActive
            || timeoutedPopupMode
            || TouchEvent.GetState() != Touch::Idle
            || compositor->InhibitionRequested()
            || Transition::AnyRunning();
    }

    Manager& Manager::AddFontToFontContainer(const std::string& name, Font* font)
    {
        FontContainer[name] = font;
        return *this;
    }

    void Manager::AddKeyMappingToContainer(uint32_t code, const std::string& name, uint32_t repeat)
    {
        if(code == 0x0) {
            return;
        }
        KeyData k;
        k.name = name; // NOLINT
        k.repeat = repeat;
        KeyMappingContainer[code] = k;
    }

    void Manager::AddDefaultKeyMappingToContainer(uint32_t code, const std::string& name, uint32_t repeat)
    {
        if(code != 0 && KeyMappingContainer.find(code) == KeyMappingContainer.end()) {
            AddKeyMappingToContainer(code, name, repeat);
            KeyMappingContainer[code].isDefault = true;
        }
    }

    Manager& Manager::SetFontCallback(const FontLoader& callback)
    {
        font_callback = callback;
        return *this;
    }

    void Manager::SetRenderCallback(const std::function<void(Painter&)>& callback)
    {
        this->render_callback = callback;
    }

    Font* Manager::GetFontFromContainer(const std::string& name) const
    {
        if(name.empty()) {
            return nullptr;
        }

        auto it = FontContainer.find(name);

        if(it == FontContainer.end()) {

            // notify callback, it then has a chance to load the font
            font_callback(name);
            it = FontContainer.find(name);
        }

        if(it != FontContainer.end()) {
            return it->second;
        }

        return nullptr;
    }

    Font* Manager::GetDefaultFontFromContainer() const
    {
        if(!FontContainer.empty()) {
            FontContainerMap::const_iterator searchFont = FontContainer.find("default");
            if(searchFont != FontContainer.end()) {
                return searchFont->second;
            }
        }
        Log(ERROR, "Default font doesn't exist.");
        return NULL;
    }

    const char* Manager::GetFontName(const Font* font) const
    {
        const std::string* name = nullptr;
        for(const auto& [candidate, candidateFont] : FontContainer) {
            if(candidateFont == font && (name == nullptr || candidate < *name)) {
                name = &candidate;
            }
        }
        return name ? name->c_str() : "";
    }

    Font* Manager::GetFontPointer(const char* fontName) const
    {
        Font* font = nullptr;

        if(fontName) {
            font = GetFontFromContainer(fontName);
        }

        if(!font && (strcmp(fontName, "normal") != 0)) {
            Log(WARN, "Font \"%s\" doesn't exist. Using \"normal\"!", fontName);
            font = GetFontFromContainer("normal");
        }

        if(!font) {
            Log(WARN, "Font \"normal\" doesn't exist. Using default font!");
            font = GetDefaultFontFromContainer();
        }

        return font;
    }

    AbstractView* Manager::GetScreen(const char* id)
    {
        for(AbstractView* screen : Screens) {
            if(screen->GetId() == id) {
                return screen;
            }
        }

        return nullptr;
    }

    AbstractView* Manager::GetScreen(int id)
    {
        if((int)Screens.size() > id) {
            return Screens[id];
        }
        return NULL;
    }

    Popup* Manager::GetPopupInstance()
    {
        return CurrentPopup;
    }

    Popup* Manager::OpenPopup(const char* name)
    {
        // consider removing the handling of this edge case
        if(name == nullptr) {
            name = "";
        }

        Popup* popup = GetPopupFromContainer(name);

        if(popup == nullptr) {
            Log(ERROR, "popup definition '%s' not found!", name);
            return nullptr;
        }

        if(CurrentPopup != nullptr && popup != CurrentPopup) {
            Log(WARN, "Another popup already present!");
            return nullptr; // TODO: implement popup queue
        }

        return CurrentPopup = popup;
    }

    void Manager::ShowPopup(const char* Name, const char* Message)
    {
        if(Popup* popup = OpenPopup(Name)) {
            popup->SetMessage(Message);
            ShowPopup();
        }
    }

    void Manager::ShowPopup(const char* Name)
    {
        if(Popup* popup = OpenPopup(Name)) {
            ShowPopup();
            (void)popup;
        }
    }

    void Manager::ShowPopup(const char* Name, uint32_t milliseconds)
    {
        if(Popup* popup = OpenPopup(Name)) {
            timeoutedPopupMode = true;
            popup->SetTimestamp(grvl::Callbacks()->get_timestamp() + milliseconds);
            ShowPopup();
        }
    }

    void Manager::ShowPopup(const char* Name, const char* Message, uint32_t milliseconds)
    {
        if(Popup* popup = OpenPopup(Name)) {
            timeoutedPopupMode = true;
            popup->SetTimestamp(grvl::Callbacks()->get_timestamp() + milliseconds);
            popup->SetMessage(Message);
            ShowPopup();
        }
    }

    void Manager::ShowKeyboard()
    {
        assert(keyboard && "Keyboard must be defined to show it");
        assert(activeInput && "Active input must be valid");

        if(CurrentPopup != nullptr) {
            return; // TODO: implement popup queue
        }

        CurrentPopup = keyboard;
        keyboard->SetCurrentInputDestination(activeInput);
        ShowPopup();
    }

    void Manager::SetActiveInput(TextInput* destinationInput)
    {
        activeInput = destinationInput;
        if(destinationInput) {
            destinationInput->ResetCursorBlink();
        } else {
            if(keyboard) {
                keyboard->SetCurrentInputDestination(nullptr);
            }
        }

        if(destinationInput && keyboard && keyboard->HasAutoPopoup()) {
            ShowKeyboard();
        }
    }

    void Manager::RequestAutoFocus(const char* elementId)
    {
        if(!elementId || *elementId == '\0') {
            Log(ERROR, "autoFocus needs the element to have an id");
            return;
        }

        if(!autoFocusElementId.empty() && autoFocusElementId != elementId) {
            Log(WARN, "autoFocus already requested by \"%s\", replacing it with \"%s\"",
                autoFocusElementId.c_str(), elementId);
        }

        autoFocusElementId = elementId;
    }

    void Manager::ApplyAutoFocus(AbstractView* screen)
    {
        if(autoFocusElementId.empty() || !screen) {
            return;
        }

        // The screen that is opening may not hold the element; leave the
        // current focus alone when it does not.
        if(auto* input = dynamic_cast<TextInput*>(screen->GetElement(autoFocusElementId.c_str()))) {
            SetActiveInput(input);
        }
    }

    TextInput* Manager::GetActiveInput()
    {
        return activeInput;
    }

    void Manager::SwitchKeyboardKeys()
    {
        assert(CurrentPopup == keyboard && "SwitchKeyboardKeys shouldn't be called if keyboard isn't shown");

        keyboard->SwitchKeys();
    }

    Manager& Manager::KeepPopupVisible(uint32_t milliseconds)
    {
        if(CurrentPopup && timeoutedPopupMode) {
            CurrentPopup->SetTimestamp(grvl::Callbacks()->get_timestamp() + milliseconds);
        }
        return *this;
    }

    void Manager::ShowPopup()
    {
        if(CurrentPopup) {
            CurrentPopup->Show();
            // there is none yet when autoFocus shows the keyboard on the first screen
            if(ActiveScreen) {
                ActiveScreen->ClearTouch();
                Draw();
            }
        }
    }

    bool Manager::GetGlobalTopPanelVisibility()
    {
        if(ActiveScreen) {
            return ActiveScreen->GetGlobalPanelVisibility();
        }
        return true;
    }
    int32_t Manager::GetTopPanelHeight()
    {
        if(TopPanel && TopPanel->IsVisible() && GetGlobalTopPanelVisibility()) {
            return TopPanel->GetHeight();
        }
        return 0;
    }

    int32_t Manager::GetTotalHeadersHeight()
    {
        int32_t topHeight = GetTopPanelHeight();
        int32_t headerHeight = 0;
        if(ActiveScreen && ActiveScreen->GetHeader() && ActiveScreen->GetHeader()->IsVisible()) {
            headerHeight = ActiveScreen->GetHeader()->GetHeight();
        }

        return topHeight + headerHeight;
    }

    int32_t Manager::GetBottomPanelHeight()
    {
        if(BottomPanel && BottomPanel->IsVisible()) {
            return BottomPanel->GetHeight();
        }
        return 0;
    }

    Manager& Manager::SetTouchAreaModificator(int32_t modificator)
    {
        touchAreaModificator = modificator;
        return *this;
    }

    int32_t Manager::GetTouchAreaModificator(void) const
    {
        return touchAreaModificator;
    }

    void Manager::ClosePopup()
    {
        if(CurrentPopup && CurrentPopup->IsVisible()) {
            CurrentPopup->Hide();
            CurrentPopup = NULL;
            timeoutedPopupMode = false;
            Draw();
        }
    }

    Manager& Manager::SetPopupPointer(Popup* popup)
    {
        CurrentPopup = popup;
        return *this;
    }
    bool Manager::IsPopupVisible()
    {
        return CurrentPopup && CurrentPopup->IsVisible();
    }

    Manager& Manager::SetScrollingDuration(uint32_t milliseconds)
    {
        static constexpr auto maxScrollingDuration = 30000;
        if(milliseconds > maxScrollingDuration) {
            milliseconds = maxScrollingDuration;
        }
        ScrollingDuration = milliseconds;
        return *this;
    }

    uint32_t Manager::GetScrollingDuration(void) const
    {
        return ScrollingDuration;
    }

    Manager::State Manager::GetState()
    {
        return ManagerState;
    }

    bool Manager::ShouldRedraw()
    {
        const uint64_t now = grvl::Callbacks()->get_timestamp();

        if(!throttle_on_idle) {
            return true;
        }

        uint64_t last_timestamp = std::max(
            last_input_timestamp.load(),
            last_request_timestamp.load());

        return now - last_timestamp < active_render_timeout_ms
            || frame_requested
            || now - last_redraw_timestamp.load() >= idle_render_interval_ms
            || NeedsFrames();
    }

    void Manager::SetIdleThrottle(bool throttle)
    {
        this->throttle_on_idle = throttle;
    }

    void Manager::ScheduleRedraw()
    {
        last_request_timestamp.store(grvl::Callbacks()->get_timestamp());
    }

    void Manager::MarkUserActivity()
    {
        last_input_timestamp.store(grvl::Callbacks()->get_timestamp());
    }

    void Manager::SetInputListener(const InputListener& listener)
    {
        inputListener = listener;
    }

    uint64_t Manager::GetLastInputTimestamp()
    {
        return last_input_timestamp.load();
    }

    void Manager::Draw()
    {
        last_redraw_timestamp.store(grvl::Callbacks()->get_timestamp());
        frame_requested = false;
        compositor->ClearInactivityInhibition();

        switch(ManagerState) {
            case Loading: {
                if(bgRastState == nullptr) {
                    bgRastState = compositor->CreateState(0, 0, width, height, ActiveScreen->GetBackgroundColor());
                }
                compositor->Enqueue(*bgRastState);
                DrawNextLoadingFrame();
                ApplyTransparency();
                return;
            }
            case ToTheLeft:
            case ToTheRight:
            case CrossFade: {
                if(UpdateAnimationWindowOffset()) {
                    // TODO: do the actual blending.
                }
                if(AnimationWindowOffset <= 0) {
                    ActiveScreen = TargetScreen;
                    if(TopPanel) {
                        TopPanel->SetVisible(ActiveScreen->GetGlobalPanelVisibility());
                    }
                    ManagerState = Refreshing;
                    if(auto* swCompositor = dynamic_cast<SoftwareCompositor*>(compositor.get())) {
                        grvl::Callbacks()->set_layer_pointer(reinterpret_cast<uintptr_t>(swCompositor->GetFramebufferPointer()));
                    }
                }
                break;
            }
            case Refreshing: {
                DrawShadowBuffer(screenBackground, 0xFF);

                if(ActiveScreen) {
                    ActiveScreen->SetSize(width, height - GetTotalHeadersHeight() - GetBottomPanelHeight());
                    ActiveScreen->Render(*compositor, 0, GetTotalHeadersHeight());
                }
                break;
            }
            default: {
                // unknown state-
                break;
            }
        }

        if(TopPanel && TopPanel->IsVisible() && GetGlobalTopPanelVisibility()) {
            TopPanel->Render(*compositor, 0, 0);
        }

        if(ActiveScreen && ActiveScreen->GetHeader() && ActiveScreen->GetHeader()->IsVisible()) {
            ActiveScreen->GetHeader()->Render(*compositor, 0, GetTopPanelHeight());
        }

        if(BottomPanel && BottomPanel->IsVisible()) {
            BottomPanel->Render(*compositor, 0, height - GetBottomPanelHeight());
        }

        if(ActiveScreen && ActiveScreen->GetCollectionSize() > 0) {
            DrawDots(ActiveScreen->GetCollectionSize(), ActiveScreen->GetPositionInCollection());
        }

        if(CurrentPopup && CurrentPopup->IsVisible()) {
            DrawShadowBuffer(popupShadow, 0x7F);
            CurrentPopup->Render(*compositor, 0, 0);
        }

        ApplyTransparency();

        // Debug touch point
        static constexpr auto touchDelay = 2000;
        if(debugDot && (TouchEvent.GetState() != Touch::Idle || PointerTimestamp > (grvl::Callbacks()->get_timestamp() - touchDelay))) {
            if(debugDotRastState == nullptr) {
                debugDotRastState = compositor->CreateState(0, 0, 12, 12, Format::ARGB8888);
                debugDotRastState->GetRasterizer().FillCircle(1, 1, 5, COLOR_ARGB8888_RED);
            }
            debugDotRastState->SetPosition(TouchEvent.GetCurrentX(), TouchEvent.GetCurrentY());
            compositor->Enqueue(*debugDotRastState);
        }

        compositor->WaitForQueue();
        render_callback(compositor->GetFramebufferPainter());
        DrawOverlay();
        compositor->FinishFrame();
        flips++;
    }

    void Manager::DrawOverlay()
    {

        auto ftos = [](float value, int precision) -> std::string {
            char text[32];
            snprintf(text, sizeof(text), "%.*f", precision, value);
            return text;
        };

        if(perf.overlay == Performance::NONE) {
            return;
        }

        Font* font = GetFontPointer("normal");
        const uint32_t fg = Color { 200, 200, 255, 255 }.pack(Format::ARGB8888);
        const uint32_t bg = Color { 0, 0, 0, 20 }.pack(Format::ARGB8888);

        int32_t y = 20;
        auto drawLine = [&](const std::string& text) {
            compositor->GetFramebufferPainter().DrawString(font, 4, y, text, fg, bg);
            y += 20;
        };

        const float ns_to_ms = 1.0 / 1000'000.0;

        std::string needs_frames = NeedsFrames() ? "yes" : "no";
        std::string should_redraw = ShouldRedraw() ? "yes" : "no";
        std::string last_input = std::to_string(last_input_timestamp.load());
        std::string last_request = std::to_string(last_request_timestamp.load());
        std::string last_redraw = std::to_string(last_redraw_timestamp.load());

        std::string config = throttle_on_idle
            ? " throttle=[idle: " + std::to_string(idle_render_interval_ms) + "ms, timeout: " + std::to_string(active_render_timeout_ms) + "ms]"
            : " throttle=off";

        std::string res = std::to_string(GetWidth()) + "x" + std::to_string(GetHeight());
        drawLine("FPS: " + std::to_string(perf.fps) + " (~" + ftos(perf.mspt, 2) + "ms/t) " + res + config + (perf.status ? std::string(" ") + perf.status : ""));
        drawLine(compositor->GetDebugString());
        drawLine(std::string("grvl: ") + GRVL_VER);

        if(!overlayInfo.empty()) {
            drawLine("app: " + overlayInfo);
        }

        if(perf.overlay == Performance::MINIMAL) {
            return;
        }

        size_t script_ns = perf.script_times.avg();
        size_t draw_ns = perf.draw_times.avg();
        size_t swap_ns = perf.swap_times.avg();

        drawLine("In=" + last_input + ", Rq=" + last_request + ", Rd=" + last_redraw);
        drawLine("needs-frames=" + needs_frames + ", should-redraw=" + should_redraw);

        drawLine("J: " + ftos(script_ns * ns_to_ms, 4) + "ms"); // events, JS, etc.
        drawLine("D: " + ftos(draw_ns * ns_to_ms, 4) + "ms"); // main drawing
        drawLine("S: " + ftos(swap_ns * ns_to_ms, 4) + "ms"); // time spent between MainLoopIteration() calls (includes Swaping time)
        drawLine("T: " + ftos((script_ns + draw_ns + swap_ns) * ns_to_ms, 4) + "ms"); // total time spent per frame
    }

    void Manager::DrawShadowBuffer(Shadow& shadow, uint8_t alpha)
    {
        // A screen-sized single color state, recreated when its alpha changes
        if(shadow.state == nullptr || shadow.alpha != alpha) {
            const auto [width, height] = compositor->GetSize();
            shadow.state = compositor->CreateState(0, 0, width, height, static_cast<uint32_t>(alpha) << 24);
            shadow.alpha = alpha;
        }

        compositor->Enqueue(*shadow.state);
    }

    void Manager::ApplyTransparency()
    {
        // Compute current transparency
        if(currentTransparency != desiredTransparency) {
            CurrentTimestamp = grvl::Callbacks()->get_timestamp();
            float deltaTransparency = desiredTransparency - initialTransparency;
            float deltaTime = (float)(CurrentTimestamp - fadeBeginTimestamp) / (float)(fadeEndTimestamp - fadeBeginTimestamp);
            if(deltaTime > 1.0f) {
                currentTransparency = desiredTransparency;
            } else {
                currentTransparency = initialTransparency + (deltaTransparency) * (deltaTime);
            }
        }
        // Apply transparency
        if(currentTransparency < 1.0f) {
            DrawShadowBuffer(fadeShadow, 0xff - 0xff * currentTransparency);
        }
    }

    void Manager::DrawDots(uint32_t numberOfDots, uint32_t activeDot)
    {
        if(dotYPos - dotRadius < 0 || dotYPos + dotRadius > (int32_t)height) {
            return;
        }

        int32_t XCenter;
        int XBegin;
        XCenter = width / 2;
        // odd parity
        if(numberOfDots % 2) {
            XBegin = XCenter - CollectionImage.GetWidth() / 2 - (dotDistance * (numberOfDots - 1) / 2);
        }
        // even parity
        else {
            XBegin = XCenter - CollectionImage.GetWidth() / 2 - (dotDistance / 2) - (dotDistance * ((numberOfDots / 2) - 1));
        }

        if(XBegin - dotRadius < 0) {
            return;
        }

        if(dotsRastState != nullptr) {
            compositor->Enqueue(*dotsRastState);
            return;
        }

        dotsRastState = compositor->CreateState(
            XBegin, dotYPos,
            dotDistance * numberOfDots + dotRadius * 2, dotRadius * 2,
            Format::ARGB8888);
        Painter* painter = &dotsRastState->GetRasterizer();

        // Drawing dots
        for(uint32_t i = 0; i < numberOfDots; i++) {
            int32_t pos = dotDistance * i;
            // Empty dot
            if(i + 1 != activeDot) {
                if(CollectionImage.IsEmpty()) {
                    painter->FillCircle(pos, 0, dotRadius, dotColor);
                } else {
                    CollectionImage.SetActiveFrame(0);
                    CollectionImage.Redraw(*painter, pos, 0);
                }
            }
            // Filled dot
            else {
                if(CollectionImage.IsEmpty()) {
                    painter->FillCircle(pos, 0, dotRadius, dotActiveColor);
                } else {
                    CollectionImage.SetActiveFrame(1);
                    CollectionImage.Redraw(*painter, pos, 0);
                }
            }
        }

        compositor->Enqueue(*dotsRastState);
    }

    int8_t Manager::IsLoadingIcoVisible() const
    {
        return LoadingImageVisible;
    }

    Image& Manager::GetLoadingImage()
    {
        return LoadingImage;
    }

    Popup* Manager::GetPopupFromContainer(std::string_view id)
    {
        if(id.empty()) {
            return nullptr;
        }

        for(Popup* popup : PopupsContainer) {
            if(popup->GetId() == id) {
                return popup;
            }
        }

        return nullptr;
    }

    void Manager::ProcessTouchPoint(bool touched, uint32_t touchX, uint32_t touchY)
    {

        if((previousTouchState != touched) || (previousX != touchX) || (previousY != touchY)) {
            MarkUserActivity();
            if(touched && !previousTouchState && inputListener) {
                inputListener(true, touchX, touchY);
            }

            this->previousX = touchX;
            this->previousY = touchY;
            pointer = { static_cast<int32_t>(touchX), static_cast<int32_t>(touchY) };
        }

        if(!previousTouchState && !touched) { // Idle
            TouchEvent.SetState(Touch::Idle);
        } else if(previousTouchState && touched) { // Moving
            PointerTimestamp = grvl::Callbacks()->get_timestamp();
            TouchEvent.SetState(Touch::Moving);
            TouchEvent.SetCurrentPosition(touchX, touchY);
        } else if(!previousTouchState && touched) { // Pressed
            PointerTimestamp = grvl::Callbacks()->get_timestamp();
            TouchEvent.SetState(Touch::Pressed);
            TouchEvent.SetStartPosition(touchX, touchY);
            TouchEvent.SetCurrentPosition(touchX, touchY);
        } else if(previousTouchState && !touched) { // Released
            TouchEvent.SetState(Touch::Released);
            TouchEvent.SetCurrentPosition(touchX, touchY);
        }

        if(CurrentPopup) {
            if(CurrentPopup->IsVisible() && touchToPopup) {
                CurrentPopup->ProcessTouch(TouchEvent, 0, 0, 0);
            } else if(CurrentPopup->IsVisible() && !touchToPopup) {
                touchToPopup = true;
            } else if(!CurrentPopup->IsVisible() && touchToPopup) {
                touchToPopup = false;
            }
        } else if(touchToPopup && !CurrentPopup) {
            touchToPopup = false;
        }

        if(!touchToPopup) {
            if(TopPanel && TopPanel->IsVisible()) {
                TopPanel->ProcessTouch(TouchEvent, 0, 0, 0);
            }

            if(BottomPanel && BottomPanel->IsVisible()) {
                BottomPanel->ProcessTouch(TouchEvent, 0, height - GetBottomPanelHeight(), 0);
            }

            if(ManagerState == Refreshing) {
                // Push touch to header
                if(ActiveScreen && ActiveScreen->GetHeader() && ActiveScreen->GetHeader()->IsVisible()) {
                    ActiveScreen->GetHeader()->ProcessTouch(TouchEvent, 0, GetTopPanelHeight(), touchAreaModificator);
                }

                // Push touch to screen
                if(ActiveScreen && TouchEvent.GetState() != Touch::Idle) {
                    ActiveScreen->ProcessTouch(TouchEvent, 0, GetTotalHeadersHeight(), touchAreaModificator);
                }
            }
        }
        previousTouchState = touched;
    }

    static Component* FindPointerEventTarget(const std::vector<Component*>& path, PointerEventType type)
    {
        const auto target = std::find_if(path.rbegin(), path.rend(), [type](const Component* component) {
            return component->HasPointerEvent(type);
        });
        return target != path.rend() ? *target : nullptr;
    }

    void Manager::ProcessPointerMotion(int32_t x, int32_t y)
    {
        MarkUserActivity();
        pointerPresent = true;
        pointer = { x, y };

        UpdateHover();
        if(Component* target = FindPointerEventTarget(hoverPath, PointerEventType::Move)) {
            QueuePointerEvent(target, PointerEventType::Move);
        }
    }

    void Manager::ProcessPointerLeave()
    {
        MarkUserActivity();
        pointerPresent = false;
        UpdateHover();
    }

    void Manager::ProcessPointerButton(PointerButton button, bool pressed, int32_t x, int32_t y)
    {
        MarkUserActivity();
        pointer = { x, y };

        const PointerEventType type = button == PointerButton::Right ? PointerEventType::RightClick : PointerEventType::MiddleClick;
        Component* target = FindPointerEventTarget(FindPointerPath(x, y), type);
        Component*& pressTarget = pointerPressTargets[static_cast<size_t>(button)];

        if(pressed) {
            pressTarget = target;
            if(target) {
                target->trackedByPointer = true;
            }
            return;
        }

        if(target && target == pressTarget) {
            QueuePointerEvent(target, type);
        }
        pressTarget = nullptr;
    }

    void Manager::ProcessPointerWheel(float deltaX, float deltaY, int32_t x, int32_t y)
    {
        MarkUserActivity();
        pointer = { x, y, deltaX, deltaY };

        // the innermost component that handles the wheel, or can scroll, takes it
        const std::vector<Component*> path = FindPointerPath(x, y);
        for(auto component = path.rbegin(); component != path.rend(); ++component) {
            if((*component)->HasPointerEvent(PointerEventType::Wheel)) {
                QueuePointerEvent(*component, PointerEventType::Wheel);
                break;
            }
            if((*component)->ScrollByWheel(deltaX, deltaY)) {
                break;
            }
        }
        pointer = { x, y };
    }

    std::vector<Component*> Manager::FindPointerPath(int32_t x, int32_t y)
    {
        // the same order as in ProcessTouchPoint()
        std::vector<Component*> path;

        if(CurrentPopup && CurrentPopup->IsVisible()) {
            CurrentPopup->FindPointerPath(x, y, path);
            return path;
        }

        if(TopPanel && TopPanel->FindPointerPath(x, y, path)) {
            return path;
        }

        if(BottomPanel && BottomPanel->FindPointerPath(x, y - static_cast<int32_t>(height) + GetBottomPanelHeight(), path)) {
            return path;
        }

        if(ManagerState == Refreshing && ActiveScreen) {
            Panel* header = ActiveScreen->GetHeader();
            if(header && header->FindPointerPath(x, y - GetTopPanelHeight(), path)) {
                return path;
            }
            ActiveScreen->FindPointerPath(x, y - GetTotalHeadersHeight(), path);
        }
        return path;
    }

    void Manager::UpdateHover()
    {
        const std::vector<Component*> previous = std::move(hoverPath);
        hoverPath = pointerPresent ? FindPointerPath(pointer.x, pointer.y) : std::vector<Component*> {};

        const auto contains = [](const std::vector<Component*>& path, const Component* component) {
            return std::find(path.begin(), path.end(), component) != path.end();
        };

        // leave from the inside out, enter from the outside in
        for(auto component = previous.rbegin(); component != previous.rend(); ++component) {
            if(!contains(hoverPath, *component)) {
                (*component)->OnHoverChange(false);
                QueuePointerEvent(*component, PointerEventType::Leave);
            }
        }
        for(Component* component : hoverPath) {
            component->trackedByPointer = true;
            if(!contains(previous, component)) {
                component->OnHoverChange(true);
                QueuePointerEvent(component, PointerEventType::Enter);
            }
        }
    }

    void Manager::QueuePointerEvent(Component* target, PointerEventType type)
    {
        if(!target->HasPointerEvent(type)) {
            return;
        }
        target->trackedByPointer = true;

        // A mouse can report more often than the main loop runs: merge what would be a row of the same callbacks
        if(!pointerEvents.empty() && pointerEvents.back().target == target && pointerEvents.back().type == type) {
            Pointer& last = pointerEvents.back().pointer;
            if(type == PointerEventType::Move) {
                last = pointer;
                return;
            }
            if(type == PointerEventType::Wheel) {
                last = { pointer.x, pointer.y, last.wheelX + pointer.wheelX, last.wheelY + pointer.wheelY };
                return;
            }
        }
        pointerEvents.push_back({ target, type, pointer });
    }

    void Manager::ProcessPointerEvents()
    {
        while(!pointerEvents.empty()) {
            const PendingPointerEvent event = pointerEvents.front();
            pointerEvents.pop_front();

            const Pointer current = pointer;
            pointer = event.pointer;
            event.target->TriggerPointerEvent(event.type);
            pointer = current;
        }
    }

    void Manager::ForgetPointerTarget(const Component* component)
    {
        hoverPath.erase(std::remove(hoverPath.begin(), hoverPath.end(), component), hoverPath.end());
        std::replace(pointerPressTargets.begin(), pointerPressTargets.end(), const_cast<Component*>(component), static_cast<Component*>(nullptr));
        pointerEvents.erase(std::remove_if(pointerEvents.begin(), pointerEvents.end(),
                                           [component](const PendingPointerEvent& event) { return event.target == component; }),
                            pointerEvents.end());
    }

    void Manager::ProcessKeyInput(bool pressed, uint32_t code, uint32_t legacyCode)
    {
        if(ActiveScreen == NULL) {
            return;
        }

        MarkUserActivity();
        if(pressed && inputListener) {
            inputListener(false, 0, 0);
        }

        // Preserve full SDL key symbols; only strip the legacy modifier bits.
        const uint32_t codeWithoutModifiers = code & ~uint32_t(0x1C00);

        if(!pressed) {
            if(keyActive && codeWithoutModifiers == activeKeyCode) {
                ReleaseActiveKey();
            }
            // Releases of keys that are no longer active (e.g. taken over by
            // a newer key press) are ignored.
            return;
        }

        // Auto-repeat of the held key: long presses are timed by MainLoopIteration()
        if(keyActive && codeWithoutModifiers == activeKeyCode) {
            return;
        }

        KeyMappingMap::const_iterator searchKey = KeyMappingContainer.find(code);
        // Explicit full-width mappings win. An explicit legacy SDL binding
        // still overrides a backend default, but defaults never act as aliases.
        if(legacyCode != 0 && (searchKey == KeyMappingContainer.end() || searchKey->second.isDefault)) {
            auto legacyKey = KeyMappingContainer.find(legacyCode);
            if(legacyKey != KeyMappingContainer.end() && !legacyKey->second.isDefault) {
                searchKey = legacyKey;
            }
        }
        // Check without modifiers if not found with modifiers
        if(searchKey == KeyMappingContainer.end()) {
            searchKey = KeyMappingContainer.find(codeWithoutModifiers);
        }
        if(searchKey == KeyMappingContainer.end()) {
            return;
        }
        KeyData selected = searchKey->second;
        // Preserve the dedicated kp_enter mapping when the application uses it,
        // but let existing <key id="enter"> handlers accept keypad Enter too.
        if(selected.name == "kp_enter" && !ActiveScreen->HasKey(selected.name.c_str())) {
            selected.name = "enter";
        }
        // Keys the screen doesn't handle (e.g. modifiers) must not capture
        // the active key slot, nor release the held key.
        if(!ActiveScreen->HasKey(selected.name.c_str())) {
            return;
        }

        // The last pressed key wins, like keyboard auto-repeat does: a key
        // pressed before the previous one got released must not be lost
        // (fast typing, games). The held key is released first, so that its
        // onRelease comes before the new onPress.
        if(keyActive) {
            ReleaseActiveKey();
        }

        ActiveScreen->PressKey(selected.name.c_str());
        activeKey = selected;
        activeKeyCode = codeWithoutModifiers;
        keyActive = true;
        KeyPressTimestamp = grvl::Callbacks()->get_timestamp();
    }

    void Manager::ReleaseActiveKey()
    {
        ActiveScreen->ReleaseKey(activeKey.name.c_str());
        activeKey.name = "";
        keyActive = false;
        longPressActive = false;
    }

    Key::KeyState Manager::PressKey(const char* id)
    {
        return ActiveScreen->PressKey(id);
    }

    Key::KeyState Manager::ReleaseKey(const char* id)
    {
        return ActiveScreen->ReleaseKey(id);
    }

    void Manager::ProcessTextInput(const char* text)
    {
        assert(text && "text cannot be null");
        MarkUserActivity();

        if(!activeInput) {
            return;
        }

        size_t len = strlen(text);
        for(size_t i = 0; i < len; i++) {
            activeInput->AddCharacter(text[i]);
        }
    }

    bool Manager::UpdateAnimationWindowOffset()
    {
        int32_t originalAnimationWindowOffset = AnimationWindowOffset;
        CurrentTimestamp = grvl::Callbacks()->get_timestamp();
        float progress = ((float)(CurrentTimestamp - BeginTimestamp)) / ScrollingDuration; // 0 - 1
        if(progress < 0.0f) {
            progress = 0.0f;
        } else if(progress > 1.0f) {
            progress = 1.0f;
        } else {
            progress = MotionFunc(progress);
        }
        AnimationWindowOffset = (1.0f - progress) * width;
        return AnimationWindowOffset != originalAnimationWindowOffset;
    }

    int32_t Manager::BuildFromXML(const char* filename)
    {
        File file(filename);
        return BuildFromXMLString(file.ReadString());
    }

    void Manager::ParseGuiConfiguration(XmlElement ConfigNode)
    {
        touchAreaModificator = ConfigNode.Attribute("touchRegionModificator").Parse<int32_t>().GetOr(0);
        dotColor = ConfigNode.Attribute("dotColor").ParseColor().GetOr(COLOR_ARGB8888_TRANSPARENT);
        dotActiveColor = ConfigNode.Attribute("dotActiveColor").ParseColor().GetOr(COLOR_ARGB8888_TRANSPARENT);
        dotDistance = ConfigNode.Attribute("dotDistance").Parse<uint32_t>().GetOr(20);
        dotRadius = ConfigNode.Attribute("dotRadius").Parse<uint32_t>().GetOr(5);
        dotYPos = ConfigNode.Attribute("dotYPos").Parse<uint32_t>().GetOr(0);
        debugDot = ConfigNode.Attribute("debugDot").Parse<uint32_t>().GetOr(0);
    }

    void Manager::ParseKeypadMapping(XmlElement KeypadNode)
    {
        for(XmlElement key : KeypadNode.ForEach("key")) {
            const char* id = key.Attribute("id").GetOr(nullptr);
            const uint32_t code_int = key.Attribute("code").Parse<uint32_t>().GetOr(-1);
            const uint32_t repeat = key.Attribute("repeat").Parse<uint32_t>().GetOr(DefaultKeyRepeat);

            if(id == nullptr) {
                Log(ERROR, "Missing ID for keypad mapping, skipped!");
                continue;
            }

            AddKeyMappingToContainer(code_int, std::string(id), repeat);
        }
    }
    // NOLINTBEGIN
    void Manager::ParseStyle(char* active_object, char* active_parameter, char* active_parameter_value)
    {
        char aobject[255];
        int type = 0;
        if(active_object[0] == '.')
            type = 1;
        if(active_object[0] == '#')
            type = 2;
        memmove(aobject, active_object + ((type > 0) ? 1 : 0), strlen(active_object) + ((type > 0) ? 0 : 1));

        std::string key(aobject);
        key.append("+");
        key.append(active_parameter);

        size_t value_len = strlen(active_parameter_value) + 1;
        char* value = (char*)malloc(value_len);
        strncpy(value, active_parameter_value, value_len);

        switch(type) {
            case 0:
                widgetAttributes[key] = value;
                break;
            case 1:
                classAttributes[key] = value;
                break;
            case 2:
                idAttributes[key] = value;
                break;
        }
        // TODO: actually add this style to a list, and interpret those.
    }

    void Manager::ParseFontStyles(XmlElement element)
    {
        for(XmlElement style : element.ForEach("font-style")) {
            uint32_t size = style.Attribute("size").Parse<uint32_t>().GetOr(0);
            std::string fname = style.Attribute("name").GetOr("");
            std::string flname = style.Attribute("file").GetOr("");

            Font* tfont = GetFontFromContainer(fname);
            if(tfont == nullptr) {
                std::string font_path = std::string("fonts/") + fname;
                const char* c_font_path = font_path.c_str();

                if(EndsWith(c_font_path, ".gbf") || EndsWith(c_font_path, ".gbf.gz")) {
                    AddFontToFontContainer(fname, new GrvlBakedFont(c_font_path));
                }
            } else {
                Log(WARN, "Font \"%s\" of size %d mapping to \"%s\" already loaded", flname.c_str(), size, fname.c_str());
            }
        }
    }

    void Manager::ParseStylesheet(XmlElement stylesheet)
    {
        std::string_view data = stylesheet.GetRawText();

        if(data.empty()) {
            return;
        }

        const size_t SIZE = 255;

        char active_object[SIZE];
        char active_parameter[SIZE];
        char active_parameter_value[SIZE];
        char active[SIZE];
        int count = 0;
        int level = 0;

        size_t i = 0;

        while(i < data.length()) {
            switch(data[i]) {
                case '{': {
                    if(level != 0)
                        break;
                    strncpy(active_object, active, SIZE);
                    count = 0;
                    level++;
                    break;
                }
                case ':': {
                    if(level != 1)
                        break;
                    strncpy(active_parameter, active, SIZE);
                    count = 0;
                    level++;
                    break;
                }
                case ';': {
                    if(level == 2) {
                        level--;
                        strncpy(active_parameter_value, active, SIZE);
                        ParseStyle(active_object, active_parameter, active_parameter_value);
                    }
                    count = 0;
                    break;
                }
                case '}': {
                    if(level == 2) {
                        level--;
                        strncpy(active_parameter_value, active, SIZE);
                        ParseStyle(active_object, active_parameter, active_parameter_value);
                    }
                    if(level != 1)
                        break;
                    level--;
                    count = 0;
                    break;
                }
                case ' ':
                case '\n':
                case '\t': {
                    count = 0;
                    break;
                }
                default: {
                    active[count++] = data[i];
                    if(count > static_cast<int32_t>(SIZE))
                        return;
                    active[count] = 0;
                }
            }
            i++;
        }
    }
    // NOLINTEND

    int32_t Manager::BuildFromXMLString(const std::string& document)
    {
        if(document.empty()) {
            return -1; // Parsing failed
        }

        std::string error;
        std::string source;
        if(!XMLPreprocessor::EscapeExpressions(document, source, error)) {
            Log(ERROR, "XML preprocessing failed: %s", error.c_str());
            return -1;
        }

        tinyxml2::XMLDocument doc;
        tinyxml2::XMLError Error = doc.Parse(source.c_str(), source.length());

        if(Error == tinyxml2::XML_SUCCESS) {

            if(ProcessIncludes(&doc, workingDirectory, 0) != 0) {
                return -1;
            }

            tinyxml2::XMLElement* rootPtr = doc.RootElement();

            // Adding screens
            if(rootPtr) {
                XmlElement root { rootPtr };

                JSEngine::DefineGlobalNumber("screenWidth", width);
                JSEngine::DefineGlobalNumber("screenHeight", height);
                JSEngine::DefineGlobalNumber("screenRatio",
                                             height != 0 ? static_cast<double>(width) / height : 0.0);

                // The scripts run first, so a <define> and a ${...} span can
                // call the functions they declare.
                for(XmlElement child : root.ForEach("script")) {
                    ParseScripts(child);
                }

                if(!XMLPreprocessor::CollectDefines(rootPtr, error)
                   || !XMLPreprocessor::ExpandExpressions(&doc, error)) {
                    Log(ERROR, "XML expression error: %s", error.c_str());
                    return -1;
                }

                for(XmlElement child : root.ForEach("palette")) {
                    ParsePalette(child);
                }

                if(auto child = root.FirstChild("guiConfig")) {
                    ParseGuiConfiguration(child.value());
                }

                if(auto child = root.FirstChild("stylesheet")) {
                    ParseStylesheet(child.value());
                }

                for(XmlElement child : root.ForEach("font-styles")) {
                    ParseFontStyles(child);
                }

                if(auto child = root.FirstChild("keypadMapping")) {
                    ParseKeypadMapping(child.value());
                }

                if(auto child = root.FirstChild("keyboard")) {
                    keyboard = Keyboard::BuildFromXML(child.value());
                }

                if(auto child = root.FirstChild("header")) {
                    TopPanel = Panel::BuildFromXML(child.value());
                }

                if(auto child = root.FirstChild("footer")) {
                    BottomPanel = Panel::BuildFromXML(child.value());
                }

                for(XmlElement child : root.ForEach("popup")) {
                    if(Popup* popup = Popup::BuildFromXML(child)) {
                        AddPopup(popup);
                    }
                }

                for(XmlElement child : root.ForEach("prefab")) {
                    if(Division* prefab = Division::BuildFromXML(child)) {
                        Prefabs.emplace_back(prefab);
                    }
                }

                for(XmlElement child : root.ForEach("customView")) {
                    if(AbstractView* screen = CustomView::BuildFromXML(child)) {
                        AddScreen(screen);
                        Log(INFO, "Added screen for CustomView");
                    }
                }

                for(XmlElement child : root.ForEach("ListView")) {
                    if(AbstractView* screen = ListView::BuildFromXML(child)) {
                        AddScreen(screen);
                    }
                }

                for(XmlElement child : root.ForEach("GridView")) {
                    if(AbstractView* screen = GridView::BuildFromXML(child)) {
                        AddScreen(screen);
                    }
                }
            }
        } else { // Parsing failed
            Log(ERROR, "XML parsing failed.");
            doc.Clear();
            return -1;
        }
        Log(INFO, "Parsing done.");
        doc.Clear();
        if(GetScreen("start"))
            SetActiveScreen("start", 0);
        return 0;
    }

    void Manager::ParseScripts(XmlElement script)
    {
        std::string_view embedded = script.GetRawText();

        if(!embedded.empty()) {
            JSEngine::LoadJavaScriptCode(embedded.data(), embedded.size());
        }

        const char* path = script.Attribute("src").Else("").Get();
        JSEngine::LoadJavaScriptCode(path);
    }

    Event Manager::GetEventWithArguments(const char* eventName) const
    {
        if(!eventName) {
            return Event();
        }
        std::string FunctionName = ParsingUtils::GetFunctionName(eventName);
        Event::CallbackPointer callbackPtr = GetCallbackFromContainer(FunctionName);
        Event::ArgVector argVec = ParsingUtils::GetArguments(eventName);

        if(callbackPtr) {
            return Event(callbackPtr, argVec);
        }
        return Event();
    }

    std::optional<uint32_t> FindPaletteColor(std::string_view name)
    {
        const auto color = Manager::GetInstance().GetPaletteColor(name);
        if(!color) {
            Log(ERROR, "No color \"%s\" in the palette", std::string(name).c_str());
        }
        return color;
    }

    std::unordered_set<Component*>& Manager::BoundComponents()
    {
        // never freed, so that components destroyed at exit can still remove themselves
        static auto* components = new std::unordered_set<Component*>();
        return *components;
    }

    Manager& Manager::AddPaletteColor(const std::string& palette, const std::string& color, uint32_t value)
    {
        if(palettes.empty()) {
            firstPalette = palette;
            currentPalette = palette;
        }
        palettes[palette][color] = value;
        return *this;
    }

    bool Manager::SetPalette(const std::string& palette)
    {
        if(palettes.count(palette) == 0) {
            Log(ERROR, "No palette \"%s\"", palette.c_str());
            return false;
        }
        currentPalette = palette;

        for(Component* component : BoundComponents()) {
            component->ApplyPalette();
        }
        ScheduleRedraw();
        return true;
    }

    std::optional<uint32_t> Manager::GetPaletteColor(std::string_view color) const
    {
        for(const std::string& name : { currentPalette, firstPalette }) {
            const auto palette = palettes.find(name);
            if(palette == palettes.end()) {
                continue;
            }
            const auto found = palette->second.find(color);
            if(found != palette->second.end()) {
                return found->second;
            }
        }
        return std::nullopt;
    }

    void Manager::ParsePalette(XmlElement palette)
    {
        const std::string id = palette.Attribute("id").GetOr("");
        for(XmlElement color : palette.ForEach("color")) {
            const std::string name = color.Attribute("name").GetOr("");
            const auto text = color.Attribute("value");
            const auto value = color.Attribute("value").ParseColor();
            // A reference would be resolved with another palette
            if(name.empty() || !value || text.Get()[0] == '@') {
                Log(ERROR, "Invalid color \"%s\" in palette \"%s\"", name.c_str(), id.c_str());
                continue;
            }
            AddPaletteColor(id, name, value.Get());
        }
    }

    Division* Manager::GetPrefabByID(const char* PrefabID)
    {
        for(auto& prefab : Prefabs) {
            if(prefab->GetId() == PrefabID) {
                return prefab;
            }
        }

        return nullptr;
    }

    Manager& Manager::SetLogoImage(const Image& logo)
    {
        LogoImage = logo;
        return *this;
    }

    void Manager::MainLoopIteration(bool shouldDraw)
    {
        // process popups
        if(timeoutedPopupMode && CurrentPopup && CurrentPopup->GetTimetamp() < grvl::Callbacks()->get_timestamp()) {
            ClosePopup();
            timeoutedPopupMode = false;
        }

        // check key long press
        static constexpr auto keyLongPressDelay = 500;
        if(keyActive) {
            if(!longPressActive && KeyPressTimestamp < (grvl::Callbacks()->get_timestamp() - keyLongPressDelay)) { // Long press
                longPressActive = true;
                KeyPressTimestamp = grvl::Callbacks()->get_timestamp();
                ActiveScreen->LongPressKey(activeKey.name.c_str());
            } else if(longPressActive && KeyPressTimestamp < (grvl::Callbacks()->get_timestamp() - activeKey.repeat)) { // Long press repeat
                KeyPressTimestamp = grvl::Callbacks()->get_timestamp();
                ActiveScreen->LongPressRepeatKey(activeKey.name.c_str());
            }
        }

        // end the transitions (e.g. fades) that are over, queuing their end
        // events
        Transition::UpdateAll();
        Component::UpdateMovements();

        // what is under a pointer that doesn't move can change too, e.g. when a popup opens
        if(pointerPresent || !hoverPath.empty()) {
            UpdateHover();
        }

        // What a timer changes has to be drawn. ScheduleRedraw() would keep drawing for a while, so with e.g. a clock
        // ticking each second the screen would never be idle.
        if(JSEngine::ProcessTimers()) {
            frame_requested = true;
        }

        // process events
        ProcessPointerEvents();
        ProcessEvents();

        if(!shouldDraw)
            return;

        // redraw
        Stopwatch watch {};
        Draw();
        watch.stop();

        size_t script_time = perf.js_time_this_frame;
        perf.js_time_this_frame = 0;

        perf.script_times.put(script_time);
        perf.draw_times.put(watch.get());

        perf.prev_frame_end = watch.end;
        perf.frame_count++;
        perf.since_checkpoint++;

        float elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(watch.end - perf.prev_checkpoint).count();

        if(elapsed >= 1000) {
            perf.prev_checkpoint = watch.end;

            perf.fps = perf.since_checkpoint;
            perf.since_checkpoint = 0;

            perf.mspt = (perf.fps == 0) ? 0 : (elapsed / perf.fps);
        }
    }

    void Manager::ProcessEvents()
    {
        while(true) {
            auto event = eventsQueue.pop();

            if(!event) {
                break;
            }

            (*event)->Trigger();
        }
    }

    void Manager::Initialize(uint32_t width, uint32_t height, std::unique_ptr<Compositor> compositor)
    {
        delete instance;
        instance = new Manager(width, height, std::move(compositor));
    }

    void Manager::ResetScreens()
    {
        ActiveScreen = nullptr;
        CurrentPopup = nullptr;

        for(auto* screen : Screens) {
            delete screen;
        }

        Screens.clear();

        for(auto* popup : PopupsContainer) {
            delete popup;
        }

        PopupsContainer.clear();

        if(TopPanel) {
            delete TopPanel;
            TopPanel = nullptr;
        }
        if(BottomPanel) {
            delete BottomPanel;
            BottomPanel = nullptr;
        }
    }

    void Manager::ClearBuffers()
    {
        SoftwareCompositor* swCompositor = dynamic_cast<SoftwareCompositor*>(compositor.get());
        if(swCompositor != nullptr) {
            const size_t fbSize = swCompositor->GetSize().x * swCompositor->GetSize().y
                * GetFormatStride(swCompositor->GetMainFormat());

            uint8_t* fbPtr = swCompositor->GetFramebufferPointer(0);
            std::fill(fbPtr, fbPtr + fbSize, 0x00);

            fbPtr = swCompositor->GetFramebufferPointer(1);
            std::fill(fbPtr, fbPtr + fbSize, 0x00);
        } else {
            Log(ERROR, "Clearing buffers of a compositor which is not SoftwareCompositor is not supported.");
        }
    }

    Manager* Manager::instance = nullptr;
    Manager& Manager::GetInstance()
    {
        return *instance;
    }

    Component* Manager::FindElementInTheActiveScreenById(const char* id)
    {
        if(ActiveScreen == nullptr) {
            Log(ERROR, "Can't look for element '%s', as there is no active screen!", id);
            return nullptr;
        }

        return ActiveScreen->GetElement(id);
    }

} /* namespace grvl */
