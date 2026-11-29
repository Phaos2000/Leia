#include "SmartChordDisplay.h"
#include <stdio.h>
#include <string.h>
using namespace mpk225;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static bool nameIs(uint8_t root, ChordType type, uint8_t bass, const char* expected) {
    char out[24];
    const size_t n = formatChordName(out, sizeof(out), root, type, bass);
    if (strcmp(out, expected) != 0 || n != strlen(expected)) {
        printf("name: got '%s' expected '%s'\n", out, expected);
        return false;
    }
    return true;
}

int main() {
    // Chord names: plain major/minor, table suffixes, slash chords.
    CHECK(nameIs(0, ChordType::Major, 0, "C"));
    CHECK(nameIs(0, ChordType::Minor, 0, "Cm"));
    CHECK(nameIs(4, ChordType::Minor9, 4, "Em9"));
    CHECK(nameIs(0, ChordType::Major, 4, "C/E"));
    CHECK(nameIs(2, ChordType::Dominant7, 6, "D7/F#"));
    CHECK(nameIs(10, ChordType::Major7, 10, "Bbmaj7"));
    CHECK(nameIs(1, ChordType::Diminished7, 1, "C#dim7"));
    CHECK(nameIs(0, ChordType::Major, 0xFF, "C"));        // no bass given
    CHECK(nameIs(12, ChordType::Major, 0, "?"));
    CHECK(nameIs(0, ChordType::Count, 0, "?"));
    {   // Bounded: a 4-byte buffer holds 3 characters.
        char small[4];
        CHECK(formatChordName(small, sizeof(small), 2, ChordType::Dominant7, 6) == 3);
        CHECK(strcmp(small, "D7/") == 0);
    }

    ChordDisplayState s{};
    s.mode = ChordPlayMode::Smart;
    s.tonic = 0;
    s.scale = ScaleMode::Major;
    s.colour = ChordColour::Sevenths;
    s.hasChord = true;
    s.keyPc = 4;
    s.root = 4;
    s.type = ChordType::Minor9;
    s.bass = 4;
    s.index = 2;
    s.count = 14;

    char l1[17], l2[17];
    formatChordLcd(l1, l2, s);
    CHECK(strcmp(l1, "E  Em9      3/14") == 0);
    CHECK(strcmp(l2, "C MAJ SMART  7th") == 0);
    CHECK(strlen(l1) == 16 && strlen(l2) == 16);

    char line[160];
    formatChordStatusLine(line, sizeof(line), s);
    CHECK(strcmp(line, "SMART  C Major  7ths  In key + chromatic  Voice leading   E: Em9 (3/14)") == 0);
    s.extraBass = true;
    s.latch = true;
    formatChordStatusLine(line, sizeof(line), s);
    CHECK(strstr(line, "E: Em9 (3/14)  [BASS]  [LATCH]") != nullptr);
    CHECK(strstr(line, "[STRUM]") == nullptr);
    s.choiceMissing = true;
    formatChordStatusLine(line, sizeof(line), s);
    CHECK(strstr(line, "saved chord not in this scale") != nullptr);

    // A long scale name on the LCD shortens the mode word, never the colour.
    s.tonic = 10;
    s.scale = ScaleMode::HarmonicMinor;
    s.colour = ChordColour::Lush;
    formatChordLcd(l1, l2, s);
    CHECK(strcmp(l2, "Bb HMIN SM 11/13") == 0);

    // FREE shows the family; SNAP only in FREE.
    s = ChordDisplayState{};
    s.mode = ChordPlayMode::Free;
    s.family = ChordFamily::Dominant;
    s.snap = true;
    s.hasChord = true;
    s.keyPc = 2;
    s.root = 2;
    s.type = ChordType::Dominant9;
    s.bass = 2;
    s.index = 3;
    s.count = 8;
    formatChordStatusLine(line, sizeof(line), s);
    CHECK(strstr(line, "FREE  C Major  Dominant  Voice leading") == line);
    CHECK(strstr(line, "D: D9 (4/8)  [SNAP]") != nullptr);
    formatChordLcd(l1, l2, s);
    CHECK(strcmp(l1, "D  D9        4/8") == 0);
    CHECK(strcmp(l2, "C MAJ FREE   DOM") == 0);

    // FIXED and the untouched state.
    s = ChordDisplayState{};
    s.mode = ChordPlayMode::Fixed;
    s.fixedType = ChordType::Major7;
    formatChordStatusLine(line, sizeof(line), s);
    CHECK(strcmp(line, "FIXED  maj7   (touch a key)") == 0);
    formatChordLcd(l1, l2, s);
    CHECK(strcmp(l1, "--") == 0);
    CHECK(strcmp(l2, "FIXED       maj7") == 0);

    // A short console buffer is cut off, never overrun.
    {
        char tiny[8];
        CHECK(formatChordStatusLine(tiny, sizeof(tiny), s) == 7);
        CHECK(strcmp(tiny, "FIXED  ") == 0);
    }

    // The original 16-column panel status is unchanged.
    char old[17];
    formatSmartChordStatus(old, 0, ScaleMode::Major, HarmonyFilter::Strict);
    CHECK(strcmp(old, "C MAJ IN") == 0);

    if (failures) { printf("chord display: %d failures\n", failures); return 1; }
    printf("chord display: ok\n");
    return 0;
}
