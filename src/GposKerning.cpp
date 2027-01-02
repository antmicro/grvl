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

#include <grvl/impl/GposKerning.h>

#include <set>

// Names and layouts are those of https://learn.microsoft.com/typography/opentype/spec/gpos

namespace grvl {

    namespace {

        constexpr uint16_t PAIR_ADJUSTMENT = 2;
        constexpr uint16_t EXTENSION = 9;
        constexpr uint32_t KERN = 'k' << 24 | 'e' << 16 | 'r' << 8 | 'n';
        constexpr uint16_t NO_FEATURE = 0xFFFF;
        constexpr uint16_t X_ADVANCE = 0x0004;

        /// Bytes of a ValueRecord that has the given fields
        size_t ValueSize(uint16_t format)
        {
            size_t bytes = 0;
            for(; format != 0; format &= format - 1) {
                bytes += 2;
            }
            return bytes;
        }

    } // namespace

    GposKerning::GposKerning(const uint8_t* font, size_t size, size_t gpos)
        : data(font)
        , size(size)
    {
        if(gpos == 0 || U16(gpos) != 1) {
            return;
        }

        const size_t scriptList = gpos + U16(gpos + 4);
        const size_t featureList = gpos + U16(gpos + 6);
        const size_t lookupList = gpos + U16(gpos + 8);

        // grvl does not know the script and language of a text, so take the default language of all scripts.
        // These mostly share their lookups, a set keeps those from being applied twice.
        std::set<uint16_t> indices;

        const uint16_t scriptCount = U16(scriptList);
        for(uint16_t i = 0; i < scriptCount; i++) {
            const size_t script = scriptList + U16(scriptList + 2 + 6 * i + 4);
            const uint16_t defaultLanguage = U16(script);
            if(defaultLanguage == 0) {
                continue;
            }

            const size_t language = script + defaultLanguage;
            const auto addFeature = [&](uint16_t index) {
                const size_t record = featureList + 2 + 6 * index;
                if(index >= U16(featureList) || U32(record) != KERN) {
                    return;
                }
                const size_t feature = featureList + U16(record + 4);
                const uint16_t lookupCount = U16(feature + 2);
                for(uint16_t j = 0; j < lookupCount; j++) {
                    indices.insert(U16(feature + 4 + 2 * j));
                }
            };

            if(U16(language + 2) != NO_FEATURE) {
                addFeature(U16(language + 2));
            }
            const uint16_t featureCount = U16(language + 4);
            for(uint16_t j = 0; j < featureCount; j++) {
                addFeature(U16(language + 6 + 2 * j));
            }
        }

        for(uint16_t index : indices) {
            if(index >= U16(lookupList)) {
                continue;
            }

            const size_t lookup = lookupList + U16(lookupList + 2 + 2 * index);
            const uint16_t type = U16(lookup);
            const uint16_t subtableCount = U16(lookup + 4);

            std::vector<uint32_t> subtables;
            for(uint16_t i = 0; i < subtableCount; i++) {
                size_t subtable = lookup + U16(lookup + 6 + 2 * i);
                uint16_t subtableType = type;

                if(type == EXTENSION) {
                    subtableType = U16(subtable + 2);
                    subtable += U32(subtable + 4);
                }
                if(subtableType == PAIR_ADJUSTMENT && subtable < size) {
                    subtables.push_back(static_cast<uint32_t>(subtable));
                }
            }

            if(!subtables.empty()) {
                lookups.push_back(std::move(subtables));
            }
        }
    }

    int GposKerning::GetAdvance(uint32_t left, uint32_t right) const
    {
        int sum = 0;

        // Every lookup applies, but only the first matching subtable of each
        for(const auto& subtables : lookups) {
            int advance = 0;
            for(uint32_t subtable : subtables) {
                if(ApplySubtable(subtable, left, right, advance)) {
                    sum += advance;
                    break;
                }
            }
        }

        return sum;
    }

    bool GposKerning::ApplySubtable(size_t table, uint32_t left, uint32_t right, int& advance) const
    {
        const int coverage = CoverageIndex(table + U16(table + 2), left);
        if(coverage < 0) {
            return false;
        }

        const uint16_t format = U16(table);
        const uint16_t leftFormat = U16(table + 4);
        const size_t leftSize = ValueSize(leftFormat);
        const size_t pairSize = leftSize + ValueSize(U16(table + 6));

        // The fields of a ValueRecord are in the order of the bits of its format
        const auto readAdvance = [&](size_t value) {
            advance = (leftFormat & X_ADVANCE) ? static_cast<int16_t>(U16(value + ValueSize(leftFormat & (X_ADVANCE - 1)))) : 0;
        };

        if(format == 1) { // pairs of glyphs
            if(coverage >= U16(table + 8)) {
                return false;
            }

            const size_t pairSet = table + U16(table + 10 + 2 * coverage);
            const size_t recordSize = 2 + pairSize;

            int first = 0;
            int last = U16(pairSet) - 1;
            while(first <= last) {
                const int middle = (first + last) / 2;
                const size_t record = pairSet + 2 + recordSize * middle;
                const uint32_t glyph = U16(record);

                if(right < glyph) {
                    last = middle - 1;
                } else if(right > glyph) {
                    first = middle + 1;
                } else {
                    readAdvance(record + 2);
                    return true;
                }
            }
            return false;
        }

        if(format == 2) { // pairs of classes of glyphs
            const uint32_t leftClass = GlyphClass(table + U16(table + 8), left);
            const uint32_t rightClass = GlyphClass(table + U16(table + 10), right);
            const uint32_t rightCount = U16(table + 14);

            if(leftClass >= U16(table + 12) || rightClass >= rightCount) {
                return false;
            }
            readAdvance(table + 16 + pairSize * (static_cast<size_t>(leftClass) * rightCount + rightClass));
            return true;
        }

        return false;
    }

    int GposKerning::CoverageIndex(size_t table, uint32_t glyph) const
    {
        const uint16_t format = U16(table);
        int first = 0;
        int last = U16(table + 2) - 1;

        while(first <= last) {
            const int middle = (first + last) / 2;

            if(format == 1) { // glyphs
                const uint32_t covered = U16(table + 4 + 2 * middle);
                if(covered == glyph) {
                    return middle;
                }
                if(glyph < covered) {
                    last = middle - 1;
                } else {
                    first = middle + 1;
                }
            } else if(format == 2) { // ranges of glyphs
                const size_t range = table + 4 + 6 * middle;
                if(glyph < U16(range)) {
                    last = middle - 1;
                } else if(glyph > U16(range + 2)) {
                    first = middle + 1;
                } else {
                    return U16(range + 4) + glyph - U16(range);
                }
            } else {
                break;
            }
        }

        return -1;
    }

    uint32_t GposKerning::GlyphClass(size_t table, uint32_t glyph) const
    {
        const uint16_t format = U16(table);

        if(format == 1) { // one class for each glyph, from a first one
            const uint32_t start = U16(table + 2);
            if(glyph >= start && glyph < start + U16(table + 4)) {
                return U16(table + 6 + 2 * (glyph - start));
            }
        } else if(format == 2) { // ranges of glyphs
            int first = 0;
            int last = U16(table + 2) - 1;
            while(first <= last) {
                const int middle = (first + last) / 2;
                const size_t range = table + 4 + 6 * middle;
                if(glyph < U16(range)) {
                    last = middle - 1;
                } else if(glyph > U16(range + 2)) {
                    first = middle + 1;
                } else {
                    return U16(range + 4);
                }
            }
        }

        return 0;
    }

    uint16_t GposKerning::U16(size_t offset) const
    {
        if(offset >= size || size - offset < 2) {
            return 0;
        }
        return static_cast<uint16_t>(data[offset] << 8 | data[offset + 1]);
    }

    uint32_t GposKerning::U32(size_t offset) const
    {
        return static_cast<uint32_t>(U16(offset)) << 16 | U16(offset + 2);
    }

} /* namespace grvl */
