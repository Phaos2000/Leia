# M75 reviewer 1: microtuning facts (2026-11-29)

1. MTS-ESP (ODDSound, 0BSD): one master sets tuning for many client synths through libMTS (C:\Program Files\Common Files\MTS-ESP). One master at a time. Standalone master on Windows reaching clients inside a DAW: unproven, would need testing. Open-source libMTS has no cross-process support. Clients: Pianoteq, u-he Diva/Hive 2/Zebra 3, Serum 2, Pigments/V Collection, Absynth 6, TAL, Dune 3, Surge XT, Dexed, VSL. Hosts: Renoise 3.5 (sample instruments), Bitwig via Surge "Tuning Note CLAPs". https://github.com/ODDSound/MTS-ESP https://oddsound.com/usingmtsesp.php https://github.com/baconpaul/simple-mts-main https://www.kvraudio.com/news/renoise-3-5-and-redux-1-4-released-64280 https://surge-synth-team.org/tuning-note-claps
2. MTS SysEx (bulk dump, real-time single note): hardware honours it (Novation Peak/Summit, Korg minilogue/prologue, recent Sequential); VST3 has no raw SysEx path, so plugins in DAWs rarely get it. https://midi.org/?p=1411 https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/About+MIDI/Index.html
3. MPE: manager channel 1, voices on 2-16, bend +-48. Live 11+, Bitwig, Reaper, Cubase, Studio One 5.3+, Waveform; FL partial. Live 12 tuning to plugins goes out as MPE (plugin must be +-48). Leia would need: per-voice channels (max 15), bend before each note, zone/bend-range setup; user configures MPE in DAW and synth. https://midi.org/community/midi-specifications/how-midi-mpe-pitch-bend-works https://www.ableton.com/en/live-manual/12/using-tuning-systems/
4. MIDI 2.0: Windows MIDI Services GA Feb 2026, Windows 11 24H2+ only; this PC is Windows 10; loopMIDI ports can vanish under it. Not a target yet. https://blogs.windows.com/windowsexperience/2026/02/17/making-music-with-midi-just-got-a-real-boost-in-windows-11/
5. MIDI files: can hold per-channel bend (multichannel microtonal files open in Reaper). MTS-ESP puts nothing into MIDI: a DAW recording Leia stores plain notes; tuning returns only when the same tuning is loaded again.
6. Tuning files: .scl = name, count, cents/ratios, no reference pitch (.kbm maps keys); .tun = any note any frequency. Loaded directly by Live 12 (.scl/.ascl), Renoise 3.5, Surge XT (.scl/.kbm), Pianoteq, u-he (.tun), MTS-ESP Mini (.scl/.kbm/.tun). Bitwig 6.1 beta: only 7- or 12-note .scl. Reading .scl in Leia only gives it the scale steps (to build chords); the synth still does the tuning. https://www.huygens-fokker.org/scala/scl_format.html https://en.xen.wiki/w/AnaMark_tuning_file_format https://surge-synthesizer.github.io/tuning-guide

| path | Leia sends | received by | effort | catch |
|---|---|---|---|---|
| MTS-ESP master | tuning via libMTS, notes unchanged | clients above | M | unproven standalone; install libMTS; not in recording |
| MTS SysEx | SysEx | hardware, few plugins | S | DAWs drop it |
| MPE bend | channel+bend per voice | MPE DAWs/synths | L | output rebuilt; user setup; 15 voices |
| MIDI 2.0 | per-note pitch | almost none | L | Windows 11 only |
| read .scl/.kbm | plain notes, scale-aware | synth with same file | S-M | both sides must agree on mapping |

Conclusion: let the synth/DAW tune. Cheap win: read .scl/.kbm for scale steps, point users to MTS-ESP Mini. An MTS-ESP master is the only output path worth testing, as an optional extra.
