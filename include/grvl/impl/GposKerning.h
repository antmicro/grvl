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

#ifndef GRVL_GPOSKERNING_H_
#define GRVL_GPOSKERNING_H_

#include <cstddef>
#include <cstdint>
#include <vector>

namespace grvl {

    /// Pair kerning from the GPOS table of an OpenType font.
    ///
    /// stb_truetype reads only some of it: not the lookups of the Extension type, which most newer fonts use, and
    /// not pairs whose values have more than an advance. It also takes lookups of features other than "kern".
    ///
    /// Reads past the end of the font give 0, so damaged fonts are safe to use.
    class GposKerning {
    public:
        GposKerning() = default;

        /// Finds the lookups of the "kern" feature. The font must be valid for the entire lifetime of the object.
        /// @param gpos offset of the GPOS table in the font, 0 if it has none
        GposKerning(const uint8_t* font, size_t size, size_t gpos);

        /// Without kerning in GPOS, a font can still have the older "kern" table.
        bool IsEmpty() const { return lookups.empty(); }

        /// Change of the advance between two glyphs, in font units
        int GetAdvance(uint32_t left, uint32_t right) const;

    private:
        uint16_t U16(size_t offset) const;
        uint32_t U32(size_t offset) const;

        /// Index of the glyph in a coverage table, -1 if it is not there
        int CoverageIndex(size_t table, uint32_t glyph) const;
        uint32_t GlyphClass(size_t table, uint32_t glyph) const;

        /// Returns false if the subtable says nothing about the pair, and the next one is to be tried
        bool ApplySubtable(size_t table, uint32_t left, uint32_t right, int& advance) const;

        const uint8_t* data { nullptr };
        size_t size { 0 };
        // offsets of the pair adjustment subtables of each lookup
        std::vector<std::vector<uint32_t>> lookups;
    };

} /* namespace grvl */

#endif /* GRVL_GPOSKERNING_H_ */
