[WORK:chords-rename]
# Task: Rename the chord app to Leia and untie it from any one keyboard

## Goal
The user said the chord app has no real relationship to the Akai MPK225: it reads any MIDI input, makes chords and sends them to a loopMIDI port. Remove every MPK225 / Akai mention from the app, rename it Leia, make the output safety rule a setting, and delete the old command-line tool. Commit locally, never push.

## Decisions already made by the user (Review tab "MPK225")
- Name: Leia (say LAY-uh, ancient Greek for smooth, even, level). Used for the window title, tray text, exe (Leia.exe), desktop shortcut, settings file, window class, single-copy mutex, icons/resources and docs.
- Q54: output safety becomes a tick box in the MIDI options: "Never send to the input keyboard". When ticked, the app refuses to open any output whose name matches the chosen input port's name (same rule the app uses to match ports: exact name, then prefix). Default ON. Saved in the settings file (pick a plain key, e.g. `protectinput=on|off`; bad value -> on). Replaces the hardcoded "MPK225" output block (`isMpk225PortName` in include/PcChordRouter.h).
- Q55: delete the command-line tool `tools/mpk225_live_chords_win.cpp` (git history keeps it) and every doc/README part that describes it. Move nothing of its SysEx-capture code into the app.
- Q56: stay in this project folder (D:\000 software projects\MPK225 OpenKlave) for now.
- Q59 icon = B: the exe/shortcut icon uses the light-mode colours; the tray icon follows the app's light/dark setting (light icons when the app is light, dark icons when dark, switching live when the setting changes). Generate both palette sets. Today tools/chords_gui/gen_icon.js draws every icon from `palettes().dark`; the user says it does not match the app's light-mode colours. Rebuild the .ico files, include/ChordsGuiIcon.h and the PNG previews from the light palette (see palettes.js kPaletteLight) per the choice, and rename the icon files to the new name.
- Earlier: pads always pass straight through (PAD CONTROLS was removed in d7785fa); presets leave out knob and pads; middle-C name setting C3/C4/C5 exists (b471d00).

- The layout rework (layout D, commit b80957c) IS merged into development/v0.2-chord-pipeline; build on it. Work on your own branch from b80957c.
- User request 2026-11-22 (chat): "update names to leia and fix icon". The icon fix is the Q59 item above; check the result against the light palette by eye in the PNG previews and give the parent direct paths to them.
- A preset-library session is running on its own branch and edits include/ChordPresets.h, the presets folder and docs/PC_CHORDS_RENOISE.md preset parts. Keep your edits there to renames and strings so the two merge cleanly; list any overlap in the inbox note.

## Done when
- No "MPK225", "MPK", "Akai" or "Klave" anywhere the user can see: window, tray, menus, status lines, selftest output, exe/shortcut/settings names, the app's docs (docs/PC_CHORDS_RENOISE.md, design/chords-gui/DESIGN.md, mockup file names if they say mpk225) and the app's own source file names (rename tools/mpk225_chords_app_win.cpp, tools/chords_gui/mpk225-chords.rc and the .ico if named so, with `git mv`).
- The default input is no longer "MPK225": with no saved choice, the app picks the first input that is not a loopMIDI/virtual port it sends to, or shows "no input chosen"; say which in DESIGN.md.
- The app no longer decodes Akai identity SysEx (the model-name code around include/PcChordRouter.h:866-900 and the K1-K4 factory-preset note near :902). SysEx from any input still passes or is dropped exactly as now.
- The safety tick box exists in the MIDI options, follows the grid rules, has tests (on blocks the matching output, off allows it, bad value -> on, old files without the key -> on), and the self-test covers it with fake port lists only.
- Old settings: on first run, if the new settings file is missing and `mpk225-chords-app.ini` exists next to the exe, load it once and save under the new name (keep the old file). Same for its presets\ folder: read from the old folder if the new one is missing. Test this.
- `tools/mpk225_live_chords_win.cpp` deleted; README and docs no longer mention it; build and docs still make sense.
- Internal shared engine headers (SmartHarmony.h, ChordEngine.h, VoicingPlanner.h etc.) are also used by the paused MPK225 firmware code and keep `namespace mpk225` for now; note this one exception in DESIGN.md. App-only files (PcChordRouter.h, ChordsGui*.h, ChordPresets.h, the app .cpp, its tests) lose every MPK225 mention in names, comments and strings.
- Build clean (/W4 /WX), all four checks pass, mockups and snapshots regenerated, one or a few local commits, exe copied to local-test as Leia.exe (only if not running; leave the old MPK225-Chords.exe there).
- `.inbox/incoming/chords-rename.md` written, `work.js done chords-rename "<summary>"` run, one-line SendMessage to the parent (mpk225-main, local_b02f82b2-b942-4259-9357-f7605535373a).

## Build and checks
vcvars64: `C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat`. Outputs go in your scratchpad, never the repo.
- `rc /fo <out>\<res> tools\chords_gui\<rc>`
- App: `cl /std:c++17 /EHsc /O2 /W4 /WX /MT /Iinclude <app>.cpp /link /SUBSYSTEM:WINDOWS <res>`
- Tests: tests\test_chords_gui.cpp, tests\test_pc_chord_router.cpp (same flags, no /MT)
Checks: test_pc_chord_router.exe; test_chords_gui.exe; `Leia.exe --selftest --no-ini --snapshot <dir>` (exit 0, PASS); `node tools/chords_gui/check_palette.js`.
No python or g++. Files use LF; check no CRLF/NUL with node. Watch MSVC C4456/C4389. Use the Edit tool for C++ with backslash escapes (node -e template literals broke them before).

## Hard rules
- Never run the app against real devices; never send SysEx/MIDI to a keyboard; never flash, never `make burn`, never make firmware images; never run vendor .exe files. Device behaviour is tested with fakes only.
- Never push. Never commit `.handoffs/`, `.inbox/`, `device-backup/`, `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`, `local-test/`, `local-testsnap/`, `vendor-downloads/`, `research/`. Never open `research\`.
- Do not touch firmware sources or firmware docs beyond removing mentions of the deleted command-line tool.
- Grid rules from include/ChordsGui.h and D:\000 software projects\TECH-WIKI\design\USER_DESIGN_PRIORITIES_ERA_GRID_UX_20261101.md section 2: one grid, same-size buttons in a set, centred padded text, flush edges, no staggering, rows justified to fill; exceptions written in DESIGN.md.
- Plain wording in UI and docs; no DAW branding in the UI (docs may say Renoise).
- Commit: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`, message ends `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Commit only files you changed.
- As a child: no Review asks; questions go in the inbox note. Minimise PowerShell; use Bash.
