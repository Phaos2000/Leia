# M75 reviewer 2: adversary on microtuning (2026-11-29)

Verdict: (b) + HELP text from (a).
- Against: niche in beat/keys communities; Ableton Live 12 loads .scl/.ascl and retunes incoming MIDI, so Leia's plain notes come out in tune with no Leia work (https://www.ableton.com/en/live-manual/12/using-tuning-systems/; free tunings at https://tuning.ableton.com/). Chords/Roman numerals assume 12-TET; 19-EDO third = 379 c, C# != Db, 25 keys/8 pads can't lay out 19/oct (https://en.wikipedia.org/wiki/19_equal_temperament). Maqam is melodic; 24-tone is a notational convention (https://en.wikipedia.org/wiki/Arabic_maqam).
- MTS-ESP master: library 0BSD but user must install libMTS system-wide; only ONE master at a time, so Leia would block MTS-ESP Mini; only supporting synths respond (https://github.com/ODDSound/MTS-ESP). Free MTS-ESP Mini already loads .scl/.kbm/.tun (https://oddsound.com/mtsespmini.php).
- MPE: channel per note, whole output path changes; synth bend range must be +-48 or out of tune -> support load (https://midi.org/mpe-midi-polyphonic-expression).
- For: just intonation is the real musical gain (4:5:6 triad, third 13.7 c flat), stays on 12 keys. Existing "(approx.)" Maqam/Raga/Gamelan/Byzantine presets could point to their proper tuning.
- Plan: tag presets with a recommended tuning; ship 6-8 self-written .scl files (JI major/minor, Hijaz, Rast, Bayati, slendro, pelog) in a tunings folder; one HELP page on loading a tuning in Live 12, MTS-ESP Mini, a synth's tuning menu. No new code path or grid cell. Revisit MTS-ESP master only on repeated requests. Reject MPE.
- Unverified: Bitwig, FL Studio, Reaper tuning support (left out).
