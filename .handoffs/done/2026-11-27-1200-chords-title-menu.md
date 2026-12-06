[WORK:chords-title-menu]
# Task: Leia title bar: replace SHORTCUT, THEME, ZOOM, HIDE with one MENU drop-down (THEME, ZOOM, HIDE); remove SHORTCUT

## Goal
The user wants the title-bar buttons hidden behind a drop-down menu. Their words: "all these buttons should be hidden behind a drop down menu. i also really dont understand why we would need a shortcut button". Decision (Review Q77 = A, and typed in chat): "drop shortcut, just theme zoom hide in the menu".

## Done when
- Title bar shows only the Leia logo and ONE menu button. The menu opens a drop-down (reuse `popupUnder` in `tools\leia_app_win.cpp`, ~line 1019) with three items: THEME (show current, e.g. "THEME LIGHT"/"THEME DARK" or "Light theme"/"Dark theme" with a check), ZOOM (current size, cycles via existing `cycleZoom()`; or a ZOOM sub-list of sizes that fit — keep `nextZoom`/`zoomFits` "no bigger size fits" note behaviour), HIDE.
- SHORTCUT is gone entirely: control id `C_SHORTCUT`, its button, help text, handler, `makeDesktopShortcut` function (if nothing else uses it), tests, docs. `--tray` startup advice in docs stays, just without "click SHORTCUT".
- Logo click still toggles theme (keep).
- Menu button sits on the grid (pick the cell that keeps eurythmy; right end where HIDE was, cell 5, is the obvious choice; check `tests\test_chords_gui.cpp` ~line 750, which aligns SAVE/DELETE under ZOOM/HIDE — re-anchor that alignment check to whatever now sits in those columns, and make sure the row still reads as one aligned whole). Label: "MENU" (plain word, same pixel font as other buttons).
- Keyboard: menu button focusable in Tab order; Enter/Space opens the menu. Update Tab-order tests (~lines 390-402).
- All 6 tests pass, Leia.exe builds with /W4 /WX, `--selftest --no-ini --snapshot` exits 0 (add/adjust a self-test step that opens the menu via `g.testPick` and checks THEME, ZOOM and HIDE each act), `node tools\chords_gui\check_palette.js` OK.
- `design\chords-gui\DESIGN.md` updated (title-bar row ~line 53, keyboard order ~item 13, table rows for SHORTCUT/THEME/ZOOM/HIDE ~lines 188-216, anything at ~110 and ~288); `docs\PC_CHORDS_RENOISE.md` ~line 29 updated; any mockups/snapshots under `design\chords-gui\` regenerated or updated if they show the title bar. Also fix stale help text "Window size: 1x, 1.5x or 2x" (sizes are now 1X 1.1X 1.2X 1.3X 1.5X 2X).
- Build copied to `D:\000 software projects\MPK225 OpenKlave\local-test\Leia-menu.exe`.
- One commit on branch `development/v0.2-chord-pipeline` (current branch; you work directly in this checkout, no worktree).

## Context
- Leia = Windows tray MIDI chord app (sends to loopMIDI; user records in Renoise). GUI is custom-painted on a cell grid (`include\ChordsGui.h`: `cellRect`, `cellX`, `kTitleBtnY`, `kHeadH`, `put(...)`, `helpFor`), app in `tools\leia_app_win.cpp` (`act()` switch ~line 1130, SHORTCUT case ~1161, self-test ~line 2029).
- Title-bar code: `C_LOGO, C_SHORTCUT, C_THEME, C_ZOOM, C_HIDE` enum ~line 303; layout `title[4]` ~line 434; `put` calls ~537-540 and 568; help text ~606-627; comment ~line 301 mentions SHORTCUT.
- Popup menus already exist: `popupUnder(const Control&, items, current)` returns chosen index, self-test uses `g.testPick`. Preset picker builds nested popups ~line 1042 if you want a ZOOM sub-menu.
- ZOOM: `kZoomNames`, `kZoomCount=6`, `kZoomDefault=4`, `nextZoom(z, fits)`, `cycleZoom()` notes "ZOOM stays at 1X: no bigger size fits this screen" etc. User's screens are 1024x768 (only 1X and 1.1X fit). Keep this behaviour.
- Design rule (paramount): eurythmy and grid symmetry — every control on one grid, like with like, grouped by function. See `D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md`. Removing three buttons must not leave a ragged row.
- Plain wording in UI and notes; no DAW branding.

## Relevant files
- D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h — layout, controls, help text, ini
- D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp — app, act(), popups, self-test
- D:\000 software projects\MPK225 OpenKlave\tests\test_chords_gui.cpp — layout/Tab-order tests
- D:\000 software projects\MPK225 OpenKlave\design\chords-gui\DESIGN.md — design spec
- D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_RENOISE.md — user doc
- D:\000 software projects\MPK225 OpenKlave\tools\chords_gui\check_palette.js — palette check

## Steps / plan
1. Read the code areas above.
2. Replace the four controls with `C_MENU`; remove SHORTCUT code paths.
3. Wire menu to THEME / ZOOM / HIDE via popupUnder; keep logo theme toggle.
4. Update tests and self-test; build and run everything (command below).
5. Update DESIGN.md, docs, mockups.
6. Copy build to local-test\Leia-menu.exe; commit.

## Gotchas
- Build command (cmd, from repo root) — vcvars: `call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"`; tests: `cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /MT /Iinclude tests\<T>.cpp` for test_pc_chord_router test_chords_gui test_smart_chord_map test_chord_families test_chord_engine test_chord_display; resources `rc /nologo /fo <out>\app.res tools\chords_gui\leia.rc`; app `cl ... tools\leia_app_win.cpp /Fe<out>\Leia.exe /link /SUBSYSTEM:WINDOWS <out>\app.res`; then `start /wait "" <out>\Leia.exe --selftest --no-ini --snapshot <out>\snap` and check errorlevel 0. Put build outputs in your scratchpad, not the repo. A ready script: C:\Users\ADMINT~1\AppData\Local\Temp\claude\f33eca1f7fec0777\e0b5a1e1-8731-450d-9fb3-1fd970dc577e\scratchpad\buildmerge.bat (copy and change its output folder).
- Compiler "out of heap space" (C1002/C1060) = machine low on memory (Pro Tools running), not a code fault; wait and retry. Never close the user's apps.
- Bash tool is broken on this machine; use PowerShell (batch commands into few calls; each opens a console) plus Read/Grep/Glob/Edit.
- Commit with: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`, message ending `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Never push.
- Never commit or open `research\`; never commit `.handoffs/`, `.inbox/`, `device-backup/`, `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`, `local-test/`, `local-testsnap/`, `vendor-downloads/`.
- Never send MIDI/SysEx to the keyboard, never flash, never run vendor .exe files. Tests use fakes only.
- Finish: write asks (or "none") to `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\chords-title-menu.md`, then `node "C:/Users/Admin tempt/.claude/tools/work.js" done chords-title-menu "<summary>"`, then message parent mpk225-main in one line. No own artifacts or Review asks.
