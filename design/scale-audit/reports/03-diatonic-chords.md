# 03 Diatonic chords (auditor 3)

**Verdict:** SMART builds the right triad and seventh on every step of all nine 7-note scales; the faults are in the names and labels shown.

Sources used throughout: [S1] teoria.com seventh chords by degree for major, natural, harmonic and melodic minor, https://www.teoria.com/en/reference/s/7th-degree.php ; [S2] Wikipedia, Harmonic minor scale (table i, ii°, III+, iv, V, VI, vii°; sevenths i(maj7), iiø7, III+maj7, iv7, V7, VImaj7, vii°7), https://en.wikipedia.org/wiki/Harmonic_minor_scale ; [S3] Wikipedia, Jazz minor scale (i(maj7), ii7, III+maj7, IV7, V7, viø7, viiø7), https://en.wikipedia.org/wiki/Jazz_minor_scale ; [S4] learnjazzstandards.com, Harmonize minor scales with 7th chords (Cm(maj7), Ebmaj7(#5), G7, Bdim7 in C harmonic minor).

## SERIOUS

1. **Chord names in sharp keys are spelled with flats.** `include\SmartChordDisplay.h:13-15` has one fixed name per pitch (C# Eb F# Ab Bb). `formatChordName` (lines 127 and 130) uses it in every key. So in E major the iii chord shows "Abm" instead of G#m, and vii shows "Ebm7b5" instead of D#m7b5. In A harmonic minor, vii°7 shows "Abdim7" instead of G#dim7. In A melodic minor, vii shows "Abm7b5". In B major and F# major, A#m shows as "Bbm" and E# as "F". A player reads these as wrong chords. Evidence: Wikipedia E major (G# minor, D# diminished), https://en.wikipedia.org/wiki/E_major ; Wikipedia A minor (raised 7th written G#), https://en.wikipedia.org/wiki/A_minor ; Mount, *Fundamentals, Function and Form*, ch. 6 (each letter used once), https://milnepublishing.geneseo.edu/fundamentals-function-form/chapter/6-major-scales-2/ . **Fix:** spell each scale step from the tonic's letter (one letter per step). Name each chord root by its scale step, and name off-scale notes by the key's direction.

2. **Locrian's own chord on step 5 is labelled "#IV (raised fourth)" and listed as Chromatic.** `include\ChordFunctionLabel.h:64-65` (interval 6 is always "#IV"), line 112, and lines 145-151 (`raisedFourthMajor` / `listedKind`). In C Locrian, Gb-Bb-Db (6, 10, 1) and Gbmaj7 are in the scale. They are its V chord on the lowered fifth, but they are moved out of MAIN with a false claim. Evidence: Wikipedia Locrian mode (B Locrian: Bdim C Dm Em **F** G Am, degree 5 is the diminished fifth), https://en.wikipedia.org/wiki/Locrian_mode ; [S1] and the major-scale rotation (Locrian is major started on step 7, so its step-5 chord is major IV of the parent major key). **Fix:** apply Q208 only when the chord does not fit the scale (`!SmartChordMap::fits(c.mask, scaleMask(s))`). Write the numeral "bV" when the scale has step 6 but not step 7. Add a Locrian test next to `tests\test_pc_chord_router.cpp:744`.

## MINOR

1. `ChordFunctionLabel.h:107`: the diatonic bII of Phrygian and Locrian is called "Neapolitan", but a Neapolitan is a chromatic chord in major or minor. Wikipedia, Neapolitan chord. One source only.
2. `include\HelpText.h:185`: the leading-tone chord's "top note is one key below the tonic". It is the root (bottom note). Wikipedia, Leading-tone chord; [S1] (vii).
3. `HelpText.h:162-164` explains capitals and ° only. Harmonic and melodic minor show "+" (bIII+) and "ø" (iiø7, viø7), and neither is explained.
4. In harmonic minor, MAIN also lists enharmonic look-alikes that are not chords of the scale. For example, in C harmonic minor it lists "Abm" (Ab-B-Eb) and "Fdim" (F-Ab-B), because the fit test compares pitch classes only (`SmartChordMap.h:274-277`). The defaults are unaffected. Fix: keep a root-position Root entry only when its third and fifth are scale steps 3 and 5 above it, or list such entries under BASS.
5. No test checks the per-step chords of the modes, harmonic minor or melodic minor. `tests\test_smart_chord_map.cpp:102-130` covers C major only. Add tables for all nine scales.

## Checked and correct

- The masks at `SmartHarmony.h:19-27` match the listed semitones for all nine scales.
- Triad defaults (first fit of maj, min, dim, aug at `SmartChordMap.h:99`) equal the stacked-thirds triad on every step of all nine scales, computed independently.
- The 7ths defaults equal the stacked seventh on every step. Harmonic minor: mMaj7, m7b5, maj7#5, m7, 7, maj7, dim7 [S1][S2][S4]. Melodic minor: mMaj7, m7, maj7#5, 7, 7, m7b5, m7b5 [S1][S3]. Major and the modes rotate correctly [S1].
- Augmented III appears in both minors, as a triad and as maj7#5. dim7 appears only on harmonic minor vii. m7b5 appears where expected.
- Interval spellings in `ChordEngine.h:38-49` for maj, min, aug, dim, maj7, m7, 7, m7b5, dim7 and mMaj7 are correct. So is maj7#5 at line 75.
- 9ths defaults are sensible: harmonic minor V gives 7b9, i gives mMaj9, melodic minor vi gives m9b5, and where no 9 fits it falls back to the 7th.
- Numerals for both minors are correct relative to major: i(maj7), iiø7, bIII+, bIIImaj7#5, iv7, V7, bVImaj7, vii°7, IV7, viø7, viiø7.
