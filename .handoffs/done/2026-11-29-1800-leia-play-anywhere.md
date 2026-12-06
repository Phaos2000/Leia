[WORK:leia-play-anywhere]
# Task: Leia "play anywhere" - play chords from the PC keyboard while another app has focus

## Goal
Today Leia's play pad (two rows of PC keys play notes/chords) only works while Leia's window has focus. The user
chose (Review Q148, option A): a toggle that lets the two note rows play from anywhere, with Leia shrinking to a
thin strip or hiding, so they can play while a music program is in front.

## Done when
- A low-level keyboard hook (WH_KEYBOARD_LL) is installed only while PLAY ANYWHERE is armed. While armed it
  swallows ONLY the keys of the two note rows (and the octave/chord keys the pad already uses, if any); every
  other key passes through untouched. Disarmed: no hook installed at all.
- Scroll Lock toggles it by default (the Scroll Lock lamp shows the state); the toggle key is choosable in MENU.
- When armed, the play pad shrinks to a thin strip (on/off, octave, chord) or hides (user choice in MENU); the tray
  icon shows on/off (two icon states).
- Stuck-note safety: disarming, losing the hook, or Leia closing sends note-offs for every held note.
- Tests with fakes only (no real hook in unit tests; hook logic behind a pure function deciding swallow/pass and
  which note). The existing 44 test files still pass; `Leia.exe --selftest` exits 0 and covers arm/disarm.
- docs\PC_CHORDS_GUIDE.md gets a short plain-language section on PLAY ANYWHERE.
- One commit on branch development/v0.2-chord-pipeline (do not push). Newest Leia.exe copied to
  D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe only while Leia is closed, old one kept as
  Leia.previous.exe, hash checked.

## Context
- Project: D:\000 software projects\MPK225 OpenKlave. Leia is a Windows tray MIDI chord app, all UI Leia-drawn
  (pixel font, 16-colour palette, no native menus). Grid symmetry and eurythmy are requirements: read
  D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md. Sizes 1X/1.2X/1.5X, user
  screen 1024x768. Labels in capitals, plain words, no DAW branding.
- Design notes: D:\000 software projects\MPK225 OpenKlave\docs\QWERTY_MODE_DESIGN.md (read it first).
- A separate redesign of the PRESET drop-down and MENU is being reviewed right now and will be built AFTER you
  finish. Do NOT restructure presetPopup (include\PopupMenuGui.h), PresetMenu.h, or the title-menu/runMenu code in
  tools\leia_app_win.cpp beyond adding your MENU rows. Keep your MENU additions small and self-contained.
- You are the only writer on tools\leia_app_win.cpp while you run.

## Relevant files
- D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp - Win32 app: window proc, play pad keys, tray,
  MENU, self-test (`--selftest`).
- D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h, ChordsGuiModel.h - layout/model.
- D:\000 software projects\MPK225 OpenKlave\include\PopupMenuGui.h - pop-ups (do not restructure).
- D:\000 software projects\MPK225 OpenKlave\tests\ - unit tests (fakes only).
- D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_GUIDE.md - user guide.
- Build scripts (parent's scratchpad, copy them if useful):
  C:\Users\ADMINT~1\AppData\Local\Temp\claude\f33eca1f7fec0777\e0b5a1e1-8731-450d-9fb3-1fd970dc577e\scratchpad\build_leia.bat
  (builds leiabuild\Leia.exe), verify_fa84272.bat (runs the 44 tests; a driver RUN-FAIL that needs --dll is not
  a real failure), copy_when_closed.ps1 (set $want to the new SHA256).

## Steps / plan
1. Read QWERTY_MODE_DESIGN.md and the current play pad key handling in leia_app_win.cpp.
2. Pure decision function (key, armed, layout) -> swallow/pass + note action; unit tests.
3. Hook install/uninstall tied to arm state; Scroll Lock toggle + lamp; choosable key in MENU.
4. Thin strip / hide mode; tray icon on/off.
5. Note-off safety on disarm/close/hook loss.
6. Self-test section, guide section, build, tests, commit, copy exe.
7. Write asks (if any) to D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-play-anywhere.md, then
   `node "C:/Users/Admin tempt/.claude/tools/work.js" done leia-play-anywhere "<summary>"` (or owes/blocked).

## Gotchas / hard rules
- Never send MIDI or SysEx to the keyboard, never flash, never run vendor .exe files, never launch the user's real
  Leia (local-test\Leia.exe). Only run your build's Leia.exe with --selftest (hidden window).
- Never push. Never commit .goal/, .handoffs/, .inbox/, device-backup/, local-test/, local-testsnap/,
  vendor-downloads/, research/, docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md. Commit only your paths:
  `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit -q -F .git\<MSG>.txt -- <paths>`;
  message ends with "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>". Git warnings on stderr may give
  exit 255; harmless.
- The Bash tool's quote parsing is broken here; use PowerShell (few calls, each opens a console) and Read/Edit/Grep.
- No registry or device changes. Don't close the user's apps. A WH_KEYBOARD_LL callback must return fast (no
  MIDI-out blocking inside it: post to the window and return).
- Questions for the user go to the asks file and a one-line message to the parent (mpk225-main); no own Review asks.
