# leia-term-rename (child of mpk225-main)

## TRY (after deploy)
- Main window: the boxes say EXTENSIONS, VOICING, RANGE; their lists say "11ths & 13ths", "Drop-2-and-4", "Voice leading", "In key + chromatic". KEYS says ALL KEYS / WHITE KEYS.
- Chord list: groups MAIN, BASS, LEAD TO, CHROMATIC, OTHER; each row names its job with the standard word (tonic, dominant, secondary dominant ...).
- HELP > Chords: five groups, and a list explaining every function name.
- PRESET: groups DREAM POP and MELANCHOLY.
- Old settings and preset files still load (colour=, lush, open, smooth, spice are read as the new words); saving writes extensions=, 11ths-13ths, drop-2-and-4, voice-leading, chromatic.

- Layout (Q206 A): VOICING, EXTENSIONS and RANGE are two-cell boxes; FAMILY and SNAP TO KEY have their own row under EXTENSIONS; STRUM is at the end of the EXTENSIONS row. The window is one row taller: 590 px at 1X, 683 at 1.2X, 899 at 1.5X (sketch open). Tab runs row by row.

## Build
- Commit de99d7e. D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe SHA256 1C957998A50F15712E5EECD0BC529C9765AA94EAF53C96E2B113C82A09015B62.
- Leia.previous.exe = 34034a5 (416BFACF...); the old previous is Leia.previous-c6ed265.exe (DBF2DA9A...).
- Tests 45 of 46 (test_leia_midi_driver fails as before); self-test passes; pictures checked at 1X, 1.2X and 1.5X, dark and light.

## [ASK] After trying it
- A) Works
- B) Something is wrong (say what)

## [ASK] Held for the preset audit (M96)
- Six presets the drop-2-and-4 change would add or merge are held, not built: 4 Gospel 7ths drop 2 (major, Mixolydian, minor, Dorian), Hijaz 7ths and Ajam.
- 81 preset names still carry the old words (lush, smooth, open, spice) and the "Sad" prefix. Renaming single presets waits for the preset audit (leia-preset-audit).

## [ASK] Words to confirm
- "Raised fourth (Lydian)" for a major chord on the raised 4th step: is there a better standard name you want?
- The LEAD TO header reads "Lead to X (Y): its secondary dominants and approach chords".
- KEYS values: ALL KEYS / WHITE KEYS (was WHITE = SCALE), lists "All keys play their own note" / "White keys play the scale".
