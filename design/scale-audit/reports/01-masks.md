# 01 - Scale masks (auditor 1)

## 1. Verdict
All 12 bit masks are correct and every scale-indexed table has the same order. The only false claim is in the help text, which says every scale has seven notes.

## 2. SERIOUS
**S1. The help says "seven notes, steps 1 to 7". That is false for 3 of the 12 scales.**
- Where: D:\000 software projects\MPK225 OpenKlave\include\HelpText.h line 156 ("SCALE is the set of seven notes the SMART chords are made from") and line 159 ("counted as steps, from 1 on KEY up to 7"). The same sentence is in D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_GUIDE.md line 112.
- What is wrong: Major pentatonic (mask 0x295) and minor pentatonic (mask 0x4A9) have 5 notes. Chromatic (mask 0xFFF) has 12 notes and no steps at all (SmartChordMap.h lines 225-227).
- Evidence: Wikipedia "Pentatonic scale" (C D E G A; A C D E G), https://en.wikipedia.org/wiki/Pentatonic_scale. pianoscales.org (1 2 3 5 6; 1 b3 4 5 b7), https://pianoscales.org/pentatonic.html.
- Fix: change the text to "SCALE is the set of notes (seven in most scales, five in the pentatonics) the SMART chords are made from" and "counted as steps from 1 on KEY (up to 7, or 5 in a pentatonic; CHROMATIC has no steps)". Make the same change in the guide.

## 3. MINOR
**M1. The name "Melodic minor" does not say which form.** In D:\000 software projects\MPK225 OpenKlave\include\SmartChordDisplay.h line 52 the name is "Melodic minor", but the mask 0xAAD is the ascending form only (0,2,3,5,7,9,11). Classical melodic minor uses natural minor (0,2,3,5,7,8,10) on the way down. Wikipedia "Minor scale" (https://en.wikipedia.org/wiki/Minor_scale) and Hutchinson, *Music Theory for the 21st-Century Classroom*, section 3.1 (https://musictheory.pugetsound.edu/mt21c/MinorScales.html) both give the two forms. Wikipedia also says the ascending-only form is the jazz minor. Fix: add one line to the help, "Melodic minor is the rising form (jazz minor)". The name itself can stay.

**M2. Tests pin only 3 of the 12 masks.** In D:\000 software projects\MPK225 OpenKlave\tests\test_smart_harmony.cpp lines 13-15, only major, A natural minor and chromatic are checked against fixed values. Fix: add one assert per mode, checking that `scaleMask(0, mode)` equals the textbook semitone set listed below.

## 4. Checked and correct
I decoded each mask by hand (bit 0 = home note), then checked it against Wikipedia "Mode (music)" (step patterns) and the Youngstown State University "Seven Diatonic Modes" table (https://academics.ysu.edu/percussion/diatonic-modes) for the modes, and against Wikipedia and Hutchinson for the minor scales:
- 0xAB5 major = 0,2,4,5,7,9,11. Correct.
- 0x6AD Dorian = 0,2,3,5,7,9,10. Correct.
- 0x5AB Phrygian = 0,1,3,5,7,8,10. Correct.
- 0xAD5 Lydian = 0,2,4,6,7,9,11. Correct.
- 0x6B5 Mixolydian = 0,2,4,5,7,9,10. Correct.
- 0x5AD natural minor = 0,2,3,5,7,8,10. Correct.
- 0x56B Locrian = 0,1,3,5,6,8,10. Correct.
- 0x9AD harmonic minor = 0,2,3,5,7,8,11. Correct.
- 0xAAD melodic minor (rising form) = 0,2,3,5,7,9,11. Correct.
- 0x295 major pentatonic = 0,2,4,7,9. Correct.
- 0x4A9 minor pentatonic = 0,3,5,7,10. Correct.
- 0xFFF chromatic = all 12 notes.
- Every code comment matches its mask.
- The scale tables use the same enum order and size: ScaleMode, kScaleMasks, kModeShortNames, kScaleLongNames, kScaleWords, and the old copy of kScaleWords in tests\legacy. A static_assert checks the size of each table except the legacy copy.
- Every `scale=` word in BuiltinPresets.h and BuiltinPresetGenerator.h is a valid kScaleWords entry.
- The code that steps or indexes by scale wraps or is bounded correctly: EmbeddedSmartChordController.h lines 71-78, Mpk225PanelControls.h line 224, PcChordRouter.h line 1114, PopupMenuGui.h T_SCALE0, leia_app_win.cpp lines 1188-1194 and 3958, PresetMenu.h subType.
- The SmartChordMap.h line 188 test for a major-sounding scale (bit 4, the major third, is set) picks major, Lydian, Mixolydian and major pentatonic. That is correct.
- The WHITE KEYS layout code (SmartChordMap.h line 339) and the LEAD TO list handle 5-note scales: the list stops at the last step (ChordsGui.h line 1812).
