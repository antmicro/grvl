#include <catch2/catch_test_macros.hpp>

#include <grvl/Font.h>
#include <grvl/Manager.h>
#include <grvl/component/SwitchButton.h>
#include <grvl/grvl.h>
#include <grvl/render/SoftwareCompositor.h>

#include <memory>
#include <string>

using namespace grvl;

namespace {
    constexpr uint32_t black = 0xFF000000;
    constexpr uint32_t white = 0xFFFFFFFF;
    constexpr uint32_t blue = 0xFF0000FF;

    uint64_t now = 0;
    uintptr_t frontBuffer = 0;

    constexpr int screenWidth = 40;
    constexpr int screenHeight = 20;

    // A switch 30 pixels wide at x 5, black when off and blue when on, with a white indicator 10 pixels wide
    Manager& Build(const std::string& attributes = "")
    {
        static gui_callbacks_t callbacks {};
        callbacks = {};
        callbacks.get_timestamp = [] { return now; };
        callbacks.set_layer_pointer = [](uintptr_t address) { frontBuffer = address; };
        grvl::grvl::Init(&callbacks);
        now = 1000;

        Manager::Initialize(screenWidth, screenHeight,
                            std::make_unique<SoftwareCompositor>(screenWidth, screenHeight, Format::XRGB8888));
        Manager& manager = Manager::GetInstance();
        manager.AddFontToFontContainer("normal", new GrvlBakedFont(GRVL_TEST_FONT));

        const std::string document = R"(<doc><stylesheet></stylesheet><script></script>
            <customView id="home" backgroundColor="#FF000000">
                <SwitchButton id="switch" x="5" y="5" width="30" height="10" backgroundColor="#FF000000"
                              activeBackgroundColor="#FF0000FF" foregroundColor="#FFFFFFFF"
                              stateIndicatorWidth="10" stateIndicatorHeight="10" )"
            + attributes + R"( />
            </customView></doc>)";
        REQUIRE(manager.BuildFromXMLString(document) != -1);
        manager.InitializationFinished();
        manager.SetActiveScreen("home", 0);
        return manager;
    }

    SwitchButton* Switch(Manager& manager)
    {
        return static_cast<SwitchButton*>(manager.FindElementInTheActiveScreenById("switch"));
    }

    uint32_t Pixel(int x, int y)
    {
        return reinterpret_cast<const uint32_t*>(frontBuffer)[y * screenWidth + x];
    }

    // where the indicator starts, from the left of the switch
    int IndicatorX()
    {
        for(int x = 0; x < 30; ++x) {
            if(Pixel(5 + x, 10) == white) {
                return x;
            }
        }
        return -1;
    }
}

TEST_CASE("Switch changes its state at once by default", "[component][switch]")
{
    Manager& manager = Build();
    SwitchButton* button = Switch(manager);

    manager.MainLoopIteration();
    REQUIRE(IndicatorX() == 0);

    button->SetSwitchState(true);
    REQUIRE_FALSE(manager.NeedsFrames());
    manager.MainLoopIteration();
    REQUIRE(IndicatorX() == 20);
    REQUIRE(Pixel(6, 10) == blue);
}

TEST_CASE("Switch indicator slides to its state", "[component][switch]")
{
    Manager& manager = Build(R"(transitionTime="100")");
    SwitchButton* button = Switch(manager);

    manager.MainLoopIteration();
    REQUIRE(IndicatorX() == 0);

    button->SetSwitchState(true);
    REQUIRE(button->GetSwitchState());
    REQUIRE(manager.NeedsFrames());

    // at the start of the transition, the indicator
    // should still be in its previous position
    manager.MainLoopIteration();
    REQUIRE(IndicatorX() == 0);

    // half way in time: eases out, so past half way, and the track between its colors
    now += 50;
    manager.MainLoopIteration();
    REQUIRE(IndicatorX() > 10);
    REQUIRE(IndicatorX() < 20);
    const uint32_t track = Pixel(6, 10);
    REQUIRE(track != black);
    REQUIRE(track != blue);

    now += 50;
    manager.MainLoopIteration();
    REQUIRE(IndicatorX() == 20);
    REQUIRE(Pixel(6, 10) == blue);
    REQUIRE_FALSE(manager.NeedsFrames());

    // turned off mid-slide, it slides back from where it got
    button->SetSwitchState(false);
    now += 50;
    manager.MainLoopIteration();
    const int back = IndicatorX();
    REQUIRE(back > 0);
    REQUIRE(back < 10);
    button->SetSwitchState(true);
    now += 10;
    manager.MainLoopIteration();
    REQUIRE(IndicatorX() >= back);

    now += 100;
    manager.MainLoopIteration();
    REQUIRE(IndicatorX() == 20);
}

TEST_CASE("Switch starts in its state from XML without sliding", "[component][switch]")
{
    Manager& manager = Build(R"(transitionTime="100" state="true")");

    REQUIRE_FALSE(manager.NeedsFrames());
    manager.MainLoopIteration();
    REQUIRE(IndicatorX() == 20);
}
