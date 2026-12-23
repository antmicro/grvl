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

// NOLINTBEGIN

#include <cstdint>
#include <grvl/Endian.h>
#include <grvl/ImageContent.h>
#include <grvl/Misc.h>
#include <grvl/Painter.h>
#include <grvl/grvl.h>

// save on binary size
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF

#define STBI_FAILURE_USERMSG
#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

namespace grvl {

    union Pixel {
        Color channels;
        uint32_t data;
    };

    ImageContent::ImageContent(const char* path, std::optional<Format> format)
    {
        Format image_format = Format::ARGB8888;
        Format target_format = format.value_or(Format::ARGB8888);

        if(target_format == Format::L8 || target_format == Format::AL88) {
            image_format = target_format;
        }

        this->format = image_format;

        File file(path);
        const std::vector<char> fileData = file.Read();
        if(fileData.empty()) {
            Log(ERROR, "Failed to read image %s", path);
            return;
        }

        int32_t file_channels;
        const int channels = GetFormatChannelCount(image_format);

        int* gifDelays = nullptr;
        int gifFrames = 0;
        this->data = stbi_load_gif_from_memory(
            reinterpret_cast<const stbi_uc*>(fileData.data()),
            static_cast<int>(fileData.size()),
            &gifDelays,
            &width,
            &height,
            &gifFrames,
            &file_channels,
            channels);

        if(this->data) {
            this->frames = gifFrames;
            frameDurations.reserve(gifFrames);
            for(int frame = 0; frame < gifFrames; ++frame) {
                frameDurations.push_back(gifDelays[frame] > 0 ? gifDelays[frame] : 100);
            }
            free(gifDelays);
        } else {
            this->data = stbi_load_from_memory(
                reinterpret_cast<const stbi_uc*>(fileData.data()),
                static_cast<int>(fileData.size()),
                &width,
                &height,
                &file_channels,
                channels);
            this->frames = this->data ? 1 : 0;
        }

        if(!this->data) {
            Log(ERROR, "Failed to load image %s: %s", path, stbi_failure_reason());
            return;
        }

        // grvl and STB use a different channel order, we swap them here
        if(image_format == Format::ARGB8888 || image_format == Format::XRGB8888) {
            Pixel* pixels = reinterpret_cast<Pixel*>(this->data);
            const uint32_t length = width * height * frames;
            uint8_t alpha_and = 0xff;

            for(uint32_t i = 0; i < length; i++) {
                Pixel& pixel = pixels[i];
                alpha_and &= pixel.channels.a;

#if GRVL_BIG_ENDIAN
                pixel.data = (pixel.data >> 8) | (pixel.channels.a << 24);
#else
                std::swap(pixel.channels.r, pixel.channels.b);
#endif
            }

            // if the user did not select any specific format we will choose one based
            // on whether or not the image contains trasparent pixels
            if(alpha_and == 0xff && !format.has_value()) {
                target_format = Format::XRGB8888;
            }
        }

        // if the format could not have been loaded directly we perform transcoding
        Transcode(target_format);

        Log(INFO, "Loaded %dx%d image %s as %s", width, height, path, GetFormatName(target_format));
    }

    ImageContent::ImageContent(uint8_t* pixels, int width, int height, int frames, Format format, uint32_t frameDelay)
    {
        this->data = pixels;
        this->width = width;
        this->height = height;
        this->frames = frames;
        this->format = format;
        frameDurations.clear();
        frameDurations.resize(frames, frameDelay);
    }

    ImageContent::ImageContent(int32_t width, int32_t height, int32_t frames, Format format)
    {
        this->width = width;
        this->height = height;
        this->frames = frames;
        this->format = format;
        this->data = static_cast<uint8_t*>(malloc(this->GetDataLength()));
        this->frameDurations.clear();
    }

    ImageContent::ImageContent(const ImageContent& other)
    {
        const auto size = other.GetDataLength();
        data = static_cast<uint8_t*>(malloc(size));
        if(data && other.data) {
            memcpy(data, other.data, size);
        }

        width = other.width;
        height = other.height;
        frames = other.frames;
        format = other.format;
        rotated = other.rotated;
        frameDurations = other.frameDurations;
        frameRate = other.frameRate;
    }

    ImageContent& ImageContent::operator=(const ImageContent& other)
    {
        if(this == &other) {
            return *this;
        }

        const auto size = other.GetDataLength();
        if(data)
            free(data);
        data = static_cast<uint8_t*>(malloc(size));
        if(data && other.data) {
            memcpy(data, other.data, size);
        }

        width = other.width;
        height = other.height;
        frames = other.frames;
        format = other.format;
        rotated = other.rotated;
        frameDurations = other.frameDurations;
        frameRate = other.frameRate;

        return *this;
    }

    ImageContent::~ImageContent()
    {
        if(data) {
            free(data);
            data = nullptr;
        }
    }

    uint32_t ImageContent::ReadPixel(int x, int y, int frame) const
    {
        const uint8_t* data = (const uint8_t*)At(x, y, frame);
        return ConvertPixel(data, format, Format::ARGB8888);
    }

    void ImageContent::WritePixel(int x, int y, int frame, uint32_t color)
    {
        uint8_t* data = (uint8_t*)At(x, y, frame);
        ConvertPixel((uint8_t*)&color, data, Format::ARGB8888, format);
    }

    void ImageContent::Blit(int tx, int ty, int tf, const ImageContent* other, int sf)
    {
        const int32_t srcWidth = other->GetPixelsPerLine();
        const int32_t srcHeight = other->GetNumberOfLines();

        const int32_t dstWidth = GetPixelsPerLine();
        const int32_t dstHeight = GetNumberOfLines();

        for(int32_t y = 0; y < srcHeight; y++) {
            for(int32_t x = 0; x < srcWidth; x++) {
                const int32_t dx = x + tx;
                const int32_t dy = y + ty;

                if(dx < 0 || dy < 0 || dx >= dstWidth || dy >= dstHeight) {
                    continue;
                }

                WritePixel(dx, dy, tf, other->ReadPixel(x, y, sf));
            }
        }
    }

    void ImageContent::Fill(uint8_t value, int frame)
    {
        uint8_t* begin = GetFrameData(frame);
        size_t size = GetBytesPerPixel() * GetPixelsPerLine() * GetNumberOfLines();

        memset(begin, value, size);
    }

    uint32_t ImageContent::GetFrameAt(uint64_t milliseconds, bool loop, bool* over) const
    {
        if(over) {
            *over = false;
        }
        if(frames <= 0 || !IsAnimated()) {
            return 0;
        }

        const uint32_t frameCount = static_cast<uint32_t>(frames);

        if(frameRate > 0) {
            // counted from the start, not frame by frame, so that frames of
            // a fractional duration (1000 / 60 ms) don't drift
            const uint64_t frame = milliseconds * frameRate / 1000;
            if(frame < frameCount) {
                return frame;
            }
            if(loop) {
                return frame % frameCount;
            }
            if(over) {
                *over = true;
            }
            return frameCount - 1;
        }

        uint64_t total = 0;
        for(uint32_t duration : frameDurations) {
            total += duration;
        }
        if(total == 0) {
            return 0;
        }
        if(milliseconds >= total) {
            if(!loop) {
                if(over) {
                    *over = true;
                }
                return frameCount - 1;
            }
            milliseconds %= total;
        }
        for(uint32_t frame = 0; frame < frameCount; ++frame) {
            if(milliseconds < frameDurations[frame]) {
                return frame;
            }
            milliseconds -= frameDurations[frame];
        }
        return frames - 1;
    }

    uint64_t ImageContent::GetFrameStart(uint32_t frame) const
    {
        if(frameRate > 0) {
            // rounded up: rounded down, it could still be the previous frame
            return (static_cast<uint64_t>(frame) * 1000 + frameRate - 1) / frameRate;
        }

        uint64_t start = 0;
        for(uint32_t i = 0; i < frame && i < frameDurations.size(); ++i) {
            start += frameDurations[i];
        }
        return start;
    }

    ImageContent* ImageContent::Resize(int width, int height) const
    {
        ImageContent* target = new ImageContent(width, height, frames, format);
        target->frameDurations = frameDurations;
        target->frameRate = frameRate;

        for(int32_t i = 0; i < frames; i++) {
            target->Blit(0, 0, i, this, i);
        }

        return target;
    }

    void ImageContent::Transcode(Format target)
    {
        if(format == target) {
            return;
        }

        const int input_stride = GetBytesPerPixel();
        const int output_stride = GetFormatStride(target);

        const uint32_t input_size = GetDataLength();
        const uint32_t output_size = output_stride * width * height * frames;

        const uint8_t* input_buffer = data;
        uint8_t* output_buffer = static_cast<uint8_t*>(malloc(output_size));

        for(uint32_t j = 0, i = 0; i < input_size; i += input_stride) {
            ConvertPixel(input_buffer + i, output_buffer + j, format, target);
            j += output_stride;
        }

        // update object
        free(this->data);
        this->data = output_buffer;
        this->format = target;
    }

    // Rotates image content CCW
    //
    // 0 1 2     2 5
    // 3 4 5  => 1 4
    //           0 3
    void ImageContent::Rotate90()
    {
        if(this->rotated) {
            return;
        }

        uint8_t* frame_copy = static_cast<uint8_t*>(malloc(GetFrameDataLength()));
        uint32_t bytes_per_pixel = GetBytesPerPixel();

        for(int32_t f = 0; f < frames; f++) {
            uint8_t* frame_data = GetFrameData(f);
            memcpy(frame_copy, frame_data, GetFrameDataLength());

            for(int32_t y = 0; y < height; y++) {
                for(int32_t x = 0; x < width; x++) {
                    int32_t new_x = y;
                    int32_t new_y = width - x - 1;
                    memcpy(frame_data + (new_y * height + new_x) * bytes_per_pixel, frame_copy + (y * width + x) * bytes_per_pixel, bytes_per_pixel);
                }
            }
        }
        free(frame_copy);
        this->rotated = true;
    }

    uint32_t ConvertPixel(const uint8_t* data, Format input, Format output)
    {
        uint32_t color = 0;
        memcpy(&color, data, GetFormatStride(input));
        return ConvertColorFormat(color, input, output);
    }

    void ConvertPixel(const uint8_t* in, uint8_t* out, Format input, Format output)
    {
        uint32_t color = ConvertPixel(in, input, output);
        memcpy(out, &color, GetFormatStride(output));
    }

} /* namespace grvl */
// NOLINTEND
