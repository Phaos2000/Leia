# 21 Descriptions (auditor 21, 2026-11-29)

**Verdict:** Tuning cents and scale-step text are right, but six generated sentences are false for some presets.

## SERIOUS
1. **Chosen chords name the bass, not the root.** tools\presets\BuiltinPresetGenerator.h 124-130 prints the key (bass) step. "6:7:8" is D7 with F# in the bass (II7 over its 3rd) but reads "7 on #4 over its 3rd", which a musician reads as F#7. Hits include Backdoor (include\BuiltinPresets.h 241), Bossa tritone subs (991), V of V (1713), Mi sheberakh (2093). Gospel walk-up "4:7:8" is C7 over E but reads "7 on 3 over its 3rd" (768). Also, D7 over F# is not a tritone sub (that is 1:7:0), so "tritone subs" in those names oversells it. Fix: print the root, e.g. "7 on 2 over its 3rd (#4 in the bass)".
2. **"moved onto the X scale" is false** (generator 145). include\ChordFamilies.h 103-113 moves only the root and keeps the shape. Quartal shimmer (generator 417, major pentatonic 0 2 4 7 9): roots 0, 2 and 7 play 5 or 10, which are outside the scale. 5 chords (Organum fifths): in Dorian the chord on 9 plays 9 and 4, and 4 is not in Dorian; in Phrygian the chord on 7 plays 7 and 2, and 2 is not in Phrygian. Fix: "root moved to the nearest scale note; the shape is kept, so some notes fall outside", or snap every note.
3. **Colour words state the setting, not what plays.** The SMART sentence prints the EXTENSIONS level, but include\SmartChordMap.h 151-166 drops to fewer notes when the scale lacks them. Minor pentatonic 9ths (BuiltinPresets 1293): only the key on 3 gets a 9th-type chord; the others play m7, 7sus4, quartal and sus4. "Three-note chords" on pentatonic presets: the keys on 7 (minor pentatonic) and 4 (major pentatonic) play 4-note quartal. Phrygian 9ths: the chords on 0 and 7 play 7ths. Fix: build the phrase from the chords actually chosen.
4. **Tradition sentences contradict voicing.** tSad (generator 200) says "spread voicings", but the five voice-led Melancholy presets (1053, 1093, 1133, 1233, 1293) use close, smooth-moving voicing. tHymn (202) says "close parts", but Amen cadence (341) uses open (drop 2 and 4). Fix: drop the voicing words from these tradition sentences.
5. **"Maqam is melody with quarter tones"** (tMaqam, 206) is used for Nahawand (378) and Kurd (379), which have no quarter tones. Sources: Wikipedia "Arabic maqam" (Nahawand and Ajam playable on piano); en.xen.wiki/w/Maqamat_in_maqamic_temperament (Nahawand is natural/harmonic minor, Kurd is Phrygian). Fix: a separate sentence for those two.
6. **Japan** (tJapan 216, presets 419-424): "Japanese pentatonic scale", but the scales are seven-note Phrygian and minor, and the chords add notes outside the named scale. In is 0 1 5 7 8 (Wikipedia "In scale"; ragajunglism.org/scales/in/): quartal on 5 adds 10, maj7 on 8 adds 3. Hirajoshi is 0 2 3 7 8 (Wikipedia "Hirajōshi scale", citing Speed and Kostka & Payne; one source only for this spelling): quartal on 2 adds 5, maj7 on 3 adds 10. Fix: drop those chords, or say "Phrygian, with In-scale colours".

## MINOR
1. Saba extra (377): in IN KEY, key 4 plays key 3's chord, so Saba's 400-cent 4th is never heard. The 4:400 entry is plain equal temperament.
2. "Also:" merge (Organum fifths Dorian, 1755) claims to be the Mixolydian presets, but keys 3 and 4 differ, and those are the notes that define the mode.
3. generator 150-152 checks range=="spice" (the old word), so a "chromatic" preset would print "Every chord type is offered on every key".
4. The tuning sentence says the instrument "plays it exactly" but does not mention loading the .kbm (include\Tuning.h 394-402).
5. "Phrygian dominant 7ths" (392) uses a Phrygian scale. "Bright major triads" (tHighlife 220) is said while ii, iii and vi are minor.

## Checked and correct
- target= is 1-based and matches "scale step N" (include\PcChordRouter.h 1541-1545).
- The IN KEY sentence matches effectiveKey (SmartChordMap.h 169-180).
- The cents for Rast, Bayati, Saba and the six thaats match their tables. Just-intonation cents round correctly. Every nudge is under 64 cents.
- Scale names, the Bossa, Gospel and Jazz sentences (bass, rootless, chromatic), Dream pop wide/open voicing, Tizita as major pentatonic and the Andalusian cadence chords are correct.
