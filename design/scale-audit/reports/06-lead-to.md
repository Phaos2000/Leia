# 06 LEAD TO and passing chords

**Verdict:** The approach chords are the right ones; four label errors are wrong.

Sources: [A] en.wikipedia.org/wiki/Secondary_chord; [B] Hutchinson, *Music Theory for the 21st-Century Classroom* 17.2 and 18.4 (musictheory.pugetsound.edu/mt21c); [C] en.wikipedia.org/wiki/Locrian_mode; [D] LibreTexts *Equipping the Musical Ear* 11.2.7; [E] en.wikipedia.org/wiki/Relative_key; [F] en.wikipedia.org/wiki/Neapolitan_chord.

## SERIOUS
1. **The tonic's own dominant is labelled "secondary dominant".** `include\ChordFunctionLabel.h:163-167, 186-191`; `include\SmartChordMap.h:198-206` (`resolvesTo` accepts the tonic); `include\ChordsGuiModel.h:132-153`. LEAD TO I in C major lists the in-key G7 as "V7/I, secondary dominant (V of C)". C minor, Dorian and Mixolydian list G7 as "V7/i". Test `test_pc_chord_router.cpp:758` expects this, against `HelpText.h:190`. [A] "the tonic ... is not an applicable target"; [B] "a chord other than the I chord". Fix: if the target is the tonic, label it "V7" / "dominant" (add "borrowed" when outside the scale).
2. **Diminished, augmented and sus targets are offered.** `include\ChordsGui.h:1810` lists every step; `SmartChordMap.h:245` never checks the chord; the spice table excludes these (`:517-524`). So "vii° (Bdim)", minor "ii°", Locrian "i°", harmonic minor "bIII (Ebaug)" and pentatonic "III (F#quartal)" get V7s. [B] "diminished chords such as vii° and ii° ... are not tonicized"; [A] only major or minor triads. Fix: offer only steps that pass `resolvesTo`.
3. **Lead chord roots use the wrong letter.** `include\SmartChordDisplay.h:13, 121-131` (one name per key). C major LEAD TO vi shows "Abdim7"; `docs\PC_CHORDS_GUIDE.md:106` says G#dim7. LEAD TO iii shows "Ebdim7" (should be D#dim7). E major V7/vi shows "Ab7" (should be G#7). [B] the root is "a m2 below" the target, which takes a different letter; [A] spells V/ii A–C♯–E. Fix: spell from the target's letter.
4. **Locrian's flat fifth is called "#IV (raised fourth)" and listed as Chromatic.** `ChordFunctionLabel.h:63-66, 112, 143-152`. C Locrian (0 1 3 5 6 8 10): Gb–Bb–Db is in the mode. It shows as "#IV", and LEAD TO shows "#IV (F#)". [C] "1, ♭2, ♭3, 4, ♭5, ♭6, ♭7"; [D] "diminished fifth". Fix: write "bV" when the scale has 6 and not 7, and skip `raisedFourthMajor` in that case.

## MINOR
1. `ChordFunctionLabel.h:109, 115, 117`: "relative major" on Dorian and Phrygian bIII, "relative minor" on Lydian and Mixolydian vi, and "leading-tone chord" on Lydian's Bm are false by [E] and by `HelpText.h:183, 185` (one outside source only).
2. `ChordFunctionLabel.h:84-86`: an augmented target has no "+" ("bIII" against the list's "bIII+").
3. `ChordFunctionLabel.h:207` "°7 to ii" and `:177` "vii°7/ii" label the same chord two ways.
4. `SmartChordMap.h:43, 226`: the target is stored as a step number, so "IV (F)" becomes pentatonic "V (G)", and steps 6-7 go silent under an "Off" box (`ChordsGui.h:1928`). Store semitones.
5. `ChordFunctionLabel.h:107`: Phrygian and Locrian bII is called "Neapolitan", which [F] treats as a chromatic chord (one source only).

## Checked and correct
- Arithmetic: V = target+7, subV = target+1, vii°7 = target−1.
- V7b9 goes to minor targets and V9 to major; vii°7 is fully diminished [A].
- Numeral case and °, ø, + are right in minor, Lydian and harmonic minor.
- The preset pins match their targets.
