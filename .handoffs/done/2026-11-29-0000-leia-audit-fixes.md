[WORK:leia-audit-fixes]
# Task: Leia audit fixes build (everything in docs\AUDIT_2026-11-28.md, plus the saved-list drawer)

## Goal
Make every fix listed in `D:\000 software projects\MPK225 OpenKlave\docs\AUDIT_2026-11-28.md` (sections 1 and 2, B1-B17 and C1-C40, plus the nits in section 4 where cheap) and the user decisions below, in the Leia Windows tray app. The audit was 8 adversarial reviewers; raw notes with exact line references are in `D:\000 software projects\MPK225 OpenKlave\.goal\audit\1-modes.md` ... `8-robust.md` (read them; do not commit them).

## User decisions (final, from the user's Review window)
- D1 / Q129 A: EXPORT opens a save dialog with choices: tempo, step length, MIDI channel. Add OPEN EXPORTS FOLDER (MENU > MEMORY group).
- D2 / Q130 A: STORE adds at the end of the list, the new item becomes the current item, the view and keys 1-8 stay on the page being played (no jump). WHAT FITS NEXT then ranks from it.
- D3 / Q131 A: hold only (sound while held). No latch for saved or fit cells.
- D6 / Q134 A: each out-of-scale note keeps its own chord choice (choosing on C# in C major no longer changes C; RESET NOTE on C# resets only C#). Keep old leia.ini/presets loading correctly; add tests.
- D7 / Q135 A: START WITH WINDOWS on/off cell in MENU > APP, off by default. Only when ticked, write HKCU\Software\Microsoft\Windows\CurrentVersion\Run value "Leia" = "<exe path>" --tray; unticking removes it. Never write it in tests or the self-test (use a fake). Do not tick it yourself on this PC.
- Q136 A: saved list becomes a bottom drawer. One full-width header row (on the 12-column grid) reads e.g. "SAVED LIST 3 OF 12: Am7" (empty: "SAVED LIST EMPTY: OPEN, PLAY, THEN STORE") and opens/closes the drawer. The drawer holds the memory actions row, the 8 cells row with < > STORE, and the WHAT FITS NEXT row, with captions. The status lines stay the last thing in the window (drawer opens between the header and the status lines). Window is 3 rows shorter when closed; the window grows/shrinks downward, top-left fixed, clamped to the screen. Keys 1-8, number pad 1-8, and learned pedals keep working while closed; the header shows what plays. Open/closed remembered in leia.ini; first run closed. All six sizes must pass gridOk in both states.
- Q120 B: MIDI learn targets for STORE, NEXT, PREVIOUS, page < and page >, beside CHORD SELECT / KEEP LAST / UNDO PIN.
- Q124 B: number pad 1-8 plays saved cells in both the main window and the play pad window (the pad's number pad -/+ stay octave).
- Q125 A: WHAT FITS NEXT cells keep the roman numeral plus the name; names shortened with "..." via squeezed drawing, never cut mid-name (B10).
- Q126 A: right-click menu on a saved cell (Leia-drawn, same style as MENU, all capitals): INSERT LAST PLAYED HERE, REPLACE WITH LAST PLAYED, MOVE LEFT, MOVE RIGHT, DELETE. No dragging, no rename. All undoable with UNDO.
- Q128 A: CLEAR LIST and WRAP stay in MENU > MEMORY, no confirm; after CLEAR LIST the status line says LIST CLEARED - UNDO BRINGS IT BACK.
- Q122: Ctrl+Z stays on the saved list, as built.

## Still open (do these LAST; wait for the parent's message with the answer)
- D4 / Q132 renames: recommended A = KEEP LAST -> PIN LAST, UNDO/REDO (list) -> UNDO LIST/REDO LIST, STAY IN TRAY -> X HIDES TO TRAY, SAVED LIST as the one name everywhere, caption PEDAL OR KNOB FOR on the learn row. B = keep names, captions only.
- D5 / Q133 MIDI channels: recommended A = KEYBOARD CHANNEL (1-16 or ANY, default 1) and SEND CHANNEL in MENU > MIDI. B = channel 1 only, status line explains when notes arrive on another channel.
If everything else is done and no answer has arrived, write the question to `.inbox/incoming/leia-audit-fixes.md`, send the parent one line, and wait; do not guess.

## Done when
- Every B and C item is fixed or has a one-line reason in `.inbox/incoming/leia-audit-fixes.md` why not.
- New tests cover at least B1 (failed/interrupted save keeps the old file), B2, B3 (panic on all channels, pedal off, raw notes), B4, B5, B8, B9, B15 (overlapping sources), D2, D6, Q126 menu edits with undo, drawer layout in all sizes.
- `buildlow.bat` (below) passes: 7 test sets, app at /W4 /WX, self-test exit 0, palette check (now also a contrast check, C32).
- Mockups regenerated for main window (drawer open and closed), pad, menus, 1X/1.2X/1.5X, dark and light; `docs\images\leia-app.png` replaced (C40). Docs updated: PC_CHORDS_GUIDE.md, DESIGN.md, README.md, no brand names anywhere (B17).
- Small, logical commits on branch `development/v0.2-chord-pipeline` with only the paths you changed. A test exe copied to `D:\000 software projects\MPK225 OpenKlave\local-test\Leia-audit.exe` (never touch `local-test\Leia.exe`).
- `work.js done leia-audit-fixes "<summary>"` with the asks file written.

## Context
- Project `D:\000 software projects\MPK225 OpenKlave`. Leia is a Windows tray MIDI chord app: `tools\leia_app_win.cpp` (app), `include\ChordsGui.h` (layout/drawing), `include\ChordsGuiModel.h`, `include\PcChordRouter.h` (engine, settings file), `include\ChordMemory.h`, `include\ChordFit.h`, `include\MidiFileExport.h`, `include\PlayPadGui.h`, `include\QwertyKeys.h`, `include\PopupMenuGui.h`, `include\SmartChordMap.h`; tests in `tests\`; palette check `tools\chords_gui\check_palette.js`; design rules `design\chords-gui\DESIGN.md`; guide `docs\PC_CHORDS_GUIDE.md`.
- Design is paramount: every control on the one 12-column grid with one pitch (eurythmy; `D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md`). Like goes with like, groups by function, captions in dim text, thin 1 px rules between groups that add no height. All capitals in UI labels. Fonts and palette unchanged except the contrast fix (darker light-theme TEXT_DIM etc.).
- Host-neutral: never name a music program or DAW. Preset names: Cocteau Twins titles or coined words, never lyrics.
- User wants nothing to ruin their settings: old leia.ini must load; new keys get defaults.

## Build
Copy and use this script (it uses MSVC 18, /Od because /O2 hits C1002 on this machine; put its output folder in your own scratchpad):
```
@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
set S=D:\000 software projects\MPK225 OpenKlave
set O=<your scratchpad>\bmlow
if exist "%O%" rmdir /s /q "%O%"
mkdir "%O%"
cd /d "%S%"
for %%T in (test_pc_chord_router test_chords_gui test_smart_chord_map test_chord_families test_chord_engine test_chord_display test_qwerty_keys) do (
  cl /nologo /std:c++17 /EHsc /Od /W4 /WX /MT /Iinclude tests\%%T.cpp /Fe"%O%\%%T.exe" /Fo"%O%\\" >"%O%\%%T.build.txt" 2>&1 || (echo BUILD FAIL %%T & type "%O%\%%T.build.txt" & exit /b 1)
  "%O%\%%T.exe" >"%O%\%%T.run.txt" 2>&1 && (echo PASS %%T) || (echo RUN FAIL %%T & type "%O%\%%T.run.txt" & exit /b 1)
)
rc /nologo /fo "%O%\app.res" tools\chords_gui\leia.rc || (echo RC FAIL & exit /b 1)
cl /nologo /std:c++17 /EHsc /Od /W4 /WX /MT /Iinclude tools\leia_app_win.cpp /Fe"%O%\Leia.exe" /Fo"%O%\\" /link /SUBSYSTEM:WINDOWS "%O%\app.res" >"%O%\app.build.txt" 2>&1 || (echo APP BUILD FAIL & type "%O%\app.build.txt" & exit /b 1)
echo APP BUILT
mkdir "%O%\snap"
start /wait "" "%O%\Leia.exe" --selftest --no-ini --snapshot "%O%\snap"
echo SELFTEST EXIT %errorlevel%
node tools\chords_gui\check_palette.js && echo PALETTE OK
```
If a new test file is added, add it to the loop.

## Gotchas / hard rules
- The Bash tool fails on this machine; use PowerShell, few calls (each opens a console). Hide or close any test window you open; never close the user's own Leia or other apps.
- Never send MIDI or SysEx to the hardware keyboard; tests use fakes only. Never run vendor .exe files. No downloads or installs. No registry writes except D7's Run value, only through the app when the user ticks it (never in tests).
- Never push. Never commit `.goal/`, `.handoffs/`, `.inbox/`, `device-backup/`, `local-test/`, `local-testsnap/`, `vendor-downloads/`, `research/`, `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`. Commit with `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit -m "..." -- <paths>` and end messages with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- You are the only writer on these files right now. Do not start other sessions.
- Questions for the user: write them to `.inbox/incoming/leia-audit-fixes.md` and send the parent (mpk225-main) one line; do not use Review or AskUserQuestion. Final message 1-2 lines.
