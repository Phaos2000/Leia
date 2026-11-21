#pragma once
// MPK225 Q-Link knobs K1..K4 (absolute pots), reproduced from stock
// application v1.02 (image base 0x08006000, MPK225 = model code 1).
// No heap, no exceptions, bounded work. C++17.
//
// What v1.02 does:
// - ADC1 scans channels 0..7 by DMA into 0x20002C96. 0x08010C24 returns one
//   channel as a 14-bit value (0..0x3FFF); 0x08010C08 a 10-bit mean.
// - The knobs reach ADC channel 6 (PA6) through an analogue mux whose address
//   is PE4..PE6, with PE7 held low (GPIOE BSRR 0x40011810). ADC channel 7 has a
//   second mux: slot 0 expression (control id 9), slot 1 pitch bend (id 10),
//   slot 3 id 11, slot 5 mod wheel (id 8).
// - Task 0x08009000 runs every 10 ticks and handles ONE mux slot: it stores
//   the reading through 0x08011F44 into 0x20003E44[slot] and moves on. With 8
//   slots each knob is read every 80 ticks (8 ms: one tick is 4800 core cycles, 0.1 ms at 48 MHz).
// - Task 0x0800DEAC runs every 100 ticks over 12 controls with thresholds t
//   (halfwords at 0x20003E0C; 0x080178CC sets knobs 0..7 to 0x40, ids 8 and 9
//   to 0x80, id 10 to 0x40) and held values h (halfwords at 0x20003DC8 + 2i):
//       raw <= t/2           -> h = 0
//       raw >= 0x3FFF - t/2  -> h = 0x3FFF
//       h + t < raw          -> h = raw - t/2
//       h > raw + t          -> h = raw + t/2
//       otherwise h unchanged
//   A change sets flag 0x20000D98. The untimed task 0x0800DE30 then walks the
//   21-entry value table 0x20003DB8 and sends changes through 0x08008156.
// - The display shows (h >> 7) & 0x7F. The MIDI scaling inside 0x08016CB0 was
//   not traced; this model assumes the same h >> 7 (0..127).
//
// NOT known (hardware test): which mux slots K1..K4 use on the MPK225 (this
// model assumes slots 0..3); the core clock (48 or 72 MHz), which sets the
// real tick length.
#include <stdint.h>

#ifndef MPK225_PANEL_INPUT_HW
#define MPK225_PANEL_INPUT_HW 0
#endif
static_assert(MPK225_PANEL_INPUT_HW == 0 || MPK225_PANEL_INPUT_HW == 1,
              "MPK225_PANEL_INPUT_HW requires 0/1");

namespace mpk225 {

struct Mpk225AnalogHysteresis {
    static constexpr uint16_t kFullScale = 0x3FFF;
    // Exact v1.02 0x0800DEAC step for one control.
    static uint16_t apply(uint16_t held, uint16_t raw, uint16_t threshold) {
        const uint32_t h = held, r = raw, t = threshold, half = threshold / 2u;
        if (r <= half) return 0;
        if (r + half >= kFullScale) return kFullScale;
        if (h + t < r) return static_cast<uint16_t>(r - half);
        if (h > r + t) return static_cast<uint16_t>(r + half);
        return held;
    }
};

class Mpk225KnobReader {
public:
    static constexpr unsigned kSlots = 8;           // mux slots on ADC6
    static constexpr unsigned kKnobs = 4;           // K1..K4
    static constexpr uint16_t kThreshold = 0x40;    // stock knob threshold
    static constexpr unsigned kSlotTicks = 10;      // one slot per 10 ticks
    static constexpr unsigned kHysteresisTicks = 100;
    // Assumed K1..K4 -> mux slot (not verified on hardware).
    static constexpr uint8_t kKnobSlot[kKnobs] = {0, 1, 2, 3};

    // One 14-bit reading for one slot (what 0x08009000 stores).
    bool sample(unsigned slot, uint16_t raw14) {
        if (slot >= kSlots) return false;
        raw_[slot] = static_cast<uint16_t>(raw14 & Mpk225AnalogHysteresis::kFullScale);
        sampled_ = static_cast<uint8_t>(sampled_ | (1u << slot));
        return true;
    }

    // A single 12-bit conversion scaled to the stock 14-bit range.
    static uint16_t from12Bit(uint16_t adc12) {
        return static_cast<uint16_t>((adc12 & 0x0FFFu) << 2);
    }

    // Hysteresis pass (stock: every 100 ticks). Returns a bit mask of slots
    // whose 0..127 value changed. A slot's first pass after it was sampled
    // only sets its baseline, so boot never reports a knob move.
    uint8_t update() {
        uint8_t changed = 0;
        for (unsigned s = 0; s < kSlots; ++s) {
            if (!(sampled_ & (1u << s))) continue;
            const uint8_t before = value7(s);
            held_[s] = Mpk225AnalogHysteresis::apply(held_[s], raw_[s], kThreshold);
            if (!(primed_ & (1u << s))) {
                primed_ = static_cast<uint8_t>(primed_ | (1u << s));
                continue;
            }
            if (value7(s) != before) changed = static_cast<uint8_t>(changed | (1u << s));
        }
        return changed;
    }

    uint16_t held(unsigned slot) const { return slot < kSlots ? held_[slot] : 0; }
    uint8_t value7(unsigned slot) const {
        return slot < kSlots ? static_cast<uint8_t>((held_[slot] >> 7) & 0x7Fu) : 0;
    }
    uint8_t knobValue7(unsigned knob) const { return knob < kKnobs ? value7(kKnobSlot[knob]) : 0; }
    bool primed(unsigned slot) const { return slot < kSlots && (primed_ & (1u << slot)); }

    // Round-robin slot order of 0x08009000.
    unsigned nextSlot() {
        const unsigned s = cursor_;
        cursor_ = (cursor_ + 1u) % kSlots;
        return s;
    }

#if MPK225_PANEL_INPUT_HW
    // Thin register layer: put mux address on PE4..PE6 and drive PE7 low with
    // one BSRR write (set bits low half, reset bits high half). The ADC value
    // itself comes from the stock DMA buffer, which this header does not own.
    static void selectMux(unsigned slot) {
        const uint32_t addr = slot & 7u;
        const uint32_t set = addr << 4;
        const uint32_t clear = ((~addr & 7u) << 4) | 0x80u;
        reg(0x40011810u) = set | (clear << 16);
    }

private:
    static volatile uint32_t& reg(uint32_t a) {
        return *reinterpret_cast<volatile uint32_t*>(static_cast<uintptr_t>(a));
    }
#else
private:
#endif
    uint16_t raw_[kSlots] = {};
    uint16_t held_[kSlots] = {};   // RAM zeroed at boot, as stock
    uint8_t sampled_ = 0;
    uint8_t primed_ = 0;
    unsigned cursor_ = 0;
};

}  // namespace mpk225
