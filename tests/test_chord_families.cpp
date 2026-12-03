#include "ChordFamilies.h"
#include "SmartHarmony.h"
#include <stdio.h>
using namespace mpk225;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

int main() {
    // Every one of the 62 shapes appears exactly once across the families.
    unsigned seen[static_cast<unsigned>(ChordType::Count)]{};
    unsigned total = 0;
    for (unsigned f = 0; f < ChordFamilies::kFamilies; ++f) {
        const ChordFamily family = static_cast<ChordFamily>(f);
        CHECK(ChordFamilies::size(family) > 0);
        for (unsigned i = 0; i < ChordFamilies::size(family); ++i) {
            const ChordType t = ChordFamilies::shape(family, i);
            ++seen[static_cast<unsigned>(t)];
            ++total;
            CHECK(ChordFamilies::familyOf(t) == family);
            CHECK(ChordFamilies::indexInFamily(t) == i);
        }
    }
    CHECK(total == static_cast<unsigned>(ChordType::Count));
    for (unsigned t = 0; t < static_cast<unsigned>(ChordType::Count); ++t) CHECK(seen[t] == 1);

    // Plain -> rich: each family starts with its simplest shape.
    CHECK(ChordFamilies::shape(ChordFamily::Major, 0) == ChordType::Major);
    CHECK(ChordFamilies::shape(ChordFamily::Minor, 0) == ChordType::Minor);
    CHECK(ChordFamilies::shape(ChordFamily::Dominant, 0) == ChordType::Dominant7);
    CHECK(ChordFamilies::shape(ChordFamily::Sus, 0) == ChordType::Sus2);
    // Non-decreasing voice count within the plain part of each family.
    CHECK(kChords[static_cast<unsigned>(ChordFamilies::shape(ChordFamily::Minor, 0))].count <=
          kChords[static_cast<unsigned>(ChordFamilies::shape(ChordFamily::Minor, 2))].count);

    // Clamped index and invalid family.
    CHECK(ChordFamilies::shape(ChordFamily::Major, 200) == ChordType::MajorAdd4No5);
    for (unsigned f=0; f<ChordFamilies::kFamilies; ++f) {
        const auto family=static_cast<ChordFamily>(f);
        CHECK(ChordFamilies::shape(family, 200) == ChordFamilies::shape(family, ChordFamilies::size(family)-1));
    }
    CHECK(ChordFamilies::size(ChordFamily::Count) == 0);
    CHECK(ChordFamilies::shape(ChordFamily::Count, 0) == ChordType::Major);

    // Scale snap (C major mask): in-scale keys unchanged, C# -> C (tie down),
    // F# -> F (tie down), Bb -> A (tie down), empty mask = identity.
    const uint16_t cMajor = SmartHarmony::scaleMask(0, ScaleMode::Major);
    CHECK(ChordFamilies::snapToScale(60, cMajor) == 60);
    CHECK(ChordFamilies::snapToScale(61, cMajor) == 60);
    CHECK(ChordFamilies::snapToScale(66, cMajor) == 65);
    CHECK(ChordFamilies::snapToScale(70, cMajor) == 69);
    CHECK(ChordFamilies::snapToScale(61, 0) == 61);
    CHECK(ChordFamilies::snapToScale(200, cMajor) == 200);
    // Edges: note 0 and 127 never leave MIDI range.
    const uint16_t onlyD = static_cast<uint16_t>(1u << 2);
    CHECK(ChordFamilies::snapToScale(0, onlyD) == 2);
    CHECK(ChordFamilies::snapToScale(127, onlyD) == 122);
    for (unsigned k = 0; k < 128; ++k)
        for (unsigned tonic = 0; tonic < 12; ++tonic) {
            const uint16_t m = SmartHarmony::scaleMask(static_cast<uint8_t>(tonic), ScaleMode::MinorPentatonic);
            const uint8_t s = ChordFamilies::snapToScale(static_cast<uint8_t>(k), m);
            CHECK(s <= 127 && (m & (1u << (s % 12u))));
            CHECK((s > k ? s - k : k - s) <= 2);
        }

    if (failures) { printf("chord families: %d failures\n", failures); return 1; }
    printf("chord families: ok\n");
    return 0;
}
