[WORK:chords-gui-themes-2]
# Task: Finish the MPK225 Chords pixel GUI (dark + light themes, bespoke icon) and add chord-knob Learn (default K5)

## Goal
The user asked: "id like to make a gui for chords. see our recent work with zedfilters and eureka. 1 dark mode and 1 light mode please",
"we also need a bespoke icon for it, same style as gui." and "not an S like it currently has". Later (Review Q25): "in our software
tool, id like to map these myself. do k5 for now". The PC tray app `D:\000 software projects\MPK225 OpenKlave\tools\mpk225_chords_app_win.cpp`
gets a hand-drawn pixel GUI (indexed-palette software canvas blitted with GDI), two themes, a pixel icon, and a learnable chord knob.

The original brief, with the full rules verbatim, is `D:\000 software projects\MPK225 OpenKlave\.handoffs\done\2026-11-21-1600-chords-gui-themes.md`.
Read it first. Its "Progress so far" section lists what the previous session finished.

## Done when
1. PNG mockups of both themes and a contact sheet are in `D:\000 software projects\MPK225 OpenKlave\design\chords-gui\mockups\`.
   - States: SMART with the list open, FREE, OFF, keyboard focus, a note playing, keyboard disconnected, knob learning.
   - The icon appears in the mockups and on the contact sheet.
   - `D:\000 software projects\MPK225 OpenKlave\design\chords-gui\DESIGN.md` covers grid, palette tables, type, the font licence (our own font, project licence), and what each control does.
2. The app is rebuilt on the canvas:
   - zoom 1x / 1.5x / 2x, remembered in the .ini;
   - THEME button and logo click toggle dark/light, saved in the .ini (`theme=`, `zoom=`); on first run, follow the Windows AppsUseLightTheme setting;
   - every existing feature kept;
   - Tab/arrows move focus, Enter/Space activate, and every control shows a visible focus mark.
3. Chord knob Learn replaces the fixed None/K1-K4 menu:
   - LEARN control: click it, turn any knob, and the app stores that knob's channel and CC.
   - Show it in plain text, e.g. "K5 (CC 16, ch 1)"; use "CC 16 ch 1" if the knob is unknown. Known stock knobs: K1-K4 = CC 7, 8, 14, 15 on ch 1.
   - CLEAR option = no chord knob.
   - Saved in the .ini. Keyboard-accessible.
   - Default is K5, but its CC is not confirmed. Do not guess: show "K5: turn it once to learn" until the first move arrives while in that state, then save it. Exception: if you find a reliable published source for the MPK225 Generic preset's K5 CC, use it and cite it in DESIGN.md. No downloads or installs.
   - The pads option stays, default off (Review Q24).
4. Palette discipline:
   - Each theme uses only its own 16 colours.
   - `D:\000 software projects\MPK225 OpenKlave\tools\chords_gui\check_palette.js`: `*-dark*` / `*-light*` files use only that palette; the contact sheet may use both.
   - `MPK225-Chords.exe --selftest --snapshot DIR` writes both themes, and the check passes on them.
5. Tests and build:
   - Portable `D:\000 software projects\MPK225 OpenKlave\tests\test_chords_gui.cpp` (g++ `-Wall -Wextra -Werror -pedantic`, no windows.h) passes.
   - The full MSVC test suite passes.
   - `MPK225-Chords.exe --selftest` passes, including knob learn/clear and the ini round trip.
   - CI (`D:\000 software projects\MPK225 OpenKlave\.github\workflows\offline-verify.yml`, job windows-live-bridge) builds with rc + the .res. While there, fix the missing backslash: it has `toolsmpk225_chords_app_win.cpp`. Also add the snapshot + palette-check steps.
6. Icon:
   - .ico resources in the exe: window, taskbar, shortcut (`SetIconLocation(exe, 0)`).
   - The tray uses the same art; the mode is shown by shape (SMART rising dots, FREE stacked dots, OFF bar), never a letter.
   - Resource IDs: 1 SMART (app icon), 2 OFF, 3 FREE.
   - `D:\000 software projects\MPK225 OpenKlave\tools\chords_gui\mpk225-chords.rc`; update the header build comment.
7. The exe is built into `D:\000 software projects\MPK225 OpenKlave\local-test\`.
8. `D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_RENOISE.md`:
   - screenshots of both themes;
   - knob Learn;
   - `--snapshot DIR` (line ~86 still says FILE.png).
9. A TECH-WIKI note on the method goes in `D:\000 software projects\TECH-WIKI`, using the technical-wiki skill.
10. Local commit on `development/v0.2-chord-pipeline`, my files only, never push:
    - command: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`
    - trailer: `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`
11. Finish off:
    - Move this brief to `.handoffs\done\`.
    - Write `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\chords-gui-themes-2.md` with [decision] and [try it] asks, e.g. try both themes, and learn K5 on the hardware.
    - In that note, mention that `.handoffs\2026-11-21-1500-smart-chords-followups.md` was restored from done/ because a hook wrongly archived it.
    - `node "C:/Users/Admin tempt/.claude/tools/work.js" done chords-gui-themes-2 "<summary>"`
    - Then also close the previous entry: `node "C:/Users/Admin tempt/.claude/tools/work.js" done chords-gui-themes "continued as chords-gui-themes-2" --no-asks` (use `--resolved` if it asks).
    - Send ONE line to the top parent session `local_b02f82b2-b942-4259-9357-f7605535373a` with SendMessage.

## Absolute rules
- The app must never send anything to the MPK225 and never open an MPK225 output. Pass-through behaviour is unchanged.
- No firmware work, no push, no installs or downloads. Stock Akai firmware stays.
- Do not copy ZedFilters or eureka art, fonts or logos; draw new art. The eureka repo is read-only (reference for method only).
- Never open or commit anything under `research\` (it is in `.git\info\exclude`).
- Run heavy jobs one at a time (go easy on memory). Minimise PowerShell calls; prefer the Bash tool. Close any test windows you open.
- Don't re-ask Review Q23/Q24. Plain words, full absolute paths, concise. The `py` launcher is broken, so use node.
- Child rules: no artifacts of your own; asks go in the inbox file; final message 1-2 lines.

## Already done (uncommitted new files)
- `D:\000 software projects\MPK225 OpenKlave\design\chords-gui\font\mpk-5x9.txt`: own 5x9 font, 6-px advance, codes 32-131 (127 °, 128 ø, 129 down triangle, 130 up triangle, 131 check).
  - `tools\chords_gui\gen_font.js` turns it into `include\ChordsGuiFont.h`, which already exists.
  - That header holds `kFont[100][9]` (bit 0x10 = left column) and the constants kFontFirst/Last/W/H/Advance and kGlyphDegree/HalfDim/Down/Up/Check.
  - A string of n characters is 6n-1 px wide. UTF-8 "°" (C2 B0) maps to 127 and "ø" (C3 B8) to 128.
- `design\chords-gui\icon\icon-{smart,free,off}-{16,24,32}.txt`: icon grids. Letters: K=0 line, F=2 face, H=3 face light, W=8 key white, D=9 display, M=11 display mid, O=12 display lit; '.' is transparent.
- `tools\chords_gui\pngio.js`: `writeRgba(w,h,rgba)` and `readPng(buf)`.
- `tools\chords_gui\palettes.js`: reads the palettes from include/ChordsGui.h with the regex `kPaletteDark\[16\]\s*=\s*\{([^}]*)\}`. It needs 16 unique 0xRRGGBB values.
- `tools\chords_gui\gen_icon.js`: NOT RUN YET, because it needs ChordsGui.h. When run, it writes:
  - `design\chords-gui\icon\png\*` and `icon-preview.png`;
  - `tools\chords_gui\mpk225-chords-{off,smart,free}.ico` (16/24/32/48/256);
  - `include\ChordsGuiIcon.h` (`kIcon16[3][16]`, `kIcon32[3][32]`; index 0 OFF, 1 SMART, 2 FREE).
  - Run it, then Read the preview and fix the art if it looks wrong.
- `include\ChordsGuiModel.h`: portable model ported from the app. Not compiled yet.
  - Contents: Tile, Row, computeTile, computeRows, applyRow, modeIndex, modeText, trayTip, kKnobNames/kKnobShort, kLayoutNames/Short.
  - Replace the knob names with the learn model.

## Design decided (implement in include\ChordsGui.h, portable, namespace chordsgui)
Palette roles 0-15, Dark / Light. Put these in the header exactly as `inline constexpr uint32_t kPaletteDark[16] = { ... };` and `kPaletteLight[16]`:

| Role | Dark | Light |
|---|---|---|
| 0 LINE | 0x000000 | 0x141414 |
| 1 BG | 0x101215 | 0x9c988c |
| 2 FACE | 0x1f2227 | 0xc9c4b6 |
| 3 FACE_HI | 0x3a3f47 | 0xeae6da |
| 4 FACE_LO | 0x0a0b0d | 0x7a766a |
| 5 TEXT | 0xc4c8ce | 0x18181a |
| 6 TEXT_DIM | 0x6e747c | 0x5e5a50 |
| 7 HEAD | 0x5c1812 | 0x24306a |
| 8 HEAD_TEXT | 0xf0ece4 | 0xf2eee2 |
| 9 DISP_BG | 0x050807 | 0xa8b86a |
| 10 DISP_OFF | 0x102620 | 0x98a85e |
| 11 DISP_MID | 0x2f9c84 | 0x4a5628 |
| 12 DISP_ON | 0x72f2d2 | 0x1c2410 |
| 13 ACCENT | 0xf0a032 | 0xc8501a |
| 14 OK | 0x58d068 | 0x2e8a3a |
| 15 ERR | 0xff4a36 | 0xb82418 |

Layout: logical canvas 720x520, margin 8, default zoom 1.5x.
- **0-23 header** (HEAD fill):
  - 16-px icon at (8,4), then the wordmark "MPK225 CHORDS" in the font at 2x, at x=30.
  - Clicking the logo toggles the theme; the logo is not a focus stop.
  - Right side: THEME button ("THEME: DARK"/"THEME: LIGHT"), ZOOM picker (1X/1.5X/2X), HIDE.
- **28-63 ports:**
  - Row at y=30: "KEYBOARD IN [picker]" and "SEND TO [picker]".
  - Status row at y=50: LED (OK/ERR) plus the status text, truncated with "...".
- **68-139 VFD display** (LINE outline, FACE_LO bezel, DISP_BG inside):
  - Left side:
    - "NOTE C > D" in DISP_MID.
    - Big dot-matrix chord name: each font pixel becomes a 2x3 dot on a 3x4 pitch. Unlit dots are DISP_OFF, lit ones DISP_ON.
    - Numeral underneath.
    - Custom chord shows "*"; OFF shows "--" plus "OFF: KEYS PASS THROUGH UNCHANGED".
  - Right side (x≈440):
    - Mode row OFF/SMART/FREE: filled LED for the active one, hollow for the others.
    - KEY.
    - Layout.
    - IN ✓/x and OUT ✓/x.
    - PLAYING LED, lit while any `sounding[]` / `rawHeld[]` note is held.
- **144-183 controls:**
  - Row 1: OFF/SMART/FREE radios, KEY, SCALE, KEYS (layout) pickers.
  - Row 2: COLOUR, RANGE, VOICING, FAMILY pickers and the SNAP toggle.
  - Colour and range are disabled in FREE; family and snap are disabled outside FREE. Disabled = dithered with TEXT_DIM.
- **y=188:** strip label "CHORD ON EACH NOTE (^ = HOME NOTE, * = YOUR CHOICE, DOTTED = OUTSIDE THE SCALE)".
- **Tiles y 200-251:** 12 tiles, 55 wide with 4-px gaps.
  - Text lines: note at +4 (up triangle for the tonic), chord at +18, numeral at +32.
  - Out of scale: dithered FACE/BG.
  - Selected: DISP_BG fill, DISP_ON text, ACCENT corner brackets.
  - Held: LED.
- **List title** y 256-267.
- **List body** y 268-427: 11-px rows, 14 visible, VFD colours.
  - Current row: DISP_ON with ">" and its tag.
  - Header rows: DISP_OFF band.
  - Keyboard cursor row: inverse.
  - Columns: name at +14, numeral at +90, purpose at +216, tag at +468.
  - Scrollbar 8 px wide.
- **Actions y 432-475:**
  - Row 1: RESET NOTE, RESET ALL, PANIC, SHORTCUT.
  - Row 2: PADS toggle, KNOB display, LEARN button, CLEAR button, BASS, LATCH, STRUM.
- **y=480:** last-event line. **y=494/505:** help lines ("Tray icon shape shows the mode", "Tab/arrows move, Enter/Space press").

Controls:
- One vector `controls(const View&)` of {id, kind, rect, label, value, enabled, on}, built from the View struct (theme, zoom, mode, ports/status, all setting names, toggles, tiles[12], selKey, tonic, held, list rows/top/cursor, lastLine, focus, pressed, knob text, learning flag).
- render(), hitTest and the focus order all use that vector.
- Arrow keys: spatial, scored as primary distance + 2 × secondary offset.
- List: Up/Down move the cursor, Enter applies the row.
- Pickers: Enter/Space opens a native TrackPopupMenu (app side); the wheel steps the value.
- Focus ring: dashed, 2 px outside the control, ACCENT/LINE.
- Also: an own indexed PNG writer (colour type 3, stored-deflate zlib + adler32, crc32), and a contact sheet with a 32-entry PLTE (dark 0-15, light 16-31).

App side:
- 8-bit DIB with a 16-colour table, StretchDIBits COLORONCOLOR. Mouse coordinates ÷ zoom. Invalidate only the changed region.
- Remove the native child controls, IsDialogMessage, GDI+, makeModeIcon, drawTile/drawRow.
- Keep:
  - MIDI senders and selftest capture;
  - strum timer;
  - port enumeration; openOutput refuses `isMpk225PortName`, and output choices exclude MPK225 names;
  - every statusText string, the tray menu, the shortcut;
  - all onCommand actions and notes;
  - timers REFRESH 50 / RESCAN 2000 / SAVE 2000;
  - mutex `Local\\MPK225ChordsApp`;
  - args `--tray --selftest --no-ini --snapshot --ini`.
- ini: `loadIni` (PcChordRouter.h ~line 784) counts unknown keys as bad. Strip the GUI-only keys (theme=, zoom=, knob learn keys) before loadIni, and append them after saveIni. Alternatively, if knob learn belongs in the router, add it to ChordRouter and its ini there (check `chordKnobOption` ~line 900 and how the knob CC is matched now).
- Selftest: drive it through an `act(Ctl, value)` API rather than HWNDs; keep the existing 13 steps and add the knob learn steps.

## Gotchas
- MSVC: `call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"`.
  - CI uses `/W4 /WX`, so stay warning-clean.
  - Current build line: `cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /MT /Iinclude tools\mpk225_chords_app_win.cpp /Fe:MPK225-Chords.exe /link /SUBSYSTEM:WINDOWS`.
  - Add `rc /nologo /fo mpk225-chords.res tools\chords_gui\mpk225-chords.rc` and link the .res. Add dwmapi.lib if you set a dark title bar.
- Linux CI compiles every tests/test_*.cpp with `g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic -Iinclude`.
- Bash heredocs with quotes sometimes break; use the Write tool for files.
- Pre-existing untracked items (NOT yours, don't commit): .handoffs/, .inbox/, device-backup/, docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md, local-test/, vendor-downloads/.
- Optional context: the shared notes folder `C:\Users\Admin tempt\AppData\Local\Claude-Data\claude_pzs8sxrjxfjjc\side-session-notes\local_b02f82b2-b942-4259-9357-f7605535373a`.
- The previous session's transcript has more detail: `C:\Users\Admin tempt\.claude\projects\D--000-software-projects-MPK225-OpenKlave\478271e4-a0ee-4ff0-aa06-a3ed5eb96131.jsonl`.
- This is a big job: at ~150k context, use the handoff skill again.

## Added requirement (user, typed in chat): icon = stylized chord glyph
"instead of S make it a chord glyph, stylized."
- Redraw `design\chords-gui\icon\*.txt` as stacked noteheads (a triad on one stem). Pixel style, GUI palette roles, no letters.
- SMART, FREE and OFF still differ by shape (a badge, or how the stack is drawn), never by colour alone or a letter.
- The existing screen-with-dots grids are superseded. Render the previews with gen_icon.js and check them.
