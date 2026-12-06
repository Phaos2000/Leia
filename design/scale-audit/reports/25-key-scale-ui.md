# 25 - KEY and SCALE as the player meets them

## 1. Verdict
The KEY and SCALE controls are sound, but three paths make the window show one thing while Leia plays another: a scale change under a tuned preset, a preset with an unknown scale word, and a lowercase key word.

## 2. SERIOUS
**S1. A tuning table survives a SCALE change, with no sign of it.** D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp:1180 (setScale from the drop-down and tray) and D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h:1114-1123 (knob K4) change the scale but never touch r.tuning. The PRESET button keeps the old name (g.view.preset is cleared only at lines 1402 and 7788), and the window never shows the tuning name (D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h:1915-1968 uses tuningAny only to grey SAVE .SCL). Evidence: load Maqam Rast (BuiltinPresetGenerator.h:365, keys 4 at 350 and 11 at 1050), then pick MINOR. Any B natural, such as the major V chord offered under IN KEY + CHROMATIC, now sounds 50 cents flat, and SAVE .SCL still writes "Maqam Rast". Another case: Kalyan just intonation (line 398) followed by MAJOR leaves key 5 at 500 in equal temperament among just-tuned keys, still under the Kalyan name. Fix: on any scale change, clear the table, or keep only the keys in the new scale and rename it "(edited)". Show the tuning name, or a TUNED mark, beside SCALE, and drop or mark the preset name.

**S2. An unknown scale word keeps the old scale.** D:\000 software projects\MPK225 OpenKlave\include\ChordPresets.h:158 calls resetAll, which clears only the chord choices (D:\000 software projects\MPK225 OpenKlave\include\SmartChordMap.h:477). Then applySetting (PcChordRouter.h:1525-1531) refuses "natural-minor", "aeolian", "ionian" or "harmonic minor" (with a space), because kScaleWords (line 79) has no other names. The preset's saved chord choices are then applied over whatever scale was set before. The only notice is "N lines not understood". Fix: when a load has no scale=, or a bad one, set MAJOR, name the bad word in the message, and accept those common other names.

**S3. tonic= is case-sensitive.** tryParseTonic (PcChordRouter.h:111-118) matches exactly, so a hand-edited "tonic=eb" or "c" is refused and the old KEY stays while the preset's chords load. Scale words, by contrast, are matched in any case (line 98). Fix: match the key word in any case, as the scale word is.

**S4. HELP says every scale has seven notes.** D:\000 software projects\MPK225 OpenKlave\include\HelpText.h:156 ("the set of seven notes") and :159 ("steps, from 1 on KEY up to 7") are false for MAJOR PENTATONIC and MINOR PENTATONIC (masks 0x295 and 0x4A9, 5 notes each) and for CHROMATIC (0xFFF, 12 notes). Fix: "the set of notes, five to twelve", with the steps counted "1 up to the number of notes in the scale".

## 3. MINOR
1. In FREE, the display still shows "KEY C MAJOR", and tiles are greyed with "OUTSIDE THE SCALE" (ChordsGui.h:1367, 1557, 1569; ChordsGuiModel.h:45-52). This contradicts modeReadout (ChordsGuiModel.h:204: "no key applies"), except where SNAP TO KEY is on.
2. The Planing presets in FREE silently set SCALE to MAJOR, through kBase (BuiltinPresetGenerator.h:46).
3. A scale change from knob K4 writes no "Scale:" log line, unlike the drop-down (PcChordRouter.h:1114).
4. LOAD .SCL settles halfway notes by the scale set at load time (Tuning.h:205). A later SCALE change does not settle them again.
5. Key names have one fixed spelling (SmartChordDisplay.h:13): F# major shows "Bb" for its 4th step, which should be A#.

## 4. Checked and found correct
- The 12 masks, kScaleWords, kModeShortNames and kScaleLongNames line up, with static_asserts.
- The tray menu lists all 12 scales in full, and its radio follows the scale.
- The ini file saves and reloads every scale word, which is matched in any case.
- Tuning cents are counted from KEY, and the .kbm puts 1/1 on MIDI 60 plus KEY, so a KEY change stays in tune.
- A preset load clears the old tuning first (ChordPresets.h).
- Built-in presets carry no key. User presets saved without key say "(no KEY: plays in X)".
- HELP line 234: the CHROMATIC scale is clearly told apart from the IN KEY + CHROMATIC range.
