[WORK:leia-preset-redesign]

# Task: Replace Leia's cascading PRESET drop-down with a fixed two-pane browser (layout A), fix every bug the 10 reviewers found, make F9 the default PLAY ANYWHERE key

## Goal
The user found the PRESET drop-down awkward: every group opens a side list that must go left over the window
(no room on the right), and big groups (JAZZ, GOSPEL, SAD, DREAM) open a hidden third level. Ten adversarial
reviewers agreed: stop cascading. The user chose layout A (Review Q162) and "stays open" (Q163).

## Done when
- Clicking PRESET opens ONE fixed panel in grid columns 6-11 (under PRESET + MENU), hanging from the title-bar
  line exactly like MENU (same top as MENU, on the window row grid; today PRESET sits 6 px off,
  PopupMenuGui.h:401-405 vs :153-154). Nothing ever opens sideways; no third level.
- Left pane (cols 6-7): USER first, then the 17 built-in groups; never scrolls; hover only lights a row, a click
  (or Enter/Right) chooses the group. Counts right-aligned in their own column, no brackets, no ">" arrows.
- Right pane (cols 8-11): the chosen group's presets in ONE scrolling list; sub-types (MAJOR, DORIAN, LEAD-INS...)
  become dim rule rows inside it (remove the split into sub-lists, PresetMenu.h:21 kPresetMenuMax and :168-195);
  scroll bar like listPopup (PopupMenuGui.h ~486-540); wheel 3 rows a notch through wheelNotches
  (leia_app_win.cpp ~3049, never raw delta); PgUp/PgDn/Home/End; a letter jumps to the next name starting with it.
  ETHIOPIAN (1 preset) shows one row in the same frame; the frame never changes size between groups.
- Opens with the loaded preset's group chosen and the preset lit and scrolled into view.
- Panel height fits the work area at 1X, 1.2X and 1.5X (user screen 1024x768, work area 728); clamp sideways too.
- Action rows (UNDO PRESET LOAD, NAME, SAVE PRESET, DELETE PRESET) as half-cell buttons in MENU's grammar at the
  panel top (two per row, 3+3 columns), not six-column list rows.
- Each built-in's existing `description` (BuiltinPresets.h) shows in the HINT line for the lit preset.
- Q163: a click on a preset loads it and the panel STAYS OPEN; it closes on a click on the PRESET box (same as
  other drop-downs after Q161: eatRelease), Esc, or a click outside; Enter on a preset loads and closes.
  While open, PC letters go to the list. PLAY ANYWHERE (keyboard hook) and the MPK225 keep playing.
- Q165 + Q168 + Q169 = A: PLAY ANYWHERE stops being a separate mode. The play pad gets ONE switch,
  KEYS: PAD IN FRONT / ALL WINDOWS (ALL WINDOWS = the existing keyboard hook in include\PlayAnywhere.h takes the
  note rows from every program). F9 flips it from any window (default key now F9 instead of Scroll Lock:
  PlayAnywhere.h ~34, ChordsGui.h ~1878; ini `keysarm=` still read, saved settings keep their own key). F9 with
  the pad closed opens the pad and turns ALL WINDOWS on. Remove: MENU > TOOLS PLAY ANYWHERE, WHILE ON, the
  STRIP/HIDE behaviour and the shrinking strip (`keysanywhere=` ignored when read); the pad stays full size.
  MENU > TOOLS keeps PLAY PAD; ON/OFF KEY stays only if it sits cleanly on the grid next to it (else ini only).
  Keep all safety: starts as PAD IN FRONT every run, tray icon corner while ALL WINDOWS, panic keys from any
  window, every note ends on switch-off/lock/sleep/quit, hook-drop detection, admin-window limit in the guide.
  Update test_play_anywhere.cpp and self-test step 36 to match.
- Every bug in D:\000 software projects\MPK225 OpenKlave\.goal\audit3\MERGED.md sections "Bugs and stale text found"
  and "R8 code bugs" fixed or made impossible by the new design, each one checked off in your final report.
  Key ones: NAME typing must not depend on where the pointer rests (click or Enter starts editing with a caret,
  Esc leaves, Enter saves); Enter on NAME over an existing user preset asks REPLACE/CONFIRM first; loading a
  built-in must not make SAVE shadow it; DELETE acts on the lit user row; CONFIRM DELETE disarms on any other
  pick; wheel stepping over the closed PRESET box must not overwrite the undo snapshot each step (UNDO returns to
  the state before browsing); SAVE With KEY / Without KEY reachable as the guide promises (or guide fixed to
  match a deliberate choice); g.eatRelease cleared when a menu closes because another program was clicked;
  chord-list scroll hit zone sized per zoom (:3008-3010); stale comments/hints listed there fixed.
- MENU: QUIT on its own last row, apart from START WITH WINDOWS (R1).
- Q167 = A: the full play pad stays as it is.
- Tests with fakes only: update/replace the cascade tests and Leia.exe --selftest preset section (~4140-4171)
  for the new panel; all test files pass (test_leia_midi_driver needs --dll args: a RUN-FAIL there without them
  is not a failure); `Leia.exe --selftest` exits 0.
- docs\PC_CHORDS_GUIDE.md PRESET section rewritten in plain words for the new panel; PLAY PAD / PLAY ANYWHERE
  sections (~132-161) merged into one play pad section describing the KEYS switch and F9.
- ONE commit on development/v0.2-chord-pipeline, never pushed. Then copy the new Leia.exe over
  D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe ONLY while Leia is not running (check the process
  list; if it runs, do not close it: write the ask and wait), keep the old one as Leia.previous.exe, verify SHA256.

## Context
- Full review: D:\000 software projects\MPK225 OpenKlave\.goal\audit3\MERGED.md (read all of it first), with
  R7_prior_art.md and R9_new_user.md beside it. Layout A sketch idea from R7: top rows NAME (cols 6-9) + SAVE
  (10-11), UNDO (6-8) + DELETE (9-11); dim labels GROUPS / PRESETS IN <group>; groups cols 6-7, presets cols 8-11
  (232 px at 1X, ~36 letters; cut names show in full in HINT).
- Metrics (include\ChordsGui.h:173-243): 1X canvas 720, column pitch 59, row pitch 19, margin 8, title bar 24,
  gap 4, control height 15; 1.2X 844/69/22/10/28/4/18; 1.5X 1088/89/29/13/36/6/23. Window rows at 1X: y = 29 + 19k.
- All Leia UI is Leia-drawn (pixel font, 16-colour palette, capitals; chord names keep their own case, Am7).
  No native Windows menus. No DAW branding. Plain words in labels.
- Eurythmy is a requirement: one grid, like with like, parts grouped by function. Read
  D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md. Every edge on the column grid.
- Rejected: cascading in any direction; hover-to-open; layouts B-E.

## Relevant files
- D:\000 software projects\MPK225 OpenKlave\include\PopupMenuGui.h - presetPopup (~348-470), listPopup (~486),
  PopupMenu modes flat/cascade/listing (~628-867), key handling (~781-866).
- D:\000 software projects\MPK225 OpenKlave\include\PresetMenu.h - groups, counts, sub-type split.
- D:\000 software projects\MPK225 OpenKlave\include\BuiltinPresets.h - built-ins with `description`.
- D:\000 software projects\MPK225 OpenKlave\include\ChordPresets.h - preset names, Backspace editing (~66-75).
- D:\000 software projects\MPK225 OpenKlave\include\PlayAnywhere.h - default ON/OFF key.
- D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp - runMenu/menuWndProc (~1971), NAME typing
  (~2000-2050), preset drop-down (~2531-2600), load/undo (~911-983), eatRelease (~1927, 3296, 3312).
- D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h - layout, grid, MENU panel, hints (~1170).
- D:\000 software projects\MPK225 OpenKlave\tests\ - test_*.cpp.

## Steps / plan
1. Read MERGED.md, R7, R9, the eurythmy note, and the code above.
2. Build the panel in PopupMenuGui.h (new mode or a new popup), drop the sub-list split, wire it in leia_app_win.cpp.
3. Fix the bug list; F9 default; QUIT row.
4. Tests and self-test; draw check at 1X, 1.2X, 1.5X via the existing render/self-test paths (no real Leia launch).
5. Guide. One commit. Exe copy (Leia closed only).
6. Write .inbox/incoming/leia-preset-redesign.md with one [TRY] ask (A works / B something is wrong) and
   `node "C:/Users/Admin tempt/.claude/tools/work.js" done leia-preset-redesign "<summary>"`; message the parent
   (mpk225-main, local_b02f82b2-b942-4259-9357-f7605535373a) in one line.

## Gotchas
- Build: C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat, then
  `rc /nologo /fo <out>\leia.res tools\chords_gui\leia.rc` and
  `cl /nologo /std:c++17 /EHsc /O2 /W4 /MT /Iinclude tools\leia_app_win.cpp /Fo<out>\ /Fe<out>\Leia.exe /link /SUBSYSTEM:WINDOWS <out>\leia.res`.
  Tests: each tests\test_*.cpp with the same cl flags plus `/link winmm.lib user32.lib gdi32.lib shell32.lib
  comdlg32.lib ole32.lib advapi32.lib`. Build outputs go to your scratchpad, never into the repo.
- Commit: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit -q -F .git\<MSG>.txt -- <paths>`;
  message ends with "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>". Exit 255 from git warnings is harmless.
- Never commit .goal/, .handoffs/, .inbox/, device-backup/, local-test/, local-testsnap/, vendor-downloads/,
  docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md, or anything in research\ (never open research\ either).
- Never push. Never send MIDI or SysEx to the keyboard. Never run vendor .exe files. Never launch the user's real
  Leia (local-test\Leia.exe); --selftest on your own scratch build only. Don't close the user's apps.
- The Bash tool breaks on quotes here: use PowerShell (few calls) plus Read/Edit/Grep/Write.
- You are the sole writer on these files; no other session edits them.
