[WORK:chords-grid-rework]
# Task: Chords app layout rework: every control, label and word on the 12 note-tile columns (mockups first)

## Goal
The user looked at the chord app after the first grid tidy (commit 3498baf) and said it "looks exactly the same". That commit only evened widths inside each row. The user now wants a real rework (Review Q61: "yes, text and words snapped"; then "mockups"):
- Every row of controls snaps to the same 12 columns as the 12 chord tiles (C .. B), so edges line up vertically down the whole window, not just within a row.
- Text and words snap too: labels (KEYBOARD IN, SEND TO, KEY, SCALE, KEYS, COLOUR, RANGE, VOICING, FAMILY, LEAD TO, KNOB, PRESET, NAME ...), readout text in the green display, list columns, and the status lines start on column edges (or on a declared sub-grid of the column), and their baselines sit on the row grid.
- Mockups first: the user approves the look before anything merges.

## Layout to build (from the adversarial layout review)
Read `D:\000 software projects\MPK225 OpenKlave\local-test\grid-rework\layout-review.md` in full first (it is outside the repo; read it by that absolute path). Build its section 3 layout, "six cells on the twelve columns":
- One cell = two tile columns = 114 px; cell starts x 8, 126, 244, 362, 480, 598. Allowed widths 114, 232, 350 (display only), 704. Every row is halves (3+3) or thirds (2+2+2) and fills all six cells.
- Rows and groupings exactly as its table: SHORTCUT moves to the title bar with THEME/ZOOM/HIDE; all mode-only controls in one row (SMART half left: COLOUR, RANGE, LEAD TO; FREE half right: FAMILY, SNAP TO KEY); BASS/LATCH/STRUM in their own play row; knob readout + LEARN + CLEAR together, readout drawn as a sunken readout, not an editable field; ports row and presets row both thirds; vertical rhythm restored (display 72, tiles 53, list 148 = 13 rows).
- Write its 13 exceptions into DESIGN.md. For exception 5 (even-width boxes cannot centre text exactly), pick one rule and test it. Check exception 11 (longest LEAD TO string fits one cell, 15 chars) before committing; if it does not fit, say so in the inbox note with the options.
- Make mockups of two variants so the user can choose: F = labels above their boxes (window 621 tall, the review's choice) and D = labels inside the pickers ("KEY: C", window 526 tall, same cells). Commit F as the app's layout; keep D as mockup images only (or behind a test-only switch), and ask in the inbox note which one the user wants.
- The review sketch shows the title as "LEIA": ignore that, keep today's title text (the rename is a later task). Draw the "Never send to the input keyboard" tick box spot (ports row, x 480, two cells) as a disabled placeholder in the mockups only; the rename task wires it.

## Done when
- Work happens on branch `chords-grid-rework` in your own worktree, based on `development/v0.2-chord-pipeline` HEAD (d7785fa or later). One or a few local commits there. Never push, never merge into the development branch yourself.
- Before/after mockups (light and dark, all states in design/chords-gui/mockups) rendered from the real drawing code via the app's `--selftest --no-ini --snapshot <dir>` path, plus a contact sheet, and an overlay image of the new layout with the 12 column lines and row lines drawn on top so the user can see the snapping. Copy the after images, the overlay and one before image into `D:\000 software projects\MPK225 OpenKlave\local-test\grid-rework\` (not committed).
- design/chords-gui/DESIGN.md describes the new grid: the 12 columns (content 704 px from x 8; tiles 55 px wide with 4 px gaps, so column k starts at x 8 + 59k), how controls span whole columns, the text sub-grid (font cell width/baseline), and every exception with its reason.
- checkGrid in tests/test_chords_gui.cpp asserts that every control's left and right edges fall on a column edge (start of a column or end of a column) and every label/text start falls on the declared text grid, at 1x and 2x zoom. Arrow-key focus order still works and is updated for the new positions.
- All four checks pass (below). Build clean /W4 /WX.
- Leave room in the top row (KEYBOARD IN / SEND TO) for a coming tick box "Never send to the input keyboard" (a later rename task adds it); show its planned spot in the mockups as a disabled tick box only if that fits the grid cleanly, otherwise describe the planned spot in DESIGN.md.
- `.inbox/incoming/chords-grid-rework.md`: short note with the image paths, the branch name and commit ids, and any questions (for example two layout options if one choice is a matter of taste). Then `node "C:/Users/Admin tempt/.claude/tools/work.js" done chords-grid-rework "<summary>"` and a one-line SendMessage to the parent (mpk225-main, local_b02f82b2-b942-4259-9357-f7605535373a).

## Context
- The app: tools/mpk225_chords_app_win.cpp, a Windows tray chorder (reads a MIDI keyboard, sends chords to loopMIDI). Drawing is in include/ChordsGui.h (pixel-drawn 720-wide canvas, 16-colour palettes light/dark, bitmap font, no Windows code), model in include/ChordsGuiModel.h, presets in include/ChordPresets.h.
- Grid constants today (include/ChordsGui.h): kW 720, kMargin 8, kContentW 704, kGap 4, control height 15, row pitch 19. Button widths 71/91/45 from 3498baf no longer need to be kept; pick widths that span whole columns (1 col = 55, 2 = 114, 3 = 173, 4 = 232 ...). Odd widths centre text exactly; if a span gives an even width, note how text is centred.
- Current look: compare git show 3498baf^:design/chords-gui/mockups/chords-playing-light.png with the current file; also in local-test\grid-compare\.
- Rows today: title bar (title + THEME/ZOOM/HIDE), ports row, running line, green display, OFF/SMART/FREE + KEY + SCALE + KEYS, COLOUR/RANGE/VOICING/FAMILY/SNAP TO KEY, chord-on-each-note caption, 12 tiles, "Chords for A" line, chord list, RESET NOTE/RESET ALL/PANIC/SHORTCUT/LEAD TO, KNOB/LEARN/CLEAR/BASS/LATCH/STRUM, PRESET/NAME/SAVE/DELETE, status lines. PAD CONTROLS was removed (d7785fa).
- The user's design rules: D:\000 software projects\TECH-WIKI\design\USER_DESIGN_PRIORITIES_ERA_GRID_UX_20261101.md sections 2 and the acceptance checklist: one declared grid; same-size buttons in a set; centred padded text; flush edges; no staggering; rows justified to fill; accidental one-pixel drift is a defect; exceptions written down. Keep the existing retro look (font, palette, VFD display); this is layout, not restyling.
- A separate rename task will follow later (app name not chosen yet; it removes "MPK225" from the title and adds the tick box). Do not rename anything now; keep your changes to layout so the rename merges cleanly.
- Q59 (icon colours) is also for the later rename task. Do not touch icons.

## Build and checks
vcvars64: `C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat`. Outputs in your scratchpad, never the repo.
- `rc /fo <out>\mpk225-chords.res tools\chords_gui\mpk225-chords.rc`
- App: `cl /std:c++17 /EHsc /O2 /W4 /WX /MT /Iinclude tools\mpk225_chords_app_win.cpp /link /SUBSYSTEM:WINDOWS <res>` (add libs the existing build needs: see `#pragma comment` lines in the .cpp)
- Tests: tests\test_chords_gui.cpp, tests\test_pc_chord_router.cpp (same flags, no /MT)
Checks: 1) test_pc_chord_router.exe 2) test_chords_gui.exe 3) `MPK225-Chords.exe --selftest --no-ini --snapshot <dir>` exit 0 and PASS 4) `node tools/chords_gui/check_palette.js`.
No python or g++. Files use LF; check no CRLF/NUL with node. Watch MSVC C4456/C4389. Use the Edit tool for C++ with backslash escapes. You can view PNGs with the Read tool to check your mockups.

## Hard rules
- Never run the app against real MIDI devices; never send SysEx or MIDI to a keyboard; never flash; never `make burn`; never run vendor .exe files. The self-test with --no-ini and fakes only.
- Do not copy anything into local-test except the images named above (the user runs local-test\MPK225-Chords.exe; leave it alone).
- Never push. Never commit `.handoffs/`, `.inbox/`, `device-backup/`, `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`, `local-test/`, `local-testsnap/`, `vendor-downloads/`, `research/`. Never open `research\`.
- Commit: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`, message ends `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Plain wording; no DAW branding in the UI.
- As a child: no Review asks; questions go in the inbox note. Minimise PowerShell; use Bash.
