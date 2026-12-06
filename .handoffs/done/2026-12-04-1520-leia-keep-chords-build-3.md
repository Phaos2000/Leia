[WORK:leia-keep-chords-build-3]
# Task: Finish the Leia keep-chords build (build, fix, test, screenshots, report, commit)

## Goal
Finish the keep-chords build of the Leia app in the worktree `D:\000 software projects\MPK225 OpenKlave\work\keep-chords-native` (branch `feature/leia-keep-chords`). The code is written. What is left: build, fix compile errors and the self-test, update tests, take screenshots, write the report, and commit. The previous session (leia-keep-chords-build-2) ran out of context during the first build.

Parent for the completion note: session `local_ee7fc502-7383-480c-8b0e-2b09207df0a1` (leia-bank-sketch-2). Send it one short SendMessage when done. Commit locally; never push.

## Hard rules
- Write files ONLY inside `D:\000 software projects` (in practice: only inside the worktree). Never write to C:, and never to another D: folder. build-test.cmd sets TEMP/TMP to `<worktree>\.tmp`.
- Do not edit `include\HelpText.h`.
- Do not modify:
  - the installed release
  - Prototype A (`work\fits-next-native`) or Prototype B (`work\shared-bank-native`), which are read-only
  - Help, firmware, CPU optimisation, or SEQ/ARRANGE
- Builds run at BelowNormal with at most two parallel jobs. Keep PowerShell calls to a minimum; use Bash and `cd` into the worktree in each command. Hide or close any GUI windows you launch.
- Commit only your own files. Never stash, reset or switch branches.
- Talk in plain words and give full absolute paths.

## Specification (read these first)
- The brief, with the full done-when list (items 1-11 and the layout): `D:\000 software projects\MPK225 OpenKlave\.handoffs\done\2026-12-04-2200-leia-keep-chords-build-2.md`. The original brief is `...\.handoffs\done\2026-12-04-1930-leia-keep-chords-build.md`.
- The audit: `D:\000 software projects\MPK225 OpenKlave\work\shared-bank-native\docs\UX_AUDIT_KEEP_CHORDS_01.md`, sections 5, 6, 8 and 9 (8.2 overrides 5).
- User decisions:
  - D1 a: one exact key per assignment.
  - D2 a: SKETCH is the one saved place.
  - D3 a: one UNDO with named steps.
  - D4 b: a freed key's chord goes to SKETCH unless SKETCH already has it.
  - D5 a: a drop on a note box assigns the chord.
  - D6 b: presets never carry assigned keys or SKETCH.
  - D7 a: keep both YOUR CHOICE and ASSIGN, drawn differently.
  - D8 a: build on Prototype A plus Prototype B's single history.
  - D9: deferred.

## Already done (uncommitted, in the worktree)
- New `include\KeepChords.h` contains:
  - KeepHistory, AssignArm, TwoPressConfirm, DropStrip/dropCellAt/dropLanding, freeKey and keysHolding.
  - New tests in `tests\test_keep_chords.cpp`.
- Router, GUI and model edits: `include\PcChordRouter.h`, `ChordPins.h`, `ChordMemory.h`, `MidiLearn.h`, `ChordsGui.h` (layout; drag box centred on the pointer, outline only), `PopupMenuGui.h` (SC_MOVE_TO_SKETCH, SC_MAKE_CHOICE, "ASSIGN: CHOOSE FROM LIST...").
- Test edits: `tests\test_pc_chord_router.cpp` and `tests\test_chords_gui.cpp`.
- `tools\leia_app_win.cpp` is fully wired:
  - **Selection and held click:** memoryHoldStart covers trail, tile and list. A click sounds for at least 250 ms (TIMER_HOLD_END) and sets the selection `g.sel`.
  - **Note boxes:** tile helpers tileTrailKey, tilePinnedKey, tileOriginKey and tileDropKey. sketchSourceItem plays a tile at its own key.
  - **ASSIGN:** C_KEEP arms an AssignArm. assignCapture sits in onShortIn and padNote.
  - **UNDO:** C_UNDO and C_MEM_REDO go through keepUndo (KeepHistory). keepName names each step. keepResync runs in loadDone and undoPresetLoad.
  - **Two-press clears:** C_CLEAR_PINS and C_CLEAR_SKETCH use TwoPressConfirm.
  - **Freeing a key:** unassignKey uses freeKey, from the tile x, from the menu's UNASSIGN or MOVE TO SKETCH.
  - **Drag:** uses sketchStrip/dropCellAt/dropLanding. A drop on a note box assigns, with a replace guard. The remove branch is gone.
  - **List:**
    - A click on a list row only selects it and sounds it.
    - Right-click on the list opens a menu: MAKE THIS X'S CHORD, ADD TO SKETCH, CHOOSE FROM LIST.
    - Enter on the list applies YOUR CHOICE.
  - **Esc** cancels, in order: ASSIGN, the clears, then the selection.
  - **Timers and focus:** TIMER_KEEP handles the 10 s time-out. Focus loss cancels an armed ASSIGN.
- `build-c\leia.ini` is created: a copy of `work\fits-next-native\fits-evidence\testable\fits-next-user-settings.ini` with only line 24 changed to `latch=off`. Verified with diff.
- `build-c\build-test.cmd` and `.gitignore` exist (untracked; commit them).

## Steps
1. Check that no stray `cl.exe` is still compiling `leia_app_win.cpp` from the stopped build (`tasklist //FI "IMAGENAME eq cl.exe"`). If one is, let it finish or end it, but only if it is from this worktree.
2. Build everything (the app compile takes 10+ minutes, so run it in the background):
   `cd "/d/000 software projects/MPK225 OpenKlave/work/keep-chords-native" && cmd //c "start /belownormal /wait /b build-c\\build-test.cmd"`
   For the tests only, append ` tests`. The app builds with /W4 /WX, so every warning is an error. The self-test log is `build-c\selftest.log`.
3. Fix compile errors. Likely spots:
   - unused variables (`d` in onMouseUp; `sketchArea` may now be used only by onWheel)
   - `App::Selection` naming
   - `g.selKey` versus `g.view.selKey`
   - the type of `v.tileKeyCount`
4. Fix the self-test expectations in `tools\leia_app_win.cpp` (the line numbers are approximate):

   | What changed | Lines | Note |
   |---|---|---|
   | "UNDO ASSIGN" label | ~5841 | |
   | CONFIRM CLEAR, now press again via TwoPressConfirm | 7516-7610, 8031-8047, 8138-8234, 8289-8400, 8474-8534, 7864-7869, 8788-8792 | the self-test must fake the time with `g.clearKeys.at -= 1000` before the second press |
   | C_MEM_UNDO focus | 7753, 7777-7797 | |
   | Drag lift position, now centred | 8270-8390 | |
   | Tile and list clicks | various | a list click no longer applies the row; tiles no longer pinTrail |
5. Update the layout assertions in `tests\test_chords_gui.cpp` (around lines 165, 240-412, 2273-2340, 2508 and 2737). Also check `tests\test_chord_fit_explore.cpp:53` and `tests\test_sketch_mode.cpp:137`.
6. Make all of these pass: test_pc_chord_router, test_chords_gui, test_chord_memory, test_qwerty_keys, test_keep_chords, `--selftest`, and testNoPinWords. The helper `.tmp\pins.js` lists PIN words.
7. Take screenshots in light and dark, of the main window and of the armed ASSIGN state, into `work\keep-chords-native\docs\`. Check them against the Eurythmy grid (TECH-WIKI design note). Long labels must stay legible.
8. Write the report `work\keep-chords-native\docs\KEEP_CHORDS_BUILD_01.md`. It covers:
   - What was built.
   - Deferred items:
     - D9: LAST PLAYED paging and a history file.
     - NUMBER PAD and Ctrl+1-8.
     - The first Ctrl+Z after a settings change only warns.
     - Review 03 rule 2: the TRY NEXT re-rank.
   - The Help lines that disagree with the new wording. Grep HelpText.h for PIN, CONFIRM CLEAR, UNDO SKETCH, ASSIGN TO KEY and DROP TO REMOVE.
   - That the VST3 plugin (`plugin\source\EditorModel.h`, `MemoryEdits.h`) was NOT updated.
   - A 10-line "what to try" list.
   - That UNASSIGN ALL KEYS uses pins.clearAll, not freeKey on each key, so SKETCH is not flooded; UNDO brings the keys back.
   - That MOVE TO SKETCH and UNASSIGN do the same thing.
   - That a note box with no played key falls back to 60+pc.
   - The C: audit:
     - Nothing lasting was created on C:.
     - The old scratchpad `C:\Users\ADMINT~1\AppData\Local\Temp\claude\f33eca1f7fec0777\fde739fd-4965-43dd-afbe-046c4a2b8e97` is 8 KB and empty.
     - Not from this task: about 497 MB of `leia-*` folders and five .cjs scripts in `C:\Users\Admin tempt\AppData\Local\Temp`, dated 2026-12-03. The largest are leia-vst3-full at 397 MB, leia-help-r02 at 11 MB and leia-opt-build at 9.7 MB.
     - These are listed for the user's decision. Nothing was deleted.
9. Commit on `feature/leia-keep-chords`:
   - Include the source, the tests, `build-c\build-test.cmd` and `.gitignore`.
   - Leave out build outputs.
   - End the message with "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>".
   - Do not push.
10. Finish:
    - Write asks to `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-keep-chords-build-3.md`.
    - Run `node "C:/Users/Admin tempt/.claude/tools/work.js" done leia-keep-chords-build-3 "<summary>"`.
    - SendMessage the parent `local_ee7fc502-7383-480c-8b0e-2b09207df0a1` with one line.
    - Call wrap_up and give a 1-2 line final message.

## Gotchas
- Python is not available; use node.
- Edit helper: `node .tmp/rep.js <spec>`.
  - Spec blocks look like `@@@FILE path` / `@@@OLD` / text / `@@@NEW` / text / `@@@END`.
  - Each OLD must match exactly once, or nothing is written.
  - It keeps CRLF line endings.
- `KeepChords.h`'s `freeKey` is a global function. The router also has a member `freeKey`; the two do not clash.
- TwoPressConfirm only acts on a second press 500 ms to 4 s after the first.
- Deliverables: `build-c\Leia.exe` and `build-c\leia.ini`.
