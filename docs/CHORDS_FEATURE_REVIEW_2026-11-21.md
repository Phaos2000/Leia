# MPK225 Chords: feature review (2026-11-21)

Read-only review of the PC app's features, based on the code on branch `development/v0.2-chord-pipeline` at commit 71844d7. No code was changed. Ideas from the Harmony Improvisator study are described in our own words only; the program and `research\` were not opened.

## 1. What the app does today

The app (`D:\000 software projects\MPK225 OpenKlave\tools\mpk225_chords_app_win.cpp`, logic in `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h`) reads the MPK225 keybed on MIDI channel 1 and sends chords to a loopMIDI port that Renoise reads. Pads, CCs, pitch bend, clock and SysEx pass through unchanged unless the user hands a control to the chord logic.

- **Modes (window radio buttons):**
  - **OFF**: every message passes through raw. Keys pressed while OFF are released raw even after switching back on.
  - **SMART**: each note plays a chord that fits the chosen key (tonic) and scale (12 scales: major, the 6 other church modes, harmonic and melodic minor, both pentatonics, chromatic). Each scale degree remembers its own chosen chord, stored relative to the tonic, so changing the key transposes every choice.
  - **FREE**: every key plays the same chord shape on its own note, chosen from 8 families. Optional "snap to key" moves off-scale keys to the nearest scale note.
  - The router also has a hidden **FIXED** mode (one chord type for all keys, stepping through all 49 types). The window does not offer it; only the settings file can set it.
- **The list (SMART):** for the selected note, four groups in a fixed order: *Main* (chords built on the note, triads first, richer later), *Bass* (inversions and slash chords that keep the note in the bass), *Spice* (borrowed chords from the parallel major/minor, secondary dominants, Neapolitan, tritone substitute, diminished passing chords), *Other* (everything else, only with range "anything"). Each row shows a Roman numeral and a short purpose ("tension, leads home"). The default chord and the one playing are marked. Clicking a row makes it that note's chord.
- **Settings for SMART:** COLOUR (triads / 7ths / 9ths / lush) picks each note's default chord. RANGE (in key / with spice / anything) controls how big the list is; "in key" makes off-scale keys play the nearest scale key's list. KEYS layout: every key its own note, or white keys play the scale degrees in order and black keys play the off-scale notes.
- **Chord knob:** one knob (K5 learned on first turn by default, or any knob through LEARN) steps the last-touched note's chord up or down the list, one step per 8 knob values. In SMART the step is saved as that degree's choice and the held chord re-sounds at once. The list scrolls to follow it. Only this one knob can be learned in the window; the router can also drive colour/family, voicing and scale from three more knobs, but the window never assigns them.
- **Pad controls (off by default):** 8 pads on channel 10: SMART, FREE, KEY (hold and press a key to set the tonic), RESET (tap: this note back to default; hold 1 s: all notes), BASS, LATCH, STRUM, PANIC.
- **Voicing (VOICING picker):** Close, Open, Wide, Smooth (see section 3). **BASS** adds a copy of the lowest note an octave down. **LATCH** holds the chord until the next key. **STRUM** plays the notes low to high with a 5 to 25 ms gap (harder hits strum faster).
- **Persistence:** plain-text `mpk225-chords.ini`: ports, mode, key, scale, colour, range, voicing, family/shape, switches, per-degree choices (saved by chord name, so adding new chord types later does not break old files), pad and knob numbers.
- **Display:** dot-matrix readout of the selected note's chord, its function, "your choice" / "outside the scale", 12 note tiles with each note's chord, a LAST line with the last event (chord name and voice count, but not the actual notes).

## 2. Chord vocabulary

### What is there

`D:\000 software projects\MPK225 OpenKlave\include\ChordEngine.h` defines **49 chord types** (the brief said 51; the table and its `static_assert` say 49), each 3 to 5 voices in `semitone[5]`. Several 5-voice types leave out the fifth to make room for tensions.

| Group (FREE family) | Types (semitones above the root) |
|---|---|
| Major | maj (0 4 7), maj7 (0 4 7 11), maj9 (0 4 7 11 14), maj7#11 (0 4 11 14 18; renamed maj9#11 in commit 95d18bd), maj7b5 (0 4 6 11) |
| Minor | min, m7, m9, m11 (0 3 10 14 17), m13 (0 3 10 14 21), mMaj7, m7b9, mMaj9, m9#11 |
| Dominant | 7, 9, 13 (0 4 10 14 21), 7#11 (0 4 7 10 18), 9#11 (0 4 10 14 18) |
| Altered dominant | 7b9, 7#9, 7b5, 7#5, 7b13, 13b9, 13#9, 7#9b13 (0 4 10 15 20) |
| Sus | sus2, sus4, 7sus4, 9sus4 (0 5 7 10 14), sus4add9, maj7sus2, maj7sus4 |
| Diminished / augmented | dim, aug, m7b5, dim7, m9b5, maj7#5, dimMaj7 |
| Sixths / add9 | 6, m6, add9, madd9, 6/9, m6/9 |
| Quartal / power | 5 (0 7 12), quartal (0 5 10 15) |

`D:\000 software projects\MPK225 OpenKlave\include\ChordFamilies.h` puts every type in exactly one of the 8 families, ordered plain to rich (sizes 5, 9, 5, 8, 7, 7, 6, 2). SMART uses its own orders in `D:\000 software projects\MPK225 OpenKlave\include\SmartChordMap.h` (a root-position order of all 49, 17 common types for slash chords, and 32 types for the four COLOUR levels).

**Answer to "do we have jazz chords of many types?":** yes, the core jazz set is covered: all four seventh qualities plus mMaj7 and dim7, 9ths, 11ths, 13ths, the common altered dominants (b9, #9, b5, #5, b13, 13b9, 13#9, 7#9b13 = "7alt"), sus dominants, 6/9 and m6/9, half-diminished 9, quartal. What is missing is mostly the second tier of altered and Lydian colours below.

Two naming points:
- **maj7#11 is really maj9#11.** Its notes are 1 3 7 9 #11 (0 4 11 14 18). Either rename it, or keep the name and add a true maj7#11 (0 4 7 11 18). Renaming changes saved `choiceN=` lines in existing .ini files, so adding is safer. **Done in commit 95d18bd:** renamed to maj9#11 and a true maj7#11 added; old settings files (no `chordnames=2` line) first still read maj7#11 as maj9#11; that alias was later removed (Q41), so maj7#11 now always loads as C E G B F#.
- **"11" is already covered by 9sus4.** A dominant 11 with the third left out (1 5 b7 9 11) has exactly the same notes as 9sus4 (1 4 5 b7 9). No new type needed; at most a display alias.

### Missing chords, judged

All semitones are above the root. "Fits 5" means the useful version fits the current 5-voice limit.

| Chord | Status | Suggested notes | Fits 5? | Worth adding? |
|---|---|---|---|---|
| 11 (dominant) | covered by 9sus4 | 0 7 10 14 17 = same notes | yes | no (alias only) |
| 13sus4 | missing | 0 5 10 14 21 (1 4 b7 9 13) | yes | **yes**, very common in modern jazz/neo-soul |
| 7b9sus4 (sus4 b9, "phrygian") | missing | 0 5 7 10 13 | yes | **yes** |
| 7alt | present as 7#9b13 | 0 4 10 15 20 | yes | already there |
| 7#9#5 | same notes as 7#9b13 (#5 = b13) | - | - | no, duplicate |
| 7b9b13 | missing | 0 4 10 13 20 | yes | **yes**, the standard dominant in minor keys |
| 7b5b9 = 7b9#11 | missing (b5 and #11 are the same note) | 0 4 6 10 13 | yes | yes, one type covers both names |
| 7#9b5 / 7#9#11 | missing | 0 4 6 10 15 | yes | maybe, lower priority |
| 9#5 (aug9) | missing | 0 4 8 10 14 | yes | **yes**, whole-tone dominant |
| 9b5 | missing | 0 4 6 10 14 | yes | maybe |
| 13#11 (Lydian dominant) | missing | 0 4 10 18 21 (1 3 b7 #11 13, no 9) | yes; with the 9 it needs 6 | **yes** |
| maj9#11 | present under the name maj7#11 (renamed in 95d18bd) | 0 4 11 14 18 | yes | done: renamed, true maj7#11 added |
| maj13 | missing | 0 4 11 14 21 (1 3 7 9 13) | yes | **yes** |
| m11b5 (half-diminished 11) | missing | 0 3 6 10 17 | yes | yes |
| m(maj9) | present (mMaj9) | 0 3 7 11 14 | yes | already there |
| dim(maj9) | missing | 0 3 6 11 14 | yes | no, rare |
| 6/9#11 (Lydian 6/9) | missing | 0 4 9 14 18 (no 5) | yes | yes, a classic ending chord |
| m7add11 (minor 11 with the 5, no 9) | missing | 0 3 7 10 17 | yes | yes, it is the note set of the "so what" voicing |
| add11 / madd11 (pop) | missing | 0 4 7 17 / 0 3 7 17 | yes | yes, cheap, useful outside jazz |
| So-what voicing | not a chord type: m7add11 stacked as fourths plus a third | 0 5 10 15 19 | yes | add as a voicing style (section 3) or as its own type for FIXED/FREE |
| Upper-structure triads (e.g. D/C7) | missing | shell 0 4 10 + triad 14 18 21 = 6 notes | 5 only if the root is dropped | via a rootless style, not as types |
| Rootless "A/B" voicings | missing | e.g. C9 A: 4 9 10 14 / B: 10 14 16 21 | yes (4 notes) | as a voicing style |
| Drop-2 / drop-3 / spread | missing | voicing rules, not chord types | yes | as voicing styles |

Twelve new types would bring the table to about 61. Recommended first batch (most use, all fit 5 voices): **13sus4, 7b9sus4, 7b9b13, 7b9#11, 9#5, 13#11, maj13, m11b5, 6/9#11, m7add11, add11, madd11**, plus a true maj7#11.

What adding types touches (small to medium, low risk if appended at the end of the enum):
- `D:\000 software projects\MPK225 OpenKlave\include\ChordEngine.h`: enum and `kChords` rows.
- `D:\000 software projects\MPK225 OpenKlave\include\ChordFamilies.h`: `kChordFamilyOrder` and `kChordFamilyStart` (the `static_assert` forces every type into a family).
- `D:\000 software projects\MPK225 OpenKlave\include\SmartChordMap.h`: `kSmartRootOrder` (also forced complete by `static_assert`), optionally the COLOUR "lush" level.
- `D:\000 software projects\MPK225 OpenKlave\include\ChordFunctionLabel.h`: `qualityOf()` reads chord quality from the name string. "m11b5" would be read as plain minor (wrong numeral case and suffix) unless it gets an explicit case like m7b5/m9b5 have. New sus names are handled by the existing "sus" check.
- Tests that count 49 types or list lengths, and the ARM build in `D:\000 software projects\MPK225 OpenKlave\tests\arm_smart.cpp` (the table is shared with the embedded code; each new row costs 7 bytes of flash).
- Side effect: SMART lists with range "anything" and FREE families get longer, so the chord knob needs more turns to reach the far end.

### The 5-voice limit

Every chord type above fits in 5 voices once the fifth (and sometimes the 9th) is left out, which is normal jazz practice. The limit actually bites in two places:
1. **BASS on a 5-voice chord.** `addBass()` in `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h` drops a note (the upper copy of the bass, else the top note, which is often the colour tone) to make room for the low bass. With 6 voices nothing would be dropped.
2. **Bass plus upper-structure or full 13#11** (root, 3, b7, 9, #11, 13) needs 6.

Raising the limit to 6 costs:
- `ChordDefinition::semitone[5]`, `ChordEngine::kVoicesPerKey`, `HeldKey::notes`, `MidiBatch::events[10]` (becomes 12) in `D:\000 software projects\MPK225 OpenKlave\include\ChordEngine.h`. RAM of the engine goes from about 1.0 KB to about 1.15 KB, still under its 2 KB `static_assert`.
- `VoicedChord::notes[5]`, the 6x6 movement table, `finish()`'s `count > 5` check and the 5-tone "drop the fifth" rule in `D:\000 software projects\MPK225 OpenKlave\include\VoicingPlanner.h`. The Smooth search grows only slightly (one more rotation).
- `addBass()`, and the embedded pipeline's FIFO reservation (`2 * kVoicesPerKey` in `D:\000 software projects\MPK225 OpenKlave\include\MpkMidiPipeline.h`).
- Every test that checks 5-note results.
- The embedded firmware path shares `ChordEngine.h`, so the change also changes the firmware build. Since replacement firmware is on hold (only the Akai updater counts as recovery), the cleanest way is a compile-time constant (5 for firmware, 6 for the PC) rather than a hard change.

Verdict: worth doing only together with rootless/upper-structure voicing styles or if BASS is used a lot with 9ths and 13ths. Not needed for the new chord types.

## 3. Voicing review

`D:\000 software projects\MPK225 OpenKlave\include\VoicingPlanner.h` already separates "which chord" from "how it is stacked": the VOICING picker is independent of the chord type, which is the right design. Current styles:
- **Close:** bass, then the other notes packed into the octave above it.
- **Open:** Close with the lowest upper note raised an octave.
- **Wide:** bass, then the Close upper part an octave higher.
- **Smooth (default):** bass fixed on the played note; the upper part's inversion and octave are chosen for the least total movement from the previous chord (a proper voice-leading cost with no voice crossing, 12 semitones per added or dropped voice), ties broken by the smallest span. In FREE mode with root bass it uses the older planner that also allows inversions in the bass.

Register: the voicing must fit from an octave below the played key to 28 semitones above it, so chords follow the hand and cannot drift. If nothing fits, a single note is played and counted as a fallback.

Bass handling: in SMART the played key is always the lowest note (slash chords included); a foreign bass on a 5-tone chord drops the fifth. This is musically sound.

Weak points:
1. **Close packs tensions right above the bass.** A C9#11 in Close becomes C D E F# Bb: a whole-tone cluster at the bottom, muddy in a low register. A C13 becomes C D E A Bb. Jazz practice puts 9, 11 and 13 above the 3rd and 7th. A simple rule "tensions go at least a 7th above the bass" would fix Close and Smooth without new styles.
2. **Stacked shapes lose their stacking.** Quartal (C F Bb Eb) in Close becomes C Eb F Bb, which is no longer fourths; only Open and the FREE Smooth path keep the fourths. The "5" chord is fine.
3. **Missing styles** that would each be a real choice, not a chord type:
   - **Drop-2** (second voice from the top of a close 4-note voicing dropped an octave) and **Drop-3**: the standard guitar and big-band sound; easy rules on top of the Close result.
   - **Rootless** (A and B forms: 3-5-7-9 / 7-9-3-5 with 13 for the 5 on dominants): the jazz piano left hand. Natural pair with BASS or with a separate bass part in Renoise.
   - **Spread** (root low, 3rd and 7th in the middle, tensions on top): the "pad" sound.
   - **Fourths / so-what**: stack the chord's notes in fourths where possible.
   Each costs one enum value, one branch in `arrange()`, a word in `kVoicingWords` and the GUI picker, and tests. Rootless needs the voice-leading cost to accept the bass being absent.
4. **All voices get the same velocity.** No top-note accent or softer inner voices.

## 4. Tuning (.scl / .tun): recommendation is no

The app outputs plain 12-note MIDI note numbers to a loopMIDI port. MIDI note numbers carry no tuning; the synth decides what pitch a note number plays. So microtuning belongs in the instrument:
- **Renoise 3.5 (released July 2025) supports Scala .scl tuning files natively** as part of an instrument's own tuning settings, saved with the instrument or song, and its sample-based instruments can also follow an MTS-ESP tuning master (for example the free MTS-ESP Mini). The release notes mention neither .tun nor .kbm keyboard-mapping files, and describe the MTS-ESP part for sample-based instruments only, not plugin instruments. Sources: [Renoise 3.5 and Redux 1.4 released (Renoise forum)](https://forum.renoise.com/t/renoise-3-5-and-redux-1-4-released/76590), [KVR news, 8 July 2025](https://www.kvraudio.com/news/renoise-3-5-and-redux-1-4-released-64280). Older Renoise versions needed a community tool ("scl to xrni", [renoise.com/tools/scl-to-xrni](https://renoise.com/tools/scl-to-xrni)) that rewrites an instrument's sample tuning.
- Many plugin synths load .scl/.kbm or .tun themselves, so a tuned song works whatever plays the notes.
- The app could only retune notes itself by sending MIDI Tuning Standard SysEx or per-note pitch bend (MPE, one channel per voice). Both need support in the receiving synth, MPE would need the whole output path changed to multi-channel, and Renoise's own tuning makes them unnecessary.

So importing .scl/.tun into this app would add work and no sound. The one real use is choosing **which pitch classes count as "in key"**: a **custom scale** (tick any of the 12 notes) for scales the app does not list (Hungarian minor, whole-tone, diminished/octatonic, blues, Japanese pentatonics). That is a small feature inside `D:\000 software projects\MPK225 OpenKlave\include\SmartHarmony.h` (scale masks are already plain 12-bit masks), the .ini and the SCALE picker. Reading a 12-note .scl just to get that mask is not worth the parser.

Open question for the user: which Renoise version is in use (3.5 or later has the built-in Scala support)?

## 5. Harmony Improvisator ideas

From `D:\000 software projects\MPK225 OpenKlave\docs\SMART_CHORDS_IDEAS_FROM_HARMONY_IMPROVISATOR.md`:

Adopted (all visible in the current list):
1. Roman numeral for every chord, measured from the home note (I, ii, V7/vi, subV7/V, bVII).
2. Chords built on the played note come first, the rest after.
3. A short plain-word purpose per chord ("home", "tension, leads home", "points to vi", "borrowed colour").
4. A separate Bass group of chords that keep the played note lowest (inversions, slash chords).
5. Fixed, predictable list order with the default marked, so the knob always walks the same path.

Still open (also the three tasks of the parked brief `D:\000 software projects\MPK225 OpenKlave\.handoffs\parked\2026-11-21-1500-smart-chords-followups.md`):
1. **Leading chords aimed at a chosen target** ("lead to vi" gives V7/vi, subV7/vi, vii°7/vi as a set). The spice table already builds secondary dominants, tritone substitutes and passing diminished chords for every major/minor degree; what is missing is a target picker that filters and orders them for one target. Medium size, low risk.
2. **Follow the scale from what is played.** Useful when jamming over unknown material, risky live (a wrong guess changes every key). Only with a clear off-by-default switch, the guess shown on the status line, and one click to accept. Medium size, medium-high risk.
3. **Progression timeline** (record the chosen chords in order and step through them). Large. Renoise's pattern editor and phrases already do most of this; not worth it unless the user asks for it.

## 6. Ranked improvements

Ranked by benefit for the effort. Size: small (a day or less), medium (a few days), large (a week or more).

1. **Add the missing jazz chord types** (the batch in section 2, plus a true maj7#11). Benefit: high for jazz and neo-soul, closes the gaps the user asked about. Size: small to medium. Risk: low (append to enum; names in .ini stay valid); watch `qualityOf()` for m11b5. Files: `D:\000 software projects\MPK225 OpenKlave\include\ChordEngine.h`, `D:\000 software projects\MPK225 OpenKlave\include\ChordFamilies.h`, `D:\000 software projects\MPK225 OpenKlave\include\SmartChordMap.h`, `D:\000 software projects\MPK225 OpenKlave\include\ChordFunctionLabel.h`, tests.
2. **Better voicings: tensions-on-top rule for Close/Smooth, then Drop-2 and Rootless styles.** Benefit: high; the chords will sound like jazz voicings instead of clusters. Size: medium. Risk: medium (changes the sound of existing settings; keep the old Close available or make the rule part of new styles only). Files: `D:\000 software projects\MPK225 OpenKlave\include\VoicingPlanner.h`, `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h` (voicing words), `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`, `D:\000 software projects\MPK225 OpenKlave\tests\test_voicing_styles.cpp`.
3. **Show the notes being sent** (for example "C3 E3 Bb3 D4" on the LAST line or under the chord name). Benefit: high for learning, checking voicings and debugging Renoise. Size: small. Risk: very low. Files: `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h` (`play()` log line), `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`.
4. **Named presets per song** (save / load a set: key, scale, colour, range, voicing, per-note choices). Benefit: high; one preset per Renoise song. Size: small to medium, since `saveIni()`/`loadIni()` already exist. Risk: low. Files: `D:\000 software projects\MPK225 OpenKlave\tools\mpk225_chords_app_win.cpp`, `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`, `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h`.
5. **Leading chords aimed at a target** (open Harmony Improvisator idea 1). Benefit: medium-high for writing progressions. Size: medium. Risk: low. Files: `D:\000 software projects\MPK225 OpenKlave\include\SmartChordMap.h`, `D:\000 software projects\MPK225 OpenKlave\include\ChordFunctionLabel.h`, `D:\000 software projects\MPK225 OpenKlave\include\ChordsGuiModel.h`, `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`.
6. **Learn more knobs** (COLOUR/FAMILY, VOICING, SCALE). The router already handles four knobs; the window only ever assigns the chord knob. Benefit: medium (hands stay on the keyboard). Size: small. Risk: low, but each learned knob is taken away from Renoise. Files: `D:\000 software projects\MPK225 OpenKlave\include\ChordsGuiModel.h` (`KnobLearn`), `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`, `D:\000 software projects\MPK225 OpenKlave\tools\mpk225_chords_app_win.cpp`.
7. **Custom scale** (tick any of the 12 notes). Benefit: medium; covers every scale the list lacks and is the only sensible "tuning" feature. Size: small to medium. Risk: low; the spice rules assume a major-or-minor-like scale and should be off or simplified for unusual masks. Files: `D:\000 software projects\MPK225 OpenKlave\include\SmartHarmony.h`, `D:\000 software projects\MPK225 OpenKlave\include\SmartChordMap.h`, `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h`, `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`.
8. **Velocity shaping per voice** (top note a little louder, inner voices softer, optional small random variation). Benefit: medium, makes pads and pianos sound less mechanical. Size: small. Risk: low. Files: `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h` (`emitBatch()`), `D:\000 software projects\MPK225 OpenKlave\include\ChordEngine.h` (`noteOnVoicing()` takes one velocity today).
9. **Strum options** (down / up / alternate, speed setting). Benefit: medium for guitar-like parts. Size: small. Risk: low. Files: `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h`, `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`.
10. **Undo for the last chord choice.** Turning the knob overwrites the note's saved choice at once; one-level undo (or "back to what it was before this knob turn") would help. Benefit: low-medium. Size: small. Risk: low. Files: `D:\000 software projects\MPK225 OpenKlave\include\SmartChordMap.h` or `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h`, GUI button.
11. **Raise the voice limit to 6** (section 2). Benefit: medium only with BASS on rich chords or with upper-structure voicings. Size: medium. Risk: medium (shared with the firmware code; many tests). Do it after item 2, behind a compile-time constant.
12. **Follow the scale automatically** (open idea 2). Benefit: medium for jamming. Size: medium. Risk: high live. Only off by default with a visible guess and one-click accept.
13. **Arpeggiator synced to MIDI clock.** Large (clock following, patterns, timing). Not worth it: Renoise phrases and its own arpeggio tools do this better inside the song.
14. **Progression timeline** (open idea 3). Large. Not worth it now; Renoise patterns cover it.
15. **Chord history list** (last N chords played, click to reuse). Small, but low value next to presets and the note tiles. Not worth it unless asked.
16. **.scl / .tun import, MTS SysEx or MPE output.** Not worth it (section 4).

## Small findings for the code side (not fixed here)

- The BASS tooltip says "Add the root an octave below", but the code doubles the lowest note, which on slash chords and inversions is not the root (`D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`, `controlHelp`). The behaviour is reasonable; the wording is not.
- The hidden FIXED mode can be set from the .ini (`mode=fixed`) but the window shows it as SMART (`modeIndex()` in `D:\000 software projects\MPK225 OpenKlave\include\ChordsGuiModel.h` treats anything not FREE as SMART). Either expose it or map it to SMART on load.
- `maj7#11` contains the 9th (see section 2). Fixed in 95d18bd: now maj9#11, plus a true maj7#11.
