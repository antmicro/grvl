#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <grvl/grvl.h>
#include <grvl/render/SoftwareRasterizer.h>

#include <array>
#include <cmath>

namespace {
    constexpr int displayWidth = 64;
    constexpr int displayHeight = 48;
    constexpr int guard = 256; // after the framebuffer, must stay untouched
    constexpr uint32_t background = 0xFF000000;
    constexpr uint32_t color = 0xFFFFFFFF;
    constexpr uint32_t untouched = 0xDEADBEEF;

    struct LineEnvironment {
        LineEnvironment()
        {
            grvl::grvl::Init(nullptr);
            memory.fill(untouched);
            std::fill(memory.begin(), memory.begin() + displayWidth * displayHeight, background);
            painter = new grvl::SoftwareRasterizer();
            painter->SetRotation(false);
            painter->SetDisplaySize(displayWidth, displayHeight);
            painter->CreateFramebuffersCollection(grvl::Format::ARGB8888, memory.data(), memory.data());
            painter->InitFramebuffersCollection();
        }

        ~LineEnvironment()
        {
            delete painter;
            grvl::grvl::Destroy();
        }

        uint32_t Pixel(int x, int y) const
        {
            return memory[y * displayWidth + x];
        }

        // distance of the pixel center from the line through a and b
        static float Distance(int x, int y, float ax, float ay, float bx, float by)
        {
            const float cx = x + 0.5f;
            const float cy = y + 0.5f;
            return std::abs((bx - ax) * (ay - cy) - (ax - cx) * (by - ay)) / std::hypot(bx - ax, by - ay);
        }

        std::array<uint32_t, displayWidth * displayHeight + guard> memory;
        grvl::SoftwareRasterizer* painter;
    };
}

TEST_CASE("Thick lines cover their width", "[painter][line]")
{
    LineEnvironment environment;
    const float width = GENERATE(3.0f, 6.0f, 9.5f);
    // a diagonal line, well inside the screen
    constexpr float ax = 10.3f, ay = 8.7f, bx = 50.6f, by = 38.2f;
    environment.painter->DrawLine(ax, ay, bx, by, color, width);

    for(int y = 0; y < displayHeight; ++y) {
        for(int x = 0; x < displayWidth; ++x) {
            // only along the segment, away from its ends
            const float t = ((x + 0.5f - ax) * (bx - ax) + (y + 0.5f - ay) * (by - ay)) / ((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
            if(t < 0.1f || t > 0.9f) {
                continue;
            }
            INFO("width=" << width << ", pixel=" << x << "," << y);
            const float distance = LineEnvironment::Distance(x, y, ax, ay, bx, by);
            if(distance < width / 2 - 1) {
                REQUIRE(environment.Pixel(x, y) == color);
            } else if(distance > width / 2 + 1.5f) {
                REQUIRE(environment.Pixel(x, y) == background);
            }
        }
    }
}

TEST_CASE("Thick lines have smooth edges", "[painter][line]")
{
    LineEnvironment environment;
    environment.painter->DrawLine(10.0f, 10.0f, 50.0f, 30.0f, color, 6.0f);

    // some pixels at the edge are partly covered: between the colors
    int blended = 0;
    for(uint32_t pixel : environment.memory) {
        if(pixel != color && pixel != background && pixel != untouched) {
            ++blended;
        }
    }
    REQUIRE(blended > 20);
}

TEST_CASE("Thick lines stay in the framebuffer", "[painter][line]")
{
    LineEnvironment environment;
    const float width = GENERATE(1.0f, 4.0f, 12.0f);
    constexpr float w = displayWidth, h = displayHeight;
    // across and along the edges of the screen, and past them
    environment.painter->DrawLine(-10.0f, -10.0f, w + 10, h + 10, color, width);
    environment.painter->DrawLine(-5.0f, h + 5, w + 5, -5.0f, color, width);
    environment.painter->DrawLine(-5.0f, h - 0.5f, w + 5, h - 0.2f, color, width);
    environment.painter->DrawLine(w - 0.5f, -5.0f, w - 0.3f, h + 5, color, width);
    environment.painter->DrawLine(-5.0f, h - 1, w + 5, h + 3, color, width);
    environment.painter->DrawLine(w - 1, -5.0f, w + 3, h + 5, color, width);

    for(int i = displayWidth * displayHeight; i < (int)environment.memory.size(); ++i) {
        INFO("width=" << width << ", past the end by " << i - displayWidth * displayHeight);
        REQUIRE(environment.memory[i] == untouched);
    }
}
