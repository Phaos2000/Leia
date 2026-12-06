# 02 Scale names (auditor 2)

**Verdict:** the 12 name tables agree with the masks and each other, but preset names, one preset title and HELP mislead musicians in four places.

## SERIOUS

**S1. Preset names read as chord types.** BuiltinPresetGenerator.h lines 231-233 (gridName), 279, 282, 291, 428 make names like "Major 9ths, rootless", "Minor 7ths, drop 2&4", "Gospel major 7ths, close", "Bossa minor 9ths", "Minor triads, wide", "Celtic major triads, wide" (BuiltinPresets.h lines 20, 220, 566, 586, 606, 666, 726, 830, 910, 1012, 1032, 1052, 1212, 1526, 1610, 2587, 2607). The rule is in PRESET_LIBRARY.md lines 62-64. A player reads "major 7ths" as Cmaj7 (0 4 7 11) and "minor 9ths" as Cm9 (0 3 7 10 14). But the preset plays the scale's own chords (in major: Cmaj7, Dm7, Em7, Fmaj7, G7, Am7, Bm7b5). Evidence: Wikipedia "Major seventh chord" and "Minor ninth chord"; musictheory.net lessons 45 and 46 (seventh chord types). Fix: name the scale as a key or with a colon, for example "Minor key: 9ths, rootless" or "Gospel major key, 9ths, drop 2&4" (32 letters). Add the old names to kBuiltinOldNames.

**S2. "Phrygian dominant 7ths" is not Phrygian dominant.** BuiltinPresetGenerator.h line 392, BuiltinPresets.h line 2198, PRESET_LIBRARY.md line 94. Phrygian dominant is 0 1 4 5 7 8 10 (major 3rd). The preset uses scale=phrygian, which is 0 1 3 5 7 8 10, and only the home chord becomes a dominant 7. Its own description says "Phrygian scale". Evidence: Wikipedia "Phrygian dominant scale"; muted.io/phrygian-dominant-scale. Fix: rename it "Phrygian, dominant 7 home" (or similar).

**S3. HELP and the guide say every scale has seven notes.** HelpText.h lines 156-159 ("the set of seven notes … from 1 on KEY up to 7") and PC_CHORDS_GUIDE.md line 112. Major pentatonic (0 2 4 7 9) and Minor pentatonic (0 3 5 7 10) have 5 notes, and Chromatic has 12 (SmartHarmony.h lines 28-30). Evidence: Wikipedia "Pentatonic scale"; the masks themselves. Fix: "usually seven notes; the pentatonic scales have five, CHROMATIC all twelve."

**S4. "Melodic minor" is never explained.** The mask (SmartHarmony.h line 27) is the ascending form only, 0 2 3 5 7 9 11, in both directions. A classical player expects steps 9 and 11 to fall back to 8 and 10 on the way down. No HELP text, guide or description says this. Evidence: Wikipedia "Minor scale" (melodic section, jazz minor); learnjazzstandards.com/blog/melodic-minor-scale. Fix: a HELP and guide line, "Melodic minor: the jazz form, raised 6th and 7th going up and down."

## MINOR

1. **"Minor" sits next to "Harmonic minor" and "Melodic minor".** SmartChordDisplay.h line 51. The code calls it NaturalMinor (SmartHarmony.h lines 12, 24), and the other five modes use mode names, so a reader cannot tell it is Aeolian (Wikipedia "Minor scale": natural minor = Aeolian; same two sources as S4). Fix: show "Natural minor" (16 letters, like "Major pentatonic", which fits), or explain "Minor" in HELP. In PcChordRouter.h lines 119-124, also accept `natural-minor`, `aeolian` and `ionian` when reading a file.
2. **Preset picker headings file tradition presets under Western scale names.** PresetMenu.h lines 74-83 and 137-147. Hijaz appears under "Phrygian" (Hijaz has a major 3rd: Phrygian dominant sources above). Mi sheberakh appears under "Dorian" (it has a raised 4th, 0 2 3 6 7 9 10: Wikipedia "Ukrainian Dorian scale", one source only). Bayati and Saba appear under "Minor". Fix: no sub-type headings in the tradition groups, or headings like "played as Phrygian".
3. **The file word "chromatic" means three things:** `scale=chromatic`, `range=chromatic` (IN KEY + CHROMATIC) and `layout=chromatic` (ALL KEYS). PcChordRouter.h lines 81, 85, 86. HELP line 234 explains only the words on screen. Fix: write `in-key-chromatic` and `all-keys`, and keep reading the old words.
4. **The short names "PMAJ", "PMIN" and "MMIN" read oddly.** SmartChordDisplay.h line 18. "MMIN" can be read as major-minor. Fix: choose them together with whoever audits the display.
5. **"1 saved chords not offered in Minor".** PcChordRouter.h lines 1120-1121: "1 chords" is plural, and the scale is named without its key. Fix: make the singular right and write "in C minor".

## Checked and correct

- All 11 masks match their comments and names (bit-checked by hand).
- kScaleLongNames, kModeShortNames, kScaleWords and scaleName() all follow the enum order, with static_asserts.
- The tray and SCALE picker labels fit their cells (test_chords_gui.cpp line 487, testPickerFit).
- Saving writes kScaleWords and reading accepts them back (PcChordRouter.h lines 1425 and 1528).
- Hijaz and Freygish are the same scale as Phrygian dominant (Wikipedia; muted.io), as PRESET_LIBRARY.md line 160 says.
