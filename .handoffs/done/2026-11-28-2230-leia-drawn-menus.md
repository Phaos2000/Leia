[WORK:leia-drawn-menus]
# Task: Leia-drawn pop-up menus (MENU, presets, tray), all capitals, with PLAY PAD

## FIRST: wait for the font redraw
The user chose "fonts first". Session leia-native-sizes (local_939c4eee-6be6-4907-9750-a54cd5ed828d) is redrawing the 1.2X and 1.5X fonts (1.2X capitals 6x8, 1.5X capitals 7x10) and may edit `include\ChordsGui.h`, the font headers, `tests\test_chords_gui.cpp` and `design\chords-gui\DESIGN.md`.
**Edit no file and commit nothing until mpk225-main messages you "fonts committed <id>".** Until then you may only read code and plan. After the message, run `git log --oneline -3` and `git status --short` to confirm that those files are clean.

## Goal
Replace Leia's native Windows menus with pop-ups that Leia draws itself, in its pixel font and palette. The user said the current menus look "glued on", and that menu style should match the app's own look, not default Windows. This covers:
- The MENU button drop-down.
- The preset drop-down.
- The tray (right-click) menu. The user said mixed case there "looks weird", and it has no play pad item.

## Done when
- **Look and placement**
  - Every pop-up is drawn by Leia, in its 16-colour palette and its native font at each of the six ZOOM sizes: 1X, 1.2X and 1.5X are native; 2X, 3X and 4X are exact pixel blocks.
  - No smoothing.
  - Each pop-up opens flush under its button and sits on the same grid as the panel.
- **Wording:** all capitals (the user chose this: Q98 = A, confirmed as M31). Group labels are dimmer and set apart by a thin rule.
- **MENU groups**
  - VIEW: theme DARK/LIGHT and the six sizes, as lit cells.
  - TOOLS: PLAY PAD.
  - APP: REMEMBER SETTINGS and STAY IN TRAY, as on/off cells.
- **Preset drop-down:** the same style, keeping every current preset action.
- **Tray menu groups**
  - MODE: OFF, SMART, FREE. OFF must be explained as passing notes straight through.
  - MUSIC: KEY, SCALE, MIDDLE C NAME.
  - TOOLS: PLAY PAD (opens/closes the pad window), PANIC.
  - APP: SHOW WINDOW, QUIT.
  - It opens at the tray icon, stays on screen, and closes on click-away.
- **Behaviour**
  - Keyboard use: arrows, Enter, Esc.
  - Click-away closes the pop-up.
  - Hover is lit.
  - Hit targets match the drawn cells at every size.
- **Self-test:** update the step that uses the tray Middle C name (`tools\leia_app_win.cpp` about line 2153) to the new menu.
- **Palette check:** drop the `chords-preset-menu` skip in `tools\chords_gui\check_palette.js`. New snapshots of each pop-up, in both themes, must pass the palette check.
- **Test folder fix:** `tests\test_chords_gui.cpp` about line 718 uses a fixed temp folder `leia-gui-test-presets`, and two runs at once collide. Give each run its own folder, for example by adding the process id.
- **Checks:** all 7 tests, the app build with /W4 /WX, `Leia.exe --selftest --no-ini --snapshot <dir>` (exit 0) and `node tools\chords_gui\check_palette.js` pass.
- **Docs:** `design\chords-gui\DESIGN.md` and `docs\PC_CHORDS_GUIDE.md` are updated. Snapshots or mockups are regenerated.
- **Commits:** commit with a pathspec on the current branch. Do not push.
- **Test build:** copy it to `D:\000 software projects\MPK225 OpenKlave\local-test\Leia-menus.exe`. Never overwrite `local-test\Leia.exe`, because the user's copy is running.
- **Finish:**
  - Write the asks (for example "do the menus look right", A/B) to `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-drawn-menus.md`.
  - Run `node "C:/Users/Admin tempt/.claude/tools/work.js" done leia-drawn-menus "<summary>"`.
  - Send mpk225-main (local_b02f82b2-b942-4259-9357-f7605535373a) one line with the commit ids.

## Context
- Leia is a Windows tray MIDI chord app (`tools\leia_app_win.cpp`, `include\ChordsGui.h`).
- The canvas is 720x583 at 1X.
- Per-size values live in a Metrics table (`gM`).
- Fonts are in `include\ChordsGuiFont*.h`. The 1X font is 5x9, advance 6, with lower case available.
- **Design rules**
  - Grid symmetry and eurythmy are paramount: one grid, like with like, parts grouped by job. See `D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md`.
  - Host-neutral wording: no music-program brand names.
  - Plain words in all user-facing text.
- **Hard rules**
  - Never send MIDI or SysEx to the keyboard. Tests use fakes only.
  - Never run vendor .exe files.
  - Never commit `research\`, `.handoffs\`, `.inbox\`, `.goal\`, `device-backup\`, `local-test\`, `local-testsnap\`, `vendor-downloads\` or `docs\PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`.
- Do not close the user's running Leia.exe.
- You are a child: no Review posts or artifacts of your own. Asks go in the inbox file. Your final message is 1-2 lines.

## Relevant files
- `D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp`: the app.
  - The tray menu is at about lines 620-655 (`AppendMenuW`, `ID_TRAY_OFF`, "Middle C name", `ID_TRAY_SHOW`).
  - MENU and the preset menus use TrackPopupMenu.
  - The self-test step is at about line 2153.
- `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`: drawing, layout and the Metrics table.
- `D:\000 software projects\MPK225 OpenKlave\tests\test_chords_gui.cpp`: GUI tests. The temp folder is at about line 718.
- `D:\000 software projects\MPK225 OpenKlave\tools\chords_gui\check_palette.js`: palette check, including the skip to remove.
- `D:\000 software projects\MPK225 OpenKlave\design\chords-gui\DESIGN.md`: design record.
- `D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_GUIDE.md`: user guide.

## Gotchas
- **Build:** use the VS 18 Community `vcvars64.bat`.
  - Tests: `cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /MT /Iinclude tests\<t>.cpp`. The 7 tests are test_pc_chord_router, test_chords_gui, test_smart_chord_map, test_chord_families, test_chord_engine, test_chord_display and test_qwerty_keys.
  - Resources: `rc tools\chords_gui\leia.rc`.
  - App: `cl ... tools\leia_app_win.cpp /link /SUBSYSTEM:WINDOWS app.res`.
  - Build into your own scratch folder.
- **Shell:** the Bash tool may fail with a profile error; use PowerShell. Batch commands into few PowerShell calls.
- **Commits:** `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit -m ... -- <paths>`. End the message with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- **Self-test:** the snapshot run opens a window briefly; hide or close any test windows you launch.
