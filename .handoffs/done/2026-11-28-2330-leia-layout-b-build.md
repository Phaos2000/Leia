[WORK:leia-layout-b-build]

# Task: Leia lower panel redo (layout B "PRESETS IN TITLE"), size fixes, and the 11 confirmed bugs

## Goal
A brand-new user must understand Leia's lower panel at first sight, and 1.2X must fit a 1024 x 768 screen (work area 728 high) with the sketch open. The owner chose every design point below in the Review window; build exactly that.

## Done when
- Layout B is built as in `D:\000 software projects\MPK225 OpenKlave\.goal\audit2\MERGED.md` section 4 ("Layout B, bolder"), with the names below. 1.2X canvas 661 open / 617 shut (+29 title bar = 690 / 646 <= 728); 1X 571 / 533. The height asserts at include\ChordsGui.h:285-291 and buildLayout row numbers updated; grid symmetry kept (one 12-column / 6-cell grid, 19 px pitch at 1X, 22 at 1.2X; rules between groups move with them).
- The size fixes (below) and all 11 bugs in MERGED.md section 2 are fixed, each with a test using fakes.
- MERGED.md section 5 items 1-8 and 10-12 done (9, renames KEYS/LATCH/RANGE, is owner taste: leave as is). Item 13 is for later.
- Mockups regenerated (`D:\000 software projects\MPK225 OpenKlave\design\chords-gui\mockups\`, all sizes and both themes), checked by eye with the Read tool, incl. the -1.2x- ones.
- Full test suite passes, both architectures as before. Commits on branch development/v0.2-chord-pipeline (never push).
- `D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_GUIDE.md`: only replace old words (SAVED LIST, STORE, SAVE, PANIC, UNDO LOAD, the pedal-or-knob row location) so it is not wrong; the full rewrite is a later task.
- Asks (if any) in `.inbox/incoming/leia-layout-b-build.md`; `work.js done leia-layout-b-build "<summary>"`.

## Decisions (owner, final; do not reopen)
- Layout B (Q157): title strip = logo (cells 0-1), PRESET: <NAME> drop-down (2 cells, in cells 2-4; checked free: ChordsGui.h:832-835 puts MENU in cell 5), MENU. The drop-down lists presets and holds NAME: TYPE ONE, SAVE PRESET, DELETE PRESET (CONFIRM DELETE) and UNDO PRESET LOAD. Rows: actions; last played; rule; sketch header; sketch cells (open only); rule; fits next (open only). Foot: LATEST (was LAST) and HINT (was FOCUS); the HELP foot line goes (its text, incl. the tray-icon legend, goes to the later HELP window; keep it in a constant for that). The status row at the top stays only if MERGED.md layout B keeps it; follow section 4 exactly.
- Pedal-or-knob row moves to MENU > MIDI > PEDALS AND KNOBS (same picker, readout, LEARN, CLEAR), a Leia-drawn panel/pop-up on the grid.
- Last-chords caption row removed; the last-played row gets a dim label cell LAST PLAYED: and an empty-state cell PLAY A CHORD; pinned chord's lamp lit.
- The saved list is now SKETCH (Q158). Header "SKETCH 3/11: Em7, PAGE 1/2", "SKETCH EMPTY: PLAY, THEN ADD", shut "SKETCH EMPTY: CLICK TO SHOW" (<= 35 chars). Buttons: ADD TO SKETCH (stays visible while shut), PLAY PREVIOUS, PLAY NEXT, UNDO SKETCH, REDO SKETCH (hidden while shut; Ctrl+Y still works), EXPORT SKETCH if there is such a button, PAGE < / PAGE >. Rename every user-visible SAVED LIST / STORE / LIST word, incl. status messages, saved-cell menu, settings help text. Internal code names may stay.
- Fit row: dim label cell FITS NEXT:, suggestions name first ("Dm7 ii").
- Presets (Q155): unchanged content (key, scale, voicing, mode, chord per note); SAVE PRESET's status message says pins and the sketch are not kept.
- Chord names keep their own case (Q154): Am7, Cmaj7 - the one exception to all-capitals; all other runtime text goes through upper().
- Smaller points (owner did not object, P253): Ctrl+Z / Ctrl+Y undo the sketch only while focus is in the sketch group (status line says so elsewhere); PANIC becomes ALL NOTES OFF in the actions row; the hint line follows the mouse, else the focus. UNDO PIN only ever undoes pins.
- Size fixes (M53, M57, M58, Q150 A): every ZOOM size always choosable, never greyed; if a size overflows the screen, the status line says by how many pixels; the title bar is kept on screen so the window can be dragged; at a size that fits only with the sketch shut, opening the sketch drops to 1X and shutting returns to the chosen size by itself; Leia remembers the chosen size (zoom= is saved at ChordsGui.h:~1979 but startup steps down at tools\leia_app_win.cpp ~3136/3143: reopen at the chosen size; never write the temporary 1X drop to the file). zoomFits uses frameFor(zoom,1) at tools\leia_app_win.cpp:~1037, which assumes open: judge open and shut separately. With layout B, 1.2X fits open on 1024 x 768, so the drop mainly matters at 1.5X and up.

## Relevant files
- `D:\000 software projects\MPK225 OpenKlave\.goal\audit2\MERGED.md` - the spec: bugs (section 2), layout B (4), other fixes (5). Reports 01-20 beside it for detail.
- `D:\000 software projects\MPK225 OpenKlave\.goal\audit3\` - naming reports (SKETCH label lengths in 03-label-fit.md).
- `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h` (Metrics, buildLayout, drawing, labels), `include\PcChordRouter.h`, `include\PopupMenuGui.h`, `include\QwertyKeys.h`, `include\ChordsGuiModel.h`, `tools\leia_app_win.cpp`, `tests\`.
- Design rule: `D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md` (one grid, like with like, grouped by function).

## Not in this task (later children)
Play anywhere (Scroll Lock hook, strip; MERGED.md section 6) - but do fix bug 10 now (Scroll Lock never a panic key). HELP window and the guide rewrite. Copying to local-test\Leia.exe.

## Gotchas
- The Bash tool is broken here; use PowerShell, batched, few calls. Never run the real Leia or any vendor .exe; tests use fakes. Never send MIDI or SysEx to the keyboard. Never open or commit `research\`. Never commit .goal/, .handoffs/, .inbox/, device-backup/, local-test/, local-testsnap/, vendor-downloads/, docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md.
- Commit: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit -F <msgfile> -- <paths>`, message file UTF-8 without BOM, ending "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>". Never push.
- Do not overwrite local-test\Leia.exe. No DAW or brand names in the UI. Plain words; all capitals except chord names.
- You are the only writer on ChordsGui.h, PcChordRouter.h, leia_app_win.cpp and tests\.
- Child rules: no Review posts, no artifacts; asks go to .inbox/incoming/leia-layout-b-build.md and a one-line SendMessage to the parent (mpk225-main); final message 1-2 lines; finish with work.js done.
