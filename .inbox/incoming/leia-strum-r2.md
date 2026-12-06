# leia-strum-r2 (done under [WORK:leia-queue-2]), 2026-11-29

Commits 041063d, 59f87a5 and d097be2 on development/v0.2-chord-pipeline (not pushed).

Build to try: D:\000 software projects\MPK225 OpenKlave\local-test\Leia.next-d097be2.exe (SHA-256 0CD7A19D7152646D7638E44BC659974685CF00166FD57C59F25D7E33AFDAFCCC)

## What changed
- 041063d: include\MidiClockFollower.h follows MIDI clock (F8 ticks, FA/FB/FC start, continue and stop) and gives a tempo.
- 59f87a5: the router keeps CLOCK IN, TEMPO and the STRUM RATE; RATE shows note values whenever there is a tempo. Settings: tempo=N|off, clockin=<port>, strumrate.
- d097be2: MENU > MIDI gets CLOCK IN, WITHOUT CLOCK, TEMPO and TAP (all keep MENU open). Status line: CLOCK <bpm> BPM, CLOCK STOPPED (last tempo kept, Q219 A), CLOCK <port> when the port is missing. CLOCK IN refuses SEND TO's own port. Leia holds a 1 ms Windows timer only while a clock port is open.
- HELP has a new part, "Follow the tempo": a loopMIDI "Leia Clock" cable setup and checked steps for Ableton Live, FL Studio (including Enable MIDI master sync) and Bitwig. docs\PC_CHORDS_GUIDE.md and design\chords-gui\DESIGN.md updated.

Tests: Leia.exe --selftest passes (new block 38: fake clock port, 120 BPM, ring overflow, stop, driver close and reopen, SEND TO refusal, missing port, help part). test_chords_gui passes. All tests: 49 passed, 1 failed (test_leia_midi_driver, the known failure).

## Notes
- Step 8 of .goal\strum-plan.md is your own check: send clock from your music program into Leia and listen to STRUM follow it. Not done here.
- The Reaper and Cubase steps were not checked; the help says so.
- MENU > CLOCK IN and WITHOUT CLOCK do not open the help directly (HELP cannot open while MENU is open). A click on the status line opens "Follow the tempo" while the clock port is missing, and CLOCK IN with no other MIDI input names that help part.
- No questions for you from this step.
