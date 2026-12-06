# 09 Maqam sources (tuning-plan.md section 6)

**Verdict:** Rast and Saba are supported by their sources; Bayati's 150-cent second is not. Section 6 also misstates what two of its sources say.

## SERIOUS

1. **Bayati second step at 150 cents is higher than every practice source the plan cites.**
   BuiltinPresetGenerator.h line 373 (`2:150`), BuiltinPresets.h line 2028, PRESET_LIBRARY.md line 172, tuning-plan.md line 119 (where the two sources are said to "agree").
   - Schulter, topicId_106300 (the plan's source 2): Marcus "125-145 cents" (Egypt "135-145"), Signell "around 140", Beyhom about 130 in folk style and 155 in classical Lebanese style. The top of the plan's quoted range, 157, is Schulter's own comma model, not a measurement.
   - Abu Shumays, https://tuning.ableton.com/arabic-maqam/maqam-guide: "The E1/2♭ in Bayati tends to be lower than the E1/2♭ in Rast." The code tunes Bayati's E half-flat to exactly Rast's (Rast 350 minus D 200 = 150). His "Bayati G" row gives about 138.
   - Wikipedia "Jins" gives no Bayati number, only that a quarter tone is "conceptually" 50 cents.
   - **Fix:** set `2:140` and cite Marcus, Signell and Abu Shumays. Or keep 150, but label it as the 24-step theory value and change "agree" to "no: practice is 130-145".

## MINOR

1. **tuning-plan.md line 118 says the Ableton guide is "measured".** Its author says "I did not use a measuring device". He tuned the values by ear. Fix: write "tuned by ear (Abu Shumays)".
2. **tuning-plan.md lines 119-120 cite Wikipedia "Jins" as a source of cents for Bayati and Saba.** That page gives spellings only (D E half-flat F G, and D E half-flat F G flat), plus the "conceptually 50 cents" remark. Fix: say "24-step reading of the spelling" so the theory column is not mistaken for a number on the page.
3. **The Hijaz row (line 122) leaves out a disagreement.** Wikipedia "Jins" says Hijaz's D to E flat step is "usually larger than equal-tempered semitones". Schulter's 4-12-6 commas give 91 cents (smaller). She calls it "I often play it", her own practice, not a citation. The code has no Hijaz table, so nothing plays wrong.
4. **The Saba chords use a perfect 4th (key 5, 500 cents), which Saba does not have.** Generator line 377 says so openly. Wikipedia "Arabic maqam" (D E half-flat F G flat) and Abu Shumays ("Saba G: G A1/2♭ B♭ C♭") both spell the 4th diminished. Fix: build the Saba chords on key 4, or say in the description that the 4th is wrong.
5. **Docs and code use different ratios for the thaat flat 7th.** PRESET_LIBRARY.md line 176 lists 16/9 (996 cents). The code (generator line 182) and plan line 127 use 9/5 (1018 cents). This belongs to the raga auditor; flagged only.

## Checked and correct

- Rast 0 200 350 500 700 900 1050: Abu Shumays gives 204, 342-356, 498, 702, 906-911, 1056-1061. Wikipedia gives "near ... 350"; Turkish practice is "e.g. 380". Schulter gives 355-370. All within 11 cents.
- Rast and Saba note sets match maqamworld.com: Rast is jins Rast plus upper Rast on the 5th. Saba is jins Saba plus Hijaz on the 3rd plus Ajam or Nikriz on the 6th. Bayati is jins Bayati plus Nahawand on the 4th, also on maqamworld.com and on Wikipedia "Bayati (maqam)".
- Saba 150 300 400: Touma (via Wikipedia "Arabic maqam") gives 160, 140 and 95, so 0 160 300 395. Abu Shumays' Saba G gives about 0 138 291 390. 150 lies between them.
- Every nudge is at most 50 cents, under the 64-cent limit.
- The generated BuiltinPresets.h lines 2006, 2028 and 2050 match the generator.
- Sikah (one source, no preset): the 24-step reading 0 150 350 550 700 850 1050 checks against the Sikah spelling.
