[WORK:chords-keep]
# Task: Chords app (Leia): chord memory Stage 1 (Trail + Pin), CHORD SELECT with MIDI learn, Close voicing default

The user said "start keep" while the Leia rename (ledger chords-rename, session local_9de9f15e-e686-4363-8ac8-24702a7aaf75, its own branch) is still running. Both change the same window and app files, and the rename moves files with `git mv`. So: branch from development/v0.2-chord-pipeline as it is now (b80957c, old names). Put the new logic in new headers (e.g. `include\ChordTrail.h`, `include\ChordPins.h`, `include\MidiLearn.h`) and keep edits to the app .cpp, ChordsGui.h, ChordsGuiModel.h and docs as small and local as you can, so a later rebase onto the rename is easy. New user-visible strings must not say MPK225/Akai. Before you finish, run `git branch --list "*rename*"` and `git log development/v0.2-chord-pipeline --oneline -5`: if the rename is already merged into development, rebase onto it and re-run all checks; if not, say so in the inbox note. Work on your own branch; commit locally; never push or merge.

## Why (user, 2026-11-22)
- "i need to be able to remmeber the ones i liked without them changing on me." The user does not know music theory; they find a chord by playing, then look for others that fit. Today a chord they liked changes or is lost when they play the next one.
- Review Q68 = A: build Stage 1 (Trail + Pin) first, together with the CHORD SELECT rename and MIDI learn.
- "the knob selector knob is pointless since people might want to use any type of lever or knob or slider or pedal to change. it should just be appropriately named as the thing that will change the chord selection via midi. and it should have midi learn"
- Research behind it: D:\000 software projects\TECH-WIKI\midi\CHORD_MEMORY_PRIOR_ART_AND_EXPORT_20261122.md (no existing tool lets you keep a chord after you played it without arming something first).

## Done when
1. Trail: the app keeps a rolling list of the last 64 chords it sent. Each entry stores the exact output notes, the chord name as shown, the input key that played it, the mode (SMART/FREE) and, in SMART, scale degree + chord type. Memory only, not saved to disk.
2. Trail row in the window: shows the newest chords as names in one row of equal cells on the layout D grid. Use 6 cells (sits on the 12 columns); if another count is clearly better, document it as a DESIGN.md exception. Newest position stated in DESIGN.md. Clicking a cell plays nothing; it keeps that chord (item 3). Arrow-key focus order and keyboard activation work like other cells.
3. Keep = Pin: keeping a chord pins it to the input key that played it (exact MIDI note number). While pinned, that key always sends exactly the stored notes, in SMART and FREE, whatever voicing, colour, key/scale, chord-select or other key was played before. Pinned keys are marked in the window (and in the key row if one exists). The chord-select control and the list-row selection never change a pinned key's chord; the ergonomics research found that today K5 and the list row replace the last-played key's chord, which is part of the user's frustration.
4. Unpin and undo: clicking a pinned key's cell (or a context action) unpins; each key keeps an undo of its previous pin (one level is enough; say if you did more). A "clear all pins" action exists with a confirm.
5. Pins persist: saved in the settings file (plain keys, e.g. `pin=<inputnote>:<n1>,<n2>,...`, bad lines ignored), loaded at start. Presets do not store pins (same rule as knob and pads); note this as an open question in the inbox note.
6. Optional hold-to-pin (keep a chord by holding its key 2 seconds): a setting, default OFF, because holding long chords is normal playing. If it hurts the design, leave it out and say why.
7. CHORD SELECT: rename the chord knob everywhere the user sees it (window, tray, status/log lines, tooltips, docs) to a job name that fits one cell, e.g. CHORD SELECT. MIDI learn: a Learn button; the next CC that moves on the chosen input becomes the control; Esc or a second click cancels; learned CC and channel shown in the window; stored in the settings file, not presets. Absolute CCs (knob, slider, fader, expression pedal) use today's step logic (`include\PcChordRouter.h` handleKnob, kKnobStepSize). Decide and document how a switch pedal (only 0/127) steps (e.g. each press = next).
8. MIDI learn also for two memory actions: KEEP LAST (pins the newest Trail chord) and UNDO PIN (undo on the key of the newest chord). Momentary buttons or pedals; a value over 63 counts as a press. Learned CCs are consumed by the app and never passed through.
9. Voicing default CLOSE in SMART and FREE (the user asked for a suggestion and was told Close so the same key always gives the same notes; Smooth stays selectable). Old settings files that saved a voicing keep it.
10. Tests (fakes only): trail capacity and order; pin survives voicing/key/chord-select changes; unpin and undo; settings round trip and bad lines; MIDI learn capture, cancel, absolute step, switch pedal step; learned CC not passed through; Close default with and without an old setting. Self-test covers pin and learn with fake ports.
11. Build clean (/W4 /WX), all four checks pass, mockups and snapshots regenerated, including light and dark pictures of the window with a filled Trail row and two pinned keys. Give the parent direct paths to those PNGs.
12. Docs: docs/PC_CHORDS_RENOISE.md and design/chords-gui/DESIGN.md describe Trail, Pin, CHORD SELECT learn in plain words.
13. `.inbox/incoming/chords-keep.md` written in your worktree, `work.js done chords-keep "<summary>"`, one-line message to the parent mpk225-main (local_b02f82b2-b942-4259-9357-f7605535373a).

## Not in this task (later stages)
8 saved slots, palette keys, step-through playback, "chords that fit" map, .mid drag export, chord sheet. Do not build them; keep the data model able to grow into slots.

## Build and checks
vcvars64: `C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat`. Outputs in your scratchpad, never the repo. Check names after the rename (Leia.exe, renamed .rc/.cpp).
Checks: router test, GUI test, `Leia.exe --selftest --no-ini --snapshot <dir>` (exit 0, PASS), `node tools/chords_gui/check_palette.js`. LF only; no python or g++. Use the Edit tool for C++ with backslash escapes.

## Hard rules
- Never run the app against real devices; never send SysEx/MIDI to a keyboard; never flash, never `make burn`, never make firmware images; never run vendor .exe files. Fakes only.
- Never push or merge. Never commit `.handoffs/`, `.inbox/`, `device-backup/`, `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`, `local-test/`, `local-testsnap/`, `vendor-downloads/`, `research/`. Never open `research\`.
- Grid rules (one grid, same-size cells in a set, centred padded text, flush edges, rows justified, exceptions in DESIGN.md): include/ChordsGui.h and D:\000 software projects\TECH-WIKI\design\USER_DESIGN_PRIORITIES_ERA_GRID_UX_20261101.md section 2. Eurythmy note: D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md.
- Plain wording; no DAW branding in the UI. Never use song lyrics.
- Commit: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`, ending `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- As a child: no Review asks; questions go in the inbox note. Minimise PowerShell.
