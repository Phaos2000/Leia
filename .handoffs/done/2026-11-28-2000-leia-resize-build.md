[WORK:leia-resize-build]
# Task: Leia resize: sizes that look exactly the same, just bigger, plus a drag that snaps between them

## Goal
The user wants Leia bigger without any change in look: "i want it to look the same, just bigger. that means no smoothing or warping". Their own screen is small (1024x768, work area 1024x728) and today only about 1.2X fits there. They also worry how Leia looks for other users on 1080p, 1440p and 4K screens, which they cannot test. They chose plan A (Review Q89):
- draw about 1.2X and 1.5X natively (a real redraw on a bigger grid with a bigger hand-made pixel font, not a stretch),
- add whole-number sizes 3X and 4X (2X exists),
- let the user drag a window corner, snapping to the nearest available size,
- previews for other screen sizes.

## Done when
- Every size is either a whole-number pixel copy of 1X (2X, 3X, 4X: nearest neighbour, exact) or a native redraw (about 1.2X and about 1.5X) drawn on its own grid with its own pixel font. No other stretched size remains (today's 1.1X, 1.2X, 1.3X and 1.5X are non-whole stretches, which the user calls warping: remove them).
- 1X output is byte-identical to today (add a regression check against the current snapshots).
- The native sizes obey the same grid rules as 1X: twelve columns, rows on one pitch, every edge on a column or row edge, text on the character grid, the same exceptions (see the comment at the top of `include\ChordsGui.h` and `design\chords-gui\DESIGN.md` "Grid"). Grid symmetry and eurythmy are requirements: `D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md`.
- The native 1.2X size fits a 1024x728 work area with its title bar (check the real outer height). The 1.5X size fits 1080p.
- The play pad window (MENU > PLAY PAD) follows the same sizes.
- Dragging a window edge or corner keeps the aspect ratio and snaps to the nearest size that fits the monitor (WM_SIZING / WM_GETMINMAXINFO; Leia has its own title bar, check how the window is framed). The ZOOM menu entry lists the same sizes. Opening still picks the biggest size that fits; a saved size that no longer fits steps down.
- `leia.ini` `zoom=` keeps working: old words (1, 1.1, 1.2, 1.3, 1.5, 2) map to the nearest new size.
- Self-test (`--selftest --no-ini --snapshot <dir>`) renders every size and checks it (grid, palette, fits). `tools\chords_gui\check_palette.js` passes. All tests pass at /W4 /WX.
- Snapshots of each native size in dark and light, and a preview sheet showing Leia on 1024x768, 1366x768, 1080p, 1440p and 4K at the size it would open. The parent already made whole-number previews with `C:\Users\ADMINT~1\AppData\Local\Temp\claude\f33eca1f7fec0777\e0b5a1e1-8731-450d-9fb3-1fd970dc577e\scratchpad\resize_preview.js` (output in `D:\000 software projects\MPK225 OpenKlave\local-testsnap\resize-preview\`); redo them so they include the native sizes.
- Committed in small steps on `development/v0.2-chord-pipeline` (not pushed). Build at `D:\000 software projects\MPK225 OpenKlave\local-test\Leia-resize.exe`.

## Suggested order (commit after each)
1. Whole-number sizes 2X/3X/4X plus the snapping drag, with the stretched sizes removed. Quick and safe.
2. Turn the layout constants (today `inline constexpr` in `include\ChordsGui.h`, lines ~24-80, and everything derived from them) into a metrics set per size, with 1X identical. Watch the many static_asserts: keep them as checks per size.
3. A larger hand-made pixel font for each native size (`include\ChordsGuiFont.h` holds today's font; today's text sits on a 6 px character grid, `kFontH` tall). Same letter shapes, same weight look: draw them, do not scale them. Icons (`include\ChordsGuiIcon.h`) likewise.
4. Native ~1.5X, then native ~1.2X. Pick exact numbers so the grid rules hold (canvas width a multiple of 4 for DIB rows). Write the chosen numbers and why into DESIGN.md.
5. Previews, docs (`docs\PC_CHORDS_RENOISE.md` mentions ZOOM), self-test.
If the native redraw proves impossible to do well (for example, the font cannot keep its look), stop after step 1, write why in the asks file with mockups, and report. Do not ship a weak native size.

## Context
- The app is Leia: a Windows tray MIDI chord app (`tools\leia_app_win.cpp`, Win32, one file) with all drawing in `include\ChordsGui.h` on a 720x583 canvas of 16 palette colours. `paint()` (around line 870-913 of `tools\leia_app_win.cpp`) stretches the canvas nearest-neighbour by `kZoomTenths` (`include\ChordsGui.h:329-334`). `SetProcessDPIAware()` (around line 3061) means Windows display scaling does not enlarge Leia; keep that (we scale ourselves).
- The play pad was just added (commits b2fe301..565b6e4): `include\QwertyKeys.h`, pad drawing in `include\ChordsGui.h`, the pad window in `tools\leia_app_win.cpp`.
- Host-neutral wording; no music-program names in the UI. Plain words in UI and docs.
- You are the only writer on `tools\leia_app_win.cpp`, `include\ChordsGui*.h`, `include\PcChordRouter.h` and `tests\` while you run.

## Relevant files
- `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`: layout grid, drawing, zoom table, ini.
- `D:\000 software projects\MPK225 OpenKlave\include\ChordsGuiFont.h`, `include\ChordsGuiIcon.h`: font and icons.
- `D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp`: window, paint, menu, self-test.
- `D:\000 software projects\MPK225 OpenKlave\tests\test_chords_gui.cpp`: host-side rendering tests and PNG mockups.
- `D:\000 software projects\MPK225 OpenKlave\design\chords-gui\DESIGN.md`: grid rules and numbered exceptions.
- `D:\000 software projects\MPK225 OpenKlave\tools\chords_gui\check_palette.js`, `pngio.js`: PNG checks (node built-ins only).

## Gotchas
- Build: `C:\Users\ADMINT~1\AppData\Local\Temp\claude\f33eca1f7fec0777\e0b5a1e1-8731-450d-9fb3-1fd970dc577e\scratchpad\buildmerge.bat` (vcvars64 for VS 18, 7 test sets, rc, Leia.exe /W4 /WX, self-test with snapshots, palette check). Copy it into your own folder and change the output path; then copy the exe to `local-test\Leia-resize.exe`. "Out of heap space" from cl means low memory, not a code fault: retry.
- Bash is broken here; use PowerShell, and batch commands (each call opens a visible console). Close any test window you open; never close the user's own running Leia.
- Commit with: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`, message ending `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Use a pathspec. Never commit `.handoffs/`, `.inbox/`, `.goal/`, `device-backup/`, `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`, `local-test/`, `local-testsnap/`, `vendor-downloads/`, or anything in `research\`. Never push.
- Never send MIDI or SysEx to the keyboard; tests use fakes only. Never run vendor .exe files.
- Questions for the user: write them to `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-resize-build.md` (short, tagged [ASK now|later], with options), then tell the parent (mpk225-main, local_b02f82b2-b942-4259-9357-f7605535373a) in one line. Do not use the Review tool yourself.
- Finish: `node "C:/Users/Admin tempt/.claude/tools/work.js" done leia-resize-build "<summary>"` (needs the asks file or `--no-asks`), then message the parent in 1-2 lines.
