// Copyright 2014-2024 Antmicro <antmicro.com>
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

#include "Apng.h"

#include <stb/stb_image.h>

#include <stdlib.h>
#include <string.h>

// APNG: https://wiki.mozilla.org/APNG_Specification
//
// Each frame is a PNG image of its own (the IDAT data for the first frame,
// fdAT for the next ones), placed on the animation at an offset. Every frame
// is rebuilt into a standalone PNG, decoded with stb_image, then composited.

namespace grvl {

    namespace {
        constexpr uint8_t signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
        constexpr int bytesPerPixel = 4;

        enum DisposeOp : uint8_t { DisposeNone = 0,
                                   DisposeBackground = 1,
                                   DisposePrevious = 2 };
        enum BlendOp : uint8_t { BlendSource = 0,
                                 BlendOver = 1 };

        struct Frame {
            uint32_t width;
            uint32_t height;
            uint32_t x;
            uint32_t y;
            uint16_t delayNumerator;
            uint16_t delayDenominator;
            uint8_t dispose;
            uint8_t blend;
            std::vector<uint8_t> imageData;
        };

        uint32_t Read32(const uint8_t* bytes)
        {
            return (uint32_t(bytes[0]) << 24) | (uint32_t(bytes[1]) << 16) | (uint32_t(bytes[2]) << 8) | bytes[3];
        }

        uint16_t Read16(const uint8_t* bytes)
        {
            return uint16_t((bytes[0] << 8) | bytes[1]);
        }

        void Append32(std::vector<uint8_t>& out, uint32_t value)
        {
            out.push_back(value >> 24);
            out.push_back(value >> 16);
            out.push_back(value >> 8);
            out.push_back(value);
        }

        uint32_t Crc32(uint32_t crc, const uint8_t* bytes, size_t size)
        {
            for(size_t i = 0; i < size; ++i) {
                crc ^= bytes[i];
                for(int bit = 0; bit < 8; ++bit) {
                    crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
                }
            }
            return crc;
        }

        void AppendChunk(std::vector<uint8_t>& out, const char* type, const uint8_t* body, size_t size)
        {
            Append32(out, size);
            const size_t typeStart = out.size();
            out.insert(out.end(), type, type + 4);
            out.insert(out.end(), body, body + size);
            Append32(out, Crc32(0xFFFFFFFFu, out.data() + typeStart, size + 4) ^ 0xFFFFFFFFu);
        }

        // Over operator, on non-premultiplied RGBA
        void BlendPixel(uint8_t* destination, const uint8_t* source)
        {
            const uint32_t sourceAlpha = source[3];
            if(sourceAlpha == 255) {
                memcpy(destination, source, bytesPerPixel);
                return;
            }
            if(sourceAlpha == 0) {
                return;
            }
            const uint32_t destinationAlpha = destination[3] * (255 - sourceAlpha);
            // the alpha of the result, times 255
            const uint32_t alpha = sourceAlpha * 255 + destinationAlpha;
            for(int channel = 0; channel < 3; ++channel) {
                destination[channel] = (source[channel] * sourceAlpha * 255 + destination[channel] * destinationAlpha + alpha / 2) / alpha;
            }
            destination[3] = (alpha + 127) / 255;
        }
    }

    uint8_t* LoadApng(const uint8_t* data, size_t size, int* width, int* height, int* frames, std::vector<uint32_t>* delays)
    {
        if(size < sizeof(signature) || memcmp(data, signature, sizeof(signature)) != 0) {
            return nullptr;
        }

        const uint8_t* header = nullptr;
        // chunks the frame images need too (the palette and its transparency)
        std::vector<uint8_t> sharedChunks;
        bool animated = false;
        uint32_t frameCount = 0;
        std::vector<Frame> parsed;

        for(size_t position = sizeof(signature); position + 12 <= size;) {
            const uint32_t length = Read32(data + position);
            if(length > size - position - 12) {
                return nullptr;
            }
            const uint8_t* type = data + position + 4;
            const uint8_t* body = type + 4;

            if(memcmp(type, "IHDR", 4) == 0 && length == 13) {
                header = body;
            } else if(memcmp(type, "acTL", 4) == 0 && length >= 8) {
                animated = true;
                frameCount = Read32(body);
            } else if(memcmp(type, "fcTL", 4) == 0 && length >= 26) {
                parsed.push_back({ Read32(body + 4), Read32(body + 8), Read32(body + 12), Read32(body + 16), Read16(body + 20), Read16(body + 22), body[24], body[25], {} });
            } else if(memcmp(type, "IDAT", 4) == 0) {
                // without a frame control before it, the default image isn't
                // part of the animation
                if(!parsed.empty()) {
                    parsed.back().imageData.insert(parsed.back().imageData.end(), body, body + length);
                }
            } else if(memcmp(type, "fdAT", 4) == 0 && length >= 4) {
                if(!parsed.empty()) {
                    // without its sequence number
                    parsed.back().imageData.insert(parsed.back().imageData.end(), body + 4, body + length);
                }
            } else if(memcmp(type, "PLTE", 4) == 0 || memcmp(type, "tRNS", 4) == 0) {
                sharedChunks.insert(sharedChunks.end(), data + position, body + length + 4);
            } else if(memcmp(type, "IEND", 4) == 0) {
                break;
            }
            position += 12 + length;
        }

        if(!animated || !header || parsed.empty() || parsed.size() != frameCount) {
            return nullptr;
        }

        const uint32_t canvasWidth = Read32(header);
        const uint32_t canvasHeight = Read32(header + 4);
        if(canvasWidth == 0 || canvasHeight == 0 || canvasWidth > 0x4000 || canvasHeight > 0x4000 || frameCount > 0x10000) {
            return nullptr;
        }
        const size_t frameBytes = size_t(canvasWidth) * canvasHeight * bytesPerPixel;
        if(frameCount > SIZE_MAX / frameBytes) {
            return nullptr;
        }

        auto* output = static_cast<uint8_t*>(malloc(frameBytes * frameCount));
        if(!output) {
            return nullptr;
        }
        std::vector<uint8_t> canvas(frameBytes, 0);
        std::vector<uint8_t> previous;
        std::vector<uint32_t> durations;

        for(size_t index = 0; index < parsed.size(); ++index) {
            const Frame& frame = parsed[index];
            if(frame.width == 0 || frame.height == 0 || uint64_t(frame.x) + frame.width > canvasWidth
               || uint64_t(frame.y) + frame.height > canvasHeight) {
                free(output);
                return nullptr;
            }

            // the frame as a PNG of its own
            std::vector<uint8_t> png(signature, signature + sizeof(signature));
            uint8_t frameHeader[13];
            memcpy(frameHeader, header, sizeof(frameHeader));
            for(int i = 0; i < 4; ++i) {
                frameHeader[i] = uint8_t(frame.width >> (24 - 8 * i));
                frameHeader[4 + i] = uint8_t(frame.height >> (24 - 8 * i));
            }
            AppendChunk(png, "IHDR", frameHeader, sizeof(frameHeader));
            png.insert(png.end(), sharedChunks.begin(), sharedChunks.end());
            AppendChunk(png, "IDAT", frame.imageData.data(), frame.imageData.size());
            AppendChunk(png, "IEND", nullptr, 0);

            int decodedWidth = 0;
            int decodedHeight = 0;
            int channels = 0;
            uint8_t* pixels = stbi_load_from_memory(png.data(), int(png.size()), &decodedWidth, &decodedHeight, &channels, bytesPerPixel);
            if(!pixels || uint32_t(decodedWidth) != frame.width || uint32_t(decodedHeight) != frame.height) {
                stbi_image_free(pixels);
                free(output);
                return nullptr;
            }

            // a first frame disposed to the previous one is cleared instead
            const uint8_t dispose = (frame.dispose == DisposePrevious && index == 0) ? DisposeBackground : frame.dispose;
            if(dispose == DisposePrevious) {
                previous = canvas;
            }

            const size_t rowBytes = size_t(frame.width) * bytesPerPixel;
            for(uint32_t row = 0; row < frame.height; ++row) {
                uint8_t* destination = canvas.data() + ((size_t(frame.y) + row) * canvasWidth + frame.x) * bytesPerPixel;
                const uint8_t* source = pixels + row * rowBytes;
                if(frame.blend == BlendOver) {
                    for(uint32_t column = 0; column < frame.width; ++column) {
                        BlendPixel(destination + column * bytesPerPixel, source + column * bytesPerPixel);
                    }
                } else {
                    memcpy(destination, source, rowBytes);
                }
            }
            stbi_image_free(pixels);

            memcpy(output + index * frameBytes, canvas.data(), frameBytes);

            if(dispose == DisposeBackground) {
                for(uint32_t row = 0; row < frame.height; ++row) {
                    memset(canvas.data() + ((size_t(frame.y) + row) * canvasWidth + frame.x) * bytesPerPixel, 0, rowBytes);
                }
            } else if(dispose == DisposePrevious) {
                canvas.swap(previous);
            }

            // a denominator of 0 means hundredths of a second
            const uint32_t denominator = frame.delayDenominator ? frame.delayDenominator : 100;
            durations.push_back((uint32_t(frame.delayNumerator) * 1000 + denominator / 2) / denominator);
        }

        *width = int(canvasWidth);
        *height = int(canvasHeight);
        *frames = int(frameCount);
        *delays = std::move(durations);
        return output;
    }

} /* namespace grvl */
