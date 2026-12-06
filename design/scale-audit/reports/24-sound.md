# 24 What the presets sound like (M98)

KEY=C, keys C4 to B4 (MIDI 60-71) pressed in order C D E F G A B, worked out by hand from SmartChordMap.h, VoicingPlanner.h and PcChordRouter.h play() (lines 698-774). C3 = 48.

## 1. Verdict
At the C4 octave, none of the ten presets has a muddy or clashing voicing. But Hijaz and the other Phrygian presets without range=in-key play C major's chords on four white keys, and nothing stops muddy chords lower down.

## 2. SERIOUS
**S1. Hijaz plays C major's chords on its white keys.** D:\000 software projects\MPK225 OpenKlave\tools\presets\BuiltinPresetGenerator.h line 365 has no range=in-key, so the default (In key + chromatic) applies. The off-scale keys borrow from parallel major (SmartChordMap.h lines 188-197): D = 50 62 65 69 (D minor), E = 52 64 67 71 (E minor), A = 57 69 72 76 (A minor), B = 59 71 74 77 (B diminished). Hijaz on C is 0 1 4 5 7 8 10, so D, A and B natural (2, 9, 11) are foreign, and three of those four chords are not Hijaz chords. Sources: https://www.maqamworld.com/en/maqam/hijaz.php; https://en.wikipedia.org/wiki/Phrygian_dominant_scale. The same default applies on lines 359, 378, 379 and 388-393. **Fix:** set range=in-key, as Rast, Bayati and Saba do (lines 368-376), together with the 0 1 4 5 7 8 10 mask from report 20. Without that mask, in-key sends the E key to E flat major.

## 3. MINOR
1. **No lower limit.** PcChordRouter.h lines 729-730 set low = t-12, and addBass (lines 179-191) adds a note a further octave down. Gospel major 7ths, close, key C2 = 24 36 40 43 47: a major third at 36-40. Sweetwater, "Low Interval Limit" (https://www.sweetwater.com/insync/low-interval-limit/), puts the lowest clear major third at MIDI 47-51. Robin Hoffmann (https://www.robin-hoffmann.com/dfsb/low-interval-limits) agrees with the idea but gives no numbers in the text, so the figures are one source only. **Fix:** with Close or Smooth, when the second note is below 48, raise the upper part an octave and keep the bass.
2. **Root played three times, third once.** In Open triads the bass is doubled on top, and then BASS adds a third copy: Kalyan D = 50 62 69 78 86 (three Ds, one F sharp), Tizita D = 50 62 69 79 86. **Fix:** in addBass, drop the copy at bass+24 when one exists, as it already does for five-note chords.
3. **Open turns quartal chords into fourth, seventh, fifth.** Japanese In G = 67 72 82 89 (steps of 5, 10 and 7 semitones) and Tizita E = 52 64 69 79 86. The fourths are only stacked under Close. Wikipedia "Quartal and quintal harmony" (one source only). **Fix:** voice quartal chords as Close stacks raised as a block.

## 4. Checked, correct
- Kalyan: C 48 60 67 72, D 50 62 69 78 86, E and F 52 64 71 79 88, G 55 67 74 83 91, A 57 69 76 84 93, B 59 71 78 86 95. This confirms report 10 (Sa-Pa on C only) and report 11 (D major's fifth is 680.45 cents).
- Mi sheberakh: C 48 60 75 79 82, D7 50 62 78 81 84, F7 53 65 81 84 87. The gaps are 13-16 semitones, nothing muddy.
- Japanese In: E plays E flat major (63 70 79 87) and B plays B flat minor (70 77 85 94), as report 13 says.
- Tizita: C 48 60 64 74 79, D 50 62 69 79 86, G 55 67 74 84 91, A 57 69 76 84 93, B (moved to C) 60 72 76 86 91. Every note is in C D E G A.
- Slendro-like: the same shapes without the bass (C 60 67 76 84), five notes only.
- Celtic Dorian, wide: C 48 60 75 79, D 50 62 77 81, E (moved to E flat) 51 63 79 82, F 53 65 81 84, G 55 67 82 86, A 57 69 84 87 (diminished), B (moved to B flat) 58 70 86 89.
- Gospel major 7ths, close: 48 60 64 67 71 up to 59 71 74 77 81. The thirds start at 60.
- Bossa major 9ths (rootless, depends on the order played): C 48 59 62 64 67, D 50 60 64 65 69, E 52 62 67 71, F 53 64 67 69 72, G13 55 65 69 71 76, A 57 67 71 72 76, B 59 69 74 77. The root bass sits 7-11 semitones below the chord.
- Ison-like: D minor 50 62 77 81 and A diminished 57 69 84 87, as report 15 S2 says.
- finish() rejects repeated MIDI numbers, so no note sounds twice at the same pitch.
