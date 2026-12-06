# 05 Out-of-scale keys (M98)

Home note C. Checked by running the logic of include\SmartChordMap.h (build, effectiveKey, spiceTable, defaultIndex, leadChords) for all 12 scales, 4 colours, 3 RANGE settings.

## 1. Verdict
No key is ever silent, but "In key + chromatic" breaks its own description in 7 of 12 scales, and the "BOR" label promises a limit the device never applies.

## 2. SERIOUS

**S1. Off-scale keys play a bare fallback, not "passing and borrowed".** include\SmartChordMap.h build() (fallback dim7 + dominant 7 on the pressed key) vs tools\presets\BuiltinPresetGenerator.h line 151. Default chord on semitone 8 in Dorian (Abdim7), 6 in Phrygian, 10 in harmonic minor, 8 and 10 in melodic minor, 6 in both pentatonics, 8 in minor pentatonic: a diminished 7th that leads to no scale chord. Cause: spiceTable() borrows from parallel major for every scale without semitone 4, so Dorian never gets the chord on semitone 8 (major chord 8-0-3). Evidence: code above; describe() line 151; mixture is defined as borrowing from the parallel mode (https://intmus.github.io/inttheory/17-mode-mixture/a1-ex-intromodemix.html, https://milnepublishing.geneseo.edu/fundamentals-function-form/chapter/29-mixture/). Applying this to modes such as Dorian: one source only. Fix: borrow from the nearest of major/natural minor that differs from the scale, not only by semitone 4; add a "Passing" tag to the fallback or change the text.

**S2. "Borrowed" plays chords with up to 4 notes outside the scale.** include\SmartHarmony.h lines 35-37 define Borrowed as "root in scale and at most two out-of-scale notes"; include\EmbeddedSmartChordController.h lines 93-105 map RANGE "In key + chromatic" onto that filter and include\SmartChordDisplay.h lines 20-21 show it as "BOR". The device never applies the limit. Locrian semitone 4: Em7, 4 notes outside. Phrygian semitone 4: Em7, 3 outside. Lydian semitone 5: Fm7, 3 outside (lush Fm11, 4). Major semitone 8, 9ths: Abmaj9, 3 outside. Every one has its root off the scale. Evidence: the two files quoted; simulation output. Fix: either cap spice chords at two out-of-scale notes (thin to a triad) or stop calling RANGE "BOR"/Borrowed and fix the SmartHarmony.h comment.

## 3. MINOR

1. BuiltinPresetGenerator.h line 152: the else branch says "Every chord type is offered on every key" for any range not "in-key"/"spice". PcChordRouter.h line 85 now writes "chromatic", so a preset using that word gets the wrong text. Fix: match "chromatic" too.
2. "In key" with LEAD TO set plays chords outside the scale (major, target 2: A7, Dbdim7/E, Eb7/G). These are leadChords added in build() lines 295-299 for every range. "IN"/Strict says all notes are in the scale. Fix: document it or drop off-scale leads under In key.
3. Under "In key" the off-scale lead keys are snapped away (major, target 1: Db7 on Db cannot be reached). HelpText.h lines 233-237 say every note that can lead offers chords. Fix: skip snapping when the key has lead chords.
4. HelpText.h lines 156 and 159 say "seven notes" and "up to 7"; the pentatonics have 5 and chromatic has 12. Fix: "the notes of the scale".
5. Chromatic scale: all three RANGE settings play the same thing, but all three are still offered. Fix: grey RANGE out or say so in help.

## 4. Checked, correct
- kScaleMasks for all 12 scales match their names.
- In key snaps to the nearest scale key, and a tie goes down, as SMART_CHORDS_UX_DESIGN.md lines 127-128 say.
- Pentatonic snapping is consistent (major pentatonic F and Ab go to E and G).
- Scale keys default to the chord native to the scale in every colour.
- Secondary dominant slash basses are correct (A7/Db, D7/F#, G7/B).
- Harmonic and natural minor Neapolitan: Db major/Dbmaj7.
- No key plays nothing in any scale or range.
- SmartHarmony evaluate() matches its own comment (test only; not used on the device).
- LEAD TO target is 1-based on both write and read.
