#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "grvl/render/SoftwareCompositor.h"
#include <grvl/Font.h>
#include <grvl/JSEngine.h>
#include <grvl/Manager.h>
#include <grvl/component/ProgressBar.h>
#include <grvl/grvl.h>

#include <memory>
#include <string>

using namespace grvl;

namespace {
    constexpr uint32_t black = 0xFF000000;
    constexpr uint32_t white = 0xFFFFFFFF;

    uint64_t now = 0;
    uintptr_t frontBuffer = 0;

    constexpr int screenWidth = 40;
    constexpr int screenHeight = 20;

    // a black bar 20 pixels wide, filled in white, on a black screen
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
                <progressBar id="bar" x="10" y="5" width="20" height="10" backgroundColor="#FF000000"
                             progressBarColor="#FFFFFFFF" )"
            + attributes + R"( />
            </customView></doc>)";
        REQUIRE(manager.BuildFromXMLString(document) != -1);
        manager.InitializationFinished();
        manager.SetActiveScreen("home", 0);
        return manager;
    }

    ProgressBar* Bar(Manager& manager)
    {
        return static_cast<ProgressBar*>(manager.FindElementInTheActiveScreenById("bar"));
    }

    uint32_t Pixel(int x, int y)
    {
        return reinterpret_cast<const uint32_t*>(frontBuffer)[y * screenWidth + x];
    }

    // width of the fill, from the left of the bar
    int FillWidth()
    {
        int width = 0;
        while(width < 20 && Pixel(10 + width, 10) == white) {
            width++;
        }
        return width;
    }

    std::string Evaluate(const std::string& expression)
    {
        std::string result, error;
        REQUIRE(JSEngine::EvaluateExpression(expression, result, error));
        return result;
    }
}

TEST_CASE("Progress bar shows its value at once by default", "[component][progressbar]")
{
    Manager& manager = Build();
    ProgressBar* bar = Bar(manager);

    bar->SetProgressValue(50);
    REQUIRE_FALSE(manager.NeedsFrames());
    manager.MainLoopIteration();
    REQUIRE(FillWidth() == 10);
    REQUIRE(Pixel(9, 10) == black);
}

TEST_CASE("Progress bar glides to its value", "[component][progressbar]")
{
    Manager& manager = Build(R"(transitionTime="100")");
    ProgressBar* bar = Bar(manager);

    bar->SetProgressValue(50);
    REQUIRE(bar->GetProgressValue() == Catch::Approx(50));
    REQUIRE(manager.NeedsFrames());
    manager.MainLoopIteration();
    REQUIRE(FillWidth() == 0);

    // eases out: past half way at half the time
    now += 50;
    manager.MainLoopIteration();
    REQUIRE(FillWidth() > 5);
    REQUIRE(FillWidth() < 10);

    now += 50;
    manager.MainLoopIteration();
    REQUIRE(FillWidth() == 10);
    REQUIRE_FALSE(manager.NeedsFrames());

    // the same value again doesn't restart it
    bar->SetProgressValue(50);
    REQUIRE_FALSE(manager.NeedsFrames());

    // a new one mid-glide carries on from where it got
    bar->SetProgressValue(100);
    now += 50;
    bar->SetProgressValue(0);
    manager.MainLoopIteration();
    REQUIRE(FillWidth() > 15);
    now += 100;
    manager.MainLoopIteration();
    REQUIRE(FillWidth() == 0);
}

TEST_CASE("Progress bar from JavaScript", "[component][progressbar][js]")
{
    Manager& manager = Build(R"(transitionTime="100")");

    Evaluate("GetElementById('bar').progressValue = 12.5");
    REQUIRE(Evaluate("GetElementById('bar').progressValue") == "12.5");
    now += 100;
    manager.MainLoopIteration();
    REQUIRE(FillWidth() == 2);
}

TEST_CASE("Rounded progress bar renders short fills", "[component][progressbar]")
{
    Manager& manager = Build(R"(borderType="box" borderArcRadius="5")");
    ProgressBar* bar = Bar(manager);

    // 9 pixels, requiring
    bar->SetProgressValue(45);
    manager.MainLoopIteration();
    REQUIRE(Pixel(14, 10) == white);
    REQUIRE(Pixel(18, 10) == white);
    REQUIRE(Pixel(19, 10) == black);

    bar->SetProgressValue(50);
    manager.MainLoopIteration();
    REQUIRE(Pixel(14, 10) == white);
    REQUIRE(Pixel(18, 10) == white);
    REQUIRE(Pixel(20, 10) == black);
    REQUIRE(Pixel(21, 10) == black);
}
