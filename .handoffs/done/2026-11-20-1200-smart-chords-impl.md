[WORK:smart-chords-impl]
# Task: Implement the Smart Chords / Free chord modes designed in docs/SMART_CHORDS_UX_DESIGN.md

## Goal
The user wants an MPK225 chord instrument with clever, logical, simple UX:
- SMART mode: press one key, it plays a harmonic chord; each key plays a different chord;
  a knob changes which chord the last-touched key plays, choosing from a wide but always
  harmonic list (in-scale chords, inversions/slash chords, and borrowed/secondary "spice" on
  off-scale keys).
- FREE mode: normal one-finger chords from the full jazz/extended library, grouped by family.
- Many scales/modes, key selection, voicing styles, bass, latch, strum, panic, save/restore.
The full UX spec (controls table, ordering rules, display, state rules, test list) is in
`D:\000 software projects\MPK225 OpenKlave\docs\SMART_CHORDS_UX_DESIGN.md`. Follow it; if a
detail turns out musically or technically wrong, change it and update the doc with the reason.

## Done when
- New no-heap, C++17, allocation-free headers (e.g. `include/SmartChordMap.h`,
  `include/ChordFamilies.h`) implement candidate lists, defaults, spice table, per-key
  selection stored relative to tonic, colour/range/voicing settings, FREE families.
- `include/VoicingPlanner.h` supports a forced bass note (slash chords) and the four voicing
  styles (Close, Open/drop-2, Wide, Smooth) without breaking existing tests.
- `tools/mpk225_live_chords_win.cpp` supports SMART/FREE modes live from the stock MPK225:
  knobs treated as relative, pads as in the spec, `--learn` for CC/pad mapping, single
  redrawn console status line, state saved to `mpk225-chords.ini` beside the exe, `--layout
  degrees` option. Existing flags (`--smart`, `--chord`, `--suggest`, `--monitor`,
  `--selftest`) keep working; `--selftest` covers the new modes.
- `include/EmbeddedSmartChordController.h` uses the same map so firmware and bridge agree.
- New `tests/test_*.cpp` covering every item in the doc's "Engineering notes → Tests" list;
  all existing tests still pass with `-std=c++17 -Wall -Wextra -Werror` (CI recipe:
  `.github/workflows/offline-verify.yml`).
- Built and run locally with MSVC (see Gotchas) — tests and bridge `--selftest` pass.
- README and `docs/LIVE_STOCK_MPK225_TEST.md` explain how to use the new modes in plain words.
- Committed on branch `development/v0.2-chord-pipeline` (do NOT push without the user typing
  yes in session chat).

## Context
- Project: experimental MPK225 chord firmware research. NOTHING is flashable; never flash,
  never run `make burn`, never send SysEx or firmware commands. Read
  `D:\000 software projects\MPK225 OpenKlave\docs\PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md` first.
- The usable target today is the Windows bridge with the stock firmware (keyboard sends USB
  MIDI; bridge sends chords to a virtual port such as loopMIDI). It refuses to open an output
  named MPK225 — keep that.
- Stock MPK225 controls: 25 keys, 8 pads (4 banks), 4 Q-Link knobs (banked), transport
  buttons. CC numbers/pad notes depend on the Akai preset, hence the learn mode with sane
  defaults. Pads often send on channel 10 — the bridge must not chord pad notes.
- Existing engine: `ChordEngine.h` (49 shapes, note ownership), `SmartHarmony.h` (12 scale
  modes, strict/borrowed/any filters, ranking), `VoicingPlanner.h` (inversions, minimal
  motion), `MpkMidiPipeline.h`, `SmartChordDisplay.h` (16-char formatter).
- Musical honesty: describe candidates as rule-based (scale fit + curated borrowed/secondary
  table), not context-aware harmony.
- User style: concise, plain words, full absolute paths when naming files.

## Relevant files
- D:\000 software projects\MPK225 OpenKlave\docs\SMART_CHORDS_UX_DESIGN.md — the spec
- D:\000 software projects\MPK225 OpenKlave\include\ChordEngine.h — chord table, note ownership
- D:\000 software projects\MPK225 OpenKlave\include\SmartHarmony.h — scales, filters, ranking
- D:\000 software projects\MPK225 OpenKlave\include\VoicingPlanner.h — voicing
- D:\000 software projects\MPK225 OpenKlave\include\EmbeddedSmartChordController.h — firmware-side controller
- D:\000 software projects\MPK225 OpenKlave\include\SmartChordDisplay.h — LCD formatter
- D:\000 software projects\MPK225 OpenKlave\tools\mpk225_live_chords_win.cpp — Windows bridge (WinMM)
- D:\000 software projects\MPK225 OpenKlave\tests\ — host tests
- D:\000 software projects\MPK225 OpenKlave\.github\workflows\offline-verify.yml — authoritative build/test recipe
- D:\000 software projects\MPK225 OpenKlave\docs\LIVE_STOCK_MPK225_TEST.md — user-facing bridge instructions

## Steps / plan
1. (done) UX design written.
2. Read the spec and existing headers/tests; set up local MSVC build (one script, one PowerShell call).
3. Chord families + smart map headers, with tests.
4. Voicing planner: bass note + styles, with tests.
5. Bridge: modes, relative knobs, pads, learn, status line, ini save/load, layout option, selftest.
6. Controller integration; full test run; docs; commit.

## Gotchas
- MSVC 14.51 is installed at C:\Program Files\Microsoft Visual Studio\18\<edition>\VC (run
  vcvars64.bat inside one script). No g++/clang locally; CI uses g++ — keep code portable,
  C++17, no heap in include/ headers. `py` launcher is broken (points to R:\python.exe);
  Python may be unavailable locally — Python checks can be left to CI.
- User rule: minimise PowerShell calls (each opens a visible console); batch builds into one
  script.
- `git status` showed an untracked `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`; leave it
  unless relevant.
- Finish with `node "C:/Users/Admin tempt/.claude/tools/work.js" done smart-chords-impl "<summary>"`
  (needs `.inbox/incoming/smart-chords-impl.md` with any asks, or `--no-asks`).
