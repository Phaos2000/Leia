# 12 Gamelan (slendro-like, pelog-like)

## 1. Verdict
Pelog as Phrygian holds up. Slendro as major pentatonic is the worst five-note fit 12 keys allow. Two FREE presets play notes outside their own scale. The descriptions stay silent on both points.

## 2. SERIOUS
**S1. Slendro uses the wrong pentatonic.** tools\presets\BuiltinPresetGenerator.h:411-414 sets scale=major-pentatonic (0 2 4 7 9).
- Measured slendro: Sethares, 30+ gamelan average, 0 231 474 717 955. New Grove: 0 257 494 725 969 (both quoted at https://yahootuninggroupsultimatebackup.github.io/tuning/topicId_6358.html). Wikipedia "Slendro" calls the steps roughly equal.
- Key 4 (400) sits 74 cents (Sethares) or 94 cents (New Grove) below slendro's third tone. That is over Leia's 64-cent limit (include\Tuning.h:31), so the slendro table planned in .goal\tuning-plan.md:155 can never be attached to these presets. The plan's own "45 cents" figure (line 128) is for 0 2 5 7 10, not for the scale the presets use.
- 0 2 5 7 10 fits within 45 cents (Sethares) and 57 cents (New Grove).
- Slendro has no interval near 400 cents, yet the presets play C major (0 4 7) and A minor (9 0 4) as their main chords.
- Fix: rename these presets to "Major pentatonic", or play slendro on 0 2 5 7 10. That needs a new scale, or KEY set a whole step below the home note, stated in the description.

**S2. "Pelog-like fifths" plays a note outside its scale.** Line 415: FREE mode with snap moves only the root (include\ChordFamilies.h:103, PcChordRouter.h:1394).
- The 5 chord on key 7 is 7-2-7, and key 2 is in neither Phrygian nor pelog. Udanaram has 140 and 264, nothing near 200 (Alves, citing Surjodiningrat, https://yahootuninggroupsultimatebackup.github.io/tuning/topicId_4064.html).
- Key 7 is pelog tone 5, the home tone of pathet lima.
- Fix: switch to SMART in-key with "5" choices on degrees 0 1 3 5 8 10, or add the out-of-scale note to the description.

**S3. "Gamelan quartal shimmer" is mostly outside its scale.** Line 417: the quartal shape (0 5 10 15) on roots 0, 2 and 7 adds keys 5, 10 and 3. On C the chord is C F Bb Eb: three of its four notes are off the pentatonic. Only roots 4 and 9 fit.
- The description says "moved onto the major pentatonic scale", which is true of the root only.
- Fix: SMART in-key with quartal only on 4 and 9 and sus chords elsewhere, or say so in the description.

## 3. MINOR
- M1. "Slendro-like, white keys" and "Gamelan quartal shimmer" lack "(approx.)", against docs\PRESET_LIBRARY.md:109. Fix: add it.
- M2. Pelog uses all seven tones, mixing pathets. Tone 4 (key 5) is no regular pathet member (Wikipedia "Pelog"; Alves, https://pages.hmc.edu/alves/pleng.html), and tone 7 (key 10) belongs to barang only. Yet both get root chords. Fix: say in the description that pathet nem/lima is 0 1 3 7 8.
- M3. The slendro descriptions say "three-note chords", but the key-4 default is the four-note quartal E A D G (SmartChordMap.h:100). Fix the wording.
- M4. "Shimmer" names the Balinese paired detuning ("Gamelan" pages on Wikipedia and newworldencyclopedia.org). The text says Javanese and nothing is detuned. Fix: rename, or describe it.
- M5. tGamelan (line 214) skips the honest note the raga and maqam texts have. Gamelan's vertical intervals are octaves (gembyang) and kempyung, about a fifth (newworldencyclopedia.org "Gamelan"; Wesleyan bonang entry), not triads. Fix: add "the chords only suggest it". Also: the plan's Udanaram table (largest nudge 40) fits Phrygian and could be attached to S2's preset.

## 4. Checked, correct
- Phrygian mask 0x5AB = 0 1 3 5 7 8 10; major pentatonic 0x295 = 0 2 4 7 9.
- Udanaram 0 140 264 513 678 786 962 rounds to Phrygian, largest nudge 40. A Phrygian-like pelog is also in Wikipedia "Gamelan" (Balinese) and in Erlich's 1 3 1 1 3 in 9-equal (tuning list topicId_31873).
- Pelog pathets nem/lima 1 2 3 5 6 and barang 2 3 5 6 7 (Wikipedia; Alves).
- Snap, the degrees layout wrapping and in-key snapping all behave as their code comments say.
- The generated text in include\BuiltinPresets.h:2383-2444 matches the generator.
