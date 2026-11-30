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

#ifndef GRVL_SOFTWARE_RASTERIZER_STATE_H_
#define GRVL_SOFTWARE_RASTERIZER_STATE_H_

#include "RasterizerState.h"
#include "grvl/Format.h"
#include "grvl/render/SoftwareRasterizer.h"
#include <cassert>
#include <cstdint>
#include <variant>

namespace grvl {
    class SoftwareRasterizerState final : public RasterizerState {
    public:
        // TODO: Use DrawingBound.
        SoftwareRasterizerState(uint32_t x, uint32_t y, uint32_t width, uint32_t height, Format format);
        SoftwareRasterizerState(uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color);
        SoftwareRasterizerState(uint32_t x, uint32_t y, const ImageContent& image, uint32_t frame = 0);

        [[nodiscard]] Painter& GetRasterizer() override;

        void SetPosition(int32_t x, int32_t y) override
        {
            this->x = x;
            this->y = y;
        }

        [[nodiscard]] const uint8_t* GetPixelData() const
        {
            if(std::holds_alternative<const uint8_t*>(pixelData)) {
                return std::get<const uint8_t*>(pixelData);
            } else {
                return std::get<std::unique_ptr<uint8_t[]>>(pixelData).get();
            }
        }

        [[nodiscard]] uint32_t GetSingleColor() const
        {
            return std::get<uint32_t>(pixelData);
        }

        [[nodiscard]] bool OwnsPixelData() const
        {
            return std::holds_alternative<std::unique_ptr<uint8_t[]>>(pixelData);
        }

        [[nodiscard]] bool IsSingleColor() const
        {
            return std::holds_alternative<uint32_t>(pixelData);
        }

        [[nodiscard]] int32_t GetX() const
        {
            return x;
        }

        [[nodiscard]] int32_t GetY() const
        {
            return y;
        }

        [[nodiscard]] int32_t GetWidth() const
        {
            return width;
        }

        [[nodiscard]] int32_t GetHeight() const
        {
            return height;
        }

        [[nodiscard]] Format GetFormat() const
        {
            return format;
        }

        // Identifies the pixel contents for damage tracking: a state's own buffer is
        // considered modified whenever its rasterizer is requested.
        [[nodiscard]] uint64_t GetContentId() const
        {
            return id;
        }

        [[nodiscard]] uint32_t GetContentVersion() const
        {
            return version;
        }

    private:
        int32_t x, y, width, height; // TODO: Use DrawingBound.
        Format format;
        // The pixel data is either:
        //   - a single color (uint32_t)
        //   - owned (std::unique_ptr<uint8_t[]>)
        //   - not owned, read only (const uint8_t*).
        std::variant<uint32_t, std::unique_ptr<uint8_t[]>, const uint8_t*> pixelData;
        SoftwareRasterizer rasterizer;
        uint64_t id { NextId() };
        uint32_t version { 0 };

        static uint64_t NextId()
        {
            static uint64_t next = 0;
            return ++next;
        }
    };
}

#endif // GRVL_SOFTWARE_RASTERIZER_STATE_H_
