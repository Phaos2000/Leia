# leia-tempo-grey — done (commit b5913f4, not pushed)

What changed (M136): TEMPO and TAP in MENU > MIDI are greyed whenever CLOCK IN is set to any port, whether or not its clock runs; they are editable only with CLOCK IN at NONE. While greyed, TEMPO shows the clock's BPM while it runs and the last clock tempo after it stops or is lost (Q219, unchanged). The app's TEMPO/TAP handlers also refuse input while CLOCK IN is a port.

DESIGN.md now states the rule (parent's addendum): "TEMPO and TAP are the internal clock; Leia sends no clock. With CLOCK IN set to any port they are greyed (M132, M136)". DESIGN.md's MENU > MIDI line also lists the CLOCK IN | TEMPO | TAP row, which was missing. HELP (Follow the tempo > Without a clock) and docs\PC_CHORDS_GUIDE.md (STRUM and MENU > MIDI) updated.

Tests: unit test checks greying with a port both running and not; selftest 38 checks greyed at CLOCK --, that a greyed TEMPO pick or TAP changes nothing, still greyed at 120 BPM after a stop, live again at NONE. All unit tests pass (test_leia_midi_driver needs --dll arguments, not run); app --selftest passes on a scratch build.

Mockups: none of the tracked ones changed (they draw MENU with CLOCK IN at NONE). The only hash differences were the untracked chords-dropdown-*.png files, which are not mine and were left alone.

Note: git has no identity set here; I committed with the identity of the earlier commits (Phaos) through environment variables for this one commit, no git config change.

No asks for the user.
