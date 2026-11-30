// Copyright 2026 Antmicro <antmicro.com>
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

#include "SoftwareRasterizerState.h"
#include "grvl/ImageContent.h"
#include <algorithm>
#include <cstring>

namespace grvl {
    SoftwareRasterizerState::SoftwareRasterizerState(
        uint32_t x, uint32_t y, uint32_t width, uint32_t height, Format format)
        : x(x)
        , y(y)
        , width(width)
        , height(height)
        , format(format)
    {
        const size_t fbSize = static_cast<size_t>(GetFormatStride(format)) * width * height;
        pixelData = std::make_unique<uint8_t[]>(fbSize);

        rasterizer.SetDisplaySize(width, height);
        rasterizer.AssignBuffer(std::get<std::unique_ptr<uint8_t[]>>(pixelData).get(), format);
    }

    SoftwareRasterizerState::SoftwareRasterizerState(
        uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color)
        : x(x)
        , y(y)
        , width(width)
        , height(height)
        , format(Format::ARGB8888)
        , pixelData(color)
    {
        rasterizer.SetDisplaySize(width, height);
    }

    SoftwareRasterizerState::SoftwareRasterizerState(
        uint32_t x, uint32_t y, const ImageContent& image, uint32_t frame)
        : x(x)
        , y(y)
        , width(image.GetWidth())
        , height(image.GetHeight())
        , format(image.GetColorFormat())
        , pixelData(image.GetFrameData(frame))
    {
        rasterizer.SetDisplaySize(width, height);
    }

    Painter& SoftwareRasterizerState::GetRasterizer()
    {
        // The caller may draw, the contents can no longer be assumed unchanged.
        version++;

        if(std::holds_alternative<const uint8_t*>(pixelData)) {
            // If we don't own the pixel data and the rasterizer is requested make a copy and make the data owned.
            const size_t fbSize = static_cast<size_t>(GetFormatStride(format)) * GetWidth() * GetHeight();
            const uint8_t* oldData = std::get<const uint8_t*>(pixelData);

            pixelData = std::make_unique<uint8_t[]>(fbSize);
            std::unique_ptr<uint8_t[]>& newData = std::get<std::unique_ptr<uint8_t[]>>(pixelData);

            std::copy_n(oldData, fbSize, newData.get());
            rasterizer.AssignBuffer(newData.get(), format);
        } else if(std::holds_alternative<uint32_t>(pixelData)) {
            // If we have a single color and the rasterizer is requested, create a filled buffer.
            assert(format == Format::ARGB8888 && "The single color format is always assumed to be ARGB8888.");

            const uint32_t color = std::get<uint32_t>(pixelData);
            const size_t fbSize = sizeof(color) * GetWidth() * GetHeight();

            pixelData = std::make_unique<uint8_t[]>(fbSize);
            uint32_t* newData = reinterpret_cast<uint32_t*>(std::get<std::unique_ptr<uint8_t[]>>(pixelData).get());

            std::fill_n(newData, fbSize / sizeof(color), color);
            rasterizer.AssignBuffer(reinterpret_cast<uint8_t*>(newData), format);
        }

        return rasterizer;
    }
}
