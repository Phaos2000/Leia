#include "EmbeddedSmartChordController.h"
#include "Mpk225PanelControls.h"
#include <cassert>
#include <cstdio>
using namespace mpk225;

namespace {
struct Drained { unsigned ons = 0, offs = 0, all = 0, cc120 = 0, cc123 = 0; };
Drained drain(EmbeddedSmartChordController& c) {
    Drained d;
    while (c.queuedMessages()) {
        const auto f = c.takeUsbFrame();
        for (unsigned j = 0; j < f.length; j += 4) {
            const uint8_t s = f.bytes[j + 1] & 0xF0u;
            ++d.all;
            if (s == 0x90 && f.bytes[j + 3] != 0) ++d.ons;
            else if (s == 0x80 || s == 0x90) ++d.offs;
            else if (s == 0xB0 && f.bytes[j + 2] == 120) ++d.cc120;
            else if (s == 0xB0 && f.bytes[j + 2] == 123) ++d.cc123;
        }
    }
    return d;
}
bool padEv(Mpk225PanelControls& p, unsigned pad, bool down) {
    return p.consume({down ? 900u : 901u, down ? 100u : 0u, 36u + pad, 0u});
}

void panelControlsTests() {
    EmbeddedSmartChordController c;
    Mpk225PanelControls p(c);
#if MPK225_CANDIDATE_PANEL_BUTTONS
    // Pads 1/2: SMART / FREE, pressing the active mode's pad turns chords off.
    assert(c.chordEnabled() && c.playMode() == ChordPlayMode::Smart);
    assert(padEv(p, 0, true) && padEv(p, 0, false));
    assert(!c.chordEnabled() && c.queuedMessages() == 0);
    assert(padEv(p, 0, true) && padEv(p, 0, false));
    assert(c.chordEnabled() && c.playMode() == ChordPlayMode::Smart);
    assert(padEv(p, 1, true) && padEv(p, 1, false));
    assert(c.chordEnabled() && c.playMode() == ChordPlayMode::Free);
    assert(padEv(p, 1, true) && padEv(p, 1, false));
    assert(!c.chordEnabled());
    assert(padEv(p, 0, true) && padEv(p, 0, false));
    assert(c.chordEnabled() && c.playMode() == ChordPlayMode::Smart && c.queuedMessages() == 0);
    // Chords cannot be switched off while a key sounds (no stuck notes).
    assert(p.consume({0xFF, 90, 60, 0}));
    Drained d = drain(c);
    assert(d.ons >= 3);
    assert(!p.pad(0, true) && c.chordEnabled());
    (void)p.pad(0, false);
    assert(p.consume({0xFE, 0, 60, 0}));
    assert(drain(c).offs == d.ons);

    // Pad 3 KEY + key = tonic; that key makes no sound on or off.
    assert(padEv(p, 2, true) && p.keyPadHeld());
    assert(p.consume({0xFF, 90, 62, 0}) && c.tonic() == 2 && c.queuedMessages() == 0);
    assert(padEv(p, 2, false) && !p.keyPadHeld());
    assert(p.consume({0xFE, 0, 62, 0}) && c.queuedMessages() == 0);
    assert(c.setTonic(0));

    // Encoder: steps the last-touched key's chord and re-plays it while held.
    Mpk225PanelControls fresh(c);
    assert(!fresh.encoder(1));  // no key touched yet
    assert(p.consume({0xFF, 90, 60, 0}));
    d = drain(c);
    SmartChordMap::Selection before, after;
    assert(c.chordMap().select(0, before) && !before.custom);
    assert(!p.encoder(0));
    assert(p.encoder(1) && p.lastKey() == 60);
    assert(c.chordMap().select(0, after) && after.custom && after.index == before.index + 1);
    Drained re = drain(c);
    assert(re.ons >= 3 && re.offs == d.ons);
    assert(p.consume({0xFE, 0, 60, 0}));
    assert(drain(c).offs == re.ons);
    // Reset tap (pad 4) = this key back to its default.
    assert(padEv(p, 3, true) && padEv(p, 3, false));
    assert(c.chordMap().select(0, after) && !after.custom && after.index == before.index);
    // Reset hold 1 s = every key back to default.
    SmartChordMap::Selection s;
    assert(c.chordMap().step(0, 1, s) && c.chordMap().step(7, -1, s));
    p.tick(5000);
    assert(padEv(p, 3, true));
    p.tick(5999);
    assert(c.chordMap().select(0, s) && s.custom);
    p.tick(6000);
    assert(c.chordMap().select(0, s) && !s.custom && c.chordMap().select(7, s) && !s.custom);
    assert(c.chordMap().step(0, 1, s));
    assert(padEv(p, 3, false));                     // release after the hold: no tap
    assert(c.chordMap().select(0, s) && s.custom);
    c.chordMap().resetAll();

    // Knobs: relative steps from the last value, clamped, like the bridge.
    assert(!p.knob(1, 64));                         // first value, no baseline
    assert(p.knob(1, 65) && c.colour() == ChordColour::Ninths);
    assert(p.knob(1, 66) && c.colour() == ChordColour::Lush);
    assert(p.knob(1, 67) && c.colour() == ChordColour::Lush);
    assert(p.knob(1, 60) && c.colour() == ChordColour::Ninths);
    p.setKnobBaseline(2, 50);
    assert(p.knob(2, 49) && c.voicingStyle() == VoicingStyle::Wide);
    assert(p.knob(2, 60) && c.voicingStyle() == static_cast<VoicingStyle>(static_cast<unsigned>(VoicingStyle::Count) - 1u));  // clamps at the last style
    p.setKnobBaseline(3, 10);
    assert(p.knob(3, 11) && c.scale() == ScaleMode::Dorian);
    assert(p.knob(3, 0) && c.scale() == ScaleMode::Major);
    assert(p.knob(3, 0) && c.scale() == ScaleMode::Major);  // held at 0: still -1, clamped
    assert(!p.knob(4, 10));
    p.setKnobBaseline(0, 20);
    assert(p.knob(0, 21) && c.chordMap().select(0, s) && s.custom);  // K1 = chord step
    c.chordMap().resetAll();

    // FREE: encoder = shape, K2 = family (shape back to 0), reset tap/hold.
    assert(padEv(p, 1, true) && padEv(p, 1, false) && c.playMode() == ChordPlayMode::Free);
    assert(p.encoder(1) && c.familyShape() == 1);
    assert(!p.encoder(-5) || c.familyShape() == 0);
    assert(c.familyShape() == 0 && !p.encoder(-1));
    assert(p.encoder(1) && padEv(p, 3, true) && padEv(p, 3, false) && c.familyShape() == 0);
    p.setKnobBaseline(1, 64);
    assert(p.knob(1, 65) && c.family() == ChordFamily::Minor && c.familyShape() == 0);
    p.tick(10000);
    assert(padEv(p, 3, true));
    p.tick(11000);
    assert(c.family() == ChordFamily::Major);
    assert(padEv(p, 3, false));
    assert(padEv(p, 0, true) && padEv(p, 0, false) && c.playMode() == ChordPlayMode::Smart);
    assert(c.chordEnabled() && c.queuedMessages() == 0);

    // Pads 5..7: flags only. Pad 8: panic.
    assert(padEv(p, 4, true) && padEv(p, 4, false) && p.bass());
    assert(padEv(p, 5, true) && padEv(p, 5, false) && p.latch());
    assert(padEv(p, 6, true) && padEv(p, 6, false) && p.strum());
    assert(padEv(p, 6, true) && padEv(p, 6, false) && !p.strum());
    assert(c.queuedMessages() == 0);
    assert(padEv(p, 7, true) && padEv(p, 7, false));
    d = drain(c);
    assert(d.cc120 == 1 && d.cc123 == 1);

    // Lights: dark at rest, lit only while held; status view is opt-in.
    Mpk225PadLeds leds;
    p.updateLights(leds);
    for (unsigned i = 0; i < 8; ++i) assert(!leds.lit(0, i));
    assert(padEv(p, 4, true));                      // bass on, pad held
    p.updateLights(leds);
    assert(leds.lit(0, 4) && !leds.lit(0, 0));
    assert(padEv(p, 4, false) && !p.bass());
    assert(padEv(p, 4, true) && padEv(p, 4, false) && p.bass());
    p.updateLights(leds);
    for (unsigned i = 0; i < 8; ++i) assert(!leds.lit(0, i));
    p.setStatusLights(true);
    p.updateLights(leds);
    assert(leds.lit(0, 0) && !leds.lit(0, 1) && leds.lit(0, 4) && leds.lit(0, 5) && !leds.lit(0, 7));
    p.setStatusLights(false);
    p.updateLights(leds);
    for (unsigned i = 0; i < 8; ++i) assert(!leds.lit(0, i));

    // Panel buttons act only once bound to a known reference id.
    assert(!p.button(5, true));
    assert(p.bindButton(5, 13) && !p.bindButton(5, 99) && !p.bindButton(40, 13));
    assert(p.button(5, true) && c.tonic() == 1);
    assert(p.button(5, false) && c.tonic() == 1);
    assert(p.bindButton(5, Mpk225PanelControls::kUnbound) && !p.button(5, true));

    // Control pads never make notes (pressure too); optional pass-through.
    assert(p.consume({905, 50, 36, 0}) && c.queuedMessages() == 0);
    assert(p.consume({900, 100, 44, 0}) && c.queuedMessages() == 1);  // pad 9: a note
    assert(p.consume({901, 0, 44, 0}));
    (void)drain(c);
    p.setPadsAsControls(false);
    assert(p.consume({900, 100, 40, 0}) && p.consume({901, 0, 40, 0}));
    assert(drain(c).all == 2 && p.bass());
    std::puts("PASS: lab panel controls: mode pads/off, KEY tonic, encoder/K1 chord step + re-play, K2-K4, reset tap/hold, panic, flags, opt-in lights, bound buttons");
#else
    // Default and SMART builds: the adapter is a plain pass-through.
    assert(p.consume({0xFF, 90, 60, 0}) && c.queuedMessages() > 0);
    (void)drain(c);
    assert(p.consume({0xFE, 0, 60, 0}) && c.queuedMessages() > 0);
    (void)drain(c);
    assert(padEv(p, 0, true) && c.queuedMessages() == 1);
    assert(padEv(p, 0, false));
    (void)drain(c);
    assert(!p.encoder(1) && !p.knob(0, 10) && !p.knob(0, 11) && !p.pad(0, true));
    assert(p.bindButton(5, 13) && !p.button(5, true));
    p.tick(100000);
    assert(c.tonic() == 0 && c.scale() == ScaleMode::Major && c.queuedMessages() == 0);
    assert(c.chordEnabled() == (MPK225_CANDIDATE_CHORD_ON_BOOT != 0));
    std::puts("PASS: panel controls adapter is a pass-through unless PANEL_BUTTONS=1");
#endif
}
}  // namespace

int main() {
    panelControlsTests();
    EmbeddedSmartChordController c;
    assert(c.tonic()==0 && c.scale()==ScaleMode::Major);
    assert(c.filter()==HarmonyFilter::Borrowed); // in key + spice
    assert(!c.panelDirty());
#if MPK225_CANDIDATE_PANEL_BUTTONS
    // Reference MPK249 button events (MPK225 hardware layout not verified).
    assert(c.consume({300,0,13,0})); // right: C -> C#
    assert(c.tonic()==1 && c.panelDirty());
    c.clearPanelDirty();
    assert(c.consume({301,0,13,0})); // release must not change tonic
    assert(c.tonic()==1 && !c.panelDirty());
    for (unsigned i=0;i<11;++i) assert(c.consume({300,0,13,0}));
    assert(c.tonic()==0);
    assert(c.consume({300,0,12,0})); // left: B
    assert(c.tonic()==11);
    assert(c.consume({300,0,14,0})); // mode major -> dorian
    assert(c.scale()==ScaleMode::Dorian);
    assert(c.consume({300,0,15,0})); // mode dorian -> major
    assert(c.scale()==ScaleMode::Major);
    assert(c.consume({300,0,15,0})); // mode major -> chromatic
    assert(c.scale()==ScaleMode::Chromatic);
    assert(c.consume({300,0,14,0}));
    assert(c.scale()==ScaleMode::Major);
    for (unsigned i=0;i<3;++i) assert(c.consume({300,0,8,0}));
    assert(c.filter()==HarmonyFilter::Borrowed);
    assert(c.consume({300,0,8,0}));
    assert(c.filter()==HarmonyFilter::Any);
    assert(c.consume({300,0,8,0}));
    assert(c.filter()==HarmonyFilter::Strict);
    assert(c.consume({300,0,8,0}));
    assert(c.filter()==HarmonyFilter::Borrowed);
    assert(!c.handlePanelButton({300,0,99,0}));
    assert(!c.handlePanelButton({251,0,13,0}));
    // Change scale while a chord is sounding; key-up still releases its
    // actual notes, not the new scale's chord selection.
    assert(c.consume({300,0,13,0})); // B->C
    assert(c.consume({0xFF,88,60,0}));
    unsigned ons=0;
    while(c.queuedMessages()) {
        const auto f=c.takeUsbFrame();
        for(unsigned j=0;j<f.length;j+=4) {
            assert(f.bytes[j+1]==0x90); ++ons;
        }
    }
    assert(ons>=3 && ons<=5);
    assert(c.consume({300,0,14,0})); // switch to Dorian while C chord held
    assert(c.consume({0xFE,0,60,0}));
    unsigned offs=0;
    while(c.queuedMessages()) {
        const auto f=c.takeUsbFrame();
        for(unsigned j=0;j<f.length;j+=4) {
            assert(f.bytes[j+1]==0x80); ++offs;
        }
    }
    assert(ons==offs);
    std::puts("PASS: opt-in panel tonic/mode/filter wrap, press-only actions and held-note-safe release");
#else
    assert(!c.handlePanelButton({300,0,13,0}));
    assert(c.consume({300,0,13,0})); // unknown event ignored
    assert(c.tonic()==0 && c.scale()==ScaleMode::Major);
    assert(!c.panelDirty());
    std::puts("PASS: onboard panel map disabled by default, untouched MIDI behavior");
#endif
}
