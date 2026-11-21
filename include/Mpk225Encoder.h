#pragma once
// MPK225 data encoder (the push-less rotary next to the LCD), reproduced from
// stock application v1.02 (image base 0x08006000, MPK225 = model code 1).
// No heap, no exceptions, bounded work. C++17.
//
// What v1.02 does:
// - Task 0x08006D08 runs every 5 scheduler ticks (main loop 0x08011070; tick
//   halfword 0x20000C56 counted in SysTick 0x08012B48; SysTick LOAD is
//   0x12BF, so one tick is 4800 core cycles: 0.1 ms at 48 MHz, not 1 ms;
//   the core clock is not verified). It calls 0x080197EC, which reads GPIOD IDR
//   (0x40011408) and keeps bits 3..4 (PD3, PD4), storing them at 0x20000C33.
//   (On model code 4 it reads bits 0..1 of the SPI input buffer instead.)
// - The untimed task 0x080065E4 swaps the two bits, s = (PD3 << 1) | PD4,
//   and when s differs from the last state calls 0x08014038(new, old), whose
//   "arm" word is at 0x20000DB8. That function (exact):
//       old == 3: new == 1 -> arm = 2; new == 2 -> arm = 1; return 0
//       old == 0: new == 1 and arm == 1 -> return 2, arm = 0
//                 new == 2 and arm == 2 -> return 1, arm = 0
//                 anything else -> return 0, arm unchanged
//       any other old state -> return 0
//   So one count needs a full quadrature cycle: leaving state 3 arms a
//   direction, and the count is made when state 0 is left the same way
//   (s: 3 -> 1 .. 0 -> 2 = +1; 3 -> 2 .. 0 -> 1 = -1). Bounces between two
//   neighbouring states cannot double-count.
// - Return 1 adds one and return 2 subtracts one on the counter halfword
//   0x20003DE0 (value table index 20; direction byte 0x20000DB7).
//   0x08008156 negates table index 20 except on model code 4.
// - RAM is zeroed at boot, so the last state and arm both start at 0.
//
// NOT known: which physical direction is +1 (hardware test); the encoder pin
// mode setup (the GPIO init was not traced). The counter sends no MIDI on the
// user's stock keyboard.
#include <stdint.h>

#ifndef MPK225_PANEL_INPUT_HW
#define MPK225_PANEL_INPUT_HW 0
#endif
static_assert(MPK225_PANEL_INPUT_HW == 0 || MPK225_PANEL_INPUT_HW == 1,
              "MPK225_PANEL_INPUT_HW requires 0/1");

namespace mpk225 {

class Mpk225EncoderDecoder {
public:
    static constexpr unsigned kPollTicks = 5;  // stock poll interval

    // Exact v1.02 0x08014038. Returns 0 (no step), 1 (+1) or 2 (-1).
    static uint8_t stockStep(uint8_t now, uint8_t old, uint8_t& arm) {
        if (old == 3u) {
            if (now == 1u) arm = 2u;
            else if (now == 2u) arm = 1u;
            return 0u;
        }
        if (old != 0u) return 0u;
        if (now == 1u && arm == 1u) { arm = 0u; return 2u; }
        if (now == 2u && arm == 2u) { arm = 0u; return 1u; }
        return 0u;
    }

    // pins: bit 0 = PD3, bit 1 = PD4 (as read by 0x080197EC). Returns the
    // step this sample produced: -1, 0 or +1 (after optional inversion).
    int feed(uint8_t pins) {
        const uint8_t s = static_cast<uint8_t>(((pins & 1u) << 1) | ((pins >> 1) & 1u));
        if (s == last_) return 0;
        const uint8_t code = stockStep(s, last_, arm_);
        last_ = s;
        int d = code == 1u ? 1 : (code == 2u ? -1 : 0);
        if (inverted_) d = -d;
        count_ = static_cast<uint16_t>(count_ + static_cast<uint16_t>(d));
        return d;
    }

    // For the hardware test: flip if clockwise turns out to be -1.
    void setInverted(bool inverted) { inverted_ = inverted; }
    bool inverted() const { return inverted_; }
    // Running count; wraps like the stock halfword at 0x20003DE0.
    uint16_t count() const { return count_; }
    void reset() { last_ = 0; arm_ = 0; count_ = 0; }

#if MPK225_PANEL_INPUT_HW
    // Thin register layer: PD3/PD4 from GPIOD IDR. Assumes the pins are
    // already inputs (stock GPIO setup, not reproduced here).
    static uint8_t readPins() {
        return static_cast<uint8_t>((reg(0x40011408u) >> 3) & 3u);
    }
    int poll() { return feed(readPins()); }

private:
    static volatile uint32_t& reg(uint32_t a) {
        return *reinterpret_cast<volatile uint32_t*>(static_cast<uintptr_t>(a));
    }
#else
private:
#endif
    uint8_t last_ = 0;
    uint8_t arm_ = 0;
    bool inverted_ = false;
    uint16_t count_ = 0;
};

}  // namespace mpk225
