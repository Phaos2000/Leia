# Drawer review 1: layout, grid, eurythmy

Read from HEAD: include\ChordsGui.h, tools\leia_app_win.cpp, design\chords-gui\DESIGN.md.
Plan worked through: header at row 27, drawer at rows 28-30, foot lines at row 28 when closed and row 31 when open. Canvas heights:

| Size | Closed | Open | Today |
|------|--------|------|-------|
| 1X | 602 | 659 | 640 |
| 1.2X | 697 | 763 | 741 |
| 1.5X | 917 | 1004 | 975 |

The window frame adds 39 px.

1. BUG: With the drawer open, the window is one row taller than today. At 1.5X it is 1043 px against a 1040 px work area on a 1080p screen. This breaks the promise "1.5X: fits a 1920 x 1080 screen" (ChordsGui.h:278, DESIGN.md:18-21). Fix: see 2.

2. DECISION: header row and the memory actions row.
   - A (recommended): The header replaces the memory actions row instead of being added above it. Cells 0-1 become a click-to-toggle readout ("SAVED LIST 3 OF 12: Am7" plus an open/closed mark). PREVIOUS, NEXT, UNDO LIST and REDO LIST stay in cells 2-5 and are always visible. The drawer is two rows: the cells and WHAT FITS NEXT. The closed height matches the plan and the open height matches today, so 1.5X still fits 1080p. PREVIOUS and NEXT work while closed, and the duplicate readout in 3 disappears. Two cells hold 37 letters at every size (224/6, 262/7, 338/9). "SAVED LIST 123 OF 140: C#maj9#11/G#" is 35 letters.
   - B: Keep the full-width header and judge the fit on the open height. 1.5X is then never offered on a 1080p screen.
   - C: Keep the full-width header and step down one size, or refuse to open, when the open window does not fit.

3. CONFUSING: In the plan the header and the readout in row 27 (ChordsGui.h:1316-1318, texts at :1565-1623) both say "ITEM 3 OF 12" when the drawer is open. Two readouts of one fact break like with like. Fix: A, or drop the readout.

4. CONFUSING: "SAVED LIST EMPTY: OPEN, PLAY, THEN STORE" still says OPEN when the drawer is already open. Fix: when open, use "SAVED LIST EMPTY: PLAY, THEN STORE".

5. CONFUSING: The font has a down triangle (code 129) and an up triangle (130), but no right-pointing triangle (ChordsGuiFont.h, codes 32-131). The up triangle already means HOME NOTE (ChordsGui.h:1161, :1307), so reusing it for "closed" gives one mark two meanings. Fix: add a right triangle to all three fonts and use right for closed and down for open; otherwise use a plain "+" / "-".

6. BUG: The 1.2X window is still 736 px tall when closed, against 728 px usable on the user's 1024x768 screen. Closing the drawer does not bring 1.2X back there. Fix: say so in DESIGN.md, or take 8 px from 1.2X (for example 2 px less row pitch in the foot).

7. ROUGH: Opening near the bottom of the screen pushes the window up, because sizeWindowAt clamps to the work area (leia_app_win.cpp:894-905). Closing does not move it back, so each open/close cycle creeps the window upward. Fix: remember the top before opening and restore it on close.

8. ROUGH: zoomFits (leia_app_win.cpp:887-891) is used by zoomNearest (:1297-1306) and by the size cycle (:3161), and the plan does not say which height it judges. Fix: always judge the open height, so a toggle never makes the current size illegal.

9. ROUGH: The Ctl enum (ChordsGui.h:583-600) drives Tab order. While the drawer is closed, Tab, the arrow keys and mouse hit tests must skip the hidden cells, fits and buttons. Focus inside the drawer when it closes must move to the header. Fix: one "visible" test used by all three.

10. CONFUSING: The plan says learned pedals keep working while closed. However, the learn choices are only CHORD SELECT, KEEP LAST and UNDO PIN (ChordsGui.h:697), and none of them is for the saved list. Fix: correct the wording, or add PREVIOUS ITEM and NEXT ITEM learn targets.

11. ROUGH: Captions inside the drawer cannot be added without adding height. Fix: the header is the caption for the whole drawer. Draw a 1 px rule in the 4 px gap between the cells row and WHAT FITS NEXT, and put "WHAT FITS NEXT" as the first cell's empty text, not as its own row (audit 6 #3).

12. ROUGH: PANIC still sits between RESET ALL and PIN LAST (ChordsGui.h:761-880, row 22). It is an emergency control placed among the editing ones. Fix: put PANIC in cell 5 of the ports row or the key row, apart from the list and pin buttons.

13. ROUGH: MIDI learn (row 25, "PEDAL OR KNOB FOR") belongs to the pins group and correctly stays outside the drawer. The presets row (26) separates it from the header, which is right: presets, then saved list. Keep that order, and put the 1 px group rule above row 25 and above the header.

14. ROUGH: At 1.2X the gap is 4 px against an 18 px control (0.22, against 0.27 at 1X and 0.26 at 1.5X; audit 6 #12). With the drawer open there are three more crowded rows. Fix: a 5 px gap at 1.2X, if gridOk allows it, and check the effect on height in 6.

15. NIT: Stale numbers:
   - ChordsGui.h:1 says "720x542" and :167 says "720 x 583"; the real 1X height is 640.
   - DESIGN.md:85 frame sizes disagree with DESIGN.md:18.
   - The static asserts at ChordsGui.h:277-280 pin one height per size. They need a closed and an open value, and gridOk (:244-270) should check that both states fit the screens promised for each size.

Keep: gridOk at compile time; one 12-column grid from MENU down to STORE; the status and foot lines last; growth downward with the top-left corner fixed; first run closed; the state remembered in leia.ini.
