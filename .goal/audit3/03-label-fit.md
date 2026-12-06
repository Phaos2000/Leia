# 03 label-fit: the list's name in every label

## Room, counted from D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h and PopupMenuGui.h (same at 1X, 1.2X, 1.5X)
- Header (two cells, text after the triangle): 35 letters. Too long text is cut at the END with "...", so the page part goes first.
- One-cell button: 18 letters; 17 when an "on" lamp shows (list buttons are never on).
- MENU group label: about 58. MENU button: 28. MENU tick box: 26.
- FOCUS, LAST and HELP lines: 107 (108 at the larger sizes).
- Today SAVED LIST already overflows: "SAVED LIST 12/40: C#maj9#11, PAGE 2/5" is 37, so the page is cut. A name of 8 letters or fewer fixes this. MENU help is 138 already (over 107 for any name).

Long names fail: STORED CHORDS (UNDO 18, CLEAR 19), SAVED CHORDS (CLEAR 18), PROGRESSION/CHORD SHEET (EXPORT 18, too long once a lamp shows; header 38). Clashes in capitals: STEPS (the EXPORT panel's STEP row), SEQUENCE ("sequencer"), LINE (reads as a text line, sits by the LAST line).

## 1. SKETCH (6)
- Header: "SKETCH 3/11: Em7, PAGE 1/2" 26; worst "SKETCH 12/40: C#maj9#11, PAGE 2/5" 33; "SKETCH EMPTY: PLAY, THEN ADD" 28; shut "SKETCH EMPTY: CLICK TO OPEN" 27; "SKETCH: 11 ITEMS, PAGE 1/2" 26.
- Buttons: UNDO SKETCH 11, REDO SKETCH 11, CLEAR SKETCH 12, EXPORT SKETCH 13, ADD LAST PLAYED 15.
- New user: "my rough idea, still being built". Fits a melody, chords or a mix, at any length. No S/P look-alike among Leia's words.
- Weakness: it says nothing musical. Some users may think of drawing.

## 2. PHRASE (6)
- Header: 26 / 33 / 28 / 27, as for SKETCH; buttons UNDO PHRASE 11, CLEAR PHRASE 12, EXPORT PHRASE 13.
- New user: "a musical line I played", covering both notes and chords.
- Weakness: in capitals at 5x9 it looks like PRESET (6 letters, both start with P and share R, S, E), which is the clash the brief names. It also suggests something short, but the list can hold 9999 items.

## 3. SONG (4)
- Header: "SONG 3/11: Em7, PAGE 1/2" 24; worst 31; empty 26; shut 25. Buttons 9 to 11.
- New user: "the piece I'm writing". It reads well next to PLAY and SAVE.
- Weakness: it overpromises (no sections or lyrics). It also clashes with MIDI's own Song Select and Song Position messages, and with the song mode in many music programs.

## Text to change with any name
- "SAVED LIST: 11 SAVED" uses SAVED twice; "<NAME>: 11 ITEMS" is clearer.
- The LAST-line message "Saved list hidden: keys 1-8, Insert (STORE) ... click SAVED LIST to show it" is 94 today. With SKETCH and ADD LAST PLAYED it is 96, which fits 107.
- FOCUS help for PREVIOUS/NEXT says "MENU > SAVED LIST: WRAP AT THE ENDS" (81), which still fits.
