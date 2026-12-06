# pc-chords-renoise — PC chords for Renoise (committed locally on development/v0.2-chord-pipeline, not pushed)

[try it] 1. Start loopMIDI (port "loopMIDI Port").
  2. Run D:\000 software projects\MPK225 OpenKlave\local-test\MPK225-Chords.exe (tray icon S/F/-; status line turns green).
  3. Renoise: Edit > Preferences > MIDI > MIDI Master Keyboard: In Device A = loopMIDI Port; remove the MPK225 from every In Device slot (Windows lets only one program open it).
  Guide: D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_RENOISE.md

[decision] Pads 1-8 as chord buttons (SMART/FREE/KEY/RESET/BASS/LATCH/STRUM/PANIC)? Off by default, so pads reach Renoise. Options: keep off | turn on (tick "Pads 1-8 control chords").

[decision] Chord knob (turn to change the last-played note's chord)? Off by default. Options: K4 / CC 15 (suggested) | another knob | none.

[install] Nothing to install: loopMIDI is already on this PC. LoopBe1 is the alternative only if loopMIDI fails.

[note] Not checked locally: the Linux CI build of tests\test_pc_chord_router.cpp with g++ (no g++ here). Not tried with the real keyboard and Renoise playing.
[note] Follow-up brief for more SMART ideas: D:\000 software projects\MPK225 OpenKlave\.handoffs\2026-11-21-1500-smart-chords-followups.md
