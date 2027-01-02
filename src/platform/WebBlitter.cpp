// Copyright 2027 Antmicro <antmicro.com>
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

#include <grvl/platform/WebBlitter.h>

#include <wasm_simd128.h>

#include <algorithm>

namespace grvl {

    /// x / 255 of 16-bit lanes, exact up to 65152.
    static inline v128_t DivideBy255(v128_t x)
    {
        return wasm_u16x8_shr(wasm_i16x8_add(wasm_i16x8_add(x, wasm_i16x8_const_splat(1)), wasm_u16x8_shr(x, 8)), 8);
    }

    /// Blends two pixels, as 16-bit channels, over opaque ones.
    static inline v128_t BlendChannels(v128_t top, v128_t bottom)
    {
        const v128_t alpha = wasm_i16x8_shuffle(top, top, 3, 3, 3, 3, 7, 7, 7, 7);
        const v128_t rest = wasm_i16x8_sub(wasm_i16x8_const_splat(255), alpha);
        return DivideBy255(wasm_i16x8_add(wasm_i16x8_mul(top, alpha), wasm_i16x8_mul(bottom, rest)));
    }

    /// The same as Blend() of each of the four pixels.
    static inline v128_t BlendFour(v128_t top, v128_t bottom)
    {
        const v128_t alphaMask = wasm_u32x4_const_splat(0xFF000000);

        if(wasm_i32x4_all_true(wasm_i32x4_eq(wasm_v128_and(bottom, alphaMask), alphaMask))) {
            const v128_t low = BlendChannels(wasm_u16x8_extend_low_u8x16(top), wasm_u16x8_extend_low_u8x16(bottom));
            const v128_t high = BlendChannels(wasm_u16x8_extend_high_u8x16(top), wasm_u16x8_extend_high_u8x16(bottom));
            return wasm_v128_or(wasm_u8x16_narrow_i16x8(low, high), alphaMask);
        }

        uint32_t tops[4];
        uint32_t bottoms[4];
        wasm_v128_store(tops, top);
        wasm_v128_store(bottoms, bottom);
        for(int i = 0; i < 4; ++i) {
            bottoms[i] = Blend(bottoms[i], tops[i]);
        }
        return wasm_v128_load(bottoms);
    }

    /// The front color with its alpha scaled by the coverage of four pixels.
    static inline v128_t ColorFour(const uint8_t* coverage, uint32_t color)
    {
        const v128_t wide = wasm_u32x4_extend_low_u16x8(wasm_u16x8_extend_low_u8x16(wasm_v128_load32_zero(coverage)));
        const uint32_t alpha = color >> 24;
        const v128_t scaled = alpha == 0xFF
            ? wide
            : DivideBy255(wasm_i32x4_add(wasm_i32x4_mul(wide, wasm_u32x4_splat(alpha)), wasm_i32x4_const_splat(127)));
        return wasm_v128_or(wasm_i32x4_shl(scaled, 24), wasm_u32x4_splat(color & 0x00FFFFFF));
    }

    /// Blends a row, four pixels at a time.
    ///
    /// @param load Gives the pixels from x on to blend. Only the given number of them exist, the rest are transparent.
    template <typename Load>
    static void BlendRow(const uint32_t* background, uint32_t* output, uint32_t columns, Load load)
    {
        uint32_t x = 0;
        for(; x + 4 <= columns; x += 4) {
            // Most of a GUI is either fully opaque or not there at all
            const v128_t top = load(x, 4);
            const v128_t alpha = wasm_u32x4_shr(top, 24);
            if(wasm_i32x4_all_true(wasm_i32x4_eq(alpha, wasm_i32x4_const_splat(255)))) {
                wasm_v128_store(output + x, top);
            } else if(wasm_v128_any_true(alpha) || background != output) {
                wasm_v128_store(output + x, BlendFour(top, wasm_v128_load(background + x)));
            }
        }

        if(x < columns) {
            const uint32_t count = columns - x;
            uint32_t pixels[4] {};
            memcpy(pixels, background + x, count * sizeof(uint32_t));
            wasm_v128_store(pixels, BlendFour(load(x, count), wasm_v128_load(pixels)));
            memcpy(output + x, pixels, count * sizeof(uint32_t));
        }
    }

    static void WebBlitClt(uintptr_t inputMem, uintptr_t backgroundMem, uintptr_t outputMem, uint32_t columns, uint32_t rows,
                           uint32_t inOffset, uint32_t backgroundOffset, uint32_t outOffset,
                           Format inFormat, Format backgroundFormat, Format outFormat, uint32_t frontColor, uintptr_t, uintptr_t)
    {
        const bool coverage = inFormat == Format::A8;
        if(outFormat != Format::ARGB8888 || (backgroundMem != 0 && backgroundFormat != Format::ARGB8888)
           || (!coverage && inFormat != Format::ARGB8888 && inFormat != Format::XRGB8888)
           || (coverage && backgroundMem == 0)) {
            Log(ERROR, "The web backend can't draw %s on %s", GetFormatName(inFormat), GetFormatName(outFormat));
            return;
        }

        const size_t inStride = (columns + inOffset) * GetFormatStride(inFormat);
        const bool blend = backgroundMem != 0 && inFormat != Format::XRGB8888;

        for(uint32_t y = 0; y < rows; ++y) {
            const auto* input = reinterpret_cast<const uint8_t*>(inputMem) + y * inStride;
            auto* output = reinterpret_cast<uint32_t*>(outputMem) + static_cast<size_t>(y) * (columns + outOffset);

            if(!blend) {
                const uint32_t opaque = inFormat == Format::XRGB8888 ? 0xFF000000 : 0;
                const auto* pixels = reinterpret_cast<const uint32_t*>(input);
                // upwards, as a move can be within one buffer
                for(uint32_t x = 0; x < columns; ++x) {
                    output[x] = pixels[x] | opaque;
                }
                continue;
            }

            const auto* background = reinterpret_cast<const uint32_t*>(backgroundMem) + static_cast<size_t>(y) * (columns + backgroundOffset);
            if(coverage) {
                BlendRow(background, output, columns, [input, frontColor](uint32_t x, uint32_t count) {
                    uint8_t values[4] {};
                    memcpy(values, input + x, count);
                    return ColorFour(values, frontColor);
                });
            } else {
                BlendRow(background, output, columns, [input](uint32_t x, uint32_t count) {
                    uint32_t values[4] {};
                    memcpy(values, input + x * sizeof(uint32_t), count * sizeof(uint32_t));
                    return wasm_v128_load(values);
                });
            }
        }
    }

    static void WebBlit(uintptr_t inputMem, uintptr_t backgroundMem, uintptr_t outputMem, uint32_t columns, uint32_t rows,
                        uint32_t inOffset, uint32_t backgroundOffset, uint32_t outOffset,
                        Format inFormat, Format backgroundFormat, Format outFormat, uint32_t frontColor)
    {
        WebBlitClt(inputMem, backgroundMem, outputMem, columns, rows, inOffset, backgroundOffset, outOffset,
                   inFormat, backgroundFormat, outFormat, frontColor, 0, 0);
    }

    static void WebFill(uintptr_t outputMem, uint32_t columns, uint32_t rows, uint32_t offset, uint32_t color, Format format)
    {
        if(format != Format::ARGB8888) {
            Log(ERROR, "The web backend can't fill %s", GetFormatName(format));
            return;
        }

        auto* output = reinterpret_cast<uint32_t*>(outputMem);
        for(uint32_t y = 0; y < rows; ++y, output += columns + offset) {
            std::fill_n(output, columns, color);
        }
    }

    void InstallWebBlitter(gui_callbacks_t& callbacks)
    {
        callbacks.fill = WebFill;
        callbacks.blit = WebBlit;
        callbacks.blit_clt = WebBlitClt;
    }

}
