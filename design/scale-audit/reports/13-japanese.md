# 13 Japanese (In, Hirajoshi, Yo)

**Verdict:** the three Japan presets call themselves "Japanese pentatonic" but sound all seven notes of their parent scale; in In and Hirajoshi even the hand-chosen chords add notes from outside the five. Which Hirajoshi is used is never stated.

Scales used (0 = home note). In = 0 1 5 7 8; Yo = 0 2 5 7 9; Hirajoshi (Speed, Kostka and Payne spelling) = 0 2 3 7 8. Sources: Wikipedia "In scale", "Yo scale", "Hirajōshi scale" (which cite Titon, *Worlds of Music*, 1996, pp. 372-373; Kostka and Payne, *Tonal Harmony*, 1995, p. 484); Musicnotes, "Japanese Scales in Music Theory" (https://www.musicnotes.com/blog/japanese-scales-in-music-theory/). Notes per key below are worked out by hand from SmartChordMap.h (effectiveKey, build, select) and kChords in ChordEngine.h, with KEY at C.

## SERIOUS

1. **BuiltinPresetGenerator.h lines 419-420, Japanese In (Phrygian parent).** G quartal (G C F Bb) adds 10, and Ab maj7 (Ab C Eb G) adds 3. The Eb and Bb keys play the plain Phrygian triads (Eb G Bb, Bb Db F), and E, A and B borrow those keys' chords. That makes 7 of 12 keys sound 3 or 10. Titon, via Wikipedia, calls 3 and 10 "auxiliary" notes of In (one source only), but the description still claims the pentatonic scale. Fix with chords that stay in the five notes: `"7:sus4:5"` (Csus4 over its 5th, so G C F) and `"8:maj7:5"` (Dbmaj7 over its 5th, so Ab C Db F). Both are offered as slash chords: their types are in kSlashTypes and they fit Phrygian.
2. **Lines 421-422, Hirajoshi (natural minor parent).** D quartal (D G C F) adds 5, and Eb maj7 (Eb G Bb D) adds 10. The F and Bb keys play Fm and Bb, and Db, E, F#, B borrow neighbouring chords. That makes 7 of 12 keys leave 0 2 3 7 8. Fix: `"2:sus4:5"` (Gsus4 over its 5th, so D G C) and `"3:maj7:5"` (Abmaj7 over its 5th, so Eb G Ab C).
3. **All three presets: the claim "Japanese pentatonic scale" (line 216) is false as played.** The keys on the two extra parent notes always sound those notes, because the key is the chord's root or bass. Yo with a Dorian parent sounds 3 and 10 on Eb, E, Bb and B. Real fix: add masks for In 0x1A3, Yo 0x2A5 and Hirajoshi 0x18D, already proposed in .goal\m75\BUILD_SPEC.md. Until then, the text should say "five-note scale inside <parent>; the keys on b3 and b7 (In, Yo) or 4 and b7 (Hirajoshi) play notes outside it".
4. **Hirajoshi spelling not stated** (line 421; docs\PRESET_LIBRARY.md line 249 only says "several spellings"). Wikipedia names three: Burrows 0 4 6 7 11, Sachs and Slonimsky 0 1 5 6 10 (the same as Iwato), and Speed and Kostka and Payne 0 2 3 7 8. Musicnotes gives 0 2 3 7 8. The preset implies the Speed, Kostka and Payne version. Name it in the description and in PRESET_LIBRARY.md.

## MINOR

1. Line 216: "open sus and fourth-stacked chords" is wrong for Hirajoshi, which uses madd9, two maj7 and a wide voicing, and only partly right for In, which uses two maj7. Say "chosen chords" instead.
2. Line 423: Yo 0 2 5 7 9 fits major, Mixolydian or Dorian equally. Dorian's 3 turns the Eb and E keys into Eb major and gives the preset a minor colour. Hiscock and Metcalfe, via Wikipedia, call Yo "bright" (one source only). Either state why Dorian was picked or consider Mixolydian.
3. No test checks that the Japan presets stay inside their five notes (tests\test_chords_gui.cpp only lists the group). Add a pitch-class check through signature().

## Checked and found correct

- In 0 1 5 7 8, Yo 0 2 5 7 9 and Hirajoshi 0 2 3 7 8 agree with both sources and with docs\PRESET_LIBRARY.md line 249 and .goal\tuning-plan.md line 132.
- The parent scales hold all five notes. Phrygian is In plus its two auxiliary notes, and natural minor on C equals In on G plus its auxiliaries (Titon, one source only).
- All Yo chosen chords stay in 0 2 5 7 9: Csus4add9, Dsus4, Fsus2, Gsus4, A quartal.
- In: Csus4, Dbmaj7 and Fsus2 are clean. Hirajoshi: Cmadd9, Gsus4 and Abmaj7 are clean.
- BuiltinPresets.h lines 2463-2546 match the generator, and the borrowed choices on keys outside the scale follow effectiveKey (ties go down).
- No tuning table is set and none is claimed. The descriptions say "approx." and add no cents.
