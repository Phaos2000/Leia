# Smart Chords — UX design (v1, 2026-11-20)

Status: design agreed for implementation. Target first: the Windows live bridge
(`tools/mpk225_live_chords_win.cpp`) driven by the **stock** MPK225 over USB MIDI,
because nothing is flashable yet. All musical logic lives in no-heap headers under
`include/` so the same code can later run in firmware and drive the 16x2 LCD.

## Design principles

1. **One key = one chord.** Always. No key ever goes silent or plays a wrong-sounding chord.
2. **Touch and turn.** The CHORD knob edits *the key you last touched*. Hold a key, turn the
   knob, hear each option immediately. Let go: that key remembers its chord.
3. **Turning right = more colour.** Every list is ordered plain → rich, so the direction of
   the knob always means the same thing.
4. **Everything shown, nothing hidden.** One status line always says mode, key/scale, the
   last key's chord and its position in the list (e.g. `E: Em9  3/14`).
5. **Never lost.** One pad resets to sensible defaults; changing key/scale transposes your
   choices instead of destroying them.

## Modes (Pads 1–2)

### SMART (default)
Each of the 12 pitch classes owns a chord. Defaults are the diatonic chord of that degree
at the current COLOUR level (C major, colour 7ths: C=Cmaj7, D=Dm7, E=Em7, F=Fmaj7, G=G7,
A=Am7, B=Bm7b5).

- **Scale keys** offer a wide but harmonic list: every library chord whose **bass is that key**
  and whose voiced notes fit the scale — root-position chords first (triad → 7th → 9th →
  11th/13th → sus/quartal/6ths), then inversions and slash chords (E key in C major:
  Em, Em7, Em9 ..., then C/E, Cmaj7/E, Cmaj9/E, G6/E, Am7/E ...).
- **Off-scale keys (usually the black keys) are "spice", not silence**: they offer the
  standard borrowed and secondary chords that resolve back into the key. Ordered by how
  common they are:
  - borrowed from the parallel minor/major (in C major: Bb = bVII, Ab = bVImaj7, Eb = bIII,
    Fm on F is offered on scale keys as an extra under the borrowed filter)
  - secondary dominants placed by their bass (D7/F# on F#, E7/G# on G#, A7/C# on C#)
  - Neapolitan (Dbmaj7 on Db), tritone substitutes (Db7 on Db → C)
  - diminished passing chords (F#dim7, G#dim7, C#dim7)
- **Range** (setting, default `In key + spice`): `In key only` hides spice; `Anything` lists
  every library chord built on the key (for experiments).

### FREE (chord library)
Classic one-finger chords: every key plays the **same chord shape** transposed to it.
- **CHORD knob** browses shapes inside the current family.
- **FAMILY** (K2 in FREE mode) picks the family:
  Major · Minor · Dominant · Altered dominant · Sus · Diminished/Augmented · Sixths/add9 ·
  Quartal/Power. Families are ordered plain → rich, shapes inside them too.
- Optional **Scale snap** (off by default): keys outside the scale snap to the nearest
  scale note before the shape is applied.

## Controls (stock MPK225, bridge reads CCs/notes; learnable)

| Control | SMART | FREE |
|---|---|---|
| **K1 CHORD** | chord for the last-touched key (relative steps; re-auditions while held) | shape within family |
| **K2 COLOUR / FAMILY** | default richness for keys you have not customised: Triads · 7ths · 9ths · Lush (11/13) | chord family |
| **K3 VOICING** | Close · Open (drop-2) · Wide (spread) · Smooth (auto voice-leading, default) | same |
| **K4 SCALE** | scale/mode (12 modes) | scale for snap |
| Pad 1 / Pad 2 | SMART / FREE | |
| Pad 3 **KEY** (hold) | hold + press a key = set tonic (C..B); release to exit | |
| Pad 4 **RESET** | tap = reset last-touched key; hold 1 s = reset all keys | |
| Pad 5 **BASS** | toggle extra root/bass note an octave below | |
| Pad 6 **LATCH** | chord keeps sounding until the next key | |
| Pad 7 **STRUM** | toggle up-strum (≈15 ms between voices, velocity-scaled) | |
| Pad 8 **PANIC** | all notes off | |

Removed later (Q46): pads are no longer controls in the bridge or the Chords app; they always pass
straight through. The pad rows above are kept as design history.

Knobs are treated as **relative**: the bridge watches direction of change, so a knob at
its end stop still works by turning back, and jumps never skip options. Pads/CC numbers are
learned once (`--learn`) and saved, because they depend on the Akai preset.

**Layout option** (`--layout degrees`): white keys play the 7 scale degrees in order
(C key = I, D = II ... B = VII) whatever the tonic, black keys play spice. For players who
want "always in key" fingering. Default is `chromatic` (the key you press is the bass).

## Display

Bridge console keeps a single redrawn status line plus a one-line event log:

```
SMART  C Major  7ths  Smooth        E: Em9 (3/14)   [BASS] [LATCH]
```

Firmware-ready 16x2 layout (same formatter header):

```
E  Em9      3/14
C MAJ SMART  7th
```

## State and memory

- Per-key choices are stored **relative to the tonic** (degree + candidate id), so changing
  key transposes them; changing scale keeps a choice if it still fits, otherwise falls back
  to that key's default and the status line says so.
- The bridge saves state (mode, tonic, scale, colour, voicing, range, per-key choices,
  learned controls) to `mpk225-chords.ini` beside the executable and reloads it.
- Velocity of the pressed key applies to all voices; note-offs use the existing note
  ownership (shared notes never cut early).

## Engineering notes

- New no-heap header(s), e.g. `include/SmartChordMap.h` (candidate lists per key, defaults,
  spice table, per-key selection, colour/range) and `include/ChordFamilies.h` (FREE-mode
  grouping/order of the 49 shapes). Extend `VoicingPlanner` for a forced bass note (slash
  chords) and the four voicing styles.
- `EmbeddedSmartChordController` should call the same map so firmware and bridge agree.
- Tests: every candidate on a scale key fits the scale (in-key range); every key in every
  tonic × scale has ≥1 candidate; defaults equal the diatonic chord; spice lists are
  non-empty for off-scale keys; transposition of stored choices; voicing styles produce
  ascending, in-range notes; FREE families cover all 49 shapes exactly once.
- Musical honesty: candidates are rule-based (scale fit + a curated borrowed/secondary
  table), not context inference. Say so in the README.

## Implementation notes and deviations (2026-11-20)

What was built differs from the plan above in these places:

- **Slash chords** in a key's list are ordered by what the pressed key is in the chord
  (root first, then third, fifth, seventh). When two chords have the same notes, the first
  spelling is kept (C6/E is listed, Am7/E is dropped).
- **Colour "9ths"** leaves out m7b9. The Neapolitan chord is a plain triad at Triads colour
  (it showed as C#maj7 at 9ths). When an off-scale key has no spice chord in the table,
  a dim7 or dominant 7 on that key is offered so the key still plays a chord.
- **"In key" range on an off-scale key** uses the list of the nearest scale key (a tie goes
  to the lower one), instead of playing nothing.
- **Default range** is "In key + spice" (was Strict in the old bridge). The firmware's old
  Strict/Borrowed/Any filter is mapped onto the three ranges.
- **Single-note fallback** happens only when no voicing fits the MIDI range (for example
  key 127), never because a key is off-scale.
- **Knobs** move one step per CC message, which suits absolute knobs. Relative encoders that
  send 1/127 are not handled yet. Knobs do nothing until their CC numbers are learned
  (`--learn`) or given (`--knob-cc`), because the stock preset numbers are unconfirmed.
- **Pads and keys on the same channel**: a pad note always wins; it is never chorded.
- **RESET**: hold fires at 1 second (timed, not on release). In FREE, tap resets the shape
  to the first one; hold resets the family to Major and the shape to the first one.
- **FIXED** mode ignores the degrees layout and the voicing style.
- **The ini** is written when the bridge stops (and by `--learn`), not on every change.
- **Not confirmed on hardware**: pad notes 36-43 on channel 10 and the knob CC numbers.
  A read-only `--monitor` run on the plugged-in MPK225 received no messages because
  nothing was played during it.
- Example: `--candidates E --tonic C --scale major` at 7ths lists 21 chords with Em7 as the
  default (2/21). C# at 9ths defaults to A7/C#.
