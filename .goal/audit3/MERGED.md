# Audit 3 merged: PRESET drop-down and MENU (2026-11-29, 10 fable reviewers; R8 bugs pending)

Angles: R1 structure, R2 space/direction, R3 mouse, R4 keyboard, R5 grid/eurythmy, R6 consistency, R7 prior art,
R8 code bugs (pending), R9 new user, R10 devil's advocate. R7 and R9 full text: R7_prior_art.md, R9_new_user.md.

## Unanimous (9/9): stop cascading
- No sideways direction can work: every list is 6 columns (366 px at 1X, 430 at 1.2X, PopupMenuGui.h:386); free
  screen beside the window is 294 / 170 / 0 px. Left is forced (:435-438) and covers the whole window (R2, R5).
- Hidden third level: PresetMenu.h:21 caps lists at 24, :168-195 splits JAZZ/GOSPEL/SAD/DREAM by sub-type. 163 of
  253 presets sit three levels deep; level 3 flips right onto the group list itself (R2, R5, R7, R10).
- Prior art (R7): Yamaha Montage/MODX category search, Korg Triton select-by-category, Elektron browser, Scaler,
  Miller columns: category selector + one scrolling list side by side in a fixed frame; never a cascade. Apple HIG:
  never more than one submenu level.

## Strong majority fixes (any layout)
1. Sub-types (MAJOR, DORIAN, LEAD-INS...) become dim rule rows inside one scrolling list; no third level (all).
2. Preset lists scroll, take the wheel (3 rows a notch via wheelNotches), letters, PgUp/PgDn/Home/End (R3,R4,R6).
3. Opens with the loaded preset's group lit and the preset lit and scrolled into view (R2,R4,R5,R6).
4. Panel hangs from the title bar line like MENU, so rows sit on the window's row grid (PRESET is 6 px off today,
   PopupMenuGui.h:401-405 vs :153-154) (R5).
5. Counts right-aligned in a column, no brackets; no ">" arrows (R5, R7).
6. Action rows (NAME/SAVE/UNDO/DELETE) as half-cell buttons like MENU's grammar, not six-column list rows (R1,R2,R5,R7).
7. Show each built-in's existing `description` (BuiltinPresets.h) in the HINT line or a pane (R1,R9,R10).
8. Hover lights only; a click (or Enter/Right) chooses a group, so diagonal moves change nothing (R2,R3,R6).

## Layouts proposed
- A. Two panes in today's footprint, columns 6-11 under PRESET+MENU: groups cols 6-7 (USER + 17 groups, never
  scrolls), presets cols 8-11 (232 px, 36 letters, no name cut), ~20 rows, fixed size (R1, R2, R5, R7). Covers
  only the right half; left half (first six tiles, display) stays visible.
- B. Same footprint, group grid on top (3 per row, 2 cols each) + one list below, stays open for auditioning (R3).
- C. One list of all presets with group headings and a FIND field that narrows as you type (R4); or an accordion
  where a group opens in place (R6).
- D. No preset panel: GROUP and PRESET as two ordinary drop-downs in the title bar, actions move to MENU, small
  groups folded into CHURCH and WORLD (R10).
- E. Full-width three panes with a description pane and a real edit box (R9).

## Bugs and stale text found (fix regardless)
- Enter on NAME overwrites an existing saved preset with no confirm (leia_app_win.cpp:2001-2003, 865-891) (R4).
- Enter on empty NAME closes the drop-down instead of starting typing (:2002, 2553-2556) (R4).
- First Down lands on NAME; letters then rename instead of finding; typed text persists after Esc (R4).
- Loading a built-in sets NAME to its name, so SAVE writes a user copy that shadows the built-in (R9 F4).
- DELETE acts on the typed name, not the row you point at (PopupMenuGui.h:415) (R1, R9).
- Wheel stepping overwrites the single undo snapshot each load; UNDO cannot return to pre-browse state (:911-915) (R10).
- Guide line 54 promises SAVE With KEY / Without KEY; the drop-down never offers it (:2554; C_SAVE off canvas) (R4,R9).
- Right arrow opens a list drawn on the left (keys mirrored) (PopupMenuGui.h:847-853) (R4).
- Drop-down wheel uses raw delta*3/120; touchpad small deltas round to zero (:2046 vs wheelNotches :3049) (R6).
- Chord list scroll hit zone hard-coded 10 px while the bar is 12/15 px at 1.2X/1.5X (:3008-3010) (R6).
- 1.5X: no height clamp on the PRESET panel (:402) (R3).
- Stale: PopupMenuGui.h:344 "two cells"; PresetMenu.h:2 "native menus"; ChordsGui.h:1171 hint for moved control;
  hint "Esc stops typing" is false (R1, R4, R5).

## R8 code bugs (added 2026-11-29; all CONFIRMED unless marked)
- Third list flips right onto the first list's exact spot (PopupMenuGui.h:435-440): JAZZ > MAJOR covers the group list.
- Window at screen left edge: second list fails left test (:436, left = -11/-15/-19) and clamps over the first, under
  the pointer; next move opens a third. Normally the second list hangs 11-19 px outside the window's left edge.
- No hover delay (:739-754, leia_app_win.cpp:1916-1921): drifting one row while crossing 410 px swaps the target list.
- NAME typing only while the pointer rests on NAME (:2000); a nudge drops letters (:2031-2034) and Space becomes pick
  (:2023): type "MY", bump onto SAVE, Space saves "MY". On a preset row Space loads it.
- NAME pre-filled, no caret, Backspace only (ChordPresets.h:66-75); a mouse click on NAME does nothing.
- First list never clamped or scrolled (:399, :402-404): 1.5X ends at y 738 > 728, CELTIC off screen; low window
  opens upward and pushes UNDO/NAME/SAVE off the top.
- USER (0) opens a one-row (NONE YET) list; by keyboard cursor -1, Up/Down dead (:829).
- CONFIRM DELETE stays armed after clicking NAME or hovering groups (:2559-2560); after delete Down skips a row (:839-842).
- DELETE on a built-in only greyed (:415); "Built-in presets cannot be deleted" (:980-983) unreachable.
- g.eatRelease stays set after a menu closed by clicking another program; next right-click on a sketch cell swallowed
  (:1927, :3312, cleared only on left down :3296).
- PLAUSIBLE: title PRESET box fits ~26 chars, built-in names run to 32, tail cut. Window across two monitors clamps to
  the main one (:1072-1075); Win+Shift+Arrow leaves an open list behind.
- Sound: disk changes snapshot/rebuild (:2534-2536, :2561-2566); nested capture hand-back; 32-char names fit 6 columns.
- R8 layout: F = one six-column panel that drills in place (click a group, same frame shows its presets with BACK,
  sub-types as dim rules, scroll bar, height fits work area). Close to A but groups and presets not seen together.

## MENU itself
Mostly fine (on grid, half-cell grammar). R1: QUIT to its own last row away from the START WITH WINDOWS tick.

## Recommendation
Layout A with fixes 1-8 and the bug list; optional stay-open after a load (R3, R9) so presets can be auditioned
while playing. Decision asked in Review.

## Decisions (user, Review 2026-11-29)
- Q162 = A (two panes, groups left, presets right, cols 6-11, fixed frame, scrolls).
- Q163: user asked "click preset menu list to close maybe? what do you recommend?". Adopted (my recommendation,
  posted as reply): a click on a preset loads it and the panel STAYS OPEN; it closes by clicking the PRESET box
  again, Esc, or a click outside; Enter on a preset loads and closes. While open, PC letter keys go to the list
  (find by letter); playing from the MPK225 or with play anywhere armed is unaffected.
