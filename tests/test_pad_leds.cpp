// Offline checks for the pad RGB light model (include/Mpk225PadLeds.h).
#include "Mpk225PadLeds.h"
#include <assert.h>
#include <stdio.h>

using namespace mpk225;

static bool chainAllDark(const Mpk225PadLeds& leds) {
    for (unsigned f = 0; f < Mpk225PadLeds::kFrames; ++f)
        for (unsigned b = 0; b < Mpk225PadLeds::kFrameBytes; ++b)
            if (leds.frame(f)[b] != 0xFF) return false;
    return true;
}

static bool onlyPadLit(const Mpk225PadLeds& leds, unsigned litPad, unsigned r, unsigned g, unsigned b) {
    for (unsigned pad = 0; pad < Mpk225PadLeds::kPadsPerBank; ++pad) {
        const PadRgbLevels s = leds.shown(pad);
        if (pad == litPad) {
            if (s.red != r || s.green != g || s.blue != b) return false;
        } else if (!leds.padDark(pad)) {
            return false;
        }
    }
    // Panel-button bits 24..47 and the unused tail bytes stay untouched (dark).
    for (unsigned f = 0; f < Mpk225PadLeds::kFrames; ++f)
        for (unsigned byte = 3; byte < Mpk225PadLeds::kFrameBytes; ++byte)
            if (leds.frame(f)[byte] != 0xFF) return false;
    return true;
}

static void test_tables_match_v102() {
    // Level n lights exactly n of the 8 frames.
    for (unsigned level = 0; level < 9; ++level) {
        unsigned bits = 0;
        for (unsigned f = 0; f < 8; ++f) bits += (kPadPwmPattern[level] >> f) & 1u;
        assert(bits == level);
    }
    const PadRgbLevels off = padColourLevels(static_cast<uint8_t>(PadColour::Off));
    assert(off.red == 0 && off.green == 0 && off.blue == 0);
    const PadRgbLevels grey = padColourLevels(static_cast<uint8_t>(PadColour::Grey));
    assert(grey.red == 3 && grey.green == 3 && grey.blue == 3);
    const PadRgbLevels red = padColourLevels(static_cast<uint8_t>(PadColour::Red));
    assert(red.red == 8 && red.green == 0 && red.blue == 0);
    const PadRgbLevels blue = padColourLevels(static_cast<uint8_t>(PadColour::Blue));
    assert(blue.red == 0 && blue.green == 0 && blue.blue == 8);
    const PadRgbLevels bad = padColourLevels(17);  // out of range -> Off, as v1.02
    assert(bad.red == 0 && bad.green == 0 && bad.blue == 0);
    assert(Mpk225PadLeds::kDefaultOffColour == 0 && Mpk225PadLeds::kDefaultOnColour == 16);
}

static void test_boot_dark_and_rest_dark() {
    Mpk225PadLeds leds;
    assert(chainAllDark(leds));       // boot frames are 0xFF before any refresh
    assert(leds.refresh());
    assert(chainAllDark(leds));       // defaults: off colour = Off -> still dark
    assert(!leds.refresh());          // nothing changed -> no rewrite
    for (unsigned bank = 0; bank < Mpk225PadLeds::kBanks; ++bank) {
        assert(leds.selectBank(bank));
        leds.refresh();
        assert(chainAllDark(leds));
    }
}

static void test_hit_white_release_dark_all_pads_all_banks() {
    Mpk225PadLeds leds;
    for (unsigned bank = 0; bank < Mpk225PadLeds::kBanks; ++bank) {
        assert(leds.selectBank(bank));
        leds.refresh();
        assert(chainAllDark(leds));
        for (unsigned pad = 0; pad < Mpk225PadLeds::kPadsPerBank; ++pad) {
            assert(leds.padPressed(bank, pad));
            assert(leds.refresh());
            assert(onlyPadLit(leds, pad, 3, 3, 3));  // Grey = equal R, G, B: white
            assert(leds.padReleased(bank, pad));
            assert(leds.refresh());
            assert(chainAllDark(leds));
        }
    }
}

static void test_other_bank_not_shown() {
    Mpk225PadLeds leds;
    assert(leds.selectBank(0));
    assert(leds.padPressed(2, 5));    // bank 3 pad 6 held while bank 1 is shown
    leds.refresh();
    assert(chainAllDark(leds));
    assert(leds.selectBank(2));
    leds.refresh();
    assert(onlyPadLit(leds, 5, 3, 3, 3));
    assert(leds.padReleased(2, 5));
    leds.refresh();
    assert(chainAllDark(leds));
}

static void test_exact_frames_and_stagger() {
    Mpk225PadLeds leds;
    assert(leds.padPressed(0, 0));
    leds.refresh();
    // Pad 1 red is chain bit 0, no rotation: pattern 0x94 -> frames 2, 4, 7.
    for (unsigned f = 0; f < 8; ++f) assert(leds.channelOn(0, 0, f) == (f == 2 || f == 4 || f == 7));
    // Pad 1 green is bit 1: 0x94 rotated left 1 = 0x29 -> frames 0, 3, 5.
    for (unsigned f = 0; f < 8; ++f) assert(leds.channelOn(0, 1, f) == (f == 0 || f == 3 || f == 5));
    // Frame 2 byte 0: only bit 0 cleared.
    assert(leds.frame(2)[0] == 0xFE);
}

static void test_toggle_and_colours_and_bounds() {
    Mpk225PadLeds leds;
    assert(leds.setPadColours(1, 3, static_cast<uint8_t>(PadColour::Blue), static_cast<uint8_t>(PadColour::Red)));
    assert(leds.selectBank(1));
    leds.refresh();
    assert(onlyPadLit(leds, 3, 0, 0, 8));   // off colour shown at rest
    assert(leds.padPressed(1, 3, true));
    leds.refresh();
    assert(onlyPadLit(leds, 3, 8, 0, 0));   // toggle on
    assert(leds.padReleased(1, 3, true));
    leds.refresh();
    assert(onlyPadLit(leds, 3, 8, 0, 0));   // release does not clear a toggle
    assert(leds.padPressed(1, 3, true));
    leds.refresh();
    assert(onlyPadLit(leds, 3, 0, 0, 8));   // toggle off
    assert(!leds.selectBank(4));
    assert(!leds.padPressed(0, 8));
    assert(!leds.padPressed(4, 0));
    assert(!leds.setPadColours(4, 0, 0, 0));
    assert(leds.frame(8) == nullptr);
    leds.reset();
    leds.refresh();
    assert(chainAllDark(leds));
}

int main() {
    test_tables_match_v102();
    test_boot_dark_and_rest_dark();
    test_hit_white_release_dark_all_pads_all_banks();
    test_other_bank_not_shown();
    test_exact_frames_and_stagger();
    test_toggle_and_colours_and_bounds();
    puts("PASS: pad lights dark at rest, white on hit, dark on release, 8 pads x 4 banks");
    return 0;
}
