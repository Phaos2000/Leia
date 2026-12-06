# 14 Klezmer: Freygish on Hijaz, Mi sheberakh, Adonai malakh, Magen avot

All file paths are under D:\000 software projects\MPK225 OpenKlave. Notes are in C (0 = C).

## 1. Verdict
Adonai malakh is right. Freygish/Hijaz and Mi sheberakh play the defining note on only two keys, and other keys play the note it replaces. Magen avot's one chosen chord has no source.

## 2. SERIOUS
**S1. Freygish/Hijaz plays the minor 3rd on two keys, and the 3rd key plays E minor.** tools\presets\BuiltinPresetGenerator.h:365-366, :380; docs\PRESET_LIBRARY.md:160-162.
- What the mode is: Freygish is 0 1 4 5 7 8 10, with E natural (4) and no Eb (3).
- What the preset plays: the Phrygian scale (0 1 3 5 7 8 10) with only key 0 made major.
  - Key 3 plays Eb major and key 8 plays Ab major. Both hold Eb.
  - Key 4 (E, the defining note) plays a borrowed E minor, E G B. B natural is not in the mode either. I worked this out from SmartChordMap.h:191-197 and :300-309; I did not run it.
- The docs claim "on a piano both play the same chords" (PRESET_LIBRARY.md:160). That is false: the preset plays Phrygian, not Phrygian dominant.
- Sources: Wikipedia "Jewish prayer modes" (Ahavah rabbah on D: D Eb F# G A Bb C); Horowitz, klezmershack.com/articles/horowitz/horowitz.klezmodes.html (same spelling); Wikipedia "Phrygian dominant scale" (main chords I, bII, iv, vii).
- Fix: add the choices `4:7:8` (C7 over E) and `8:min:9` (F minor over Ab). Both are already offered on those keys. Key 3 cannot avoid Eb, because Eb is its bass note. The full fix is the Phrygian dominant scale already planned in .goal\m75\BUILD_SPEC.md:25. Correct PRESET_LIBRARY.md:160.

**S2. Mi sheberakh: the scale lacks the raised 4th, and 3 of its 7 scale keys play F natural.** BuiltinPresetGenerator.h:383-384.
- What the mode is: 0 2 3 6 7 9 10, with F# (6) in place of F (5).
- What the preset plays: the Dorian scale. F# appears only through the chosen D7 on key 2 and D7 over F# on key 6. Those two choices are correct: the chord on 2 is a dominant 7th, and the chord on #4 is diminished, which D7 over F# contains.
- What is wrong: key 5 plays F7, key 7 plays Gm7 (G Bb D F) and key 10 plays Bbmaj7 (Bb D F A).
- How serious: less than it looks. Horowitz says the natural and raised 4th "may often be used interchangeably". Malin and Shanahan (paragraph 4.3) say the mode switches between the two.
- Sources: Wikipedia "Ukrainian Dorian scale" (steps and chord table); Malin and Shanahan, Music Theory Online 31.3, paragraphs 1.7 and 5.8 (the raised 4th defines the mode; the home chord is a minor triad); Horowitz (as above).
- Fix: add `7:min:0` (G minor, no F) and `10:min:9` (G minor over Bb). Key 5 can stay as a passing key. The full fix is the planned Ukrainian Dorian scale (BUILD_SPEC.md:25).

**S3. Magen avot: no source supports the major V.** BuiltinPresetGenerator.h:382 and :387.
- What the code says: choice `7:maj:0`, a G major chord with B natural, and the comment "Magen avot = a major V".
- What the sources say: the mode is natural minor with a whole step below the home note, and its cadences lean on that step and the relative major.
- Sources: Wikipedia "Jewish prayer modes" (scale D E F G A Bb C; it moves to the relative major); Horowitz ("similar to the natural minor scale"); Malin and Shanahan, paragraph 6.9 (the note below the home note leads to the relative major).
- Fix: drop the choice, or replace it with the relative major or the major chord on the 7th degree, and correct the comment. Then re-run the "too similar" test.

## 3. MINOR
**M1. The description of the slash choice names the wrong chord.** BuiltinPresetGenerator.h:124-130.
- What it does: it prints the key, not the chord's root. "7 on #4 over its 3rd" reads as F#7 over A#, but the preset plays D7 over F#.
- Fix: print it as "7 on 2 over its 3rd (bass on #4)".

**M2. Neither description says the defining note is missing from the scale.** Mi sheberakh's description says only "Dorian scale".
- Fix: add an extra line, "The raised 4th is only in the chords on 2 and #4." Hijaz (approx.) could say the same of its major 3rd.

**M3. Adonai malakh's upper-octave changes cannot be shown.** The lowered 3rd in the upper octave (Wikipedia "a lowered (minor) seventh and tenth"; Malin and Shanahan, paragraph 1.7) cannot be played on 12 keys. The spice chord Eb major on key 3 hints at it. Say so in the description, or leave it.

## 4. Checked and correct
- Adonai malakh is the Mixolydian scale (0 2 4 5 7 9 10) with a chosen C7 that holds the flat 7th. Wikipedia, Horowitz and Malin and Shanahan agree.
- Hijaz's in-scale chords bII (Db), iv (F minor), the diminished chord on G and vii (Bb minor) are right for Freygish. Wikipedia "Phrygian dominant scale"; Malin and Shanahan, paragraph 6.8.
- Mi sheberakh's chord on key 0 (Cm7, C Eb G Bb), Ebmaj7 on key 3 and Am7b5 on key 9 also fit Ukrainian Dorian.
- The bit masks for Dorian, Phrygian, Mixolydian and minor (SmartHarmony.h:20-24) are right.
- The choice format "step:type:offset" stores root minus bass (SmartChordMap.h:54), so `6:7:8` is D7 over F#, as the code comment says.
- The old Freygish preset names load Hijaz (include\ChordPresets.h:460-463).
