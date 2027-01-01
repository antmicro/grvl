
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "helpers.h"

#include <grvl/Font.h>
#include <grvl/ImageContent.h>
#include <grvl/JSEngine.h>
#include <grvl/Manager.h>
#include <grvl/grvl.h>
#include <grvl/render/SoftwareCompositor.h>
#include <grvl/render/SoftwareRasterizer.h>

#include <array>
#include <memory>
#include <string>
#include <vector>

using namespace grvl;

static thread_local int last_callback = 0;

duk_ret_t SimpleJavascriptCallback(duk_context* ctx)
{
    last_callback = duk_to_int(ctx, 1);
    return 0;
}

TEST_CASE("Button Component", "[component]")
{

    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);

    grvl::test::InitializeManager(50, 50);
    Manager& manager = grvl::Manager::GetInstance();

    int parsed = manager.BuildFromXMLString(R"XML(
        <?xml version="1.0" encoding="UTF-8"?>
        <doc>
            <stylesheet></stylesheet>
            <customView id="home" backgroundColor="#FFFF0000">
                <button id="0" text="" x="0" y="0" width="30" height="30" backgroundColor="#FF00FF00" activeBackgroundColor="#FF0000FF" borderType="box" textColor="#FFFFFFFF" onPress="ButtonCallback('123')" />
            </customView>
        </doc>
    )XML");

    REQUIRE(parsed != -1);

    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);

    JSEngine::AddGlobalFunction("ButtonCallback", SimpleJavascriptCallback, 2);

    // inside buton bounds
    manager.ProcessTouchPoint(true, 10, 10);
    manager.MainLoopIteration();
    REQUIRE(last_callback == 123);

    last_callback = 0;

    // stop pressing
    manager.ProcessTouchPoint(false, 10, 10);
    manager.MainLoopIteration();
    REQUIRE(last_callback == 0);

    // outside button bounds
    manager.ProcessTouchPoint(true, 35, 10);
    manager.MainLoopIteration();
    REQUIRE(last_callback == 0);

    grvl::grvl::Destroy();
}

TEST_CASE("Checkbox Component", "[component]")
{

    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);

    grvl::test::InitializeManager(50, 50);
    Manager& manager = grvl::Manager::GetInstance();

    int parsed = manager.BuildFromXMLString(R"XML(
        <?xml version="1.0" encoding="UTF-8"?>
        <doc>
            <stylesheet></stylesheet>
            <customView id="home" backgroundColor="#FFFF0000">
                <checkbox id="0" text="" x="0" y="0" width="30" height="30" />
            </customView>
        </doc>
    )XML");

    REQUIRE(parsed != -1);

    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);

    Checkbox* box = dynamic_cast<Checkbox*>(manager.FindElementInTheActiveScreenById("0"));
    REQUIRE(box != nullptr);

    REQUIRE(box->GetSwitchState() == false);

    // checkbox should be selected on release
    manager.ProcessTouchPoint(true, 15, 15);
    manager.MainLoopIteration();
    REQUIRE(box->GetSwitchState() == false);

    manager.ProcessTouchPoint(false, 15, 15);
    manager.MainLoopIteration();
    REQUIRE(box->GetSwitchState() == true);

    grvl::grvl::Destroy();
}

TEST_CASE("SwitchButton toggle mode clicks, cancels and copies state", "[component][switch]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);
    grvl::test::InitializeManager(100, 50);
    Manager& manager = Manager::GetInstance();

    REQUIRE(manager.BuildFromXMLString(R"XML(
        <doc>
            <stylesheet></stylesheet>
            <customView id="home">
                <SwitchButton id="toggle" x="0" y="0" width="60" height="30"
                    showStateIndicator="false" state="false"
                    alignment="Right" contentLayout="Inline" padding="5"
                    switchOnBackgroundColor="#FF123456"
                    onSwitchON="ButtonCallback(1)" onSwitchOFF="ButtonCallback(2)" />
                <SwitchButton id="legacy" x="70" y="0" width="30" height="30" />
            </customView>
        </doc>
    )XML") != -1);

    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);
    JSEngine::AddGlobalFunction("ButtonCallback", SimpleJavascriptCallback, 2);

    auto* toggle = dynamic_cast<SwitchButton*>(manager.FindElementInTheActiveScreenById("toggle"));
    auto* legacy = dynamic_cast<SwitchButton*>(manager.FindElementInTheActiveScreenById("legacy"));
    REQUIRE(toggle != nullptr);
    REQUIRE(legacy != nullptr);
    REQUIRE(legacy->GetShowStateIndicator());
    REQUIRE_FALSE(toggle->GetShowStateIndicator());
    REQUIRE(toggle->GetContentAlignment() == HorizontalAlignment::Right);
    REQUIRE(toggle->GetContentLayoutMode() == ButtonContentLayoutMode::Inline);
    REQUIRE(toggle->GetHorizontalPadding() == 5);
    REQUIRE_FALSE(toggle->GetSwitchState());

    for(int expected : { 1, 2 }) {
        last_callback = 0;
        manager.ProcessTouchPoint(true, 10, 15);
        manager.MainLoopIteration();
        REQUIRE(last_callback == 0);
        REQUIRE(toggle->GetSwitchState() == (expected == 2));

        manager.ProcessTouchPoint(false, 10, 15);
        manager.MainLoopIteration();
        REQUIRE(last_callback == expected);
        REQUIRE(toggle->GetSwitchState() == (expected == 1));
    }

    // Dragging inside the button must not behave like the legacy slide switch.
    last_callback = 0;
    manager.ProcessTouchPoint(true, 5, 15);
    manager.MainLoopIteration();
    manager.ProcessTouchPoint(true, 55, 15);
    manager.MainLoopIteration();
    REQUIRE_FALSE(toggle->GetSwitchState());
    manager.ProcessTouchPoint(true, 90, 45);
    manager.MainLoopIteration();
    manager.ProcessTouchPoint(false, 90, 45);
    manager.MainLoopIteration();
    REQUIRE_FALSE(toggle->GetSwitchState());
    REQUIRE(last_callback == 0);

    toggle->SetSwitchState(true);
    std::unique_ptr<Component> clone(toggle->Clone());
    auto* copy = static_cast<SwitchButton*>(clone.get());
    REQUIRE(copy->GetSwitchState());
    REQUIRE_FALSE(copy->GetShowStateIndicator());
    REQUIRE(copy->GetSwitchOnBackgroundColor() == 0xFF123456);
    REQUIRE(copy->GetContentAlignment() == HorizontalAlignment::Right);

    clone.reset();
    grvl::grvl::Destroy();
}

TEST_CASE("SwitchButton toggle mode shares the Button renderer", "[component][switch]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);
    grvl::test::InitializeManager(120, 40);
    Manager& manager = Manager::GetInstance();
    manager.AddFontToFontContainer("normal", new GrvlBakedFont(GRVL_TEST_FONT));

    auto* icon = new ImageContent(6, 6, 1, Format::ARGB8888);
    for(int y = 0; y < 6; ++y) {
        for(int x = 0; x < 6; ++x) {
            icon->WritePixel(x, y, 0, 0xFFFF00FF);
        }
    }
    manager.AddImageContentToContainer("toggle_icon", icon);

    REQUIRE(manager.BuildFromXMLString(R"XML(
        <doc>
            <stylesheet></stylesheet>
            <customView id="home">
                <Button id="button" x="0" y="0" width="60" height="40"
                    image="toggle_icon" text="abc" font="normal" textColor="#FFFFFFFF"
                    backgroundColor="#FF303030" activeBackgroundColor="#FF505050"
                    contentLayout="Inline" padding="4" imageTextGap="3" />
                <SwitchButton id="toggle" x="60" y="0" width="60" height="40"
                    showStateIndicator="false"
                    image="toggle_icon" text="abc" font="normal" textColor="#FFFFFFFF"
                    backgroundColor="#FF303030" activeBackgroundColor="#FF505050"
                    switchOnBackgroundColor="#FF123456" switchOnTextColor="#FF00FF00"
                    contentLayout="Inline" padding="4" imageTextGap="3" />
            </customView>
        </doc>
    )XML") != -1);
    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);

    auto* button = dynamic_cast<Button*>(manager.FindElementInTheActiveScreenById("button"));
    auto* toggle = dynamic_cast<SwitchButton*>(manager.FindElementInTheActiveScreenById("toggle"));
    REQUIRE(button != nullptr);
    REQUIRE(toggle != nullptr);
    REQUIRE_FALSE(button->GetImagePointer()->IsEmpty());
    REQUIRE_FALSE(toggle->GetImagePointer()->IsEmpty());
    REQUIRE(button->GetButtonFont() != nullptr);
    REQUIRE(toggle->GetButtonFont() != nullptr);

    constexpr int width = 120;
    constexpr int height = 40;
    std::array<uint32_t, width * height> pixels {};
    {
        SoftwareCompositor compositor(width, height, Format::ARGB8888,
                                      { reinterpret_cast<uint8_t*>(pixels.data()), reinterpret_cast<uint8_t*>(pixels.data()) });

        for(auto alignment : { HorizontalAlignment::Left, HorizontalAlignment::Center, HorizontalAlignment::Right }) {
            button->SetContentAlignment(alignment);
            toggle->SetContentAlignment(alignment);

            for(bool state : { false, true }) {
                toggle->SetSwitchState(state);
                const uint32_t background = state ? 0xFF123456 : 0xFF303030;
                button->SetBackgroundColor(background);
                button->SetTextColor(state ? 0xFF00FF00 : 0xFFFFFFFF);

                pixels.fill(0);
                button->Draw(compositor, 0, 0);
                toggle->Draw(compositor, 0, 0);
                compositor.WaitForQueue();

                int imagePixels = 0;
                int textPixels = 0;
                for(int y = 0; y < height; ++y) {
                    for(int x = 0; x < width / 2; ++x) {
                        const auto pixel = pixels[y * width + x];
                        REQUIRE(pixel == pixels[y * width + x + width / 2]);
                        if(pixel == 0xFFFF00FF) {
                            ++imagePixels;
                        } else if(pixel != background) {
                            ++textPixels;
                        }
                    }
                }
                REQUIRE(imagePixels == 36);
                REQUIRE(textPixels > 0);
                REQUIRE(pixels[0] == background);
            }
        }
    }
    grvl::grvl::Destroy();
}

TEST_CASE("SwitchButton toggle mode keeps focus and switch state apart", "[component][switch]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);
    grvl::test::InitializeManager(40, 20);
    Manager& manager = Manager::GetInstance();

    REQUIRE(manager.BuildFromXMLString(R"XML(
        <doc>
            <stylesheet></stylesheet>
            <customView id="home">
                <SwitchButton id="toggle" x="0" y="0" width="40" height="20"
                    showStateIndicator="false"
                    backgroundColor="#FF303030" activeBackgroundColor="#FF505050"
                    switchOnBackgroundColor="#FF123456"
                    borderType="box" borderColor="#FF111111" activeBorderColor="#FFEEEEEE" />
            </customView>
        </doc>
    )XML") != -1);
    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);

    auto* toggle = dynamic_cast<SwitchButton*>(manager.FindElementInTheActiveScreenById("toggle"));
    REQUIRE(toggle != nullptr);

    constexpr int width = 40;
    constexpr int height = 20;
    std::array<uint32_t, width * height> pixels {};
    SoftwareCompositor compositor(width, height, Format::ARGB8888,
                                  { reinterpret_cast<uint8_t*>(pixels.data()), reinterpret_cast<uint8_t*>(pixels.data()) });

    // Returns { border, background }
    const auto draw = [&]() {
        pixels.fill(0);
        toggle->Draw(compositor, 0, 0);
        compositor.WaitForQueue();
        return std::make_pair(pixels[0], pixels[(height / 2) * width + width / 2]);
    };

    struct Case {
        bool on;
        bool focused;
        bool pressed;
        uint32_t border;
        uint32_t background;
    };
    for(const auto& c : {
            // Focus shows on the border only, the background keeps the switch state
            Case { false, false, false, 0xFF111111, 0xFF303030 },
            Case { false, true, false, 0xFFEEEEEE, 0xFF303030 },
            Case { true, false, false, 0xFF111111, 0xFF123456 },
            Case { true, true, false, 0xFFEEEEEE, 0xFF123456 },
            // Pressing shows the active colors, whatever the switch state
            Case { false, false, true, 0xFFEEEEEE, 0xFF505050 },
            Case { true, false, true, 0xFFEEEEEE, 0xFF505050 },
        }) {
        toggle->SetSwitchState(c.on);
        toggle->SetIsFocused(c.focused);
        toggle->SetState(c.pressed ? Component::Pressed : Component::Released);
        const auto [border, background] = draw();
        INFO("on " << c.on << ", focused " << c.focused << ", pressed " << c.pressed);
        REQUIRE(border == c.border);
        REQUIRE(background == c.background);
    }

    grvl::grvl::Destroy();
}

TEST_CASE("SwitchButton exposes its ON colors to JavaScript", "[component][switch]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);
    grvl::test::InitializeManager(40, 20);
    Manager& manager = Manager::GetInstance();

    REQUIRE(manager.BuildFromXMLString(R"XML(
        <doc>
            <stylesheet></stylesheet>
            <customView id="home">
                <SwitchButton id="toggle" x="0" y="0" width="40" height="20"
                    showStateIndicator="false"
                    activeBackgroundColor="#FF505050" activeTextColor="#FF606060" activeIcoColor="#FF707070" />
            </customView>
        </doc>
    )XML") != -1);
    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);

    auto* toggle = dynamic_cast<SwitchButton*>(manager.FindElementInTheActiveScreenById("toggle"));
    REQUIRE(toggle != nullptr);

    // Unset ON colors follow the active colors
    REQUIRE(toggle->GetSwitchOnBackgroundColor() == 0xFF505050);
    REQUIRE(toggle->GetSwitchOnTextColor() == 0xFF606060);
    REQUIRE(toggle->GetSwitchOnIcoColor() == 0xFF707070);

    JSEngine::AddGlobalFunction("Report", SimpleJavascriptCallback, 2);
    const std::string code = R"JS(
        var toggle = GetElementById("toggle");
        Report(0, toggle.switchOnBackgroundColor == 0xFF505050 ? 1 : 0);
        toggle.switchOnBackgroundColor = 0xFF123456;
        toggle.switchOnTextColor = 0xFF00FF00;
        toggle.switchOnIcoColor = 0xFF0000FF;
    )JS";
    last_callback = 0;
    REQUIRE(JSEngine::LoadJavaScriptCode(code.c_str(), code.size()));
    REQUIRE(last_callback == 1);
    REQUIRE(toggle->GetSwitchOnBackgroundColor() == 0xFF123456);
    REQUIRE(toggle->GetSwitchOnTextColor() == 0xFF00FF00);
    REQUIRE(toggle->GetSwitchOnIcoColor() == 0xFF0000FF);

    grvl::grvl::Destroy();
}

TEST_CASE("Button icon character can be any Unicode code point", "[component]")
{
    // Records the glyphs it is asked for
    struct RecordingFont : public Font {
        Glyph GetGlyph(uint32_t unicode) override
        {
            requested.push_back(unicode);
            return Glyph {};
        }
        int8_t GetKerning(uint32_t, uint32_t) const override { return 0; }

        std::vector<uint32_t> requested;
    };

    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);
    grvl::test::InitializeManager(50, 50);
    Manager& manager = Manager::GetInstance();

    RecordingFont font;
    manager.AddFontToFontContainer("icons", &font);

    // The private use area, where icon fonts have their glyphs, and a code point above 16 bits
    const uint32_t code = GENERATE(0x41u, 0xE63Eu, 0x1F600u);
    REQUIRE(manager.BuildFromXMLString(R"XML(
        <doc>
            <customView id="home">
                <button id="button" x="0" y="0" width="30" height="30" icoFont="icons" icoChar=")XML"
                                       + std::to_string(code) + R"XML("/>
            </customView>
        </doc>
    )XML") != -1);
    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);
    manager.MainLoopIteration();

    REQUIRE(!font.requested.empty());
    for(uint32_t requested : font.requested) {
        REQUIRE(requested == code);
    }
}

TEST_CASE("A copied component keeps its active border color", "[component]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);
    grvl::test::InitializeManager(50, 50);

    Button button { 0, 0, 30, 30 };
    button.SetBorderColor(0xFF112233);
    button.SetActiveBorderColor(0xFF445566);

    std::unique_ptr<Component> clone { button.Clone() };
    REQUIRE(clone->GetBorderColor() == 0xFF112233);
    REQUIRE(clone->GetActiveBorderColor() == 0xFF445566);

    Button assigned { 0, 0, 30, 30 };
    assigned = button;
    REQUIRE(assigned.GetBorderColor() == 0xFF112233);
    REQUIRE(assigned.GetActiveBorderColor() == 0xFF445566);
}

TEST_CASE("A copied TextInput keeps its callbacks", "[component]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);
    grvl::test::InitializeManager(50, 50);
    Manager& manager = Manager::GetInstance();

    REQUIRE(manager.BuildFromXMLString(R"XML(
        <doc>
            <script>
                var log = "";
                function Note(component, text) { log += component.name + ":" + text + ":" + component.text + " "; }
            </script>
            <customView id="home">
                <textInput id="original" x="0" y="0" width="30" height="30" onTextInput="Note('input')" onSubmit="Note('submit')"/>
            </customView>
        </doc>
    )XML") != -1);
    manager.InitializationFinished();
    manager.SetActiveScreen("home", 0);

    auto* original = dynamic_cast<TextInput*>(manager.FindElementInTheActiveScreenById("original"));
    REQUIRE(original != nullptr);

    std::unique_ptr<TextInput> copy { dynamic_cast<TextInput*>(original->Clone()) };
    TextInput assigned {};
    assigned = *original;
    copy->SetID("copy");
    assigned.SetID("assigned");

    for(TextInput* input : { original, copy.get(), &assigned }) {
        input->Append("x");
        input->Submit();
    }
    manager.MainLoopIteration();

    // Each callback gets the input it was triggered by
    std::string log;
    std::string error;
    REQUIRE(JSEngine::EvaluateExpression("log", log, error));
    REQUIRE(log == "original:input:x original:submit:x copy:input:x copy:submit:x assigned:input:x assigned:submit:x ");
}
