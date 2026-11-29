#pragma once
// Real Cortex-M3-friendly smart harmony -> voicing -> USB-MIDI adapter.
// NO allocation, filesystem, USB peripheral access, SysEx or flashing.
// Works on OpenKlave's *candidate* normalized LegacyEvent scheme;
// native MPK225 switch/LCD controls and hardware USB are not yet validated.
#include "SmartHarmony.h"
#include "SmartChordMap.h"
#include "ChordFamilies.h"
#include "SmartChordDisplay.h"
#include "VoicingPlanner.h"
#include "MpkMidiPipeline.h"
#include <stdint.h>

#ifndef MPK225_CANDIDATE_SMART_ON_BOOT
#define MPK225_CANDIDATE_SMART_ON_BOOT 0
#endif
#ifndef MPK225_CANDIDATE_PANEL_BUTTONS
#define MPK225_CANDIDATE_PANEL_BUTTONS 0
#endif
static_assert(MPK225_CANDIDATE_PANEL_BUTTONS == 0 ||
              MPK225_CANDIDATE_PANEL_BUTTONS == 1,
              "PANEL_BUTTONS requires 0/1");
static_assert(!MPK225_CANDIDATE_PANEL_BUTTONS ||
              MPK225_CANDIDATE_SMART_ON_BOOT,
              "PANEL_BUTTONS requires smart chord mode");

#ifndef MPK225_CANDIDATE_CHORD_ON_BOOT
#define MPK225_CANDIDATE_CHORD_ON_BOOT 0
#endif
static_assert(MPK225_CANDIDATE_SMART_ON_BOOT == 0 ||
              MPK225_CANDIDATE_SMART_ON_BOOT == 1, "SMART_ON_BOOT requires 0/1");
static_assert(!MPK225_CANDIDATE_SMART_ON_BOOT ||
              MPK225_CANDIDATE_CHORD_ON_BOOT,
              "SMART_ON_BOOT requires CHORD_ON_BOOT=1");

namespace mpk225 {

class EmbeddedSmartChordController {
public:
    // Preserve chosen key/scale and chord-on/off configuration while
    // dropping stale notes after USB bus reset or host re-enumeration.
    void resetForUsbBus() {
        pipeline_.resetForUsbBus();
        previous_ = VoicedChord{};
        fallbacks_ = 0;
    }

    // If any physical note event was lost during FIFO overflow, discard
    // queued MIDI from the stale state and enqueue channel-1 All Sound Off
    // and All Notes Off. This avoids silently sustaining notes at the host.
    // These messages are transported normally once EP1 can transmit again.
    void panicForEventLoss() {
        resetForUsbBus();
        (void)pipeline_.consume({251, 0, 120, 0}); // CC120 All Sound Off
        (void)pipeline_.consume({251, 0, 123, 0}); // CC123 All Notes Off
    }

    // Upstream OpenKlave MPK249 panel event IDs, not yet matched to the
    // physical MPK225 wiring. Only present in an explicitly requested lab
    // build (PANEL_BUTTONS=1; SMART_ON_BOOT=1).
    // SELECT L/R = tonic -/+ ; SELECT U/D = mode next/previous ;
    // knob push = range cycle: in key + spice -> anything -> in key.
    bool handlePanelButton(LegacyEvent event) {
#if MPK225_CANDIDATE_PANEL_BUTTONS
        const unsigned id=event.note;
        if (event.type!=300 && event.type!=301) return false;
        if (id!=12 && id!=13 && id!=14 && id!=15 && id!=8)
            return false;
        if (event.type==301) return true; // consume release, never change twice
        const SmartChordSettings& s=map_.settings();
        const unsigned scales=static_cast<unsigned>(ScaleMode::Count);
        switch (id) {
            case 12: (void)map_.setTonic(static_cast<uint8_t>((s.tonic+11u)%12u));break;
            case 13: (void)map_.setTonic(static_cast<uint8_t>((s.tonic+1u)%12u));break;
            case 14: (void)map_.setScale(static_cast<ScaleMode>(
                (static_cast<unsigned>(s.scale)+1u)%scales));break;
            case 15: (void)map_.setScale(static_cast<ScaleMode>(
                (static_cast<unsigned>(s.scale)+scales-1u)%scales));break;
            case 8: (void)map_.setRange(static_cast<ChordRange>(
                (static_cast<unsigned>(s.range)+1u)%
                static_cast<unsigned>(ChordRange::Count)));break;
        }
        previous_=VoicedChord{};
        panelDirty_=true;
        return true;
#else
        (void)event;
        return false;
#endif
    }
    uint8_t tonic() const { return map_.settings().tonic; }
    ScaleMode scale() const { return map_.settings().scale; }
    // Old three-way filter name for the display: Strict = in key only,
    // Borrowed = in key + spice (default), Any = anything.
    HarmonyFilter filter() const {
        return static_cast<HarmonyFilter>(static_cast<unsigned>(map_.settings().range));
    }
    ChordColour colour() const { return map_.settings().colour; }
    VoicingStyle voicingStyle() const { return style_; }
    bool setTonic(uint8_t tonic) { return map_.setTonic(tonic); }
    unsigned setScale(ScaleMode scale) { return map_.setScale(scale); }
    unsigned setFilter(HarmonyFilter filter) {
        if (static_cast<unsigned>(filter) > static_cast<unsigned>(HarmonyFilter::Any)) return 0;
        return map_.setRange(static_cast<ChordRange>(static_cast<unsigned>(filter)));
    }
    bool setColour(ChordColour colour) { return map_.setColour(colour); }
    bool setVoicingStyle(VoicingStyle style) {
        if (static_cast<unsigned>(style) >= static_cast<unsigned>(VoicingStyle::Count)) return false;
        style_ = style;
        return true;
    }
    // SMART (default) or FREE: FREE plays one shape from one family with the
    // pressed key as root and bass, as the Windows bridge does. FIXED belongs
    // to the plain chord pipeline and is refused here.
    ChordPlayMode playMode() const { return mode_; }
    bool setPlayMode(ChordPlayMode mode) {
        if (mode != ChordPlayMode::Smart && mode != ChordPlayMode::Free) return false;
        if (mode != mode_) previous_ = VoicedChord{};
        mode_ = mode;
        return true;
    }
    ChordFamily family() const { return family_; }
    unsigned familyShape() const { return shape_; }
    bool setFamily(ChordFamily family) {
        if (static_cast<unsigned>(family) >= ChordFamilies::kFamilies) return false;
        family_ = family;
        shape_ = 0;
        return true;
    }
    bool setFamilyShape(unsigned index) {
        if (index >= ChordFamilies::size(family_)) return false;
        shape_ = index;
        return true;
    }
    // FREE only: move off-scale keys to the nearest key of the chosen scale.
    void setFreeSnap(bool snap) { snap_ = snap; }
    bool freeSnap() const { return snap_; }
    // The same per-key chord map the Windows bridge uses (choices, steps, lists).
    SmartChordMap& chordMap() { return map_; }
    const SmartChordMap& chordMap() const { return map_; }
    bool panelDirty() const { return panelDirty_; }
    void clearPanelDirty() { panelDirty_=false; }

    bool smartEnabled() const { return MPK225_CANDIDATE_SMART_ON_BOOT != 0; }
    bool chordEnabled() const { return pipeline_.chordMode(); }
    // Chords on/off at run time (off = plain key passthrough). Refused while
    // any key note is held, so no note can be left without its note-off.
    bool setChordEnabled(bool on) {
        if (on == pipeline_.chordMode()) return true;
        if (!pipeline_.setChordMode(on)) return false;
        previous_ = VoicedChord{};
        return true;
    }
    unsigned fallbackCount() const { return fallbacks_; }
    size_t queuedMessages() const { return pipeline_.queuedMessages(); }
    UsbFrame takeUsbFrame() { return pipeline_.takeUsbFrame(); }
    UsbBulkFrame takeUsbBulkFrame(uint8_t cable=0) { return pipeline_.takeUsbBulkFrame(cable); }

    // A pure, finite, bounded operation in the keybed event path.
    // Input event is *already* decoded to a valid MIDI pitch by the
    // separate, experimental hardware-specific scan decoder.
    bool consume(LegacyEvent e) {
        if (handlePanelButton(e)) return true;
        if (!smartEnabled() || !pipeline_.chordMode() ||
            e.type != 0xFF || e.value == 0 || e.note > 127)
            return pipeline_.consume(e);

        const uint8_t key = static_cast<uint8_t>(e.note);
        const uint8_t velocity =
            static_cast<uint8_t>(e.value > 127 ? 127 : e.value);
        // FREE: the (optionally scale-snapped) key is the anchor, root and bass.
        const uint8_t anchor = (mode_ == ChordPlayMode::Free && snap_)
            ? ChordFamilies::snapToScale(key, SmartChordMap::scaleMask(map_.settings()))
            : key;
        const uint8_t low = anchor > 12 ? static_cast<uint8_t>(anchor - 12u) : 0;
        const uint8_t high = anchor < 99 ? static_cast<uint8_t>(anchor + 28u) : 127;
        bool found = false;
        VoicedChord voiced{};
        if (mode_ == ChordPlayMode::Free) {
            const uint8_t root = static_cast<uint8_t>(anchor % 12u);
            found = VoicingPlanner::planStyled(root, ChordFamilies::shape(family_, shape_), root,
                                               style_, anchor, previous_, low, high, voiced);
        } else {
            // SMART map: every key owns a chord whose bass is that key (scale
            // keys: diatonic default; off-scale keys: rule-based chromatic chords).
            // Rule-based scale fit + curated table, not inferred musical function.
            SmartChordMap::Selection sel;
            found = map_.select(static_cast<uint8_t>(key % 12u), sel);
            if (found)
                found = VoicingPlanner::planStyled(sel.chord.root, sel.chord.type, sel.chord.bass,
                                                   style_, key, previous_, low, high, voiced);
        }
        if (!found) {
            // Never swallow a press (e.g. no room at the top of the MIDI
            // range): play the original note.
            voiced.count = 1;
            voiced.notes[0] = key;
        }

        // On FIFO backpressure, return false without changing harmonic
        // history OR note ownership; upstream retries exactly this event.
        if (!pipeline_.playPlannedVoicing(key, velocity,
                                         voiced.notes, voiced.count))
            return false;
        if (!found) ++fallbacks_;
        // Smooth voicing follows the last chord actually played.
        previous_ = found ? voiced : VoicedChord{};
        return true;
    }

private:
    MpkMidiPipeline pipeline_{};
    SmartChordMap map_{};      // default: C major, 7ths, in key + spice
    VoicingStyle style_ = VoicingStyle::Smooth;
    ChordPlayMode mode_ = ChordPlayMode::Smart;
    ChordFamily family_ = ChordFamily::Major;
    unsigned shape_ = 0;
    bool snap_ = false;
    VoicedChord previous_{};
    unsigned fallbacks_ = 0;
    bool panelDirty_ = false;
};

} // namespace mpk225
