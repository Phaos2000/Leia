[WORK:chords-presets]
# Task: MPK225 Chords app: named presets (save / load / delete), the last open feature of the jazz+presets brief

## Goal
The user approved presets per song (Review Q36 "A Both"). The other four features from the same brief (jazz chord types, Drop-2/Rootless voicings, show sent notes, lead-to target chords) are already done and committed by session chords-jazz-build; this one was handed to you because that session ran out of context. The user plays through MPK225-Chords.exe into a loopMIDI port and records in Renoise 3.5+. Design notes: `D:\000 software projects\MPK225 OpenKlave\docs\CHORDS_FEATURE_REVIEW_2026-11-21.md` (presets section; read it first).

## Done when
- Save, load and delete named presets from the pixel GUI. A preset holds everything `saveIni()` writes for the chord setup: key, scale, colour/family, range, voicing, bass, latch, layout, chord knob, every per-note chord choice, and the new `target` (LEAD TO) setting. Decide and document whether device/port lines are left out of presets (recommended: leave ports out, so loading a preset never changes MIDI ports).
- Files: `presets\<name>.ini` next to the settings file, same text format as `saveIni()`. Names sanitised to safe file names (no path separators, reserved names, or control characters; length limit). Never overwrite an existing preset unless the GUI shows that it will (e.g. the button reads "OVERWRITE" or a confirm line appears).
- GUI row works in dark and light themes and from the keyboard (tab order, Enter/Space, typing a name). Help text for each new control, plain English, no Renoise branding.
- Loading a preset releases any sounding notes first (no stuck notes; keep note-off reference counts and latch behaviour correct). MIDI only on the UI thread, as today.
- The last used preset is remembered (e.g. `preset=<name>` in the settings file) and shown on start.
- Tests: router/preset file round trip in `tests\test_pc_chord_router.cpp` (or a new test), GUI tests in `tests\test_chords_gui.cpp`, and app self-test steps (next step number is 22) covering save, load (with a held note released), overwrite indication, delete, and name sanitising. Self-test must use a temp folder, never the user's real presets.
- All four checks pass with /W4 /WX: build.bat tests, test_chords_gui, app `--selftest`, `node tools/chords_gui/check_palette.js design/chords-gui/mockups`. Mockups regenerated, docs updated (`docs\PC_CHORDS_RENOISE.md`, `design\chords-gui\DESIGN.md`).
- One local commit for the feature. Exe copied to `D:\000 software projects\MPK225 OpenKlave\local-test\MPK225-Chords.exe` only if `tasklist` shows MPK225-Chords.exe is not running (otherwise say so).
- Inbox note `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\chords-presets.md` (what changed, how to try it on the keyboard, any questions), then `node "C:/Users/Admin tempt/.claude/tools/work.js" done chords-presets "<summary>"`, one-line message to the parent session, final message 1-2 lines.

## Context
- Branch `development/v0.2-chord-pipeline`, HEAD d655576. Recent commits: 95d18bd jazz chord types, e34b22a voicings, b1942ac sent notes, ae01759 lead-to target chords, d655576 docs. Nothing pushed. Never push.
- Parent session: chords-jazz-build (it will have finished; report to the session that started you). Top session id: local_b02f82b2-b942-4259-9357-f7605535373a.
- Keep earlier user decisions: chord-glyph icon; K5 is the chord knob; the list follows the knob; pads stay dark; no Renoise branding in UI text; plain-English wording.
- Tuning import (.scl/.tun) was rejected. Do not add it. Harmony Improvisator ideas only in our own words and code.
- LEAD TO (target) is stored as `target=off` or `target=1..7` (1 = I); presets must carry it.
- GUI layout: row y=432 holds SHORTCUT (214,432,64,16) and the LEAD TO picker (338,432,96,16, label drawn at x=290). Free space on that row is about x=440..712, or use another row. Control enum in `include\ChordsGui.h` line ~229: `... C_PANIC, C_SHORTCUT, C_TARGET, C_PADS, ...`; enum order is the tab order, so insert new controls where they belong in tab order. Picker popups are listed in a case list in the app (search `case C_TARGET:` in the app file) and `choicesFor(int ctl, const ChordRouter* r)` / `currentChoice` in ChordsGui.h.
- The app's settings path is `g.iniPath` in `tools\mpk225_chords_app_win.cpp` (~line 115, saved ~line 365, set ~line 1430). Self-test runs with `--no-ini`, so give presets a folder you can point at a temp dir in self-test.
- Self-test gotcha: the list follows the last played key on the next refresh; call `refreshAll()` after playing notes before clicking a tile.

## Relevant files
- `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h`: `saveIni`, `loadIni`, `applySetting`.
- `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`: controls, layout, help text, `fillFromRouter`, `View`.
- `D:\000 software projects\MPK225 OpenKlave\include\ChordsGuiModel.h`: tiles and list rows.
- `D:\000 software projects\MPK225 OpenKlave\tools\mpk225_chords_app_win.cpp`: Windows app, setChoice, popups, note release (PANIC path), `--selftest`.
- `D:\000 software projects\MPK225 OpenKlave\docs\CHORDS_APP_CODE_AUDIT_2026-11-21.md`: "Checked, not a problem" list = invariants to keep.
- Tests: `D:\000 software projects\MPK225 OpenKlave\tests\test_pc_chord_router.cpp`, `D:\000 software projects\MPK225 OpenKlave\tests\test_chords_gui.cpp`.
- Build scripts to copy into your scratchpad: `D:\000 software projects\MPK225 OpenKlave\.handoffs\chords-build-full.bat` (app + .res + 13 tests, runs all but test_chords_gui) and `D:\000 software projects\MPK225 OpenKlave\.handoffs\chords-build-extra.bat` (compile and run the test names given as arguments, e.g. test_panel_buttons test_embedded_smart test_mpk225_full_path). Both write to `<script folder>\build`; create that folder first.

## Steps / plan
1. Copy the two .bat files to your scratchpad, `mkdir build`, run the full build for a baseline (`cmd //c "<windows path to bat>"` from bash).
2. Design the preset file handling in a small header (e.g. `include\ChordPresets.h`): sanitise, list, save, load, delete; unit tests.
3. GUI row + help text + keyboard; app wiring (release notes before load; remember last preset).
4. Self-test steps 22+; GUI tests; mockups; palette check; docs.
5. Commit, exe copy, inbox note, work.js done.

## Gotchas
- Commands (bash): build `cmd //c "$(cygpath -w "$SP/build.bat")"`; GUI test + mockups `"$SP/build/test_chords_gui.exe" "$(cygpath -w "$SP/snap")"`; self-test `"$SP/build/MPK225-Chords.exe" --selftest --no-ini --snapshot "$(cygpath -w "$SP/snap")"`; then copy the non-live `chords-*.png` into `design\chords-gui\mockups` and run the palette check.
- Self-test check 17 (speed) is flaky on a loaded machine; rerun once.
- MSVC /W4 /WX traps seen here: C4456 shadowing, C4389 signed/unsigned compare (use static_cast).
- Some files are CRLF; use the Edit tool or node scripts that keep line endings. No python or g++; node is available. Heavy jobs one at a time; few PowerShell calls (each opens a console).
- Never run the app against real devices; never open or send to an MPK225 output port; never send SysEx/MIDI to the keyboard. Never flash, never run `make burn` or wipe scripts, never make firmware images. Never run vendor .exe files.
- Do not commit `.handoffs/`, `.inbox/`, `device-backup/`, `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`, `local-test/`, `local-testsnap/`, `vendor-downloads/`, `research/`. Never open `research\`.
- Commit with `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`, message ending `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- You are a child: no Review window asks; questions go in the inbox note; tell the parent in one line.
