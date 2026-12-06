[WORK:leia-chord-memory-core]
# Task: Leia chord memory Stages 2-4, the core logic and tests (no GUI wiring)

## Goal
The user finds a chord they like, saves it, then changes key, scale or notes to find the next one that fits, and wants to play back a melody this way. Build the logic for saving, playing back, finding what fits, and exporting, as plain headers with tests, so a later session can wire it into the Leia window once the menu rework is finished.

## Decisions already made by the user (2026-11-28)
- Q99: an unlimited saved list, shown as one row of 8 cells that pages left and right. Keys 1-8 play the 8 cells in view. Stepping (next and previous) runs through the whole list, one item per press, with the user's own timing.
- Q100: each saved item holds exactly what was played: a single note or a chord (the actual MIDI notes and velocities sent, plus its chord name if it had one), so a list can be a melody, a progression or a mix.
- Stage 3: the user must be able to change key or scale while keeping the saved chord, and see what fits next: after a chord (or with a saved item selected), rank chords that fit the current key and scale (shared notes, smooth voice leading, scale fit, function), and show them as a short list. Reuse the existing chord vocabulary and scale code; do not change it.
- Stage 4: export the saved list as a standard MIDI file (.mid, format 0 or 1, one item per step at a chosen length and tempo) and as a plain text chord sheet. Drag-out to the host is GUI work for later; you only write the file bytes and the text.
- Also: store, insert, delete, move, undo and redo on the list; save and load the list with the settings file format already used (read include\ChordPresets.h and the settings code to see how; add your own read and write functions in your new header rather than editing theirs).

## Done when
- New headers (suggested): include\ChordMemory.h (list, paging view of 8, step position, edits, undo/redo, save/load text form), include\ChordFit.h (Stage 3 ranking), include\MidiFileExport.h (Stage 4 .mid writer and chord sheet). Header-only, C++17, no Windows calls, /W4 /WX clean.
- 	ests\test_chord_memory.cpp covers them all: paging edges (0, 1, 8, 9, many items), keys 1-8 on each page, stepping wrap or stop at the ends (pick one, say which in the doc), undo/redo, melody items, key or scale change keeps the item, fit ranking examples checked by hand, a byte-exact .mid for a small list, the chord sheet text, round-trip save/load, bad input.
- docs\CHORD_MEMORY_STAGES_2_4.md: what each part does, the rules chosen, and a short plan for the GUI wiring (which panel cells, which keys, MIDI-learnable controls for store, next, previous, page), drawn on the existing grid.
- Committed (your new files only), not pushed.

## Context
- Stage 1 (Trail and Pin) is done: read include\ChordTrail.h, include\ChordPins.h, include\MidiLearn.h, include\ChordEngine.h, include\ChordFamilies.h, include\SmartChordMap.h, include\VoicingPlanner.h, include\PcChordRouter.h, include\QwertyKeys.h to reuse types and names. Do not edit them.
- Prior art and export research: D:\000 software projects\TECH-WIKI\midi\CHORD_MEMORY_PRIOR_ART_AND_EXPORT_20261122.md. Check D:\000 software projects\TECH-WIKI\INDEX.md first; record new sourced findings there.
- Preset and list names: Cocteau Twins titles or coined words, never lyrics (only if you need example names).

## Shared rules (read all)
- Project `D:\000 software projects\MPK225 OpenKlave`, branch `development/v0.2-chord-pipeline` (shared checkout, no worktree). Never push, never switch branch, never merge.
- Another session (leia-drawn-menus) is editing `tools\leia_app_win.cpp`, `include\ChordsGui.h`, `include\PcChordRouter.h`, `include\ChordsGuiModel.h`, `tests\test_chords_gui.cpp`, `tools\chords_gui\*`, `docs\DESIGN.md`, `docs\PC_CHORDS_GUIDE.md`. Do NOT edit any existing file. Create only the new files named in your brief. Read anything.
- Commit only your own files: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit -m "<msg>" -- <your paths>` (stage with `git add -- <your paths>` first). Message ends with a blank line and `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. If `.git\index.lock` exists, wait a moment and retry; never delete it while another session may be committing.
- Never commit `.goal/ .handoffs/ .inbox/ device-backup/ local-test/ local-testsnap/ vendor-downloads/ research/` or `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`.
- Build with MSVC: `call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"` then `cl /nologo /std:c++17 /EHsc /Od /W4 /WX /MT /Iinclude ...`. Output to your own scratchpad, never into the repo. The PC is near its memory limit: use /Od, compile one file at a time; C1002 "out of heap" is the environment, retry later, not a code error.
- The Bash tool may fail with a profile error (line 74); use PowerShell. Minimise PowerShell calls (each opens a console).
- Tests use fakes only. Never send MIDI or SysEx to the keyboard. Never run vendor .exe files. Never install anything, never write the registry, never download.
- Plain wording, full absolute paths, host-neutral (no DAW names in code, UI or docs). Grid symmetry and eurythmy for anything visual.
- User decisions go to `.inbox\incoming\<your name>.md` as short `[ASK now|later] <question>` lines with `Options: A = ... | B = ...`. Do not ask the user directly.
- Finish: `node "C:/Users/Admin tempt/.claude/tools/work.js" done <your name> "<summary with commit ids>"`, then message mpk225-main (local_b02f82b2-b942-4259-9357-f7605535373a) in one line with the commit ids. Final message 1-2 lines.