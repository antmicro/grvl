#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <grvl/Font.h>
#include <grvl/JSEngine.h>
#include <grvl/Manager.h>
#include <grvl/grvl.h>
#include <grvl/render/SoftwareCompositor.h>

#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

using namespace grvl;

namespace {
    constexpr uint32_t black = 0xFF000000;
    constexpr uint32_t white = 0xFFFFFFFF;
    constexpr uint32_t red = 0xFFFF0000;
    // white over black at 0.5 opacity (128/256)
    constexpr uint32_t halfWhite = 0xFF7F7F7F;

    struct CompositorEnvironment {
        static constexpr int width = 32;
        static constexpr int height = 16;

        CompositorEnvironment()
        {
            grvl::grvl::Init(nullptr);
            background = compositor.CreateState(0, 0, width, height, black);
        }

        ~CompositorEnvironment()
        {
            grvl::grvl::Destroy();
        }

        // a rectangle of a color, kept until the queue is drawn
        void Fill(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color)
        {
            states.push_back(compositor.CreateState(x, y, w, h, color));
            compositor.Enqueue(*states.back());
        }

        // starts a frame on the black background
        void Start()
        {
            compositor.Enqueue(*background);
        }

        uint32_t Pixel(int x, int y) const
        {
            uint32_t value = 0;
            std::memcpy(&value, compositor.GetFramebufferPointer(0) + (y * width + x) * 4, 4);
            return value;
        }

        SoftwareCompositor compositor { width, height, Format::ARGB8888 };
        std::unique_ptr<RasterizerState> background;
        std::vector<std::unique_ptr<RasterizerState>> states;
    };
}

TEST_CASE("Opacity layer blends what is drawn in it", "[compositor][opacity]")
{
    CompositorEnvironment environment;
    auto& compositor = environment.compositor;

    environment.Start();
    compositor.EnqueueOpacityLayer({ 4, 4, 12, 12 });
    environment.Fill(0, 0, 32, 16, white);
    compositor.EnqueueOpacityLayerEnd(0.5f);
    compositor.WaitForQueue();

    // blended inside of the layer, clipped outside of it
    REQUIRE(environment.Pixel(4, 4) == halfWhite);
    REQUIRE(environment.Pixel(11, 11) == halfWhite);
    REQUIRE(environment.Pixel(3, 4) == black);
    REQUIRE(environment.Pixel(12, 12) == black);

    // drawing after the layer isn't affected by it
    environment.Fill(0, 0, 1, 1, white);
    compositor.WaitForQueue();
    REQUIRE(environment.Pixel(0, 0) == white);
}

TEST_CASE("Opacity layer blends its items as a whole", "[compositor][opacity]")
{
    CompositorEnvironment environment;
    auto& compositor = environment.compositor;

    environment.Start();
    compositor.EnqueueOpacityLayer({ 0, 0, 32, 16 });
    environment.Fill(0, 0, 16, 16, red);
    environment.Fill(8, 0, 16, 16, white);
    compositor.EnqueueOpacityLayerEnd(0.5f);
    compositor.WaitForQueue();

    // where they overlap only the white one shows, at half opacity
    REQUIRE(environment.Pixel(4, 4) == 0xFF7F0000);
    REQUIRE(environment.Pixel(12, 4) == halfWhite);
    REQUIRE(environment.Pixel(28, 4) == black);
}

TEST_CASE("Opacity layers nest", "[compositor][opacity]")
{
    CompositorEnvironment environment;
    auto& compositor = environment.compositor;

    environment.Start();
    compositor.EnqueueOpacityLayer({ 0, 0, 16, 16 });
    environment.Fill(0, 0, 16, 16, white);
    compositor.EnqueueOpacityLayer({ 0, 0, 8, 8 });
    environment.Fill(0, 0, 16, 16, red);
    compositor.EnqueueOpacityLayerEnd(0.0f);
    compositor.EnqueueOpacityLayerEnd(1.0f);
    compositor.WaitForQueue();

    // the inner layer is invisible, the outer one opaque
    REQUIRE(environment.Pixel(4, 4) == white);
    REQUIRE(environment.Pixel(12, 12) == white);
    REQUIRE(environment.Pixel(20, 4) == black);
}

TEST_CASE("Opacity layer leaves alone what its items don't draw on", "[compositor][opacity]")
{
    CompositorEnvironment environment;
    auto& compositor = environment.compositor;

    // a pattern under a layer much larger than what is drawn in it
    environment.Start();
    for(int x = 0; x < 32; x += 2) {
        environment.Fill(x, 0, 1, 16, red);
    }
    compositor.EnqueueOpacityLayer({ 0, 0, 32, 16 });
    environment.Fill(5, 4, 8, 8, white);
    // clipped away entirely, it doesn't count
    compositor.EnqueueDrawingBound({ 0, 0, 0, 0 });
    environment.Fill(20, 0, 4, 4, white);
    compositor.EnqueueDrawingBoundPop();
    compositor.EnqueueOpacityLayerEnd(0.5f);
    compositor.WaitForQueue();

    REQUIRE(environment.Pixel(5, 4) == halfWhite);
    REQUIRE(environment.Pixel(6, 4) == 0xFFFF7F7F); // white over red
    REQUIRE(environment.Pixel(11, 11) == halfWhite);
    REQUIRE(environment.Pixel(4, 4) == red);
    REQUIRE(environment.Pixel(13, 4) == black);
    REQUIRE(environment.Pixel(20, 0) == red);
    REQUIRE(environment.Pixel(21, 0) == black);
}

TEST_CASE("Opacity layer counts what its nested layers draw", "[compositor][opacity]")
{
    CompositorEnvironment environment;
    auto& compositor = environment.compositor;

    environment.Start();
    compositor.EnqueueOpacityLayer({ 0, 0, 32, 16 });
    compositor.EnqueueOpacityLayer({ 0, 0, 32, 16 });
    environment.Fill(4, 4, 4, 4, white);
    compositor.EnqueueOpacityLayerEnd(1.0f);
    compositor.EnqueueOpacityLayerEnd(0.5f);
    compositor.WaitForQueue();

    REQUIRE(environment.Pixel(4, 4) == halfWhite);
    REQUIRE(environment.Pixel(7, 7) == halfWhite);
    REQUIRE(environment.Pixel(8, 8) == black);
}

TEST_CASE("Opacity layer mixes every channel exactly", "[compositor][opacity]")
{
    for(const float opacity : { 0.01f, 0.25f, 0.5f, 0.7f, 0.99f }) {
        CompositorEnvironment environment;
        auto& compositor = environment.compositor;
        const auto color = [](int x, int y, uint32_t seed) {
            uint32_t value = (x * 73856093u) ^ (y * 19349663u) ^ (seed * 83492791u);
            value ^= value >> 13;
            value *= 0x5bd1e995u;
            return value ^ (value >> 15);
        };

        environment.Start();
        for(int y = 0; y < 16; ++y) {
            for(int x = 0; x < 32; ++x) {
                environment.Fill(x, y, 1, 1, color(x, y, 1) | 0xFF000000);
            }
        }
        compositor.EnqueueOpacityLayer({ 0, 0, 32, 16 });
        for(int y = 0; y < 16; ++y) {
            for(int x = 0; x < 32; ++x) {
                environment.Fill(x, y, 1, 1, color(x, y, 2) | 0xFF000000);
            }
        }
        compositor.EnqueueOpacityLayerEnd(opacity);
        compositor.WaitForQueue();

        const uint32_t alpha = static_cast<uint32_t>(std::lround(opacity * 256.0f));
        for(int y = 0; y < 16; ++y) {
            for(int x = 0; x < 32; ++x) {
                const uint32_t top = color(x, y, 2) | 0xFF000000;
                const uint32_t bottom = color(x, y, 1) | 0xFF000000;
                uint32_t expected = 0;
                for(int shift = 0; shift < 32; shift += 8) {
                    expected |= ((((top >> shift) & 0xFF) * alpha + ((bottom >> shift) & 0xFF) * (256 - alpha)) >> 8)
                        << shift;
                }
                INFO("opacity " << opacity << ", pixel " << x << "," << y);
                REQUIRE(environment.Pixel(x, y) == expected);
            }
        }
    }
}

namespace {
    uint64_t now = 0;
    uintptr_t frontBuffer = 0;

    constexpr int screenWidth = 40;
    constexpr int screenHeight = 20;

    Manager& Build(const std::string& screen, const std::string& script = "")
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

        const std::string document = "<doc><stylesheet></stylesheet><script>" + script + "</script>" + screen + "</doc>";
        REQUIRE(manager.BuildFromXMLString(document) != -1);
        manager.InitializationFinished();
        manager.SetActiveScreen("home", 0);
        return manager;
    }

    // a white box on a black screen
    const std::string boxScreen = R"(
        <customView id="home" backgroundColor="#FF000000">
            <division id="box" x="10" y="5" width="20" height="10" backgroundColor="#FFFFFFFF" />
        </customView>)";

    uint32_t Pixel(int x, int y)
    {
        return reinterpret_cast<const uint32_t*>(frontBuffer)[y * screenWidth + x];
    }

    std::string Evaluate(const std::string& expression)
    {
        std::string result, error;
        REQUIRE(JSEngine::EvaluateExpression(expression, result, error));
        return result;
    }
}

TEST_CASE("Component opacity is drawn", "[component][opacity]")
{
    Manager& manager = Build(boxScreen);
    Component* box = manager.FindElementInTheActiveScreenById("box");

    manager.MainLoopIteration();
    REQUIRE(Pixel(15, 10) == white);

    box->SetOpacity(0.5f);
    manager.MainLoopIteration();
    REQUIRE(Pixel(15, 10) == halfWhite);
    REQUIRE(Pixel(5, 10) == black);

    box->SetOpacity(0.0f);
    manager.MainLoopIteration();
    REQUIRE(Pixel(15, 10) == black);
}

TEST_CASE("Component opacity from XML", "[component][opacity]")
{
    Manager& manager = Build(R"(
        <customView id="home" backgroundColor="#FF000000">
            <division id="box" x="10" y="5" width="20" height="10" backgroundColor="#FFFFFFFF" opacity="0.5" />
        </customView>)");

    REQUIRE(manager.FindElementInTheActiveScreenById("box")->GetOpacity() == Catch::Approx(0.5f));
    manager.MainLoopIteration();
    REQUIRE(Pixel(15, 10) == halfWhite);
}

TEST_CASE("Component fades out and in", "[component][opacity]")
{
    Manager& manager = Build(boxScreen);
    Component* box = manager.FindElementInTheActiveScreenById("box");

    box->FadeOut(200);
    REQUIRE(box->IsFading());
    REQUIRE(manager.NeedsFrames());
    REQUIRE(box->GetOpacity() == 1.0f);

    now += 100;
    REQUIRE(box->GetOpacity() == Catch::Approx(0.5f));
    manager.MainLoopIteration();
    REQUIRE(Pixel(15, 10) == halfWhite);

    now += 100;
    REQUIRE(box->GetOpacity() == 0.0f);
    manager.MainLoopIteration();
    REQUIRE_FALSE(box->IsFading());
    REQUIRE_FALSE(manager.NeedsFrames());
    REQUIRE(Pixel(15, 10) == black);

    box->FadeIn(100);
    now += 50;
    REQUIRE(box->GetOpacity() == Catch::Approx(0.5f));
    now += 50;
    manager.MainLoopIteration();
    REQUIRE(box->GetOpacity() == 1.0f);
    REQUIRE(Pixel(15, 10) == white);
}

TEST_CASE("Component fade starts from the current opacity", "[component][opacity]")
{
    Manager& manager = Build(boxScreen);
    Component* box = manager.FindElementInTheActiveScreenById("box");

    box->FadeOut(100);
    now += 50;
    box->FadeIn(100);
    REQUIRE(box->GetOpacity() == Catch::Approx(0.5f));
    now += 100;
    REQUIRE(box->GetOpacity() == 1.0f);
}

TEST_CASE("Component fade waits for its delay", "[component][opacity]")
{
    Manager& manager = Build(boxScreen);
    Component* box = manager.FindElementInTheActiveScreenById("box");

    int ended = 0;
    box->FadeOut(100, Event { [&](void*, const Event::ArgVector&) { ended++; } }, 50);
    REQUIRE(box->IsFading());
    REQUIRE(manager.NeedsFrames());

    now += 50;
    REQUIRE(box->GetOpacity() == 1.0f);
    manager.MainLoopIteration();
    REQUIRE(Pixel(15, 10) == white);

    now += 50;
    REQUIRE(box->GetOpacity() == Catch::Approx(0.5f));
    manager.MainLoopIteration();
    REQUIRE(ended == 0);

    now += 50;
    manager.MainLoopIteration();
    REQUIRE(box->GetOpacity() == 0.0f);
    REQUIRE(ended == 1);
    REQUIRE_FALSE(box->IsFading());

    // replaced while waiting: starts from where it was
    box->FadeIn(100, {}, 100);
    now += 50;
    box->FadeTo(0.5f, 0);
    manager.MainLoopIteration();
    REQUIRE(box->GetOpacity() == Catch::Approx(0.5f));
}

TEST_CASE("Component fade triggers its end event once", "[component][opacity]")
{
    Manager& manager = Build(boxScreen);
    Component* box = manager.FindElementInTheActiveScreenById("box");

    int ended = 0;
    box->FadeOut(100, Event { [&](void* sender, const Event::ArgVector&) {
                     REQUIRE(sender == box);
                     ended++;
                 } });

    now += 99;
    manager.MainLoopIteration();
    REQUIRE(ended == 0);

    now += 1;
    manager.MainLoopIteration();
    REQUIRE(ended == 1);

    now += 100;
    manager.MainLoopIteration();
    REQUIRE(ended == 1);
}

TEST_CASE("Component fade end event isn't triggered when replaced", "[component][opacity]")
{
    Manager& manager = Build(boxScreen);
    Component* box = manager.FindElementInTheActiveScreenById("box");

    int ended = 0;
    box->FadeOut(100, Event { [&](void*, const Event::ArgVector&) { ended++; } });
    now += 50;
    box->SetOpacity(1.0f);
    now += 100;
    manager.MainLoopIteration();
    REQUIRE(ended == 0);
}

TEST_CASE("Component fades from JavaScript", "[component][opacity][js]")
{
    Manager& manager = Build(boxScreen, R"(
        function FadeOutBox() { GetElementById('box').FadeOut(100, 'BoxFadedOut'); }
        function BoxFadedOut(box) { box.x = 0; }
        function FadeBoxTo() { GetElementById('box').FadeTo(0.25, 0); }
        function FadeInBoxLater() { GetElementById('box').FadeIn(100, 50); }
        function FadeOutBoxLater() { GetElementById('box').FadeOut(100, 'BoxFadedOutLater', 50); }
        function BoxFadedOutLater(box) { box.x = 1; }
        function FadeBoxToLater() { GetElementById('box').FadeTo(0.5, 0, undefined, 50); }
    )");
    Component* box = manager.FindElementInTheActiveScreenById("box");

    REQUIRE(Evaluate("GetElementById('box').opacity") == "1");
    Evaluate("GetElementById('box').opacity = 0.5");
    REQUIRE(box->GetOpacity() == Catch::Approx(0.5f));

    JSEngine::MakeJavaScriptFunctionCall("FadeOutBox");
    REQUIRE(box->IsFading());
    now += 100;
    manager.MainLoopIteration();
    REQUIRE(box->GetOpacity() == 0.0f);
    // the end callback got the box
    REQUIRE(box->GetX() == 0);

    JSEngine::MakeJavaScriptFunctionCall("FadeBoxTo");
    manager.MainLoopIteration();
    REQUIRE(box->GetOpacity() == Catch::Approx(0.25f));

    // with a delay, with and without an end callback
    JSEngine::MakeJavaScriptFunctionCall("FadeInBoxLater");
    now += 50;
    REQUIRE(box->GetOpacity() == Catch::Approx(0.25f));
    now += 100;
    manager.MainLoopIteration();
    REQUIRE(box->GetOpacity() == 1.0f);

    JSEngine::MakeJavaScriptFunctionCall("FadeOutBoxLater");
    now += 50;
    REQUIRE(box->GetOpacity() == 1.0f);
    now += 100;
    manager.MainLoopIteration();
    REQUIRE(box->GetOpacity() == 0.0f);
    REQUIRE(box->GetX() == 1);

    JSEngine::MakeJavaScriptFunctionCall("FadeBoxToLater");
    manager.MainLoopIteration();
    REQUIRE(box->GetOpacity() == 0.0f);
    now += 50;
    manager.MainLoopIteration();
    REQUIRE(box->GetOpacity() == Catch::Approx(0.5f));
}

TEST_CASE("Destroyed component stops its fade", "[component][opacity]")
{
    Manager& manager = Build(boxScreen);

    auto* division = new Division(0, 0, 10, 10);
    division->FadeOut(100);
    REQUIRE(manager.NeedsFrames());
    delete division;
    REQUIRE_FALSE(manager.NeedsFrames());
    now += 100;
    manager.MainLoopIteration();
}
