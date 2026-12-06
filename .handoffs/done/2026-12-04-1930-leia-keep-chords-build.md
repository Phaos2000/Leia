[WORK:leia-keep-chords-build]

# Task: Build the accepted "keep a chord" workflow (core) as Prototype C, a copy of Prototype A

## Goal
The user found Leia's chord-keeping (ASSIGN, SKETCH, YOUR CHOICE, "pin") confusing. A usability audit proposed a simpler model and the user accepted it in full on 2026-12-04. Build the CORE of it so the user can test it hands-on. Read first, fully:
`D:\000 software projects\MPK225 OpenKlave\work\shared-bank-native\docs\UX_AUDIT_KEEP_CHORDS_01.md` (sections 5, 6, 8 and 9; section 9 records the decisions; section 8.2 overrides section 5 where they differ).

## Done when
- New git worktree `D:\000 software projects\MPK225 OpenKlave\work\keep-chords-native`, branch `feature/leia-keep-chords`, cut from commit f613d3f (Prototype A). Prototype A's worktree `work\fits-next-native` and its build are NOT touched.
- Core changes built and committed there (one or a few commits, message ends with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`):
  1. Press-the-key ASSIGN TO KEY replacing ASSIGN LAST (armed state, prompt `PLAY ANY PIANO KEY`, capture from MPK225 and PC note keys in both main window and play pad, the capturing press sounds the chord, same control twice = "its own key", Esc / focus loss / ~10 s time-out cancel, occupied key needs a second press; CHOOSE FROM LIST... fallback in the right-click menu).
  2. Assigned note box marked by a key-name bar listing its keys (`E3 E4`); remove the 3x3 square (Exception 15); x on hover of a selected box holding one key.
  3. One vocabulary: ASSIGN / UNASSIGN / ASSIGNED everywhere; PIN gone from buttons, HINT, LATEST, grey reasons, MIDI Learn names, PC-key list (keep settings-file keys like `keepcc`/`undocc` for compatibility). Do NOT edit Help (`include\HelpText.h`): who may edit Help is still open; list the Help lines that now disagree in the report instead.
  4. Selection: a click on any chord (LAST PLAYED, TRY NEXT, list row, SKETCH cell, note box) selects and sounds it while held (min ~250 ms; releases a latched chord first) and never changes anything; buttons name their chord (`ASSIGN Em7 TO KEY`, `ADD Em7 TO SKETCH`); a clicked selection holds until Esc. YOUR CHOICE becomes a named action (right-click > MAKE THIS A'S CHORD, or Enter on the list).
  5. One UNDO / REDO for keys, SKETCH and list choices (incl. UNASSIGN ALL KEYS, CLEAR SKETCH, RESET NOTE, RESET LIST CHOICES), naming its step (`UNDO: ASSIGN E4`), not tied to the newest chord.
  6. CLEAR SKETCH on the panel beside UNASSIGN ALL KEYS; both need a second press (ignore a double-click's second half; lapse after ~4 s) and show a count.
  7. Drag: floating box centred on the pointer, outline only; target chosen by the box's centre; whole strip accepts; highlight equals landing; drop outside / on its source / Esc does nothing and never deletes; drop on a note box assigns (with `DROP: E4`, replace guard on occupied).
  8. MOVE TO SKETCH on an assigned box; x / UNASSIGN moves a freed chord to SKETCH unless already there (D4 b).
  10. Settings shipped with the test build have LATCH off.
  11. Note-box drag carries the chord at that box's key, not middle C.
  Also: panel layout of section 5.6 (one-column SKETCH cells, labels RESET LIST CHOICES, UNASSIGN ALL KEYS, PLAY SKETCH mode name, strip title `SAVED CHORDS: n, PAGE p OF q`), all on the existing 6-column grid; six notes per assignment (`ChordPins`); presets never touch kept keys or SKETCH (already true; keep it).
- DEFERRED (do not build now; list them in the report): LAST PLAYED paging and saved history file (D9), NUMBER PAD / Ctrl+1-8, the "first Ctrl+Z after a settings change only warns" rule, Review 03 rule 2 (TRY NEXT re-rank). Build these only if they fall out for free.
- Existing tests pass, plus new tests for: arm/capture/cancel/time-out, replace guard, single undo across keys+SKETCH+list choices, freeing a key moves the chord to SKETCH, drag drop target from the box centre, no PIN wording left in UI strings (grep test).
- A runnable build at `D:\000 software projects\MPK225 OpenKlave\work\keep-chords-native\build-c\Leia.exe` with its own `leia.ini` (LATCH off), in its own folder so it can run beside A.
- Light and dark screenshots of the main window (and the armed state) checked against the grid; the user has a strict "one grid, like with like, grouped by function" rule: `D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md`.
- Report written to `D:\000 software projects\MPK225 OpenKlave\work\keep-chords-native\docs\KEEP_CHORDS_BUILD_01.md`: what was built, what was deferred, Help lines that disagree, a 10-line "what to try" list for the user. Asks (if any) to `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-keep-chords-build.md`. Then `node "C:/Users/Admin tempt/.claude/tools/work.js" done leia-keep-chords-build "<summary>"`.

## Context
- The user (Leia's designer) tests hands-on and reports findings in plain words. Talk plainly, no codenames, full absolute paths.
- Prototype A = `D:\000 software projects\MPK225 OpenKlave\work\fits-next-native` (branch feature/leia-fits-next, f613d3f). Its build: `fits-evidence\assignment-a\Leia.exe`; build logs in `fits-evidence\assignment-a-*.log` show how it was built (CMake tree `build-vst3`, plus a standalone compile of `tools\leia_app_win.cpp`). Prototype B = `work\shared-bank-native` (has the single-history design in `include\DesktopBankEdits.h` to borrow from; `build-bank-desktop\build-test.cmd` is a working test-build script; its router test needs `#pragma comment(linker, "/STACK:16777216")`).
- Key code: `tools\leia_app_win.cpp` (drag 4400-4610: `sketchSourceItem`, `armSketchDrag`, `sketchDropCell`, `updateSketchDrag`, `finishSketchDrag`; LAST PLAYED click ~3975 `r.pinTrail`; `savedCellMenu` 4286-4321; menu 3540-3560; key handlers 1905-1979, 4684-4794), `include\ChordsGui.h` (`controls()` ~1256, layout 1150-1156, `greyReason` 1323-1356, `controlHelp` 1362+, tile drawing 1649-1656, `sketchLiftRect` 1475-1486, view building 2365-2402, `hintText` 1888-1910), `include\PcChordRouter.h` (604-649 `pinNewest` etc.), `include\PopupMenuGui.h` (CLEAR SKETCH at 242), `include\MidiLearn.h`, `include\QwertyKeys.h`, `include\ChordPresets.h` 91-92.

## Gotchas
- Do NOT modify: the installed release, Prototype A or B worktrees/builds, Help, firmware, CPU-optimization, or SEQ/ARRANGE work. No pushes, no releases.
- Builds at BelowNormal priority, at most two parallel jobs, not overlapping other CPU-heavy work.
- Minimise PowerShell calls (each opens a visible window); hide/close GUI test windows you launch.
- The user may have Prototype A running; never touch its settings or SKETCH.
- git prints "unable to find all commit-graph files" warnings; harmless.
- This is a large multi-file job: if context gets near ~150k, use the handoff skill to continue in a fresh session (re-register under the ledger as the handoff skill says).
