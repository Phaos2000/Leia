# M75 merged answer (2026-11-29)

Five read-only reviewers: 1 microtuning facts, 2 adversary on microtuning, 3 scales and progressions, 4 user presets, 5 community requests. Full reports and sources: files 1-5 in this folder.

## 1. Microtuning

DECIDED (Q177 = C, 2026-11-29): all four parts minus microtuning, plus new 7-note scales, plus bigger engine work (6-note chords; 6- and 8-note scales: whole tone, diminished, Messiaen). User: "i love messiaen! look at other catholic music, please." -> research file 6-catholic-music.md, then a build spec, then child jobs after the HELP jobs.

DECIDED (Q178 = C, 2026-11-29): microtuning dropped. No tuning files, no tuning tags, no MTS-ESP. The effort goes to scales and presets. Q177 choices are read without the microtuning part.

DECIDED (Q179 = A, 2026-11-29): scales of any size from 5 to 10 notes, so all seven Messiaen modes fit. Build spec: BUILD_SPEC.md in this folder.

- Does a DAW or MIDI output take microtuned output? Plain MIDI notes carry no tuning. Tuning reaches a synth one of four ways: MTS-ESP (a shared library, one "master" tunes many supporting synths), MTS SysEx (hardware synths mostly; plugins in DAWs rarely get it), MPE pitch bend (one channel per note; heavy setup), MIDI 2.0 (Windows 11 only; this PC is Windows 10).
- Can microtuning apply to a MIDI file? Only as per-channel pitch bend (MPE-style). With MTS-ESP or a synth's own tuning file, the recording holds plain notes and the tuning lives in the synth; that is normal and fine.
- The simple fact that decides it: the synth or DAW already does the tuning. Ableton Live 12, Renoise 3.5, Surge XT, Pianoteq, u-he synths and the free MTS-ESP Mini load .scl / .kbm / .tun files and retune Leia's plain notes with no Leia work.
- Scala .scl and .tun files: worth shipping as files for the synth, not as a Leia output mode. Reading .scl inside Leia only helps Leia build chords on the file's steps; the synth still tunes.
- Should Leia link to MTS-ESP? Yes, in HELP, pointing to MTS-ESP Mini. Leia becoming an MTS-ESP master: possible (0BSD library) but unproven from a standalone Windows app, needs libMTS installed, and only one master may run, so Leia would block MTS-ESP Mini. Optional experiment at most.
- Reject: MPE output, MTS SysEx, MIDI 2.0 for now.
- Recommended: tag the "(approx.)" presets (maqam, raga, gamelan, Byzantine) with their proper tuning; ship 6-8 self-written .scl files in a tunings folder (just intonation major and minor, Hijaz, Rast, Bayati, slendro, pelog); one HELP part "Play in another tuning" (load a .scl in your synth, Live 12, or MTS-ESP Mini). No new output code.

## 2. More presets and scales

Fits today's engine (presets only):
- Bread and butter: 12-bar blues (dominant 7ths on I, IV, V), pop group (I-V-vi-IV, vi-IV-I-V, 50s), gospel 7-3-6 and 3-6-2-5-1, Picardy third, Locrian, a plainly named major pentatonic, So What voicing (as close as 5 notes allow).
- Own flavour: Royal Road (J-pop), chromatic mediants (film), Coltrane changes, line cliche, Mu major, diatonic planing.
- Fix: PRESET_LIBRARY.md overstates "Phrygian dominant"; today those presets are Phrygian with a major home chord.

Needs new 7-note scales (small engine work, the scale list grows past 12): true Phrygian dominant and the other harmonic-minor modes, melodic-minor modes (Lydian dominant, altered), harmonic major, Hungarian minor, double harmonic, Okinawan (5-note).

Needs bigger engine work: 6-note chords (Kenny Barron), 6- and 8-note scales (whole tone, diminished, Messiaen mode 2). Blues "blue notes" are the only case needing non-12 tuning.

## 3. User-loadable presets

They already exist: a plain text file per preset in <Leia.exe folder>\presets\<name>.ini, key=value lines, read every time PRESET opens. Undocumented and fragile.
- v1 (recommended): document it with a sample file and a HELP part; first line "leia-preset=1"; chord names in any case; clear errors ("Line 9: unknown chord Maj7"); strip the UTF-8 byte-order mark (Notepad adds it); 64 KB cap; never follow paths in a file.
- Plus COPY AS TEXT and PASTE PRESET in PRESET, for sharing on forums and Discord; a name clash gets " (2)", nothing is overwritten.
- Later: friendlier lines ("IV = 9", "Ab = Ab9"), a MY PRESETS group, import progressions from MIDI files into the sketch, move the folder to Documents (Program Files is not writable).

## 4. What the community will ask for

Already there, so say it up front: inversions and voice leading, slash chords and bass, any MIDI keyboard in, any output.
Cheap and worth doing: strum direction and speed, humanize (timing and velocity spread, louder top note), name the chord the player plays (OFF mode), BASS on its own MIDI channel, preset sharing (section 3), an FAQ with tested keyboards.
Medium, maybe later: screen-reader names for controls (keyboard use is complete already).
Traps or out of scope: Mac version, VST3/AU plugin (would lose PLAY ANYWHERE; hosts handle MIDI plugins inconsistently), arpeggiator and clock sync (DAWs have arps; put one after Leia), key detection, translations, MPE.
