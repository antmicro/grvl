#include <catch2/catch_test_macros.hpp>

#include <grvl/ImageContent.h>
#include <grvl/grvl.h>

#include "Apng.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

using namespace grvl;

namespace {
    using Bytes = std::vector<uint8_t>;

    constexpr uint8_t sourceOp = 0;
    constexpr uint8_t overOp = 1;
    constexpr uint8_t disposeNone = 0;
    constexpr uint8_t disposeBackground = 1;
    constexpr uint8_t disposePrevious = 2;

    struct TestFrame {
        int width;
        int height;
        int x;
        int y;
        uint16_t delayNumerator;
        uint16_t delayDenominator;
        uint8_t dispose;
        uint8_t blend;
        uint32_t color; // RGBA, filling the frame
    };

    void Append32(Bytes& out, uint32_t value)
    {
        for(int shift = 24; shift >= 0; shift -= 8) {
            out.push_back(uint8_t(value >> shift));
        }
    }

    void Append16(Bytes& out, uint16_t value)
    {
        out.push_back(uint8_t(value >> 8));
        out.push_back(uint8_t(value));
    }

    // CRCs aren't checked by stb_image, nor the decoder
    void AppendChunk(Bytes& out, const char* type, const Bytes& body)
    {
        Append32(out, body.size());
        out.insert(out.end(), type, type + 4);
        out.insert(out.end(), body.begin(), body.end());
        Append32(out, 0);
    }

    // The PNG chunks of an image of the given size and color
    Bytes Png(int width, int height, uint32_t color)
    {
        Bytes pixels;
        for(int i = 0; i < width * height; ++i) {
            Append32(pixels, color);
        }
        int length = 0;
        unsigned char* png = stbi_write_png_to_mem(pixels.data(), width * 4, width, height, 4, &length);
        REQUIRE(png);
        Bytes result(png, png + length);
        STBIW_FREE(png);
        return result;
    }

    // The data of the IDAT chunks of a PNG
    Bytes ImageData(const Bytes& png)
    {
        Bytes data;
        for(size_t position = 8; position + 12 <= png.size();) {
            const uint32_t length = (png[position] << 24) | (png[position + 1] << 16) | (png[position + 2] << 8) | png[position + 3];
            if(std::string(png.begin() + position + 4, png.begin() + position + 8) == "IDAT") {
                data.insert(data.end(), png.begin() + position + 8, png.begin() + position + 8 + length);
            }
            position += 12 + length;
        }
        return data;
    }

    // An APNG of the given frames, with a default image of the given color
    // that isn't part of the animation, if given
    Bytes Apng(int width, int height, const std::vector<TestFrame>& frames, const uint32_t* defaultImage = nullptr)
    {
        const Bytes png = Png(width, height, defaultImage ? *defaultImage : frames[0].color);
        Bytes result(png.begin(), png.begin() + 8 + 25); // signature, IHDR

        Bytes animationControl;
        Append32(animationControl, frames.size());
        Append32(animationControl, 0);
        AppendChunk(result, "acTL", animationControl);
        if(defaultImage) {
            AppendChunk(result, "IDAT", ImageData(png));
        }

        uint32_t sequence = 0;
        for(size_t index = 0; index < frames.size(); ++index) {
            const TestFrame& frame = frames[index];
            Bytes control;
            Append32(control, sequence++);
            Append32(control, frame.width);
            Append32(control, frame.height);
            Append32(control, frame.x);
            Append32(control, frame.y);
            Append16(control, frame.delayNumerator);
            Append16(control, frame.delayDenominator);
            control.push_back(frame.dispose);
            control.push_back(frame.blend);
            AppendChunk(result, "fcTL", control);

            const Bytes data = ImageData(Png(frame.width, frame.height, frame.color));
            if(index == 0 && !defaultImage) {
                AppendChunk(result, "IDAT", data);
            } else {
                Bytes frameData;
                Append32(frameData, sequence++);
                frameData.insert(frameData.end(), data.begin(), data.end());
                AppendChunk(result, "fdAT", frameData);
            }
        }
        AppendChunk(result, "IEND", {});
        return result;
    }

    struct Decoded {
        uint8_t* pixels = nullptr;
        int width = 0;
        int height = 0;
        int frames = 0;
        std::vector<uint32_t> delays;

        explicit Decoded(const Bytes& file)
        {
            pixels = LoadApng(file.data(), file.size(), &width, &height, &frames, &delays);
        }
        ~Decoded()
        {
            free(pixels);
        }

        // RGBA
        uint32_t Pixel(int x, int y, int frame) const
        {
            const uint8_t* pixel = pixels + ((frame * height + y) * width + x) * 4;
            return (uint32_t(pixel[0]) << 24) | (pixel[1] << 16) | (pixel[2] << 8) | pixel[3];
        }
    };

    constexpr uint32_t red = 0xFF0000FF;
    constexpr uint32_t green = 0x00FF00FF;
    constexpr uint32_t blue = 0x0000FFFF;
    constexpr uint32_t transparent = 0x00000000;
}

TEST_CASE("APNG: not animated isn't decoded", "[image][apng]")
{
    Decoded decoded(Png(4, 4, red));
    REQUIRE(decoded.pixels == nullptr);

    const Bytes text { 'n', 'o', 't', ' ', 'a', ' ', 'P', 'N', 'G' };
    Decoded garbage(text);
    REQUIRE(garbage.pixels == nullptr);
}

TEST_CASE("APNG: frames and delays", "[image][apng]")
{
    Decoded decoded(Apng(4, 2, {
                                   { 4, 2, 0, 0, 1, 60, disposeNone, sourceOp, red },
                                   { 4, 2, 0, 0, 25, 0, disposeNone, sourceOp, green },
                               }));
    REQUIRE(decoded.pixels);
    REQUIRE(decoded.width == 4);
    REQUIRE(decoded.height == 2);
    REQUIRE(decoded.frames == 2);
    // 1/60 s, then hundredths of a second without a denominator
    REQUIRE(decoded.delays == std::vector<uint32_t> { 17, 250 });
    REQUIRE(decoded.Pixel(3, 1, 0) == red);
    REQUIRE(decoded.Pixel(3, 1, 1) == green);
}

TEST_CASE("APNG: frames are placed and blended over the previous ones", "[image][apng]")
{
    Decoded decoded(Apng(4, 4, {
                                   { 4, 4, 0, 0, 1, 10, disposeNone, sourceOp, red },
                                   { 2, 2, 1, 2, 1, 10, disposeNone, overOp, 0x0000FF80 },
                                   { 1, 1, 0, 0, 1, 10, disposeNone, sourceOp, transparent },
                               }));
    REQUIRE(decoded.frames == 3);
    REQUIRE(decoded.Pixel(0, 0, 1) == red);
    REQUIRE(decoded.Pixel(0, 2, 1) == red);
    // half blue over red
    REQUIRE(decoded.Pixel(1, 2, 1) == 0x7F0080FF);
    REQUIRE(decoded.Pixel(2, 3, 1) == 0x7F0080FF);
    REQUIRE(decoded.Pixel(3, 3, 1) == red);
    // replaced, not blended
    REQUIRE(decoded.Pixel(0, 0, 2) == transparent);
    REQUIRE(decoded.Pixel(1, 2, 2) == 0x7F0080FF);
}

TEST_CASE("APNG: frames are disposed of", "[image][apng]")
{
    Decoded decoded(Apng(2, 1, {
                                   { 2, 1, 0, 0, 1, 10, disposeNone, sourceOp, red },
                                   { 1, 1, 0, 0, 1, 10, disposeBackground, sourceOp, green },
                                   { 1, 1, 1, 0, 1, 10, disposePrevious, sourceOp, blue },
                                   { 1, 1, 1, 0, 1, 10, disposeNone, overOp, transparent },
                               }));
    REQUIRE(decoded.frames == 4);
    REQUIRE(decoded.Pixel(0, 0, 1) == green);
    // cleared after the previous frame
    REQUIRE(decoded.Pixel(0, 0, 2) == transparent);
    REQUIRE(decoded.Pixel(1, 0, 2) == blue);
    // back to before the previous frame
    REQUIRE(decoded.Pixel(1, 0, 3) == red);
}

TEST_CASE("APNG: the default image isn't part of the animation", "[image][apng]")
{
    const uint32_t defaultImage = blue;
    Decoded decoded(Apng(2, 2, {
                                   { 2, 2, 0, 0, 1, 10, disposeNone, sourceOp, red },
                                   { 2, 2, 0, 0, 1, 10, disposeNone, sourceOp, green },
                               },
                         &defaultImage));
    REQUIRE(decoded.frames == 2);
    REQUIRE(decoded.Pixel(0, 0, 0) == red);
    REQUIRE(decoded.Pixel(0, 0, 1) == green);
}

TEST_CASE("APNG: invalid frames aren't decoded", "[image][apng]")
{
    // out of the animation
    Decoded outside(Apng(2, 2, {
                                   { 2, 2, 0, 0, 1, 10, disposeNone, sourceOp, red },
                                   { 2, 2, 1, 0, 1, 10, disposeNone, sourceOp, green },
                               }));
    REQUIRE(outside.pixels == nullptr);

    // fewer frames than announced
    Bytes truncated = Apng(2, 2, { { 2, 2, 0, 0, 1, 10, disposeNone, sourceOp, red } });
    truncated[8 + 25 + 8 + 3] = 2;
    Decoded missing(truncated);
    REQUIRE(missing.pixels == nullptr);
}

TEST_CASE("APNG: loaded as an image content", "[image][apng]")
{
    gui_callbacks_t callbacks {};
    grvl::grvl::Init(&callbacks);

    const Bytes file = Apng(2, 2, {
                                      { 2, 2, 0, 0, 1, 60, disposeNone, sourceOp, red },
                                      { 2, 2, 0, 0, 1, 20, disposeNone, sourceOp, 0x00FF0080 },
                                  });
    const std::string path = (std::filesystem::temp_directory_path() / "grvl-test.apng").string();
    FILE* out = fopen(path.c_str(), "wb");
    REQUIRE(out);
    fwrite(file.data(), 1, file.size(), out);
    fclose(out);

    ImageContent content(path.c_str());
    std::filesystem::remove(path);

    REQUIRE(content.GetNumberOfFrames() == 2);
    REQUIRE(content.IsAnimated());
    REQUIRE(content.GetFrameDurations() == std::vector<uint32_t> { 17, 50 });
    REQUIRE(content.GetColorFormat() == Format::ARGB8888);
    REQUIRE(content.ReadPixel(1, 1, 0) == 0xFFFF0000);
    REQUIRE(content.ReadPixel(1, 1, 1) == 0x8000FF00);
}
