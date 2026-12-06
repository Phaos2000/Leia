# 12 - grid-height (reviewer 12): grid, proportion and height

Source: `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h` lines 119-157 (finishMetrics), 176-222 (metrics1x, metrics12x), 252-291 (gridOk, height asserts), 814-934 (buildLayout). The 29 px title bar is what `AdjustWindowRect(kStyle)` adds (`tools\leia_app_win.cpp:995-998`): 23 caption + 3 + 3 fixed frame. Budget: 728 - 29 = **699 canvas px**.

## Height today, row by row

Row k starts at `row0 + k * pitch`. pitch = ctlH + gap = 15 + 4 = **19** (1X), 18 + 4 = **22** (1.2X).

| Part | 1X | 1.2X |
|---|---|---|
| Title bar + rule + gap (headH + 1 + gap) | 29 | 33 |
| 0 ports, 1 status slot | 2 x 19 | 2 x 22 |
| 2-5 display (4 pitches, drawn 72 / 84) | 76 | 88 |
| 6 key, 7 play, 8 colour row | 3 x 19 | 3 x 22 |
| 9 caption slot | 19 | 22 |
| 10-12 tiles (3 pitches, drawn 53 / 62) | 57 | 66 |
| 13 list title slot | 19 | 22 |
| 14-21 chord list (8 pitches, 13 rows) | 152 | 176 |
| 22 RESET NOTE ... CLEAR PINS | 19 | 22 |
| 23 LAST CHORDS caption + pinned keys slot | 19 | 22 |
| 24 last six chords | 19 | 22 |
| 25 PEDAL OR KNOB FOR / readout / LEARN / CLEAR | 19 | 22 |
| 26 PRESET / NAME / SAVE / DELETE | 19 | 22 |
| 27 SAVED LIST header / PREVIOUS / NEXT / UNDO LIST / REDO LIST | 19 | 22 |
| 28 < / 8 saved cells / > / STORE (list open only) | 19 | 22 |
| 29 WHAT FITS NEXT (list open only) | 19 | 22 |
| Foot: 2 x footPitch + fontH + margin | 24+9+8 = 41 | 28+10+10 = 48 |
| **Total open / shut** | **640 / 602** | **741 / 697** |

1.2X open is 741: **42 px over**. One row is 22, so one row alone (719) fails; two rows (697) pass with 2 px spare.

## Findings

1. **BLOCKS (fit)** - 1.2X list open = 741 + 29 = 770 > 728. Already stated in the brief; confirmed to the pixel.
2. **CONFUSES (eurythmy)** - four text pitches at one size: rows 22, display/tile lines 15, foot 14, list rows 13 (1X: 19 / 13 / 12 / 11). gridOk enforces `tileLinePitch == readPitch` ("one line pitch for stacked text", line 274) but exempts the foot (Exception 4). The foot is stacked text on a pitch of its own: like is not with like.
3. **POLISH** - margins are not equal top and bottom: content starts `gap` (4 px) under the title-bar rule but ends `margin` (10 px at 1.2X, 8 at 1X) above the bottom edge. Sides and bottom agree; top does not. Not worth height to fix; note it as a declared exception.
4. **POLISH** - Exception 16 rules sit above rows 25, 27 and 29. Any row removal must move them with their groups, or a rule ends up between two controls of the same group.

## Exact ways to reach 699 or less (all keep gridOk)

gridOk (lines 252-277) checks widths, list rows, lamps, text centring; it never counts rows. So removing a whole row pitch can never break it. Only the height asserts (lines 285-291) change.

| Option | 1.2X open | 1.2X shut | 1X open | 1X shut | 1.5X open |
|---|---|---|---|---|---|
| A. Remove any two of rows 22-27 (or 9, 13) | **697** | 653 | 602 | 564 | 917 |
| B. Foot to one line (no foot pitch) + remove one row | **691** | 647 | 597 | 559 | 910 |
| C. Foot to one line only | 713 - fails | 669 | 616 | 578 | 939 |
| D. Drop HELP foot line only | 727 - fails | | | | |
| E. Chord list 8 -> 6 pitches (13 -> 9 rows) | 697 | 653 | 602 | 564 | 917 |

Foot-to-one-line arithmetic: H = footY + fontH + margin = 693 + 10 + 10 = 713 (1X 599 + 9 + 8 = 616); the last text still ends exactly `margin` from the bottom, so equal margins hold and Exception 4's odd pitch disappears.

E is not recommended: gridOk needs `listPadTop + kListRows * listRowH + listPadBottom == listH`; 9 rows leaves 11 px of padding at both sizes (1X 110 = 99 + 11, 1.2X 128 = 117 + 11), uneven against today's 5 / 3, and the list is the main tool.

## Proposed lower panel (option A, recommended; option B as the stronger eurythmy variant)

Rows from row 22 down, list open, 1.2X y in brackets:

1. (517) Slot cells 0-2: `LAST CHORDS, NEWEST LEFT` + pinned keys (`PINNED: E G`); buttons cells 3-5: `PIN LAST`, `UNDO PIN`, `CLEAR PINS`. Merges today's rows 22 and 23. RESET NOTE, RESET ALL, PANIC move to MENU (PANIC also in the tray menu); they are not pin actions and do not belong in this group.
2. (539) Last six chords (unchanged).
3. rule (561) `PRESET` (2) / `NAME` (2) / `SAVE` / `DELETE`.
4. rule (583) SAVED LIST header (2) / `PREVIOUS` / `NEXT` / `UNDO LIST` / `REDO LIST`.
5. (605) `<` / 8 saved cells / `>` / `STORE`.
6. rule (627) WHAT FITS NEXT.
7. Foot (649): LAST / FOCUS / HELP, unchanged. 649 + 48 = **697**.

Today 8 rows + foot; proposed 6 rows + foot: **two rows fewer, 697 <= 699**. Pedal-or-knob (today row 25) moves to MENU as a Leia-drawn PEDAL AND KNOB window (LEARN FOR, readout, LEARN, CLEAR); it is set once, not used while playing.

Option B variant: keep the pedal-or-knob row, do only the merge of rows 22/23 (one row), and cut the foot to one line (FOCUS, which carries the full names of cells and the knob text; HELP goes because HELP is now a MENU window; LAST duplicates the display). 691 px, 8 px spare, and the foot pitch exception is gone.

Changes either way: row indices 22-30 in finishMetrics (lines 143-155), the asserts at 285-291 (A: 1X 602 / HAbove 697 / HClosed 564 / HAboveClosed 659; 1.2X 697 / 653; 1.5X 917 / 859).

## Remove or hide entirely

- Row 22's RESET NOTE / RESET ALL / PANIC: rare recovery actions, cost a full 22 px row.
- Foot HELP line: superseded by the decided MENU > HELP window; 14 px that buy nothing.
- Row 25 pedal-or-knob: set-once configuration in the middle of the playing controls.
