# 15 Byzantine and Flamenco presets

## 1. Verdict
Flamenco is right today; both Byzantine presets miss their defining sound, and the planned "Phrygian dominant" change would break the Andalusian cadence.

## 2. SERIOUS
**S1. Byzantine chromatic plays the wrong 3rd and 7th.** BuiltinPresetGenerator.h line 359 (BuiltinPresets.h line 1944): Phrygian scale (0 1 3 5 7 8 10) and a dominant 7th on home (0 4 7 10). On D, plagal second mode (hard chromatic) is D Eb F# G A Bb C# D, which is 0 1 4 5 7 8 11. Second mode (soft chromatic) on C is C Db E F G Ab B C, which has the same shape. So both chromatic kinds have a major 3rd (4) and a major 7th (11). The preset keeps 3 and 10 on every chord except the home chord, and its home chord adds 10 (C natural on D), which neither mode has. The defining step, Eb to F# (1 to 4, about 333 cents), appears only inside the home chord.
Sources: Wikipedia "Neobyzantine Octoechos" (https://en.wikipedia.org/wiki/Neobyzantine_Octoechos); David Melling, *Reading Psalmodia* (https://www.scribd.com/doc/275736137/Reading-Psalmodia-David-Melling; I saw only a search snippet, which gives D Eb F# G A Bb C# D with steps 6 20 4 12 6 20 4 in moria).
Fix: home choice `0:maj:0` instead of `0:7:0`; add `4:m:0` (F# A C#) and `5:m:0`; set range=in-key so keys 3 and 10 do not play F or C-natural chords. Later, use the double harmonic scale (.goal\preset-audit.md line 43). Tuning, one source only (search snippet): 0 100 433 500 700 800 1133. Both nudges are +33 cents, which fits under 64.

**S2. "Ison-like fifths" has no ison.** Line 356 (BuiltinPresets.h line 1914): a fifth on keys 0, 3, 5, 7 and 10 moves with the melody, and the low bass follows each chord's root. That is parallel organum, the same as "Organum fifths, Dorian" (FREE quartal shape 0 is the "5" chord). An ison is one held note on the mode's base note, below the melody. A fifth appears only as a quieter second ison. Keys 2 and 9 have no chosen chord, so they play E minor and B diminished (on D), which is not drone-like.
Sources: Wikipedia "Ison (music)" (https://en.wikipedia.org/wiki/Ison_(music)); Teodorescu-Ciocănea and Crotty, "Spectral examination of Byzantine Chant archetype", JISOCM 1 (2014), "a simple bass drone called Ison" (https://journal.fi/jisocm/article/view/87616).
Fix: give every key a chord that contains the home note, so the home note sounds throughout. A choice can only move the root against the key's own bass (SmartChordMap.h lines 54 and 425), so a fixed bass note under every key cannot be written. Otherwise rename it to "Byzantine first mode, fifths" and drop "ison".

**S3. The planned "exact" Phrygian dominant would break the Andalusian cadence.** .goal\m75\BUILD_SPEC.md line 25 and .goal\preset-audit.md lines 51-52 plan this. Am G F E needs a G-natural major chord (key 3). Phrygian dominant on E (0 1 4 5 7 8 10) has no G natural. The flamenco mode uses G# over the home chord and in the melody, and G natural in the other chords.
Sources: Wikipedia "Andalusian cadence" (https://en.wikipedia.org/wiki/Andalusian_cadence) and "Flamenco mode" (https://en.wikipedia.org/wiki/Flamenco_mode), which describes G# in the melody against G natural in the harmony; Peter Manuel, "Evolution and Structure in Flamenco Harmony", *Current Musicology* 42 (1988) 46-57, with Am G F E and E as home (https://academiccommons.columbia.edu/doi/10.7916/D88051HJ).
Fix: keep Phrygian plus a major home chord for all four Flamenco presets, and strike them from the BUILD_SPEC "exact" list.

## 3. MINOR
- M1. Line 392: the name "Phrygian dominant 7ths" is wrong, because the scale is Phrygian with E7 only on home. Rename it to "Flamenco 7ths, E7 home". Same sources as S3.
- M2. Line 393: target=4 makes passing chords lead to Am, so E7b9 sounds like the dominant of A minor. In the flamenco reading E is home ("the fourth chord itself is the tonic", Andalusian cadence article). Use target=1. Same sources as S3.
- M3. .goal\tuning-plan.md line 124: the soft-diatonic row 0 200 367 500 ... is counted from Ni (C), but the Dorian Ison preset is first mode, which is on Pa (D). From Pa, first mode starts small 2nd, minor 3rd. Sources: base note D, from "Ison (music)" and "Neobyzantine Octoechos". The moria are one source only.

## 4. Checked and correct
- The Phrygian mask 0x5AB is 0 1 3 5 7 8 10 (SmartHarmony.h line 21).
- Both Andalusian presets play Am, G, F, E on keys 5, 3, 1, 0, with the home chord chosen major (BuiltinPresets.h lines 2156-2197).
- E7b9 is E G# B D F: the b9 is the Phrygian F (ChordEngine.h line 53).
- In 7ths and 9ths, the other Flamenco chords (Fmaj7, G7, Am7, Cmaj7, Dm7) fit flamenco practice.
- Dorian is a fair 12-key stand-in for first mode on D.
- Both Byzantine descriptions say "approximated"; the Flamenco text "Phrygian mode with a major chord on the home note" is accurate.
