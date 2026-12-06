# 04 Pentatonic and Chromatic in SMART

**Verdict:** Scale notes and chord names are right, but WHITE KEYS on a 5-note scale scatters the black keys, two function labels are wrong, one preset description is false, and "Chromatic" names four different things.

## SERIOUS
1. **Black keys drift under WHITE KEYS on 5-note scales.** `include\SmartChordMap.h:353-355` shares 7 off-scale notes over 5 black keys per octave, so they fall behind the white keys. C major pentatonic: A#70 plays 68 between neighbours 69 and 72; C#97 plays 87 between 110 and 112. The test (`tests\test_smart_chord_map.cpp:265`) checks white keys only. Fix: a black key plays the first off-scale note above its left white key's note (gaps of 2-3 semitones keep it between neighbours); test that.
2. **False preset text.** "Melancholy, minor pentatonic, 9ths" (`tools\presets\BuiltinPresetGenerator.h:305`, `include\BuiltinPresets.h:1293`) says "ninth chords"; in C only Eb gets one (Ebadd9). The other four equal the 7ths preset. Fix: drop it or describe it truthfully.
3. **"Secondary dominant" of the home chord.** `include\ChordFunctionLabel.h:186-191`: in C major pentatonic, G7 and G7/B read "V7/I, secondary dominant (V of I)". A secondary dominant aims at a chord other than the home chord (Wikipedia "Secondary chord"; Musicnotes "Introduction to secondary dominants"). Fix: target = home note gives "V7, dominant".
4. **Wrong roles under SCALE Chromatic.** `include\ChordFunctionLabel.h:116`: B major is "leading-tone chord", E major "mediant (tonic substitute)". The leading-tone chord is the diminished vii (Wikipedia "Leading tone"; rwu.pressbooks.pub "Western Harmonic Practice I"). Fix: use these names only when the chord quality matches, else "chromatic chord".
5. **"Chromatic" names four things.** SCALE box CHROMATIC; RANGE "In key + chromatic" box also CHROMATIC (`include\ChordsGui.h:1230`); list group "Chromatic" (`include\ChordFunctionLabel.h:137`); file word `layout=chromatic` = ALL KEYS (`include\PcChordRouter.h:86`). Under SCALE Chromatic, RANGE, LEAD TO and KEYS do nothing but stay enabled (`include\ChordsGui.h:1052,1068`). Fix: rename the range "In key + outside" (box "+OUTSIDE"); grey out those three under Chromatic.

## MINOR
1. On 5-note scales white keys do not restart each octave (key 72 plays 76); above key 117 the fold below 127 breaks order. Comment "B = VII" (`include\SmartChordMap.h:331`) is wrong here. Say so in HELP.
2. Outside chords borrow from the parallel minor (`include\SmartChordMap.h:188-190`): F plays Fm7, never F; Dm, Em, Bdim never offered. Borrow from the parent major first.
3. A LEAD TO step 5 or 6 kept from a 7-note scale silently plays nothing (`include\ChordsGui.h:1846`).

## Checked and correct
- Masks 0x295 = 0,2,4,7,9 and 0x4A9 = 0,3,5,7,10 (Wikipedia "Pentatonic scale"; Pianote/Musical U).
- SMART does not stack thirds; it lists library chords whose notes all fit, so names match notes.
- C major pentatonic defaults (Triads to 11-13): C = C to C6/9; D = Dsus4, D7sus4; E = quartal (E A D G) only; G = Gsus4; A = Am, Am7. Minor pentatonic matches.
- Numerals count semitones from home (G = V); LEAD TO lists the 5 real steps.
- SCALE Chromatic: one shape on every key (maj, maj7, maj9, maj9#11), 62-chord list, no slash, outside or lead chords.
