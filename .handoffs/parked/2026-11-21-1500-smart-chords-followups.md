# Follow-up: SMART chords ideas 2, 3, 7 for MPK225 Chords

Project: D:\000 software projects\MPK225 OpenKlave (branch development/v0.2-chord-pipeline; commit locally, never push).
App: tools\mpk225_chords_app_win.cpp (tray app, GUI), logic in include\PcChordRouter.h, include\ChordFunctionLabel.h, tests in tests\test_pc_chord_router.cpp.
Background: docs\SMART_CHORDS_IDEAS_FROM_HARMONY_IMPROVISATOR.md and docs\PC_CHORDS_RENOISE.md.

Rules: never send anything to the MPK225; no firmware work; never examine the Harmony Improvisator binary or copy anything from it; MSVC /W4 /WX; `MPK225-Chords.exe --selftest` must pass; copy the exe to local-test\.

Tasks (pick in order, each its own commit):
1. Target-aimed leading chords: choose a target degree (e.g. vi) and the note's list offers V7/target, subV7/target, vii°7/target. Add a target picker to the GUI.
2. Optional "follow the scale" from recent playing, off by default, with the guess shown in the status line and a one-click accept.
3. Progression timeline: record chosen chords in order and step through them with a pad or knob (only if the user wants it; Renoise patterns cover much of this).

Done when: tests and selftest pass, docs updated, inbox note written.
