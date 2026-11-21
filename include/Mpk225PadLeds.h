#pragma once
// MPK225 pad RGB light model, reproduced from stock application v1.02.
// No heap, no library calls, bounded loops. C++17.
//
// What v1.02 does (addresses are in the stock application image, base 0x08006000):
// - The pad and button lights hang off a shift-register chain clocked by SPI2
//   with DMA (setup at 0x080077A4). On an MPK225 (model code 1 from GPIO,
//   0x0800D850) the chain is 48 bits = 6 bytes long (0x0800D566).
// - Brightness is software PWM over 8 frames of 11 bytes each at 0x200019D8.
//   0x0800D5CC steps the frame index 0..7 and hands the next frame to the DMA.
// - The outputs are active-low: a CLEARED bit lights the LED. Boot fills every
//   frame with 0xFF (0x0800EF50), so everything starts dark.
// - Light id -> chain bit for model 1 comes from the halfword table at
//   0x0801E37C. For pad p (0..7): red id 0x20+p -> bit 3p, green id 0x30+p ->
//   bit 3p+1, blue id 0x40+p -> bit 3p+2. Ids 0x00..0x0F, 0x1B and 0x50..0x55
//   are panel-button lights on bits 24..45 (not handled here).
// - 0x080122A8(id, level 0..8) writes one light: pattern = table[level] from
//   0x080321CA {00 01 22 94 55 6B DD FE FF} (level n lights n of 8 frames),
//   rotated left by (bit % 8) so neighbouring lights do not all pulse in the
//   same frame; for frame f, pattern bit f set -> clear the chain bit (on),
//   else set it (off). A level of 9 or more gives an empty pattern (off).
// - 0x080081E4 picks the level for each pad colour channel: it reads the pad's
//   off colour (parameter 0x6F5 + bank*8 + pad), on colour (0x735 + ...) and
//   lit state (0x139 + ...) through 0x08009140, uses the on colour when lit and
//   the off colour otherwise, and looks the colour up in the 17-entry RGB level
//   table at 0x080321D3 (0x0800D8F8; an index of 17 or more uses entry 0, Off).
//   Pads per bank = 8 (0x0800D508) and banks = 4 (0x0800D526) on model 1.
//
// NOT reproduced (not decoded): the gate 0x080067C4 that can stop the pad
// colour handlers from running; the byte order in which the DMA clocks a frame
// onto the chain; who sets the lit state on toggle pads. padPressed/padReleased
// below assume momentary = lit while held, toggle = flip on each press.
#include <stddef.h>
#include <stdint.h>

namespace mpk225 {

enum class PadColour : uint8_t {
    Off = 0, Red, Orange, Amber, Yellow, Green, GreenBlue, Aqua, LightBlue, Blue,
    Purple, Pink, HotPink, PastelPurple, PastelGreen, PastelPink, Grey, Count
};

struct PadRgbLevels {
    uint8_t red = 0;    // 0..8 frames lit out of 8
    uint8_t green = 0;
    uint8_t blue = 0;
};

// v1.02 0x080321CA: frame pattern per level 0..8.
constexpr uint8_t kPadPwmPattern[9] = {0x00, 0x01, 0x22, 0x94, 0x55, 0x6B, 0xDD, 0xFE, 0xFF};

// v1.02 0x080321D3: red, green, blue level (0..8) for colour index 0..16.
constexpr uint8_t kPadColourLevels[17][3] = {
    {0, 0, 0}, {8, 0, 0}, {6, 2, 0}, {5, 3, 0}, {4, 4, 0}, {0, 8, 0},
    {0, 6, 2}, {0, 4, 4}, {0, 2, 6}, {0, 0, 8}, {2, 0, 6}, {4, 0, 4},
    {6, 0, 2}, {2, 2, 4}, {2, 4, 2}, {4, 2, 2}, {3, 3, 3},
};

inline PadRgbLevels padColourLevels(uint8_t colour) {
    const uint8_t index = colour < 17u ? colour : 0u;
    PadRgbLevels out;
    out.red = kPadColourLevels[index][0];
    out.green = kPadColourLevels[index][1];
    out.blue = kPadColourLevels[index][2];
    return out;
}

class Mpk225PadLeds {
public:
    static constexpr unsigned kPadsPerBank = 8;
    static constexpr unsigned kBanks = 4;
    static constexpr unsigned kFrames = 8;
    static constexpr unsigned kFrameBytes = 11;  // stock frame stride
    static constexpr unsigned kChainBits = 48;   // MPK225 chain length
    static constexpr unsigned kChainBytes = kChainBits / 8u;
    static constexpr unsigned kChannels = 3;     // 0 red, 1 green, 2 blue

    // Default for every pad in every bank: dark at rest, white (Grey) when hit.
    static constexpr uint8_t kDefaultOffColour = static_cast<uint8_t>(PadColour::Off);
    static constexpr uint8_t kDefaultOnColour = static_cast<uint8_t>(PadColour::Grey);

    Mpk225PadLeds() { reset(); }

    // Boot state: every frame 0xFF (all dark), default colours, nothing lit, bank 1.
    void reset() {
        for (unsigned f = 0; f < kFrames; ++f)
            for (unsigned b = 0; b < kFrameBytes; ++b) frames_[f][b] = 0xFF;
        for (unsigned i = 0; i < kBanks * kPadsPerBank; ++i) {
            offColour_[i] = kDefaultOffColour;
            onColour_[i] = kDefaultOnColour;
            lit_[i] = false;
        }
        bank_ = 0;
        dirty_ = true;
    }

    bool setPadColours(unsigned bank, unsigned pad, uint8_t offColour, uint8_t onColour) {
        if (!valid(bank, pad)) return false;
        offColour_[slot(bank, pad)] = offColour;
        onColour_[slot(bank, pad)] = onColour;
        dirty_ = true;
        return true;
    }

    bool selectBank(unsigned bank) {
        if (bank >= kBanks) return false;
        bank_ = bank;
        dirty_ = true;
        return true;
    }

    bool setLit(unsigned bank, unsigned pad, bool lit) {
        if (!valid(bank, pad)) return false;
        lit_[slot(bank, pad)] = lit;
        dirty_ = true;
        return true;
    }

    bool padPressed(unsigned bank, unsigned pad, bool toggle = false) {
        if (!valid(bank, pad)) return false;
        return setLit(bank, pad, toggle ? !lit_[slot(bank, pad)] : true);
    }

    bool padReleased(unsigned bank, unsigned pad, bool toggle = false) {
        if (!valid(bank, pad)) return false;
        return toggle ? true : setLit(bank, pad, false);
    }

    // Same job as v1.02 0x0800EF90 for the 24 pad lights: when something
    // changed, rewrite every pad channel of the shown bank into the frames.
    // Returns true when it rewrote the frames.
    bool refresh() {
        if (!dirty_) return false;
        dirty_ = false;
        for (unsigned pad = 0; pad < kPadsPerBank; ++pad) {
            const unsigned s = slot(bank_, pad);
            const PadRgbLevels levels = padColourLevels(lit_[s] ? onColour_[s] : offColour_[s]);
            writeLevel(pad * 3u + 0u, levels.red);
            writeLevel(pad * 3u + 1u, levels.green);
            writeLevel(pad * 3u + 2u, levels.blue);
        }
        return true;
    }

    // Exact v1.02 0x080122A8 frame update for one chain bit.
    void writeLevel(unsigned chainBit, uint8_t level) {
        if (chainBit >= kChainBits) return;
        const unsigned rotate = chainBit % 8u;
        unsigned pattern = level < 9u ? (static_cast<unsigned>(kPadPwmPattern[level]) << rotate) & 0xFFFFu : 0u;
        pattern = (pattern | (pattern >> 8)) & 0xFFu;
        const uint8_t mask = static_cast<uint8_t>(1u << rotate);
        const unsigned byte = chainBit >> 3;
        for (unsigned f = 0; f < kFrames; ++f) {
            if (pattern & (1u << f)) frames_[f][byte] = static_cast<uint8_t>(frames_[f][byte] & ~mask);
            else frames_[f][byte] = static_cast<uint8_t>(frames_[f][byte] | mask);
        }
    }

    const uint8_t* frame(unsigned index) const { return index < kFrames ? frames_[index] : nullptr; }
    unsigned bank() const { return bank_; }
    bool lit(unsigned bank, unsigned pad) const { return valid(bank, pad) && lit_[slot(bank, pad)]; }

    // True when this pad channel is driven on (bit cleared) in that frame.
    bool channelOn(unsigned pad, unsigned channel, unsigned frameIndex) const {
        if (pad >= kPadsPerBank || channel >= kChannels || frameIndex >= kFrames) return false;
        const unsigned bit = pad * 3u + channel;
        return (frames_[frameIndex][bit >> 3] & (1u << (bit % 8u))) == 0u;
    }

    // Frames out of 8 in which the channel is on (its brightness).
    unsigned channelOnFrames(unsigned pad, unsigned channel) const {
        unsigned n = 0;
        for (unsigned f = 0; f < kFrames; ++f) n += channelOn(pad, channel, f) ? 1u : 0u;
        return n;
    }

    PadRgbLevels shown(unsigned pad) const {
        PadRgbLevels out;
        out.red = static_cast<uint8_t>(channelOnFrames(pad, 0));
        out.green = static_cast<uint8_t>(channelOnFrames(pad, 1));
        out.blue = static_cast<uint8_t>(channelOnFrames(pad, 2));
        return out;
    }

    bool padDark(unsigned pad) const {
        const PadRgbLevels s = shown(pad);
        return s.red == 0 && s.green == 0 && s.blue == 0;
    }

private:
    static bool valid(unsigned bank, unsigned pad) { return bank < kBanks && pad < kPadsPerBank; }
    static unsigned slot(unsigned bank, unsigned pad) { return bank * kPadsPerBank + pad; }

    uint8_t frames_[kFrames][kFrameBytes] = {};
    uint8_t offColour_[kBanks * kPadsPerBank] = {};
    uint8_t onColour_[kBanks * kPadsPerBank] = {};
    bool lit_[kBanks * kPadsPerBank] = {};
    unsigned bank_ = 0;
    bool dirty_ = true;
};

}  // namespace mpk225
