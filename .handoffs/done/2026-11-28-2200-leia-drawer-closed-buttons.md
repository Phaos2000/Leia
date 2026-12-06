[WORK:leia-drawer-closed-buttons]
# Leia: keep PREVIOUS, NEXT, UNDO LIST, REDO LIST visible while the saved list is shut (Q137 A)

Project: `D:\000 software projects\MPK225 OpenKlave`, branch development/v0.2-chord-pipeline (last commits 1bb4908, 7b18663). Never push.

## Problem
The user chose Q137 A. The drawer header sits in the memory-actions row (left 2 cells). PREVIOUS, NEXT, UNDO LIST and REDO LIST take cells 2-5 and are **always visible**. The drawer itself is two rows: the row with `<`, the 8 cells, `>` and STORE, then WHAT FITS NEXT. Closed = 2 rows shorter than open (open heights 640 / 741 / 975 stay).

Today, with the drawer shut, `include\ChordsGui.h` hides every id after C_DRAWER (`inDrawer`, line ~642: `id >= C_DRAWER + 1`; `buildControls` ~line 1031), and the layout makes the shut header full width. The four buttons vanish.

## Fix
- `inDrawer(id)`: start at C_MEM_LEFT, not C_DRAWER + 1. The hide loop in buildControls should use `inDrawer`.
- Layout (`layout(inside, open)`): while shut, the header stays 2 cells and the four buttons keep cells 2-5 in the same row, as when open. Only the cells row and the WHAT FITS NEXT row go.
- The shut header's text is longer ("SAVED LIST EMPTY: PLAY A CHORD, CLICK HERE, PRESS STORE", "..., KEYS 1-8 = 9-16"). It must squeeze, then cut with "...", to fit 2 cells.
- Tab and arrow order: the four buttons stay reachable while shut.
- Tests in `tests\test_chords_gui.cpp`: update any test expecting them hidden or the header full width while shut. Add a test that they are visible and enabled as when open.
- Regenerate the mockups: `test_chords_gui.exe "<project>\design\chords-gui\mockups"`; the -closed- pictures change. Run the palette check.
- Docs: `docs\PC_CHORDS_GUIDE.md` (Saved list > The drawer) and `design\chords-gui\DESIGN.md` (row table line "with the drawer shut the header alone, full width", and exception 18 "full width while shut"). Say the four buttons stay.
- Build with the project's buildlow script (MSVC /W4 /WX, self-test PASS). Copy the exe to `local-test\Leia-audit.exe`; never touch `local-test\Leia.exe`.
- Commit only the changed source, test, doc and mockup files. Use `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit -F <msgfile> -- <paths>`. End the message with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Never commit .goal/, .handoffs/, .inbox/, device-backup/, local-test/, local-testsnap/, vendor-downloads/, docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md.

## Rules
Bash fails here; use PowerShell (few calls), Read, Edit, Write and Grep. Fake MIDI only, never the hardware. No registry writes. Old leia.ini must still load.

Also, cheap and in the same build: (a) the empty WHAT FITS NEXT row shows blank boxes in the open-drawer mockup; it should show its empty text ("WHAT FITS NEXT AFTER Em7: HOLD TO HEAR", or "PLAY A CHORD TO SEE WHAT FITS NEXT" with nothing played) per DRAWER_REVIEW item 21 (`.goal\audit\DRAWER_REVIEW.md`); (b) the FOCUS help for the drawer header is cut at 1X ("Enter or..."): shorten it to fit.

Questions: write them to `.inbox/incoming/leia-drawer-closed-buttons.md` and send the parent (mpk225-main) one line; no Review, no AskUserQuestion. Finish with `node "C:/Users/Admin tempt/.claude/tools/work.js" done leia-drawer-closed-buttons "<summary>"` (asks file written or --no-asks). Final message 1-2 lines.

Done when the four buttons show while shut, the tests pass, the mockups and docs are updated, the work is committed, and the exe is copied.
