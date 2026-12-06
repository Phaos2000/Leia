[WORK:chords-code-audit]
# Task: Audit the MPK225 Chords PC app for bugs, CPU waste, memory/handle leaks and code improvements

## Goal
The user asked for an audit of the software for bugs, CPU optimizations, memory leaks and improvements. Find real problems in the PC chords app, fix the clear and low-risk ones with tests, and write up everything else as ranked proposals.

## Done when
- `D:\000 software projects\MPK225 OpenKlave\docs\CHORDS_APP_CODE_AUDIT_2026-11-21.md` exists. It lists each finding with: file:line, what goes wrong, a concrete trigger (input/state that causes it), severity (bug / performance / leak / cleanup), and status (fixed in commit X / proposed / not a problem after checking).
- Clear bugs and leaks with an obvious, small fix are fixed, each with a test or self-test check where practical. Commit locally on branch development/v0.2-chord-pipeline in small commits. NEVER push.
- Anything larger, behaviour-changing or debatable is left as a proposal in the doc, not done.
- Build passes with MSVC /W4 /WX; all four checks pass (below). The new exe is copied to `D:\000 software projects\MPK225 OpenKlave\local-test\MPK225-Chords.exe` only if `tasklist` shows MPK225-Chords.exe is not running (otherwise say so in your note).
- Short note written to `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\chords-code-audit.md` (3-6 lines: counts fixed/proposed, top 3 proposals, commits), then `node "C:/Users/Admin tempt/.claude/tools/work.js" done chords-code-audit "<summary>"`, then one-line send_message to the parent session (mpk225-main).

## Scope (PC app only; firmware is paused, do not audit it)
- `D:\000 software projects\MPK225 OpenKlave\tools\mpk225_chords_app_win.cpp` - Win32 tray app: window, pixel renderer, winmm MIDI in/out, ini settings, self-test.
- `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h` - routing, modes OFF/SMART/FREE, knob handling, latch, logging.
- `D:\000 software projects\MPK225 OpenKlave\include\SmartChordMap.h`, `SmartHarmony.h`, `ChordEngine.h`, `ChordFamilies.h`, `VoicingPlanner.h`, `ChordFunctionLabel.h` - chord logic.
- `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`, `ChordsGuiModel.h`, `ChordsGuiFont.h`, `ChordsGuiIcon.h` - view model and drawing.
- Tests: `D:\000 software projects\MPK225 OpenKlave\tests\test_pc_chord_router.cpp`, `tests\test_chords_gui.cpp`, plus the app's `--selftest`.

## What to look for
- Bugs: stuck notes (note-off after mode change, latch, knob step while held, port reconnect, sustain), wrong channel handling, off-by-one in lists/scrolling, ini parsing of bad values, thread races between the winmm MIDI-in callback thread and the UI thread (what is touched from the callback? is it locked or posted?), behaviour when loopMIDI port disappears or reappears, multiple app instances.
- CPU: work done per MIDI message or per repaint (full rows rebuild via computeRows on every refresh, string building, full-canvas redraw, StretchDIBits size), timers that tick when idle, the self-test "many chords" timing (about 2.8 ms per refresh pair today - is that reasonable, where does it go?). Profile or time before claiming; measure after fixing.
- Memory/handles: GDI objects (HBITMAP, HDC, HICON, HFONT), midiIn/midiOut open/close pairing, MIDIHDR buffers, unbounded growth (router `log` vector, any history), tray icon cleanup on exit/crash.
- Improvements: dead code, duplicated logic, unclear names, missing error reporting to the user.

## Rules (absolute)
- Never send SysEx or any MIDI to the MPK225, never open an MPK225 output port, never flash, never run firmware make/burn/wipe scripts, never touch option bytes, never make installable or flashable images.
- Never run vendor .exe files. Never open or commit `research\`.
- Do not commit `.handoffs\`, `.inbox\`, `device-backup\`, `local-test\`, `local-testsnap\`, `vendor-downloads\`, `docs\PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`.
- Commit identity: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`, message ending with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Another session (chords-feature-review) works in the same folder at the same time, but only writes `docs\CHORDS_FEATURE_REVIEW_2026-11-21.md` and never commits. Do not touch that file; `git add` only your own files by name.
- Minimise PowerShell calls; prefer the Bash tool. Run heavy jobs one at a time. Do not ask the user anything directly; questions go in your inbox note.

## Build and test (g++ is not installed; use MSVC)
Create a build.bat in your own scratchpad with:
```
@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "D:\000 software projects\MPK225 OpenKlave"
set B=%~dp0build
if not exist "%B%" mkdir "%B%"
rc /nologo /fo "%B%\mpk225-chords.res" tools\chords_gui\mpk225-chords.rc || exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /MT /Iinclude tools\mpk225_chords_app_win.cpp /Fo"%B%\\" /Fe"%B%\MPK225-Chords.exe" /link /SUBSYSTEM:WINDOWS "%B%\mpk225-chords.res" || exit /b 2
cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /Iinclude tests\test_chords_gui.cpp /Fo"%B%\\" /Fe"%B%\test_chords_gui.exe" || exit /b 3
cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /Iinclude tests\test_pc_chord_router.cpp /Fo"%B%\\" /Fe"%B%\test_pc_chord_router.exe" || exit /b 4
echo BUILD OK
```
Run from Bash: `cmd //c "$(cygpath -w "$S/build.bat")"`. Checks:
1. `"$B/test_pc_chord_router.exe"` -> "pc chord router: ok"
2. `"$B/test_chords_gui.exe"` -> "chords gui tests passed"
3. `"$B/MPK225-Chords.exe" --selftest --no-ini --snapshot "$(cygpath -w "$B/snap")" > "$B/selftest.txt"`; exit 0 and last line PASS
4. `node tools/chords_gui/check_palette.js` -> "palette check passed"
If you change drawing, regenerate mockups with `"$B/test_chords_gui.exe" design/chords-gui/mockups` and check they still look right.

## Context
- Recent commits: 71844d7 (list follows chord knob, counters keyPresses/chordSteps in router), ae9466d (knob one step per 8 values), 85eb9a5 (tray only updates on change - fixed lag after many chords), eb36f55 (pixel GUI, themes).
- User-confirmed behaviour to keep: pads stay dark; K5 is learned by turning it once; chord glyph tray icon; no "Renoise" branding in the UI.
