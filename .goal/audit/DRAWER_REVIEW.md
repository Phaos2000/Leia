# Bottom drawer (Q136): merged 5-reviewer review, 2026-11-28

Raw reports: .goal\audit\drawer-1-layout.md, drawer-2-playing.md, drawer-3-sizes.md, drawer-4-newuser.md, drawer-5-code.md (line numbers refer to HEAD 4868559).

## Facts the plan got wrong
- The 1X canvas is 640 tall today, not 583. Heights today: 640 / 741 / 975 (1X / 1.2X / 1.5X).
- A separate header row above the 3 drawer rows makes the OPEN window one row taller than today: 1.5X open is about 1043 px of window against 1040 px usable on a 1080 screen (worse at 125% Windows scaling). Closed saves 2 rows, not 3. Any caption row adds one more row.
- HEAD has no MIDI learn target for the saved list yet (only CHORD SELECT, KEEP LAST, UNDO PIN). Q120 B adds them in this build.
- The font has down (129) and up (130) triangles only; up already means HOME NOTE.

## Asked the user
- Q137: header row merged with the memory actions row, or kept separate.
- Q138: where WHAT FITS NEXT lives, and first-run state.

## Decided (consensus of the reviewers; build these)
Structure (code):
1. `View.drawerOpen` (default closed), saved as `drawer=open|closed` in leia.ini inside the atomic write; missing/unknown = closed. Preset load must not change it (add to the preset skip list beside zoom).
2. `buildLayout(inside, open)`; layout cache keyed [size][inside][open]; rows read only from the Layout (drop the Metrics/kRow copies). `canvasH(size, open)`, `zoomH(z, open)`, `frameFor(z, open)`; refreshAll builds the canvas at the current height. Static asserts and gridOk cover every size in both states.
3. `Control.visible`: hidden controls get an empty rect; render, hitTest, canFocus, tabNext, arrowNext skip them; act() refuses hidden controls except via keys 1-8, number pad 1-8, pedals and Ctrl+Z/Y.
4. One `setDrawer(open)`: ends any held sound (note-offs), clears pressed, releases capture, cancels an edge drag (ignore the toggle during one), closes any open menu or cell right-click menu, moves focus to the header if it was inside the drawer, resizes, saves.
5. Delete, Ctrl+Left/Right, Enter/Space on saved cells are guarded by visibility.

Sizes and window:
6. A size counts as fitting only if it fits OPEN: startup pick, ZOOM menu greying, drag snap. A toggle never changes the size. On a 768 screen that keeps 1X (as today).
7. Drag snap uses the 1X height of the current state as its base. Dragging the bottom edge only changes ZOOM; it never opens/closes the drawer.
8. Keep the user's chosen top apart from the shown top: opening near the screen bottom shows the window pushed up, closing returns it to the chosen top; window position memory saves the chosen top. Create the window on the monitor the saved x, y belong to (MonitorFromRect of the target rect), size checked against that monitor, shown last (no flash). Re-run the fit rule on WM_EXITSIZEMOVE, WM_DISPLAYCHANGE and a work-area WM_SETTINGCHANGE.
9. Toggle on button-up only when the press began on the header; ignore further clicks for GetDoubleClickTime() after a toggle (a double-click must not open then close, or press a fit cell after the window moved).
10. Toggle while minimised or hidden in the tray: apply the size on restore.
11. No black strip when growing: render the new picture first, then SetWindowPos and UpdateWindow; one refresh only.
12. Play pad: if its top touches the main window's bottom, move it with the drawer (down on open, back on close), kept on screen; with no room below, place it to the right of the main window.

Keys, pedals, hidden state:
13. Keys 1-8, number pad 1-8 and learned pedals work while closed (as planned). Number pad keys recognised by physical key code whatever NumLock is (0x47-0x51 without the extended flag), so NumLock off does not move focus or step groups.
14. Ctrl+Z / Ctrl+Y keep working on the saved list while closed (Q122), and the status line says exactly what changed, e.g. "UNDO LIST: 13 OF 13 (Am7) REMOVED, 12 LEFT"; the header updates.
15. Insert is the STORE key in both the main window and the play pad, drawer open or closed. STORE never opens the drawer. After a store the status line says "STORED AS 13 OF 13: Am7" and the header shows the same in the accent colour for about a second.
16. A pedal hold remembers what started it (key, mouse or pedal); lifting one source does not stop a hold another source took over. After learning a pedal, the status line says to set the button to momentary.
17. The play pad display carries the same saved-list line as the header, so pedal steps are visible while the main window is behind.

Header text and wording:
18. Header cases: nothing current "SAVED LIST: 12 SAVED"; current "SAVED LIST 3 OF 12: Am7"; a single note "SAVED LIST 3 OF 12: NOTE D4"; an unnamed chord shows its notes, never "?"; slash chords never cut (squeezed with "..." only if needed). With more than one page add "KEYS 1-8 = 9-16". Empty: closed "SAVED LIST EMPTY: PLAY A CHORD, CLICK HERE, PRESS STORE"; open "SAVED LIST EMPTY: PLAY A CHORD, THEN PRESS STORE". Header text always in the normal text colour, never dim.
19. Open/closed mark: add a right-pointing triangle glyph to all three fonts; right = closed, down = open, at the left of the header. The header is drawn as a raised button. FOCUS help: "SHOW OR HIDE THE SAVED LIST: STORED CHORDS, STORE AND WHAT FITS NEXT. KEYS 1-8 WORK EITHER WAY. ENTER OR SPACE OPENS AND CLOSES."
20. The header's control number comes right after the PRESET row in Tab order. Opening/closing needs no MIDI learn.
21. No caption rows: the header is the drawer's caption; a 1 px rule in the gap between the cells row and WHAT FITS NEXT; "WHAT FITS NEXT AFTER Am7: HOLD TO HEAR" as the fit row's empty text / first-cell text. 1 px group rules above the learn row and above the header. MIDI learn row stays outside the drawer.
22. Remove "memory" and "item" from user-facing text: "SAVED LIST" everywhere (MENU group MEMORY becomes SAVED LIST, "MEMORY EMPTY", "Memory key 3 ...", "Memory wraps/cleared", "The memory is empty", export file names saved-list-...). "KEY 3: NOTHING SAVED THERE". "3 OF 12: Am7 = A3 C4 E4 G4". Saved-list status messages in capitals, chord names in their own case. "LIST CLEARED - CTRL+Z OR UNDO LIST BRINGS IT BACK"; same for Delete.
23. Cell help names the real key: "HOLD TO PLAY IT, OR PRESS KEY 3".
24. Help text and guide agree on "PLAY IT, THEN PRESS STORE". Guide section opens with "Click SAVED LIST at the bottom to show it". AUDIT_2026-11-28.md: mark Q127 as replaced by Q136.
25. Stale numbers in ChordsGui.h:1 and :167 and DESIGN.md frame sizes fixed.

Tests to add (reviewer 5): layout for every size x variant x state passes gridOk, closed height = open height minus the drawer rows, status lines last and bottom margin equal in both states; hidden controls never hit, focused or drawn, Tab/arrows never enter a closed drawer; self-test 29 for all 6 sizes x 2 states; toggle keeps top-left where the screen allows and does a full repaint; while closed keys 1-8, number pad, a learned pedal and Ctrl+Z work and a click at an old cell spot does nothing; toggle during a hold sends note-offs; ini round trip (missing = closed); mockups for both states (suffix -closed), demo state "memory" rendered open, contact-sheet cell height = the taller state. Self-test 34 opens the drawer before clicking saved cells.

Left to the main audit list (not drawer-specific): PANIC placement (C items), 1.2X gap crowding.
