#pragma once
// FREE-mode chord library: the 62 ChordEngine shapes grouped into families,
// each family ordered plain -> rich. No allocation, no library calls.
#include "ChordEngine.h"
#include <stdint.h>

namespace mpk225 {

enum class ChordFamily : uint8_t {
    Major, Minor, Dominant, AlteredDominant, Sus, DimAug, SixthsAdd9, QuartalPower,
    Count
};

inline constexpr const char* kChordFamilyNames[] = {
    "Major", "Minor", "Dominant", "Altered dominant", "Sus",
    "Diminished/Augmented", "Sixths/add9", "Quartal/Power"
};
inline constexpr const char* kChordFamilyShortNames[] = {
    "MAJ", "MIN", "DOM", "ALT", "SUS", "DIM", "6/9", "4TH"
};
static_assert(sizeof(kChordFamilyNames) / sizeof(kChordFamilyNames[0]) ==
              static_cast<unsigned>(ChordFamily::Count), "Family name table mismatch");
static_assert(sizeof(kChordFamilyShortNames) / sizeof(kChordFamilyShortNames[0]) ==
              static_cast<unsigned>(ChordFamily::Count), "Family short name table mismatch");

// Start offset of each family inside kChordFamilyOrder; last entry is the total.
inline constexpr uint8_t kChordFamilyStart[] = {0, 9, 21, 28, 39, 50, 58, 69, 73};
static_assert(sizeof(kChordFamilyStart) == static_cast<unsigned>(ChordFamily::Count) + 1,
              "Family start table mismatch");

inline constexpr ChordType kChordFamilyOrder[] = {
    // Major
    ChordType::Major, ChordType::Major7, ChordType::Major9, ChordType::Major9Sharp11,
    ChordType::Major7Flat5, ChordType::Major7Sharp11, ChordType::Major13,
    ChordType::MajorFlat5, ChordType::MajorAdd4No5,
    // Minor
    ChordType::Minor, ChordType::Minor7, ChordType::Minor9, ChordType::Minor11,
    ChordType::Minor13, ChordType::MinorMajor7, ChordType::Minor7Flat9,
    ChordType::MinorMajor9, ChordType::Minor9Sharp11, ChordType::Minor7Add11, ChordType::KennyBarronMinor11, ChordType::LauridsenAddedSecond,
    // Dominant
    ChordType::Dominant7, ChordType::Dominant9, ChordType::Dominant13,
    ChordType::Dominant7Sharp11, ChordType::Dominant9Sharp11, ChordType::Dominant13Sharp11, ChordType::Dominant13Add11,
    // Altered dominant
    ChordType::DominantFlat9, ChordType::DominantSharp9, ChordType::Dominant7Flat5,
    ChordType::Dominant7Sharp5, ChordType::Dominant7Flat13, ChordType::Dominant13Flat9,
    ChordType::Dominant13Sharp9, ChordType::Dominant7Sharp9Flat13, ChordType::Dominant7Flat9Flat13,
    ChordType::Dominant7Flat9Sharp11, ChordType::Dominant9Sharp5,
    // Sus
    ChordType::Sus2, ChordType::Sus4, ChordType::Dominant7Sus4, ChordType::Dominant9Sus4,
    ChordType::Sus4Add9, ChordType::Major7Sus2, ChordType::Major7Sus4, ChordType::Dominant13Sus4,
    ChordType::Dominant7Flat9Sus4,
    ChordType::Sus2Flat5, ChordType::Sus4Flat5,
    // Diminished / augmented
    ChordType::Diminished, ChordType::Augmented, ChordType::HalfDiminished7,
    ChordType::Diminished7, ChordType::Minor9Flat5, ChordType::Major7Sharp5,
    ChordType::DiminishedMajor7, ChordType::Minor11Flat5,
    // Sixths / add9
    ChordType::Major6, ChordType::Minor6, ChordType::MajorAdd9, ChordType::MinorAdd9,
    ChordType::MajorSixNine, ChordType::MinorSixNine, ChordType::MajorSixNineSharp11,
    ChordType::MajorAdd11, ChordType::MinorAdd11, ChordType::Resonance, ChordType::Major6Sharp11,
    // Quartal / power
    ChordType::Power5, ChordType::Quartal, ChordType::SixNoteFourths, ChordType::SoWhat,
};
static_assert(sizeof(kChordFamilyOrder) / sizeof(kChordFamilyOrder[0]) ==
              static_cast<unsigned>(ChordType::Count), "Families must cover all shapes");
static_assert(kChordFamilyStart[static_cast<unsigned>(ChordFamily::Count)] ==
                  sizeof(kChordFamilyOrder) / sizeof(kChordFamilyOrder[0]),
              "Family start table must end at the last shape");

class ChordFamilies {
public:
    static constexpr unsigned kFamilies = static_cast<unsigned>(ChordFamily::Count);

    static uint8_t size(ChordFamily family) {
        const unsigned f = static_cast<unsigned>(family);
        if (f >= kFamilies) return 0;
        return static_cast<uint8_t>(kChordFamilyStart[f + 1] - kChordFamilyStart[f]);
    }

    // Index is clamped to the family, so a knob can never select outside it.
    static ChordType shape(ChordFamily family, unsigned index) {
        const unsigned f = static_cast<unsigned>(family);
        if (f >= kFamilies) return ChordType::Major;
        const unsigned n = size(family);
        return kChordFamilyOrder[kChordFamilyStart[f] + (index < n ? index : n - 1)];
    }

    static ChordFamily familyOf(ChordType type) {
        for (unsigned f = 0; f < kFamilies; ++f)
            for (unsigned i = kChordFamilyStart[f]; i < kChordFamilyStart[f + 1]; ++i)
                if (kChordFamilyOrder[i] == type) return static_cast<ChordFamily>(f);
        return ChordFamily::Major;
    }

    static uint8_t indexInFamily(ChordType type) {
        const unsigned f = static_cast<unsigned>(familyOf(type));
        for (unsigned i = kChordFamilyStart[f]; i < kChordFamilyStart[f + 1]; ++i)
            if (kChordFamilyOrder[i] == type)
                return static_cast<uint8_t>(i - kChordFamilyStart[f]);
        return 0;
    }

    // Optional FREE-mode scale snap: a key outside the absolute pitch-class
    // mask moves to the nearest MIDI note inside it (ties move down).
    static uint8_t snapToScale(uint8_t key, uint16_t absoluteScaleMask) {
        if (key > 127 || (absoluteScaleMask & 0xFFFu) == 0) return key;
        if (absoluteScaleMask & (1u << (key % 12u))) return key;
        for (unsigned d = 1; d <= 11; ++d) {
            if (key >= d && (absoluteScaleMask & (1u << ((key - d) % 12u))))
                return static_cast<uint8_t>(key - d);
            if (key + d <= 127 && (absoluteScaleMask & (1u << ((key + d) % 12u))))
                return static_cast<uint8_t>(key + d);
        }
        return key;
    }
};

} // namespace mpk225
