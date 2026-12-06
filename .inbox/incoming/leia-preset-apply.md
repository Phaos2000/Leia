# leia-preset-apply (from leia-preset-apply, child of mpk225-main)

The preset audit (D:\000 software projects\MPK225 OpenKlave\.goal\preset-audit.md sections 2-6, Q213 = A) is built: 253 presets in 17 groups became 127 in 10 groups. Commit dbbabd9 on development/v0.2-chord-pipeline, not pushed. Deployed to D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe; the build before it is D:\000 software projects\MPK225 OpenKlave\local-test\Leia.previous-579f7a0.exe (also Leia.previous.exe).

## What changed
- Groups and counts: Jazz 15, Planing 12, Gospel 13, Bossa 9, Melancholy 15, Dream pop 15, Hymn & chant 15, Maqam, klezmer, flamenco 12, Asia 13, Folk & dance 8.
- Names use one form everywhere: scale, extensions, voicing, then ", bass". lush -> 11&13, open -> drop 2&4, smooth -> voice-led (close where BASS is on), "Sad" prefix dropped, "Sad pentatonic" -> "Minor pentatonic", Japanese In and Yo named as Japanese.
- Sunday six-nine, wide now plays a 6/9 home chord (it used to play plain 11th and 13th chords).
- Amen cadence, drop 2&4 says "Also: maqam Ajam on a piano."
- HELP > Modes and music > SMART only has a line saying the scale CHROMATIC is not the range IN KEY + CHROMATIC.
- The too-similar check has a third rule: presets that differ only in RANGE and play the same notes on every scale key are a repeat. After the cut it finds nothing to merge; the 10 remaining merges come from the first two rules.
- Old and cut names: a settings file naming any of the 200 old names loads the nearest kept preset (same scale and extensions), for example "Hymn, Dorian, close" loads "Chant, Dorian triads".
- Minor pentatonic triads, 7ths and 9ths were measured: none of the three sends a note outside the scale on its 5 scale keys.
- docs\PRESET_LIBRARY.md rewritten for the new library; .goal\m75\BUILD_SPEC.md job 1 item 7 holds the scale notes (Ukrainian Dorian, In, Yo, Hirajoshi, the scales to list once, Messiaen 3-7 last). No new scales built.
- Tests: build clean (only the old C4459 warning), self-test passed, 45 of 46 test programs pass; test_leia_midi_driver fails as it did before this change.

## TRY
1. Open PRESET: the left pane shows USER and the 10 groups with their counts.
2. Open Jazz: headings Major, Dorian, Lydian, Mixolydian, Minor, Melodic minor, Lead-ins; scroll to the end with the bar.
3. Load Gospel > Sunday six-nine, wide and play key 1 of the scale: the home chord is a 6/9 with a low bass note.
4. Load Melancholy > Minor pentatonic 7ths, drop 2&4 and play only the scale keys: listen whether these sound right.
5. HELP > Modes and music: read the new CHROMATIC line under SMART only.

## [ASK] leia-preset-apply-1
Three presets play nearly the same thing (Phrygian triads, a major home chord, BASS; only the voicing differs): Hijaz (approx.), Andalusian cadence, bass, Freygish, wide (approx.). Keep all three?
- A: keep all three (each names its own tradition) (recommended)
- B: cut Freygish, wide (approx.)
- C: cut Andalusian cadence, bass
