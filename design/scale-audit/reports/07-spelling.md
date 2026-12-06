# 07 Spelling: sharps and flats per key and scale

**Verdict:** Leia has no key-aware spelling. One fixed name list (C C# D Eb E F F# G Ab A Bb B) is used everywhere, so 67 of the 132 key and scale pairs (11 scales x 12 keys, chromatic left out) show at least one scale note with the wrong letter.

Sources: S1 Wikipedia "Key signature" (sharp keys G D A E B F# C#, flat keys F Bb Eb Ab Db Gb Cb; modes written with a signature), https://en.wikipedia.org/wiki/Key_signature. S2 Ableton Learning Music, "Building major scales": each letter is used only once, in order, https://learningmusic.ableton.com/advanced-topics/building-major-scales.html. S3 Wikipedia "Mode (music)": modes use the major scale's notes, Locrian's mark is the diminished 5th. S4 Wikipedia "Locrian mode": 1 b2 b3 4 b5 b6 b7, with F major on degree 5 of B Locrian. S5 Wikipedia "Harmonic minor scale": A B C D E F G#.

## SERIOUS
1. **Fixed table, no key.** `include\SmartChordDisplay.h:13-15` kTonicNames is the only speller. It is used by formatChordName (line 121), the LCD (line 184), the status line, `include\PcChordRouter.h:210-222` noteNameOctave (every note readout, including the last-played notes and the trail), `include\ChordFunctionLabel.h:128`, `include\ChordsGuiModel.h:46-213`, `include\ChordsGui.h:1800,1920`, `include\PopupMenuGui.h:370`, `include\ChordFit.h:88` and the MIDI export. Wrong examples: E major shows Ab, Eb (should be G#, D#). A major shows Ab (G#). A harmonic minor shows its leading note as Ab (G#, S5). E harmonic minor shows Eb (D#). F minor shows C# (Db). Db major shows as "C#" and mixes C# with Eb, Ab and Bb. F# major shows Ab, Bb, Eb, F (G#, A#, D#, E#). C Phrygian and C Locrian show C# and F# (Db, Gb). Correct: D minor shows Bb, and all the flat major keys are right. Evidence: S1 and S2. Full table: run the check script `C:\Users\ADMINT~1\AppData\Local\Temp\claude\f33eca1f7fec0777\e0b5a1e1-8731-450d-9fb3-1fd970dc577e\scratchpad\spell.js` with Node. **Fix:** a `spellPc(pc, tonic, scale, context)` function.
   - The KEY's spelling is the one whose key signature has the fewest accidentals (S1).
   - Each scale note gets the tonic's letter moved up by its degree number (S2). Pentatonics use their parent major or minor scale.
   - Each chord tone gets the chord root's letter moved up by its interval: the 3rd is 2 letters up, the 5th 4, the 7th 6.
   - Turn the 132 pairs into a test.
2. **Chord names in the chord list and readout.** These follow from finding 1. E major shows Abm and Ebdim (G#m, D#dim). A major shows Abdim (G#dim). In C major the chords leading into Am show as "E7/Ab" and "Abdim7". The code's own test comments name these chords correctly: `tests\test_smart_chord_map.cpp:165` says E7/G# and `tests\test_pc_chord_router.cpp:521` says G#dim7. The major 3rd of E is G# (S1 E major signature, S2). **Fix:** use finding 1's chord-tone rule. Lead-in roots: the root of a vii°7 chord is one letter below its target (G# into A). The root of a V7 chord is four letters above its target.
3. **Locrian degree 5 named as a raised 4th.** `include\ChordFunctionLabel.h:64-65` (romanOf(6) is always "#IV"), line 112 (purpose text "#IV (raised fourth)") and lines 145-151 (raisedFourthMajor). In B Locrian the major chord on F is in the scale. It is degree b5 (S3, S4). Leia labels it "#IV", calls it a "raised fourth" and moves it into the Chromatic group. **Fix:** when the scale contains the 4th (bit 5), call interval 6 "bV" and leave it in the Main group. Lydian keeps "#IV".

## MINOR
1. The KEY list cannot offer Db, G#, D# or A#. `PcChordRouter.h:1424` saves the tonic as "C#" even when the file said "Db" (line 112 reads both). G# minor (5 sharps) is shown as Ab minor (7 flats) (S1).
2. G#, C# and F# harmonic and melodic minor need E#, B# and F## (double sharp). The 12-name table cannot show them. The capitals rule in `ChordsGui.h:569`, `design\chords-gui\DESIGN.md:522` and `PopupMenuGui.h:13-14` covers only a lower-case "b". It must also keep "x" (the double-sharp sign) and "bb".
3. `ChordFunctionLabel.h:107` calls Phrygian's own bII chord "Neapolitan". A Neapolitan chord is a chromatic chord borrowed into major or minor, not a chord the scale already holds. One source only: Wikipedia "Neapolitan chord".

## Checked and correct
- Scale masks in `SmartHarmony.h:18-31` match the standard intervals.
- Minor-key numerals bIII, bVI and bVII are right, and Lydian's #iv° is right.
- `tryParseTonic` reads all 17 note names.
- 65 key and scale pairs spell correctly with the current table (all the flat major keys, D minor, E Phrygian, B Locrian and others).
- The built-in preset texts contain no note spellings.
