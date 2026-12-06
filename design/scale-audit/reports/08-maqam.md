# 08 Maqam presets

**Verdict:** Rast, Bayati, Kurd and Nahawand are defensible. Saba sounds exactly the same as Bayati, so its diminished fourth is hidden. Hijaz plays F natural against its own F sharp. The shared maqam description wrongly claims quarter tones for three maqams that have none.

## SERIOUS

**S1. Saba is Bayati under another name.** Locations: `tools\presets\BuiltinPresetGenerator.h` lines 371-377, `docs\PRESET_LIBRARY.md` line 140, `tests\test_chords_gui.cpp` lines 3239-3242.
- **What is wrong:** keys a table leaves out stay at 100 cents per step (`Tuning.h` line 36). The Saba entries `3:300` and `4:400` add nothing, because those keys are already at those pitches, and key 5 stays at 500. Both presets therefore tune all 12 keys the same: 0 100 150 300 400 500 600 700 800 900 1000 1100. They also share the same minor scale, the same three-note chords and the same voicing.
- **What a player hears:** the G natural at 500 cents (Bayati's fourth) sounds in the iv, ii-diminished and VII chords. Saba's G flat at 400 cents never sounds, because in-key mode turns key 4 into the nearest scale chord.
- **The doc and the test:** `PRESET_LIBRARY.md` line 140 says the two presets "tune them differently", which is false. The duplicate test skips any pair whose `tuningkeys` text differs, so it never notices.
- **Evidence:** Saba is "Bayati with a flattened fourth" and spans less than a perfect fourth (Wikipedia "Jins", https://en.wikipedia.org/wiki/Jins). Touma's steps are 160, 140 and 95 cents, so the fourth is about 395 (Wikipedia "Arabic maqam", https://en.wikipedia.org/wiki/Arabic_maqam).
- **Fix:**
  - Give Saba chords that use key 4 and avoid key 5. The cleanest way is a Saba scale with keys 0, 2, 3, 4, 7, 8, 10. A smaller step is a chosen chord `4:maj:0` (G flat, B flat, D flat: 400, 800, 1100).
  - Make the test compare the 12 tuned pitches, not the text.
  - Correct line 140.

**S2. Hijaz chords contain F natural.** Location: `BuiltinPresetGenerator.h` line 365.
- **What is wrong:** the Phrygian scale with a major home chord only fixes the chord on key 0. The scale chords on key 3 (F A C) and key 8 (B flat, D, F) still use F natural (key 3). Hijaz's third is F sharp (key 4).
- **Evidence:** jins Hijaz is D, E flat, F sharp, G, with an augmented second (Wikipedia "Jins"). Maqam Hijaz is jins Hijaz on the home note, then Nahawand or Rast on the 4th (https://www.maqamworld.com/en/maqam/hijaz.php). `PRESET_LIBRARY.md` line 160 itself calls Hijaz Phrygian dominant.
- **Fix:** add a Phrygian-dominant scale (keys 0, 1, 4, 5, 7, 8, 10, mask 0x5B3). It would also serve Freygish and Flamenco. Until then, choose chords on keys 4 and 8 that contain F sharp.

**S3. False quarter-tone claim.** Location: `BuiltinPresetGenerator.h` lines 206-207 (the description used by Hijaz, Nahawand and Kurd).
- **What is wrong:** the text says "maqam is melody with quarter tones". Nahawand and Kurd have no quarter tones. Hijaz's lower four notes have none either.
- **Evidence:** maqams without quarter tones, "e.g. Nahawand", can be played on a piano (Wikipedia "Arabic maqam"). Maqam Kurd is jins Kurd plus jins Nahawand (maqamworld kurd.php), which is Phrygian (Wikipedia "Jins").
- **Fix:** "Arabic maqam: melodic, not harmonic, so these chords only suggest it."

## MINOR

1. **Rast's descending B flat is missing.** Rast usually comes down through B flat (1000 cents), not the half-flat B at 1050 (Wikipedia "Rast (Arabic maqam)"; https://maqamlessons.com/analysis/rastpathnahawand.html). Key 10 is outside the major scale, so it cannot be played. Say so in the description.
2. **Saba's upper octave is unstated.** Saba has no true octave: its top note is D flat, at key 11 (1100), not D (https://tuning.ableton.com/arabic-maqam/saba; https://music.arts.uci.edu/abauer/6.2/readings/Maqam_analysis.pdf). Mention it in the description.
3. **Do not adopt Schulter's Hijaz table as it stands.** Section 7 of `.goal\tuning-plan.md` plans to offer it (0 91 362 498). Wikipedia "Jins" says Hijaz's first step is larger than 100 cents, and Ableton says Hijaz's A flat sits above equal temperament. The sources conflict, so 12-equal is the safer choice.
4. **Bayati's second step sits at the top of its range.** At 150 cents, Bayati's second step is as high as the plan's own quoted range (130-157) allows. Ableton's guide says Bayati's E half-flat is lower than Rast's, which is 150 cents above D. The value is defensible, but around 145 would be closer.

## Checked and correct

- **Rast:** 0 200 350 500 700 900 1050. Wikipedia "Jins" gives about 350 for the third. Ableton's guide measures 342-356 for the third and 1056-1061 for the seventh, and its 24-tone set is 350 and 1050.
- **Bayati:** the notes D, E half-flat, F, G, A, B flat, C (jins Bayati plus Nahawand on the 4th) match maqamworld and Wikipedia "Jins".
- **Kurd** as Phrygian: two sources (above).
- **Nahawand** as harmonic minor: this is its rising form, jins Nahawand plus Hijaz on the 5th. The Kurd-on-the-5th form is natural minor (maqamworld nahawand.php).
- **Saba's numbers on their own:** 150, 300 and 400 are within 10 cents of Touma's figures.
- **Size of the tuning nudges:** every one is 50 cents or less, inside the 64-cent limit.
- **Generated file:** `include\BuiltinPresets.h` matches the generator.
