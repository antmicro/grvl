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

#ifndef GRVL_MANAGER_H_
#define GRVL_MANAGER_H_

#include <grvl/Misc.h>
#include <grvl/Mutex.h>
#include <grvl/Painter.h>
#include <grvl/Pointer.h>
#include <grvl/Queue.h>
#include <grvl/component/Button.h>
#include <grvl/component/Checkbox.h>
#include <grvl/component/CircleProgressBar.h>
#include <grvl/component/Clock.h>
#include <grvl/component/Graph.h>
#include <grvl/component/GridCanvas.h>
#include <grvl/component/Image.h>
#include <grvl/component/KeyboardKey.h>
#include <grvl/component/Label.h>
#include <grvl/component/ProgressBar.h>
#include <grvl/component/Separator.h>
#include <grvl/component/Slider.h>
#include <grvl/component/SwitchButton.h>
#include <grvl/component/TextInput.h>
#include <grvl/container/AbstractView.h>
#include <grvl/container/CustomView.h>
#include <grvl/container/Division.h>
#include <grvl/container/GridRow.h>
#include <grvl/container/GridView.h>
#include <grvl/container/Keyboard.h>
#include <grvl/container/ListView.h>
#include <grvl/container/Panel.h>
#include <grvl/container/Popup.h>
#include <grvl/container/ScrollPanel.h>
#include <grvl/container/VerticalScrollView.h>
#include <grvl/grvl.h>
#include <grvl/render/RasterizerState.h>

#include <grvl/impl/Element.h>

#include <array>
#include <chrono>
#include <deque>
#include <map>
#include <math.h>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <time.h>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace grvl {
    class Compositor;
    class SoftwareRasterizer;

    struct Performance {

        static constexpr int samples = 128;

        enum Overlay {
            NONE,
            MINIMAL,
            FULL
        };

        Overlay overlay = NONE;
        // optional text appended to the first overlay line, set by the platform (e.g. frame skipping state)
        const char* status = nullptr;
        size_t frame_count = 0;
        size_t since_checkpoint = 0;

        size_t fps = 0;
        float mspt = 0;
        size_t js_time_this_frame = 0;

        SimpleRing<uint32_t, samples> draw_times;
        SimpleRing<uint32_t, samples> script_times;
        SimpleRing<uint32_t, samples> swap_times;

        std::chrono::time_point<PerfClock> prev_frame_end = PerfClock::now();
        std::chrono::time_point<PerfClock> prev_checkpoint = PerfClock::now();
        std::unique_ptr<RasterizerState> fps_text_state { nullptr };
        std::unique_ptr<RasterizerState> fps_debug_state { nullptr };
        std::unique_ptr<RasterizerState> fps_ver_state { nullptr };
        std::unique_ptr<RasterizerState> fps_app_state { nullptr };
        std::unique_ptr<RasterizerState> fps_time_state { nullptr };
        std::unique_ptr<RasterizerState> fps_redraw_state { nullptr };
        std::unique_ptr<RasterizerState> fps_j_state { nullptr };
        std::unique_ptr<RasterizerState> fps_d_state { nullptr };
        std::unique_ptr<RasterizerState> fps_s_state { nullptr };
        std::unique_ptr<RasterizerState> fps_t_state { nullptr };
    };

    using FontLoader = std::function<void(const std::string& name)>;

    /// grvl manager class.
    ///
    /// This class is used as an entry point for all
    /// operations invoked on the library.
    class Manager {
    public:
        static void Initialize(uint32_t width, uint32_t height, std::unique_ptr<Compositor> compositor);

        static Manager& GetInstance();

        typedef Queue<Event*> EventQueue;
        typedef Queue<Popup*> PopupQueue;

        enum State {
            Loading = 0,
            Refreshing,
            ToTheRight,
            ToTheLeft,
            CrossFade
        };

        enum Mode {
            Rotation0 = 0,
            Rotation90
        };

        /// Default long-press repeat interval of a key in milliseconds,
        /// about as fast as keyboard auto-repeat on desktops. Repeats happen
        /// on main loop iterations, so at 60 Hz this is every other frame.
        static constexpr uint32_t DefaultKeyRepeat = 30;

        class KeyData {
        public:
            KeyData()
                : name("")
                , repeat(DefaultKeyRepeat)
            {
            }
            std::string name;
            uint32_t repeat;
            bool isDefault { false };
        };

        std::unordered_map<std::string, char*> widgetAttributes;
        std::unordered_map<std::string, char*> classAttributes;
        std::unordered_map<std::string, char*> idAttributes;

        virtual ~Manager();
        Panel* GetTopPanel();
        Panel* GetBottomPanel();

        unsigned int flips;

        /// @return Width of the display in pixels.
        uint32_t GetWidth() const;
        /// @return Height of the display in pixels.
        uint32_t GetHeight() const;

        int32_t GetTopPanelHeight();
        bool GetGlobalTopPanelVisibility();
        int32_t GetTotalHeadersHeight();
        int32_t GetBottomPanelHeight();

        Manager& SetScrollingDuration(uint32_t milliseconds);
        uint32_t GetScrollingDuration(void) const;

        /// Sets transparency. TODO - Adjust the description
        ///
        /// @remark
        /// Calling this method will invoke registered callback
        /// called 'set_layer_transparency' with provided argument.
        /// It does not change internal state of a library.
        ///
        /// @param value Transparency value.
        Manager& SetTransparency(float value, uint32_t milliseconds);

        /// Changes currently displayed screen with optional animation.
        ///
        /// @param activeScreenId Identifier of a screen to display.
        /// @param direction Direction of animation (-1 = to the left, 1 = to the right, 0 = no animation)
        Manager& SetActiveScreen(const char* activeScreenId, int8_t direction);

        /// Sets an image that is displayed while the application is loading its resources.
        ///
        /// @remark
        /// In order to switch from loading to normal state, application should
        /// call InitializationFinished method.
        ///
        /// @param image Reference to image object that should be displayed when loading.
        Manager& SetLoadingImage(const Image& image);
        Manager& SetLoadingImageVisibility(uint8_t visible);

        /// Sets image that is displayed as screen collection indicator.
        ///
        /// @param image Reference to the image to display.
        Manager& SetCollectionImage(const Image& image);

        Manager& SetLogoImage(const Image& logo);

        Manager& SetTouchAreaModificator(int32_t modificator);
        int32_t GetTouchAreaModificator(void) const;

        /// Handles touch event.
        ///
        /// @param touched Indicates if the display is touched.
        /// @param touchX Position in axis X where the touch event was detected.
        /// @param touchY Position in axis Y where the touch event was detected.
        void ProcessTouchPoint(bool touched, uint32_t touchX, uint32_t touchY);

        /// Handles a move of a pointer that can hover, e.g. of a mouse, whether any button is pressed or not.
        ///
        /// @remark
        /// The pointer methods are for what a touch can't do. They don't replace ProcessTouchPoint(), which the left
        /// button has to be passed to. Callbacks are triggered by MainLoopIteration(), call these from its thread.
        void ProcessPointerMotion(int32_t x, int32_t y);

        /// Handles the pointer leaving the display (or the window), nothing is under it until the next motion.
        void ProcessPointerLeave();

        /// Handles a button other than the left one. Its click is a press and a release over the same component.
        void ProcessPointerButton(PointerButton button, bool pressed, int32_t x, int32_t y);

        /// Handles the wheel, for the directions and units of the deltas see Pointer.
        void ProcessPointerWheel(float deltaX, float deltaY, int32_t x, int32_t y);

        /// @return During a pointer event: the state of the pointer at that event. Otherwise: the last known position
        /// of the pointer or the touch, e.g. the place of the click in an onClick callback.
        const Pointer& GetPointer() const { return pointer; }

        void SetWorkingDirectory(std::string path);
        std::string GetWorkingDirectory();

        /// Sets application-specific information displayed in the performance overlay.
        ///
        /// The value is copied by the manager and displayed on a separate line.
        /// @param info Application information, e.g. application name and version.
        Manager& SetOverlayInfo(const std::string& info);

        Popup* GetPopupInstance();
        Manager& AddPopup(Popup* popup);

        /// Displays pop-up window.
        ///
        /// @param Style Name of the style defined in XML document.
        void ShowPopup(const char* Style);
        void ShowPopup(const char* Style, const char* Message);
        void ShowPopup(const char* Style, uint32_t milliseconds);
        void ShowPopup(const char* Style, const char* Message, uint32_t milliseconds);

        /// Displays keyboard pop-up window if defined.
        void ShowKeyboard();

        /// Sets the curren active text input - triggers ShowKeyboard.
        void SetActiveInput(TextInput* destinationInput);

        /// Remembers the element that takes focus when a screen holding it is
        /// opened. Called by TextInput for autoFocus="true".
        void RequestAutoFocus(const char* elementId);
        TextInput* GetActiveInput();

        /// Switches keyboard pop-up keys.
        void SwitchKeyboardKeys();

        /// Closes last pop-up window.
        void ClosePopup();

        Manager& SetPopupPointer(Popup* popup);
        Manager& KeepPopupVisible(uint32_t milliseconds);
        bool IsPopupVisible();

        /// Switches library to normal state when screens are displayed.
        ///
        /// @remark
        /// Before calling this method loading image (if defined) is displayed.
        void InitializationFinished();
        int8_t IsInitializationFinished();

        /// Returns true if the next frames should be rendered even without any new input
        bool NeedsFrames() const;
        int8_t IsLoadingIcoVisible() const;

        Manager& AddScreen(AbstractView* screen);
        std::vector<AbstractView*>& GetScreensCollection();
        AbstractView* GetLastScreen();
        AbstractView* GetActiveScreen();

        /// Gets screen based on its name.
        ///
        /// @param id Name of the screen.
        /// @return Pointer to a screen or NULL if not found.
        AbstractView* GetScreen(const char* id);

        /// Gets screen based on its location.
        /// @param id Numerical identifier of a screen (zero-based).
        /// @return Pointer to the screen or NULL if not found.
        AbstractView* GetScreen(int id);
        Image& GetLoadingImage();
        State GetState();

        void Animate(AbstractView* startScreen, AbstractView* targetScreen, int8_t direction);

        /// Registers image content in content manager.
        ///
        /// The image content will be accessible for other
        /// components by the provided name.
        ///
        /// @remark
        /// It is advised to use content manager when
        /// image content is shared by different
        /// components, as it will save memory.
        ///
        /// @param name Image content's identifier.
        /// @param image Image content object.
        Manager& AddImageContentToContainer(std::string name, ImageContent* image);

        /// Binds registered image content to an image object.
        ///
        /// @param contentName Identifier of the content.
        /// @param image Image object.
        Manager& BindImageContentToImage(const std::string& contentName, Image* image);

        /// Registers callback method for an event.
        ///
        /// @remark
        /// This method filters out empty callbacks (i.e., NULLs).
        ///
        /// @param name Identifier of an event that should invoke the callback.
        /// @param Callback Callback that should be called on event.
        Manager& AddCallbackToContainer(const std::string& name, Event::CallbackPointer Callback);

        /// Tries to search if there is callback defined with C/C++ code (added by AddCallbackToContainer), if not
        /// then it creates new one that will call JavaScript code with provided constant args.
        ///
        /// @param callbackFunctionName Identifier of a function invoked by the callback.
        /// @param callbackArgs Constant args that will be passed as callback function arguments
        Event GetOrCreateCallback(const std::string& callbackFunctionName, const Event::ArgVector& callbackArgs);
        Event GetOrCreateCallback(const CallbackDefinition& callbackDefinition);

        Division* GetPrefabByID(const char* id);

        /// Adds a color to a palette, or replaces it.
        ///
        /// A palette is a set of named colors, e.g. one for a light and one for a dark theme. In XML and JavaScript
        /// "@<name>" stands for a color of the current palette, see also Component::BindColor().
        /// The first palette becomes the current one. The others use its colors for the ones they don't have.
        Manager& AddPaletteColor(const std::string& palette, const std::string& color, uint32_t value);

        /// Changes the current palette, and every color that is bound to one of its colors.
        ///
        /// @return Whether there is such a palette.
        bool SetPalette(const std::string& palette);
        const std::string& GetPalette() const { return currentPalette; }
        bool HasPalettes() const { return !palettes.empty(); }

        /// @return Color of the current palette, or nothing if neither it nor the first one have it.
        std::optional<uint32_t> GetPaletteColor(std::string_view color) const;

        /// Register font in content manager.
        ///
        /// The font will be accessible for other
        /// components by the provided name.
        ///
        /// @remark
        /// It is advised to use content manager when
        /// font is used by multiple components, as it
        /// will save memory.
        ///
        /// @param name Font's identifier.
        /// @param font Font object.
        Manager& AddFontToFontContainer(const std::string& name, Font* font);

        /// Adds or replaces a mapping by backend-native code (including full SDL symbols).
        /// repeat is the long-press repeat interval in milliseconds.
        void AddKeyMappingToContainer(uint32_t code, const std::string& name, uint32_t repeat);

        /// Installs a backend default without replacing an existing mapping.
        void AddDefaultKeyMappingToContainer(uint32_t code, const std::string& name, uint32_t repeat);

        Font* GetFontFromContainer(const std::string& name) const;
        Font* GetDefaultFontFromContainer() const;
        Popup* GetPopupFromContainer(std::string_view id);
        Font* GetFontPointer(const char* fontName) const;
        /// @return Name that the font was added with, "" if it was not. With more than one name, the first one in
        /// alphabetical order.
        const char* GetFontName(const Font* font) const;

        // XML
        /// Loads screens from XML file.
        ///
        /// @param filename Path to the file with screens definition.
        /// @return Result of parsing the file (0 = OK, -1 = there was an error)
        int32_t BuildFromXML(const char* filename);
        int32_t BuildFromXMLString(const std::string& document);
        Event GetEventWithArguments(const char* eventName) const;

        // //Physical keys
        // /// Handles physical key press/release event.
        // ///
        // /// @param pressed Indicates if the key is pressed (true) or released (false).
        // /// @param code Code of the key.
        // legacyCode optionally supplies a backend's formerly truncated code.
        void ProcessKeyInput(bool pressed, uint32_t code, uint32_t legacyCode = 0);
        Key::KeyState PressKey(const char* id);
        Key::KeyState ReleaseKey(const char* id);

        void ProcessTextInput(const char* text);

        void DrawNextLoadingFrame();

        /// Redraws content of a display based on current state of components.
        void Draw();
        void DrawDots(uint32_t numberOfDots, uint32_t activeDot);

        EventQueue& GetEventsQueueInstance();

        /// Executes an iteration of processing loop.
        ///
        /// This method handles pop-up windows, processes events and redraw screen if needed.
        void MainLoopIteration(bool shouldDraw = true);

        void ResetScreens();
        void ClearBuffers();

        /// Registers method that is called when request for external content is issued by the library.
        ///
        /// @param callback Pointer to the method to call.
        Manager& SetLoaderCallback(const ContentManager::LoaderCallback& callback);
        Manager& SetFontCallback(const FontLoader& callback);

        void SetRenderCallback(const std::function<void(Painter&)>& callback);
        Performance perf;

        Component* FindElementInTheActiveScreenById(const char* id);

        /// Check whether the screen should be redrawn
        /// this is based on multiple factors, including displayed
        /// animations, user inputs and manual requests.
        bool ShouldRedraw();

        /// Mark that the user performed some action other than whats
        /// already handled (key, touch, text), additionally marks the
        /// screen for redraw
        void MarkUserActivity();

        /// Manually mark the screen for redraw. Works like MarkUserActivity()
        /// but doesn't affect the timestamp returned by GetLastInputTimestamp()
        /// call.
        void ScheduleRedraw();

        /// Set whether to limit FPS when there is no user input or
        /// animations present.
        void SetIdleThrottle(bool throttle);

        /// Get a timestamp, in milliseconds, of the last user input
        /// This includes any calls to MarkUserActivity().
        /// This is unaffected by calls to ScheduleRedraw().
        uint64_t GetLastInputTimestamp();

        /// Called on each key press (touch false) and on each start of a
        /// touch or click (touch true, at x, y), before it gets handled.
        /// Pointer moves and key releases don't call it.
        using InputListener = std::function<void(bool touch, int32_t x, int32_t y)>;
        void SetInputListener(const InputListener& listener);

    private:
        InputListener inputListener;

        Manager(uint32_t width, uint32_t height, std::unique_ptr<Compositor> compositor);

        static Manager* instance;

        uint32_t width;
        uint32_t height;
        std::function<void(Painter&)> render_callback = [](Painter& painter) { /* do nothing */ };
        typedef std::map<std::string, Event::CallbackPointer> EventsContainerMap;
        typedef std::unordered_map<std::string, Font*> FontContainerMap;
        typedef std::unordered_map<uint32_t, KeyData> KeyMappingMap;
        EventsContainerMap EventsContainer;
        FontContainerMap FontContainer;
        KeyMappingMap KeyMappingContainer;
        std::vector<AbstractView*> Screens;

        std::vector<Division*> Prefabs;

        std::map<std::string, std::map<std::string, uint32_t, std::less<>>> palettes;
        std::string firstPalette;
        std::string currentPalette;

        // The components with a color of the palette, also the ones that are not in any container. Static, as
        // components can outlive the Manager.
        static std::unordered_set<Component*>& BoundComponents();
        static void RememberBoundComponent(Component* component) { BoundComponents().insert(component); }
        static void ForgetBoundComponent(Component* component) { BoundComponents().erase(component); }

        void ParsePalette(XmlElement palette);

        Atomic<uint64_t> last_input_timestamp { 0 };
        Atomic<uint64_t> last_request_timestamp { 0 };
        Atomic<uint64_t> last_redraw_timestamp { 0 };

        // a frame is needed, but not the ones after it
        bool frame_requested = false;
        bool throttle_on_idle = false;
        uint64_t idle_render_interval_ms = 250;
        uint64_t active_render_timeout_ms = 1000;

        uint32_t previousX = 0;
        uint32_t previousY = 0;

        Keyboard* keyboard { nullptr };
        TextInput* activeInput { nullptr };
        std::string autoFocusElementId;

        void ApplyAutoFocus(AbstractView* screen);
        std::vector<Popup*> PopupsContainer;
        Panel* TopPanel;
        Panel* BottomPanel;
        Panel* StartHeader;
        Panel* TargetHeader;
        AbstractView *ActiveScreen, *TargetScreen;
        int32_t AnimationWindowOffset; // 0 to XSize
        uint64_t CurrentTimestamp, BeginTimestamp, PointerTimestamp, KeyPressTimestamp;
        State ManagerState;
        Image LoadingImage;
        Image CollectionImage;
        uint8_t LoadingImageVisible;
        Popup* CurrentPopup;
        uint64_t ScrollingDuration;
        Touch TouchEvent;
        Image LogoImage;
        std::unique_ptr<Compositor> compositor;
        bool previousTouchState;
        bool touchToPopup;
        bool timeoutedPopupMode;
        bool longPressActive, keyActive;
        int32_t touchAreaModificator; /* TODO: should be touchAreaModifier */
        uint32_t dotColor, dotActiveColor;
        int32_t dotDistance, dotRadius, dotYPos, debugDot;
        KeyData activeKey;
        uint32_t activeKeyCode { 0 };
        EventQueue eventsQueue;
        PopupQueue popupsQueue;
        ContentManager contentManager;
        float initialTransparency, desiredTransparency, currentTransparency;
        uint64_t fadeBeginTimestamp, fadeEndTimestamp;
        FontLoader font_callback = [](const std::string& font) { /* do nothing */ };
        std::string workingDirectory;
        std::string overlayInfo;

        // The popup and the fade each have their own shadow, they can both be in one frame's queue
        struct Shadow {
            DelOnCopy<RasterizerState> state;
            uint8_t alpha { 0 };
        };
        Shadow popupShadow;
        Shadow fadeShadow;
        Shadow screenBackground;
        DelOnCopy<RasterizerState> animateTargetHeaderRastState;
        DelOnCopy<RasterizerState> bgRastState;
        DelOnCopy<RasterizerState> debugDotRastState;
        DelOnCopy<RasterizerState> dotsRastState;

        // XML private
        void ParseGuiConfiguration(XmlElement ConfigNode);
        void ParseKeypadMapping(XmlElement KeypadNode);
        void ReleaseActiveKey();
        void ParseStylesheet(XmlElement stylesheet);
        void ParseFontStyles(XmlElement stylesheet);
        void ParseScripts(XmlElement scripts);
        void ParseStyle(char* active_object, char* active_parameter, char* active_parameter_value);

        Popup* OpenPopup(const char* name);

        void ProcessEvents();

        friend class Component;

        struct PendingPointerEvent {
            Component* target;
            PointerEventType type;
            Pointer pointer;
        };

        Pointer pointer {};
        bool pointerPresent { false };
        // the components under the pointer, the innermost one last
        std::vector<Component*> hoverPath;
        std::array<Component*, static_cast<size_t>(PointerButton::Count)> pointerPressTargets {};
        std::deque<PendingPointerEvent> pointerEvents;

        std::vector<Component*> FindPointerPath(int32_t x, int32_t y);
        void UpdateHover();
        void QueuePointerEvent(Component* target, PointerEventType type);
        void ProcessPointerEvents();
        /// Drops everything about a component that is being deleted.
        void ForgetPointerTarget(const Component* component);
        bool UpdateAnimationWindowOffset();
        void ShowPopup();

        void ApplyTransparency();

        void DrawOverlay();
        void DrawShadowBuffer(Shadow& shadow, uint8_t alpha);

        Event::CallbackPointer GetCallbackFromContainer(const std::string& name) const;
    };

} /* namespace grvl */

#endif /* GRVL_MANAGER_H_ */
