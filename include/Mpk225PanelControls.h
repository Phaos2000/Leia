#pragma once
// MPK225 on-board chord controls: maps the decoded panel inputs (data
// encoder, K1..K4, pads 1..8, panel buttons) to EmbeddedSmartChordController,
// following docs/SMART_CHORDS_UX_DESIGN.md (the same rules as the Windows
// bridge tools/mpk225_live_chords_win.cpp). No heap, no exceptions. C++17.
//
// Only active in the explicit lab build MPK225_CANDIDATE_PANEL_BUTTONS=1
// (which itself needs SMART_ON_BOOT=1 and CHORD_ON_BOOT=1). In every other
// build each call is a pass-through or a no-op and nothing changes.
//
// Controls (lab build):
//   data encoder  CHORD: SMART = step the last-touched key's chord; FREE = shape
//   K1            CHORD (same as the encoder)
//   K2            SMART colour (Triads..Lush) / FREE family (shape back to 0)
//   K3            voicing style
//   K4            scale
//   Pad 1 / 2     SMART / FREE; pressing the pad of the mode already on turns
//                 chords OFF (plain keys); pressing either pad turns them on.
//                 Refused while a key is held (no stuck notes).
//   Pad 3 KEY     hold + press a key = set the tonic (that key makes no sound)
//   Pad 4 RESET   tap = reset last-touched key (FREE: shape 0);
//                 hold 1 s = reset all keys (FREE: family Major)
//   Pad 5/6/7     BASS / LATCH / STRUM flags are kept and shown, but the
//                 firmware chord path does not apply them yet.
//   Pad 8 PANIC   all notes off (CC120 + CC123 on channel 1)
// The CHORD step re-plays the chord of the last key if it is still held.
// Knobs are relative, one step per change of the 0..127 value, as the bridge.
// Pad lights: lit only while the pad is held (stock look: dark at rest, white
// when hit). Status lights stand in for the LCD and are OFF unless
// setStatusLights(true) is called.
#include "EmbeddedSmartChordController.h"
#include "Mpk225PadLeds.h"
#include <stdint.h>

namespace mpk225 {

enum class PanelPad : uint8_t { Smart, Free, Key, Reset, Bass, Latch, Strum, Panic, Count };

class Mpk225PanelControls {
public:
    static constexpr bool kActive = MPK225_CANDIDATE_PANEL_BUTTONS != 0;
    static constexpr unsigned kPads = 8;
    static constexpr unsigned kKnobs = 4;
    static constexpr uint32_t kResetHoldMs = 1000;
    static constexpr unsigned kButtonSlots = 40;  // Mpk225PanelButtons::kButtons
    static constexpr uint8_t kUnbound = 0xFF;

    explicit Mpk225PanelControls(EmbeddedSmartChordController& controller) : c_(controller) {
        for (auto& b : bindings_) b = kUnbound;
    }

    // Every keybed and pad event goes through here instead of straight to the
    // controller. Returns false only when the controller asks for a retry
    // (output queue full); the event then had no effect and must be re-sent.
    bool consume(LegacyEvent e) {
        if constexpr (kActive) return consumeActive(e);
        else return c_.consume(e);
    }

    // Millisecond clock for the RESET hold. Call often (every main loop pass).
    // Pass real milliseconds: a stock SysTick tick is 4800 core cycles
    // (0.1 ms at 48 MHz; core clock not verified), not 1 ms.
    void tick(uint32_t nowMs) {
        now_ = nowMs;
        if constexpr (kActive) {
            if (resetHeld_ && !resetFired_ && nowMs - resetAt_ >= kResetHoldMs) {
                resetFired_ = true;
                resetAll();
            }
        }
    }

    // Data encoder steps (from Mpk225EncoderDecoder::feed). True if changed.
    bool encoder(int delta) {
        if constexpr (kActive) return chordStep(delta);
        else { (void)delta; return false; }
    }

    // A knob's new 0..127 value (from Mpk225KnobReader). True if changed.
    bool knob(unsigned k, uint8_t value7) {
        if constexpr (kActive) return knobActive(k, value7);
        else { (void)k; (void)value7; return false; }
    }
    // The knob's value at boot, so its first move is a full step.
    void setKnobBaseline(unsigned k, uint8_t value7) {
        if (k < kKnobs) knobLast_[k] = static_cast<int16_t>(value7 & 0x7Fu);
    }

    // A control pad (0..7). Normally reached through consume().
    bool pad(unsigned p, bool pressed) {
        if constexpr (kActive) return padActive(p, pressed);
        else { (void)p; (void)pressed; return false; }
    }

    // Panel button edge (index from Mpk225PanelButtons). Only bound buttons
    // act; the binding waits for the button names from a hardware test.
    bool bindButton(unsigned index, uint8_t panelId) {
        if (index >= kButtonSlots) return false;
        if (panelId != kUnbound && panelId != 8 && panelId != 12 && panelId != 13 &&
            panelId != 14 && panelId != 15)
            return false;
        bindings_[index] = panelId;
        return true;
    }
    bool button(unsigned index, bool pressed) {
        if constexpr (kActive) {
            if (index >= kButtonSlots || bindings_[index] == kUnbound) return false;
            return c_.consume({pressed ? 300u : 301u, 0u, bindings_[index], 0u});
        } else {
            (void)index; (void)pressed;
            return false;
        }
    }

    // Pads 36..43 by default (stock bank A on channel 10).
    void setPadBaseNote(uint8_t note) { padBase_ = note > 120 ? 120 : note; }
    // Lab build default: pads are chord controls and send no notes.
    void setPadsAsControls(bool on) { padsAsControls_ = on; }
    bool padsAsControls() const { return padsAsControls_; }
    void setStatusLights(bool on) { statusLights_ = on; }
    bool statusLights() const { return statusLights_; }

    // Writes the lit state of bank `bank` pads into the light model.
    // Pad lit = held, or (status lights on) showing its state.
    void updateLights(Mpk225PadLeds& leds, unsigned bank = 0) const {
        for (unsigned p = 0; p < kPads; ++p)
            (void)leds.setLit(bank, p, padDown_[p] || (statusLights_ && status(p)));
    }

    bool bass() const { return bass_; }
    bool latch() const { return latch_; }
    bool strum() const { return strum_; }
    bool keyPadHeld() const { return keyHeld_; }
    int lastKey() const { return lastKey_; }

private:
    static bool bit(const uint32_t* m, unsigned n) { return (m[n >> 5] >> (n & 31u)) & 1u; }
    static void setBit(uint32_t* m, unsigned n, bool v) {
        if (v) m[n >> 5] |= (1u << (n & 31u));
        else m[n >> 5] &= ~(1u << (n & 31u));
    }

    bool consumeActive(LegacyEvent e) {
        if (e.type == 900 || e.type == 901 || e.type == 905) {
            if (padsAsControls_ && e.note >= padBase_ && e.note < padBase_ + kPads) {
                if (e.type != 905) (void)padActive(e.note - padBase_, e.type == 900 && e.value != 0);
                return true;  // a control pad never makes a note
            }
            return c_.consume(e);
        }
        if ((e.type != 0xFF && e.type != 0xFE) || e.note > 127) return c_.consume(e);
        const unsigned n = e.note;
        const bool on = e.type == 0xFF && e.value != 0;
        if (on) {
            if (keyHeld_) {
                (void)c_.setTonic(static_cast<uint8_t>(n % 12u));
                setBit(swallowed_, n, true);
                return true;
            }
            if (!c_.consume(e)) return false;
            setBit(swallowed_, n, false);
            setBit(held_, n, true);
            lastKey_ = static_cast<int>(n);
            lastVelocity_ = static_cast<uint8_t>(e.value > 127 ? 127 : e.value);
            return true;
        }
        if (bit(swallowed_, n)) {
            setBit(swallowed_, n, false);
            return true;
        }
        if (!c_.consume(e)) return false;
        setBit(held_, n, false);
        return true;
    }

    // Best effort: when the output queue is full the new chord is heard on
    // the next key press instead.
    void reaudition() {
        if (lastKey_ < 0 || !bit(held_, static_cast<unsigned>(lastKey_))) return;
        (void)c_.consume({0xFFu, lastVelocity_, static_cast<uint32_t>(lastKey_), 0u});
    }

    static unsigned clampStep(unsigned current, unsigned count, int delta) {
        int next = static_cast<int>(current) + delta;
        if (next < 0) next = 0;
        if (next >= static_cast<int>(count)) next = static_cast<int>(count) - 1;
        return static_cast<unsigned>(next);
    }

    bool chordStep(int delta) {
        if (delta == 0 || !c_.chordEnabled()) return false;
        if (c_.playMode() == ChordPlayMode::Smart) {
            if (lastKey_ < 0) return false;
            SmartChordMap::Selection sel;
            if (!c_.chordMap().step(static_cast<uint8_t>(lastKey_ % 12), delta, sel)) return false;
        } else {
            const unsigned next = clampStep(c_.familyShape(), ChordFamilies::size(c_.family()), delta);
            if (next == c_.familyShape()) return false;
            (void)c_.setFamilyShape(next);
        }
        reaudition();
        return true;
    }

    bool knobActive(unsigned k, uint8_t value7) {
        if (k >= kKnobs) return false;
        const int v = value7 & 0x7F;
        int delta = 0;
        if (knobLast_[k] < 0 || v == knobLast_[k]) delta = v == 0 ? -1 : (v == 127 ? 1 : 0);
        else delta = v > knobLast_[k] ? 1 : -1;
        knobLast_[k] = static_cast<int16_t>(v);
        if (!delta) return false;
        switch (k) {
            case 0: return chordStep(delta);
            case 1:
                if (c_.playMode() == ChordPlayMode::Smart)
                    return c_.setColour(static_cast<ChordColour>(clampStep(
                        static_cast<unsigned>(c_.colour()), static_cast<unsigned>(ChordColour::Count), delta)));
                return c_.setFamily(static_cast<ChordFamily>(clampStep(
                    static_cast<unsigned>(c_.family()), static_cast<unsigned>(ChordFamily::Count), delta)));
            case 2:
                return c_.setVoicingStyle(static_cast<VoicingStyle>(clampStep(
                    static_cast<unsigned>(c_.voicingStyle()), static_cast<unsigned>(VoicingStyle::Count), delta)));
            default:
                (void)c_.setScale(static_cast<ScaleMode>(clampStep(
                    static_cast<unsigned>(c_.scale()), static_cast<unsigned>(ScaleMode::Count), delta)));
                return true;
        }
    }

    bool padActive(unsigned p, bool pressed) {
        if (p >= kPads) return false;
        padDown_[p] = pressed;
        switch (static_cast<PanelPad>(p)) {
            case PanelPad::Smart:
            case PanelPad::Free: {
                if (!pressed) return true;
                const ChordPlayMode mode = p == 0 ? ChordPlayMode::Smart : ChordPlayMode::Free;
                if (c_.chordEnabled() && c_.playMode() == mode) return c_.setChordEnabled(false);
                if (!c_.setChordEnabled(true)) return false;
                return c_.setPlayMode(mode);
            }
            case PanelPad::Key:
                keyHeld_ = pressed;
                return true;
            case PanelPad::Reset:
                if (pressed) {
                    resetHeld_ = true;
                    resetFired_ = false;
                    resetAt_ = now_;
                } else if (resetHeld_) {
                    resetHeld_ = false;
                    if (!resetFired_) resetTap();
                }
                return true;
            case PanelPad::Bass: if (pressed) bass_ = !bass_; return true;
            case PanelPad::Latch: if (pressed) latch_ = !latch_; return true;
            case PanelPad::Strum: if (pressed) strum_ = !strum_; return true;
            default:
                if (pressed) panic();
                return true;
        }
    }

    void resetTap() {
        if (c_.playMode() == ChordPlayMode::Smart) {
            if (lastKey_ >= 0) c_.chordMap().resetKey(static_cast<uint8_t>(lastKey_ % 12));
        } else {
            (void)c_.setFamilyShape(0);
        }
    }
    void resetAll() {
        if (c_.playMode() == ChordPlayMode::Smart) c_.chordMap().resetAll();
        else (void)c_.setFamily(ChordFamily::Major);
    }
    void panic() {
        c_.panicForEventLoss();
        for (auto& w : held_) w = 0;
        for (auto& w : swallowed_) w = 0;
    }

    bool status(unsigned p) const {
        const bool on = c_.chordEnabled();
        switch (static_cast<PanelPad>(p)) {
            case PanelPad::Smart: return on && c_.playMode() == ChordPlayMode::Smart;
            case PanelPad::Free: return on && c_.playMode() == ChordPlayMode::Free;
            case PanelPad::Key: return keyHeld_;
            case PanelPad::Bass: return bass_;
            case PanelPad::Latch: return latch_;
            case PanelPad::Strum: return strum_;
            default: return false;
        }
    }

    EmbeddedSmartChordController& c_;
    uint32_t held_[4] = {};       // keys this adapter forwarded and that are down
    uint32_t swallowed_[4] = {};  // keys used to set the tonic: drop their note-off
    int lastKey_ = -1;
    uint8_t lastVelocity_ = 100;
    int16_t knobLast_[kKnobs] = {-1, -1, -1, -1};
    uint8_t bindings_[kButtonSlots] = {};
    uint8_t padBase_ = 36;
    bool padsAsControls_ = true;
    bool statusLights_ = false;
    bool padDown_[kPads] = {};
    bool keyHeld_ = false;
    bool resetHeld_ = false;
    bool resetFired_ = false;
    uint32_t resetAt_ = 0;
    uint32_t now_ = 0;
    bool bass_ = false;
    bool latch_ = false;
    bool strum_ = false;
};

}  // namespace mpk225
