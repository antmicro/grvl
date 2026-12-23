#include <catch2/catch_test_macros.hpp>

#include <grvl/Font.h>
#include <grvl/ImageContent.h>
#include <grvl/JSEngine.h>
#include <grvl/Manager.h>
#include <grvl/component/Image.h>
#include <grvl/grvl.h>
#include <grvl/render/SoftwareCompositor.h>

#include <memory>
#include <string>

using namespace grvl;

namespace {
    uint64_t now = 0;
    constexpr int screenWidth = 40;
    constexpr int screenHeight = 20;

    // 6 frames, with no timing of their own
    ImageContent* MakeContent()
    {
        return new ImageContent(4, 4, 6);
    }

    // An image of the given content, built with the given attributes
    Manager& Build(ImageContent* content, const std::string& attributes = "", const std::string& script = "")
    {
        static gui_callbacks_t callbacks {};
        callbacks = {};
        callbacks.get_timestamp = [] { return now; };
        callbacks.set_layer_pointer = [](uintptr_t) { };
        grvl::grvl::Init(&callbacks);
        now = 1000;

        Manager::Initialize(screenWidth, screenHeight,
                            std::make_unique<SoftwareCompositor>(screenWidth, screenHeight, Format::XRGB8888));
        Manager& manager = Manager::GetInstance();
        manager.AddFontToFontContainer("normal", new GrvlBakedFont(GRVL_TEST_FONT));
        manager.AddImageContentToContainer("animation", content);

        const std::string document = "<doc><stylesheet></stylesheet><script>" + script + R"(</script>
            <customView id="home" backgroundColor="#FF000000">
                <image id="image" x="0" y="0" contentId="animation" )"
            + attributes + R"( />
            </customView></doc>)";
        REQUIRE(manager.BuildFromXMLString(document) != -1);
        manager.InitializationFinished();
        manager.SetActiveScreen("home", 0);
        return manager;
    }

    Image* GetImage(Manager& manager)
    {
        return static_cast<Image*>(manager.FindElementInTheActiveScreenById("image"));
    }

    // Draws a frame at the given time from now, returns the frame shown
    uint32_t FrameAfter(Manager& manager, uint64_t milliseconds)
    {
        now += milliseconds;
        manager.MainLoopIteration();
        return GetImage(manager)->GetActiveFrame();
    }

    std::string Evaluate(const std::string& expression)
    {
        std::string result, error;
        REQUIRE(JSEngine::EvaluateExpression(expression, result, error));
        return result;
    }
}

TEST_CASE("Image content gives the frame at a time", "[image][animation]")
{
    ImageContent content(4, 4, 3);
    REQUIRE_FALSE(content.IsAnimated());

    content.SetFrameRate(60);
    REQUIRE(content.IsAnimated());
    REQUIRE(content.GetFrameAt(0, true) == 0);
    REQUIRE(content.GetFrameAt(16, true) == 0);
    REQUIRE(content.GetFrameAt(17, true) == 1);
    // counted from the start: no drift after many frames of 16.67 ms
    REQUIRE(content.GetFrameAt(1000 * 100, true) == 0);
    REQUIRE(content.GetFrameAt(1000 * 100 + 17, true) == 1);
    REQUIRE(content.GetFrameStart(1) == 17);
    REQUIRE(content.GetFrameAt(content.GetFrameStart(2), true) == 2);

    bool over = false;
    REQUIRE(content.GetFrameAt(49, false, &over) == 2);
    REQUIRE_FALSE(over);
    REQUIRE(content.GetFrameAt(50, false, &over) == 2);
    REQUIRE(over);

    // back to the frame durations
    ImageContent timed(nullptr, 4, 4, 3, Format::ARGB8888, 100);
    REQUIRE(timed.GetFrameAt(250, true) == 2);
    REQUIRE(timed.GetFrameAt(350, true) == 0);
    REQUIRE(timed.GetFrameStart(2) == 200);
    // 25 ms frames: the 10th, looped
    timed.SetFrameRate(40);
    REQUIRE(timed.GetFrameAt(250, true) == 1);
    timed.SetFrameRate(0);
    REQUIRE(timed.GetFrameAt(250, true) == 2);
    static_cast<void>(timed.TakeData());
}

TEST_CASE("Image plays at the frame rate of its content", "[image][animation]")
{
    ImageContent* content = MakeContent();
    content->SetFrameRate(10);
    Manager& manager = Build(content);

    REQUIRE(FrameAfter(manager, 0) == 0);
    REQUIRE(manager.NeedsFrames());
    REQUIRE(FrameAfter(manager, 99) == 0);
    REQUIRE(FrameAfter(manager, 1) == 1);
    REQUIRE(FrameAfter(manager, 450) == 5);
    // loops
    REQUIRE(FrameAfter(manager, 50) == 0);
}

TEST_CASE("Image plays once and stays on its last frame", "[image][animation]")
{
    ImageContent* content = MakeContent();
    content->SetFrameRate(10);
    Manager& manager = Build(content, R"(animationLoop="false")");

    REQUIRE(FrameAfter(manager, 0) == 0);
    REQUIRE(FrameAfter(manager, 1000) == 5);
    REQUIRE_FALSE(GetImage(manager)->IsAnimationEnabled());
    REQUIRE(FrameAfter(manager, 1000) == 5);
}

TEST_CASE("Image pauses and carries on from its frame", "[image][animation]")
{
    ImageContent* content = MakeContent();
    content->SetFrameRate(10);
    Manager& manager = Build(content, R"(animationEnabled="false")");
    Image* image = GetImage(manager);

    REQUIRE_FALSE(image->IsAnimationEnabled());
    REQUIRE(FrameAfter(manager, 250) == 0);

    image->SetActiveFrame(3);
    image->SetAnimationEnabled(true);
    REQUIRE(FrameAfter(manager, 0) == 3);
    REQUIRE(FrameAfter(manager, 100) == 4);

    image->SetAnimationEnabled(false);
    REQUIRE(FrameAfter(manager, 500) == 4);
    image->SetAnimationEnabled(true);
    REQUIRE(FrameAfter(manager, 0) == 4);
    REQUIRE(FrameAfter(manager, 100) == 5);
}

TEST_CASE("Image restarts its animation after a delay", "[image][animation][js]")
{
    ImageContent* content = MakeContent();
    content->SetFrameRate(10);
    Manager& manager = Build(content, R"(animationEnabled="false" animationLoop="false")");

    REQUIRE(Evaluate("GetElementById('image').animationEnabled") == "false");
    Evaluate("GetElementById('image').RestartAnimation(200)");
    REQUIRE(FrameAfter(manager, 0) == 0);
    REQUIRE(manager.NeedsFrames());
    REQUIRE(FrameAfter(manager, 199) == 0);
    REQUIRE(FrameAfter(manager, 101) == 1);

    // without a delay
    Evaluate("GetElementById('image').RestartAnimation()");
    REQUIRE(FrameAfter(manager, 0) == 0);
    REQUIRE(FrameAfter(manager, 100) == 1);
}
