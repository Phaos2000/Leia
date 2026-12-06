# chords-presets (done)

Commit 9fc17d5 on development/v0.2-chord-pipeline (local, not pushed): named presets in MPK225-Chords.
- Files: presets\<name>.ini next to the settings file. Kept: whole chord setup incl. per-note choices, LEAD TO, pad and chord-knob mapping. Not kept: MIDI ports, OFF, theme/zoom.
- New row: PRESET picker, NAME field (Enter saves), SAVE/OVERWRITE, DELETE/CONFIRM. Canvas now 720x542.
- Loading releases all sounding/latched notes first; last preset remembered as preset=<name>.
- Checks: build.bat 12/12, test_chords_gui, app --selftest (step 22 presets), palette check 17 files: all pass.
- D:\000 software projects\MPK225 OpenKlave\local-test\MPK225-Chords.exe updated (app was not running).

Question (no rush): presets keep the chord-knob/pad mapping, so loading an old preset can bring back an old K5 setting. Keep it that way, or leave the knob mapping out of presets? Default: keep (documented).
