[WORK:leia-stage0-memory-gui]
# Task: Leia MIDI port stage 0 (prefer the "Leia" output), then wire chord memory Stages 2-4 into the Leia window

## Goal
Two phases, one commit each, in this order, on branch `development/v0.2-chord-pipeline` in
`D:\000 software projects\MPK225 OpenKlave`. Leia is a Windows tray MIDI chord app (PC keyboard and MIDI
keyboard in, chords out to a music program).

Phase A (MIDI port stage 0, small): Leia should send to its own "Leia" output when the Leia WinMM driver is
installed, and keep using "loopMIDI Port" otherwise. It must never open the "Leia" input as its keyboard input.
Phase B (chord memory GUI wiring, large): put the already-built chord memory core (saved list, what fits next,
export) into the Leia window and controls, following the wiring plan at the end of
`D:\000 software projects\MPK225 OpenKlave\docs\CHORD_MEMORY_STAGES_2_4.md`.

## Done when
Phase A:
- Output choice: if an output named exactly "Leia" exists, it is the default output; otherwise "loopMIDI Port"
  as now; a port the user picked and saved still wins. Input choice: "Leia" is never picked by default as the
  keyboard input and is treated like loopMIDI ports in the input picker (excluded from the default pick).
- Covered by tests with fake port lists (no real MIDI): Leia present, Leia absent, user's saved choice, Leia
  input excluded. Existing tests still pass.
- Messages and docs that mention loopMIDI now say the Leia port is used when installed, loopMIDI otherwise.
- Committed (not pushed).
Phase B:
- The saved list shows as one row of 8 cells that pages left/right; keys 1-8 play the 8 in view; NEXT / PREVIOUS
  step the whole list (wrap default); store, undo, save/load as the doc defines; "what fits next" short list
  shown after a chord, keeping the saved chord while the user changes key or scale; export to .mid and a text
  chord sheet. All as `docs\CHORD_MEMORY_STAGES_2_4.md` specifies (read it fully first; where it leaves a UI
  choice open, pick the plainest option that keeps the grid, note it in the doc, and list it as an ask).
- Everything drawn by Leia in its palette and pixel font, on the existing grid (see Design below). Mockups added
  under `design\chords-gui\mockups\` (1X, 1.2X, 1.5X, dark and light) and the palette check passes.
- Self-test steps added for the new controls; all tests, self-test and palette check pass; docs updated
  (`docs\PC_CHORDS_GUIDE.md`, `design\chords-gui\DESIGN.md`, the stages doc). Committed (not pushed).
- Test build copied to `D:\000 software projects\MPK225 OpenKlave\local-test\Leia-memory.exe`
  (never overwrite `local-test\Leia.exe`; the user may have it running).
- Asks for the user in `.inbox\incoming\leia-stage0-memory-gui.md`, then `work.js done`.

## Context
- Decisions already made by the user: an unlimited saved list shown as one row of 8 cells that pages (Q99);
  each saved item holds exactly what was played, one note or a chord, so a list can be a melody, a progression
  or a mix (Q100). The user's workflow: find a chord they like, change scale or notes to find the next one that
  fits, and play back a melody this way.
- Menus are Leia-drawn pop-ups (commits f0827f9, 9e2a454): MENU groups VIEW / TOOLS / APP, tray menu MODE /
  MUSIC / TOOLS / APP, all capitals; a setting keeps its menu open, an action closes it. Reuse that pop-up code
  for any new menu; put new tools (e.g. EXPORT) in the fitting group.
- The Leia driver itself (commit ca919d8, `tools\leia_midi_driver\`) is built and tested but NOT installed on
  this PC; do not install it, do not touch the registry or system folders. Phase A must work whether or not it
  is installed.
- Core already exists and is tested (commits 44c0714, 1e545e5): `include\ChordMemory.h`, `include\ChordFit.h`,
  `include\MidiFileExport.h`, `tests\test_chord_memory.cpp`. Reuse them; change them only to fix a real bug.
- Host-neutral wording: never name a music program (no DAW branding) in UI text or docs you touch; replace any
  such mention in lines you edit with "your music program".
- Plain wording in UI and docs, all capitals in menus and button labels.

## Relevant files
- `D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp`: the app. `struct MidiApi` (~line 124),
  `kRealMidi` (~144), `pickOutput` (~1684), loopMIDI messages (~450-452, ~3520), `paint()`, self-test.
- `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h`: `outputPort = "loopMIDI Port"` (~260),
  `pickDefaultInput` (~1159).
- `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h` (~930, ~1801 mention ports; the GUI model).
- `D:\000 software projects\MPK225 OpenKlave\docs\LEIA_MIDI_DRIVER.md` section "How Leia will use it".
- `D:\000 software projects\MPK225 OpenKlave\docs\CHORD_MEMORY_STAGES_2_4.md` (spec + wiring plan at the end).
- `D:\000 software projects\MPK225 OpenKlave\design\chords-gui\DESIGN.md`, `tools\check_palette.js`.
- Research: `D:\000 software projects\TECH-WIKI\midi\CHORD_MEMORY_PRIOR_ART_AND_EXPORT_20261122.md`.

## Steps / plan
1. Read the files above. Phase A: implement, test with fakes, update messages/docs, build, commit.
2. Phase B: read the stages doc fully; lay out the cells and controls on the grid; implement; self-test; mockups;
   docs; build; commit; copy test build to `local-test\Leia-memory.exe`.
3. Write asks (one per open UI choice, with A/B options) to `.inbox\incoming\leia-stage0-memory-gui.md`.
4. `node "C:/Users/Admin tempt/.claude/tools/work.js" done leia-stage0-memory-gui "<summary>"`, then send the
   parent (local_b02f82b2-b942-4259-9357-f7605535373a) a one-line message. Final message 1-2 lines.
If context gets heavy after Phase A is committed, finish cleanly: record Phase B as owed
(`work.js owes leia-stage0-memory-gui "Phase B: chord memory GUI wiring"`) and tell the parent.

## Design (requirement, not polish)
Eurythmy and grid symmetry: every new button, cell and readout sits on the window's one grid (same cell
size, spacing and margins as the existing rows), like controls grouped by function, aligned edges. Read
`D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md` first. Only the 16-colour
palette and the bitmap pixel font; it must look right at every size (1X, 1.2X, 1.5X, 2X ...).

## Gotchas
- The Bash tool is broken on this PC: use PowerShell. Minimise PowerShell calls (each opens a console).
- Memory is tight: /O2 builds fail with C1002. Build with /Od. A working low-memory build+test script (7 tests,
  rc, Leia.exe /W4 /WX, self-test, palette check) is
  `C:\Users\ADMINT~1\AppData\Local\Temp\claude\f33eca1f7fec0777\e0b5a1e1-8731-450d-9fb3-1fd970dc577e\scratchpad\buildlow.bat`;
  read it and copy it into your own scratchpad (adjust output paths so you do not overwrite `local-test\Leia.exe`).
- Tests must use fakes only: never send MIDI or SysEx to real devices, never touch the MPK225 keyboard.
- No dialogs on test failure (asserts to stderr). Test temp folders carry the process id.
- Commit with: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit -m "..." -- <paths>`,
  message ending `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Commit only the files you changed.
  Never commit `.goal/ .handoffs/ .inbox/ device-backup/ local-test/ local-testsnap/ vendor-downloads/ research/`
  or `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`. Never open `research\`. Never push.
- 48 untracked 1.2X/1.5X mockups were committed already in f288b14; check `git status` before committing.
- Never run vendor .exe files, never flash firmware, never close the user's apps.
- UTF-8 without BOM: `[IO.File]::WriteAllText(p,t,(New-Object System.Text.UTF8Encoding($false)))`.
- Preset names, if any are added: Cocteau Twins titles or coined words, never lyrics.
