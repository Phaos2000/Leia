[WORK:chords-gui-themes]

# Task: Pixel-style GUI for MPK225 Chords, with one dark and one light theme

## Goal
The user, typed in session chat on 2026-11-21: "id like to make a gui for chords. see our recent work with zedfilters and eureka. 1 dark mode and 1 light mode please".

Give the MPK225 Chords app (`D:\000 software projects\MPK225 OpenKlave\tools\mpk225_chords_app_win.cpp`, built as `local-test\MPK225-Chords.exe`) a proper designed GUI in the same family as the user's recent plugin GUIs, with exactly two themes, one dark and one light. The app currently uses plain Win32 controls: 12 note tiles, a grouped chord list (Main/Bass/Spice/Other), mode, key and scale, plus a tray icon.

## Reference work: read first, reuse the approach, do not copy their assets
- **ZedFilters** (`D:\000 software projects\ZedFilters`):
  - `design\FINAL-THEMES.md`: six skins on one layout, an indexed palette per skin, and the skin cycled by clicking the logo, with the choice saved in %APPDATA%.
  - `design\LAYOUT.md`, `design\THEME-CONCEPTS.md`, `design\C3-BUILD-NOTES.md`.
  - The palette scripts in `tools\theme\` (c3morph.js, c3hl.js, c3alt.js).
  - Mockups in `design\mockups\` (contact sheet `c3-final-sheet.png`).
- **eureka!** (`D:\000 software projects\eureka-vst`, branch `pixel-gui`): read only; that repo is private work, so don't change it.
  - The editor is a 640x400 indexed 16-colour canvas with integer zoom (1x, 1.5x, 2x, 3x), saved in state, that redraws only what changed.
  - It has dark-red or navy section headers, a spun-metal faceplate grain, and silver logo letters.
  - It has a palette checker, `mockups\check-palette.js`, and snapshots in `mockups\snapshots`.
  - Notes: `.inbox\incoming\eureka-gui.md`.
- **TECH-WIKI** (consult first; technical-wiki skill):
  - `D:\000 software projects\TECH-WIKI\USER_RESEARCH_PROFILE.md`, section "Design priorities".
  - `D:\000 software projects\TECH-WIKI\design\USER_DESIGN_PRIORITIES_ERA_GRID_UX_20261101.md`. Its rules:
    - alignment is gridlocked;
    - state is always visible;
    - the GUI works by keyboard and shows focus;
    - nothing relies on colour alone;
    - era-authentic pixel rendering and bitmap type.
  - `design\VFD_CHARACTER_DISPLAY_LOOK_20261120.md`, a character-display look that fits a chord name readout.
  - `design\SOURCE_MAP.md`.

## Done when
1. **Mockups first.** Make PNG mockups of the main window in both themes, plus a contact sheet, in `D:\000 software projects\MPK225 OpenKlave\design\chords-gui\`. Write a short `design\chords-gui\DESIGN.md` covering the grid, palette tables, type, and what each control does.
   - Show these states: SMART with a chord list open, FREE, OFF, keyboard focus, a note being played, and a disconnected keyboard.
2. **Build it.** Implement the GUI in the app.
   - Use the same approach as the references: an indexed palette canvas, drawn in software and blitted with GDI. Zoom is 1x, 1.5x and 2x and is remembered.
   - Clicking the logo, or a clear theme button, toggles dark and light. The choice is saved in the existing .ini.
   - Optionally follow the Windows light/dark app setting on first run; your call.
   - Keep every feature of the current app: tray icon, note tiles, chord list, mode, key and scale, the opt-in pads and chord-knob ticks, and the status line.
   - Keyboard: Tab or arrows move focus, Enter or Space activate, and every control has a visible focus mark.
3. **Palette discipline.** Each theme uses only its own palette entries; add a palette check like eureka's. The app's `--selftest --snapshot` saves both themes, and a test checks the snapshots against the palettes.
4. **Tests and builds.**
   - The existing MSVC suite still passes.
   - `MPK225-Chords.exe --selftest` passes.
   - The CI workflow still builds the app.
4b. **Bespoke icon.** The user, typed mid-turn: "we also need a bespoke icon for it, same style as gui." and "not an S like it currently has".
   - Draw a new pixel-art icon in the same style and palette as the GUI. Not a letter: no S, F or other text glyph.
   - Make it at 16, 24, 32, 48 and 256 px. Put it in the exe as an .ico resource and use it for the window, the taskbar and the desktop shortcut.
   - The tray icon uses the same art. Show the mode (SMART, FREE or OFF) by a shape change or badge, not by a letter or by colour alone.
   - Include the icon at each size in the mockups and contact sheet, and keep the source art in `design\chords-gui\icon\`.
   - The build line will then need `rc` plus the .res file; update the header comment and CI.
5. **Deliver.** Build the exe into `local-test\`. Update `docs\PC_CHORDS_RENOISE.md` with screenshots of both themes.
6. **Commit and report.** Commit locally on `development/v0.2-chord-pipeline`; never push.
   - Write `.inbox\incoming\chords-gui-themes.md` with short tagged asks, for example [decision] palette or layout choices worth the user's eye, and [try it].
   - Run `node "C:/Users/Admin tempt/.claude/tools/work.js" done chords-gui-themes "<summary>"`, then send the parent one line.

## Absolute rules
- The app must still never send anything to the MPK225 and never open an MPK225 output. Pass-through behaviour is unchanged.
- No firmware work, no push, no installs or downloads.
- Do not copy ZedFilters or eureka art, fonts or logos. Reuse the method and the spirit, and draw new art. Any bitmap font must be one we draw ourselves or one with a licence that allows it; note the licence in DESIGN.md.
- Never open or commit anything under `research\`; it is in `.git\info\exclude`.
- Run heavy jobs one at a time (the user asked to go easy on memory). Minimise PowerShell calls, and close any test windows you open.

## Context
- **Previous session:** commit fbed8db built the app; 809fb20 was a doc fix. Shared logic is in `include\PcChordRouter.h` and `include\ChordFunctionLabel.h`, with tests in `tests\test_pc_chord_router.cpp`.
- **Open user decisions in Review**, owned by the parent; don't ask them again: Q23 (which knob is the chord knob, suggested K4) and Q24 (pads as chord buttons, default off). Keep both as options in the GUI.
- **App build line** (in the file header): `cl /std:c++17 /EHsc /O2 /W4 /MT /Iinclude tools\mpk225_chords_app_win.cpp /Fe:MPK225-Chords.exe /link /SUBSYSTEM:WINDOWS`, from a VS 18 Community vcvars64 shell. The `py` launcher is broken, so use node for scripts.
- **Commits:** `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`, with the trailer `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- **Style for user-facing text:** plain words, full absolute paths, concise.
- **Wiki:** record new sourced design findings in TECH-WIKI.

## Progress so far (2026-11-21, session stopped at usage limit; nothing committed)
Done (uncommitted, all new files):
- design/chords-gui/font/mpk-5x9.txt (own hand-drawn 5x9 font, project licence) + tools/chords_gui/gen_font.js -> include/ChordsGuiFont.h
- design/chords-gui/icon/icon-{smart,free,off}-{16,24,32}.txt (icon grids; mode shown by dot shape: rising dots / stacked dots / bar)
- tools/chords_gui/{pngio,palettes,gen_icon}.js (gen_icon.js NOT run yet: it needs include/ChordsGui.h to exist for the palettes)
- include/ChordsGuiModel.h (portable Tile/Row/computeTile/computeRows/applyRow/modeIndex/modeText/trayTip, knob/layout names) - not compiled yet
Left: include/ChordsGui.h (palettes exactly as `inline constexpr uint32_t kPaletteDark[16] = {...}` / kPaletteLight, canvas,
text, icon, VFD big text, controls(View), render, hitTest, focus nav, indexed PNG writer, contact sheet); run gen_icon.js and
check icon-preview.png; tests/test_chords_gui.cpp + mockups; DESIGN.md; check_palette.js; app rewrite; .rc; CI fix (missing
backslash in `tools\mpk225_chords_app_win.cpp` in offline-verify.yml windows-live-bridge, plus rc/snapshot/palette steps);
build into local-test; docs screenshots; TECH-WIKI note; commit; inbox note; work.js done.
Full design details (palette values, 720x520 layout, control list) are in the previous session transcript
478271e4-a0ee-4ff0-aa06-a3ed5eb96131.jsonl (the compaction summary near its end).
