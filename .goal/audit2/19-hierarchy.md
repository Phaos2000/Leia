# 19 - Visual hierarchy, both themes (reviewer 19, hierarchy)

Images: chords-memory-dark/light, chords-memory-closed-dark, chords-keep-light, chords-learning-dark, chords-presets-light, img-M54-1. Code: `include\ChordsGui.h` render() 1376-1449, drawControl() 1139-1231, drawTile() 1233-1268, palette 354-371.

## 1. Findings, ranked

**H1 BLOCKS - a readout looks like a pressed button.** The learn readout ("TURN K5", "LEARNING") is drawn with `drawBevel(kb, true, true)` (ChordsGui.h:1422), the same sunken bevel as a latched button (1155). In chords-learning-dark, "■ LEARNING" and "■ LEARN" sit side by side, both with an orange lamp, both sunken: a new user sees two buttons and clicks the wrong one. The saved-list header ("▼ SAVED LIST 3/11: Em7, PAGE 1/2") is the reverse: a status readout drawn as a raised button. Fix: one rule, both themes - **raised grey = you press it; display colour (DISP_BG fill, DISP_ON text, as the VFD, chord list and selected tile already are) = Leia tells you something; flat dim caps = a name.** Redraw the learn readout and the pinned-keys text as display cells.

**H2 BLOCKS - the lower half has no heading level at all.** Everything from row 447 down is the same grey bevel with the same 7 px caps. Nothing outranks anything: STORE weighs the same as REDO LIST, PANIC the same as RESET NOTE. The upper half has a clear order (VFD, then chord list, then tiles); the lower half is a flat field, which is why the user called it "super confusing". Fix: (a) the saved-list header becomes a section bar in the HEAD role (title-bar oxblood dark / navy light, HEAD_TEXT), the only other place that colour appears, so it reads as "a title you can click" like the window title; (b) the main action of each group gets the classic default-button extra 1 px LINE frame inside its cell (STORE, LEARN, SAVE) - no size change; (c) PANIC label in ERR red.

**H3 CONFUSES - group rules are invisible in dark.** Rules are 1 px FACE_LO (0x0a0b0d) on FACE (0x1f2227), about 1.3:1; I cannot find the rule above PEDAL OR KNOB in chords-memory-dark. In light (0x7a766a on 0xc9c4b6, about 2.6:1) they show. Same design, two hierarchies. Fix: an etched groove, FACE_LO line plus FACE_HI line under it (2 px, fits the 4 px gap, grid unchanged), reads in both themes.

**H4 CONFUSES - "dim" is barely dim in dark.** TEXT_DIM 0xa8acb0 vs TEXT 0xd8dce0 is a small step, so captions ("LAST CHORDS, NEWEST LEFT...") compete with button labels. Fix: dark TEXT_DIM about 0x8a8e94 (still about 4.8:1 on FACE); light already has a clear step.

**H5 CONFUSES - three caption styles.** Dim caps ("CHORD ON EACH NOTE ..."), bright mixed case ("Chords for E: click one to make it E's chord.", drawn in R_TEXT at 1403) and mixed-case status ("Running: IN -> chords -> OUT..."). Fix: one caption style, dim caps: "CHORDS FOR E: CLICK ONE TO MAKE IT E'S CHORD".

**H6 CONFUSES - empty rows read as broken buttons.** Empty trail (6 boxes) and empty saved cells (8 boxes) are blank bevels, exactly what img-M54-1 shows. WHAT FITS NEXT already draws one dim line when empty (1154, 1416). Apply that to the trail ("LAST CHORDS SHOW HERE: CLICK ONE TO PIN IT TO ITS KEY") and saved cells ("EMPTY: PLAY A CHORD, PRESS STORE").

**H7 CONFUSES - dither means two things.** FACE/BG dither marks a disabled control (1128) and an out-of-scale tile (1251). C#, Eb, F#, Ab, Bb tiles look switched off, though they are clickable, and the caption calls them "DOTTED". Fix: out-of-scale tile = dotted 1 px inner frame, normal face; dither only ever means disabled.

**H8 CONFUSES - the actions row mixes three functions.** RESET NOTE, RESET ALL (the list above), PANIC (emergency), PIN LAST, UNDO PIN, CLEAR PINS (the trail two rows below). Grouping by function is broken; the pin buttons are separated from what they pin by a caption row.

**H9 POLISH** - orange means on, held, pinned, current, focus and caret. Acceptable, but keep it to those; never use it for headings.

Outside my angle but severe: SAVE (preset), STORE (saved list) and SAVED LIST in three adjacent rows are the "does save save presets?" confusion. Rename SAVE to SAVE PRESET.

## 2. Proposed lower panel (1X rows, 19 px pitch, 6-column grid)

1. **(447) List and presets:** RESET NOTE | RESET ALL | PANIC (red text), groove-gap, then PRESET: picker (cols 3-4) | SAVE PRESET (default frame). The name field replaces the picker in place while typing (as Windows rename does). DELETE and OVERWRITE move into the existing preset menu (chords-preset-menu).
2. **(466) groove, then Pins:** six last-chord cells, newest left; a pinned cell shows its orange lamp (as today). Empty: one dim line. PIN LAST = click the newest cell, so the button goes; UNDO PIN = click again; CLEAR PINS moves to a right-click menu on any trail cell and to MENU. Pedal assignment PIN LAST stays. The pinned-keys readout goes (tiles already carry the pin square, 1267).
3. **(485) groove, then Pedal or knob:** PEDAL OR KNOB FOR: picker (3 cols) | display-cell readout "K5" | LEARN (default frame) | CLEAR.
4. **(504) groove, then Saved list bar:** HEAD-colour section bar (cols 0-1) "▼ SAVED LIST 3 OF 11: Em7" | PREVIOUS | NEXT | UNDO LIST | REDO LIST.
5. **(523) Saved cells:** < | 8 cells | > | STORE (default frame). Empty: one dim line plus STORE.
6. **(542) What fits next:** six cells; groove above.

Six rows against eight today (447-580): the trail caption row and the presets row are gone. **Saves two rows** (38 px at 1X, 44 px at 1.2X: 770 to 726, under 728). Shut: rows 1-4 only.

## 3. Remove or hide

- Trail caption row "LAST CHORDS, NEWEST LEFT: CLICK TO PIN OR UNPIN" - becomes the empty-row text and the FOCUS line.
- "NO KEY IS PINNED / PINNED: ..." readout - duplicates the tile pin squares.
- PIN LAST, UNDO PIN, CLEAR PINS buttons - duplicate clicks on the trail cells.
- Separate NAME field row and DELETE button - name edits in place, DELETE in the preset menu.
