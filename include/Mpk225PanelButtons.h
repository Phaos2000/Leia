#pragma once
// MPK225 panel button scan, reproduced from stock application v1.02 (image
// base 0x08006000, MPK225 = model code 1). No heap, no exceptions. C++17.
//
// What v1.02 does:
// - Task 0x08009408 runs every 50 ticks and builds a button image at
//   0x20000C2C. Five direct inputs:
//       r4 = ((GPIOD_IDR >> 5) & 7) | (((GPIOC_IDR >> 8) & 3) << 3)
//   i.e. bit 0 = PD5, 1 = PD6, 2 = PD7, 3 = PC8, 4 = PC9.
//   The first (0x0800D544() + 7) >> 3 image bytes (4 on the MPK225, 32
//   buttons) are the inverted bytes of the buffer that 0x0800D9D0 returns
//   (0x20000C00). That buffer is most likely filled by the SPI shift-register
//   chain (SPI init 0x0801A1F4), but its writer was not found. The last byte
//   is ~r4, so bits 5..7 of it are always 1 ("pressed"); this model masks
//   them to 0x1F.
// - Inputs are active-low: a SET image bit means pressed.
// - Edge task 0x0800DD98 (struct 0x20000DA4: +0 flag, +4 image pointer,
//   +8 previous bytes) compares the image with the previous one. It handles
//   only the FIRST differing byte per pass, bit 0 upward; index = byte*8+bit.
//   Index 0x37 and above is not dispatched but its previous bit is updated.
//   Each edge stores the state at 0x20003E68[index*8] and calls 0x08014BA8
//   -> 0x08008110 -> dispatcher 0x08014D5C. A busy (nonzero) return stops the
//   pass so the same edge is retried; the flag is cleared only when not busy.
// - There is no debounce beyond sampling every 50 ticks (5 ms: one tick is
//   4800 core cycles, 0.1 ms at 48 MHz; core clock not verified).
// - Model code 1 maps function -> button index through the int16 table at
//   0x0801E2A4 (54 entries, -1 = not fitted), copied below.
//
// NOT known (hardware test): what each function number is (names), the chain
// latch/clock and writer of 0x20000C00, the button pin mode setup.
#include <stdint.h>

#ifndef MPK225_PANEL_INPUT_HW
#define MPK225_PANEL_INPUT_HW 0
#endif
static_assert(MPK225_PANEL_INPUT_HW == 0 || MPK225_PANEL_INPUT_HW == 1,
              "MPK225_PANEL_INPUT_HW requires 0/1");

namespace mpk225 {

// v1.02 0x0801E2A4: function number (0x00..0x35) -> button index, model 1.
constexpr int16_t kMpk225ButtonForFunction[54] = {
    -1, -1, 32, -1, -1, -1, -1, -1,  0,  1,  2,  3, 16, 17, 18, 20,
     8,  9, 10, 11, 12, -1, 13, 14, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, 22,  4,  5,  6,  7, 23, 24, 25, 26, 27, 19, 15, 35,
    -1, 28, 29, 30, 31, 21,
};

struct PanelButtonEvent {
    uint8_t index = 0;    // byte*8 + bit
    bool pressed = false;
};

class Mpk225PanelButtons {
public:
    static constexpr unsigned kChainBytes = 4;               // MPK225: 32 buttons
    static constexpr unsigned kImageBytes = kChainBytes + 1; // + 5 direct inputs
    static constexpr unsigned kButtons = kImageBytes * 8u;   // 40 indices
    static constexpr unsigned kPollTicks = 50;
    static constexpr unsigned kFunctions = 54;
    static constexpr uint8_t kDirectMask = 0x1F;

    // Exact image build of 0x08009408, except bits 5..7 of the last byte are
    // cleared (stock leaves them set). chain = raw active-low chain bytes.
    static void buildImage(const uint8_t chain[kChainBytes], uint32_t gpiodIdr,
                           uint32_t gpiocIdr, uint8_t image[kImageBytes]) {
        for (unsigned i = 0; i < kChainBytes; ++i)
            image[i] = static_cast<uint8_t>(~chain[i]);
        const uint32_t direct = ((gpiodIdr >> 5) & 7u) | (((gpiocIdr >> 8) & 3u) << 3);
        image[kChainBytes] = static_cast<uint8_t>(~direct & kDirectMask);
    }

    static int buttonForFunction(unsigned function) {
        return function < kFunctions ? kMpk225ButtonForFunction[function] : -1;
    }
    static int functionForButton(unsigned button) {
        for (unsigned f = 0; f < kFunctions; ++f)
            if (kMpk225ButtonForFunction[f] == static_cast<int>(button)) return static_cast<int>(f);
        return -1;
    }

    // Samples a bit must hold before it is accepted; 1 = stock (no debounce
    // beyond the 50-tick (5 ms) sampling). Values 0 and above 15 are clamped.
    void setStableSamples(uint8_t n) { stable_ = n == 0 ? 1 : (n > 15 ? 15 : n); }
    uint8_t stableSamples() const { return stable_; }

    // Feed one image (pressed = bit set). The first image only sets the
    // baseline: buttons already held at boot give no press event.
    void feed(const uint8_t image[kImageBytes]) {
        if (!primed_) {
            for (unsigned i = 0; i < kImageBytes; ++i) {
                state_[i] = image[i];
                reported_[i] = image[i];
            }
            for (unsigned b = 0; b < kButtons; ++b) count_[b] = 0;
            primed_ = true;
            return;
        }
        for (unsigned b = 0; b < kButtons; ++b) {
            const uint8_t mask = static_cast<uint8_t>(1u << (b % 8u));
            const bool raw = (image[b / 8u] & mask) != 0;
            const bool cur = (state_[b / 8u] & mask) != 0;
            if (raw == cur) { count_[b] = 0; continue; }
            if (++count_[b] < stable_) continue;
            count_[b] = 0;
            state_[b / 8u] = static_cast<uint8_t>(state_[b / 8u] ^ mask);
        }
    }

    // Pops the lowest-index pending edge. The caller may stop early (for
    // example when its event queue is full); the rest stay pending, as in the
    // stock busy/retry loop. A press and release both inside one wait are
    // collapsed to the current state.
    bool nextEvent(PanelButtonEvent& out) {
        for (unsigned i = 0; i < kImageBytes; ++i) {
            const uint8_t diff = static_cast<uint8_t>(state_[i] ^ reported_[i]);
            if (!diff) continue;
            for (unsigned bit = 0; bit < 8u; ++bit) {
                const uint8_t mask = static_cast<uint8_t>(1u << bit);
                if (!(diff & mask)) continue;
                reported_[i] = static_cast<uint8_t>(reported_[i] ^ mask);
                out.index = static_cast<uint8_t>(i * 8u + bit);
                out.pressed = (state_[i] & mask) != 0;
                return true;
            }
        }
        return false;
    }

    bool pressed(unsigned button) const {
        return button < kButtons && (state_[button / 8u] & (1u << (button % 8u))) != 0;
    }
    bool primed() const { return primed_; }

#if MPK225_PANEL_INPUT_HW
    // Thin register layer for the five direct inputs. The 32 chain buttons
    // need the SPI chain buffer, whose writer was not found; pass it in.
    void poll(const uint8_t chain[kChainBytes]) {
        uint8_t image[kImageBytes];
        buildImage(chain, reg(0x40011408u), reg(0x40011008u), image);
        feed(image);
    }

private:
    static volatile uint32_t& reg(uint32_t a) {
        return *reinterpret_cast<volatile uint32_t*>(static_cast<uintptr_t>(a));
    }
#else
private:
#endif
    uint8_t state_[kImageBytes] = {};
    uint8_t reported_[kImageBytes] = {};
    uint8_t count_[kButtons] = {};
    uint8_t stable_ = 1;
    bool primed_ = false;
};

}  // namespace mpk225
