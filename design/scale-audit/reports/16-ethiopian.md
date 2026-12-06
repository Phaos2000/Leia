# 16 Ethiopian group (auditor 16)

## 1. Verdict
Tizita major as the major pentatonic (0 2 4 7 9) is right for a piano, and the preset is honest. The other three main qenet are missing, but the sources disagree on their notes, so leaving them out is defensible. The docs give the wrong reason for leaving them out.

## 2. SERIOUS
None.

## 3. MINOR
1. **docs\PRESET_LIBRARY.md:252.** The only source listed is Wikipedia "Qenet", and that page gives no notes (checked), so the docs never back up "tizita major = major pentatonic". **Fix:** cite (a) chromatone.center/theory/scales/ethiopian/, which gives tizita major as C-D-E-G-A, and (b) the Smithsonian Folkways UNES08074 liner notes (folkways-media.si.edu/docs/folkways/artwork/UNES08074.pdf). The Folkways notes measure "Tazata" steps of 210, 175, 340, 140 and 325 cents, which is 0 210 385 725 865, within 35 cents of 0 200 400 700 900. I saw that table only in a search snippet; the PDF was too large to fetch. Also cite Weisser and Falceto 2013, Annales d'Ethiopie 28:299-322 (persee.fr), which disputes that the qenet have fixed, tempered intervals.
2. **docs\PRESET_LIBRARY.md:259-260.** "The Qenet page gives no notes" is true but no longer the real reason. Wikipedia "Ambassel scale" gives 0 1 5 7 8 (C Db F G Ab). The real reason is that the sources conflict:
   - **Ambassel:** Wikipedia says 0 1 5 7 8; Chromatone says 0 2 4 7 8.
   - **Anchihoye:** the Ethiopian Herald (as Chromatone quotes it) says 0 1 5 6 9; Chromatone's own spelling is 0 2 3 7 8.
   - **Bati minor:** Chromatone gives 0 1 5 7 9, which has a half step. sbmusicology.com/rhythms.html calls bati minor anhemitonic, meaning it has no half steps.

   Also, Ambassel 0 1 5 7 8 is the same set of notes as "Japanese In (approx.)" (Wikipedia "Ambassel scale" calls it a mode of Hirajoshi), so an Ambassel preset would copy an existing one. **Fix:** replace the sentence with "left out: sources disagree on their notes (see above); ambassel, as Wikipedia spells it, equals Japanese In".
3. **Possible addition (one source only, do not ship yet):** a Folkways snippet says bati uses tizita's intervals rotated, which would make bati (minor) 0 3 5 7 10. That is Leia's existing minor-pentatonic mask (0x4A9), so it would be exact with no new keys. This needs Abate 2009 (Proceedings of the 16th International Conference of Ethiopian Studies, Trondheim), read in full, before it is added.
4. **include\BuiltinPresets.h:2688.** The text says "three-note chords", but the default chord on scale step 3 (E in C) is a four-note quartal chord, E-A-D-G. The quartal chord sits in the TRIADS level of kColourTypes (include\SmartChordMap.h:99). This wording problem affects every TRIADS preset on a pentatonic scale, not just this one. **Fix:** say "triads and open sus/quartal chords" when a non-triad default appears.
5. **.goal\tuning-plan.md:130.** The Folkways steps add up to 1190 cents, not 1200, so the 865-cent sixth is not settled. The preset is correctly left untuned (line 157); keep it that way.

## 4. Checked and correct
- The major-pentatonic mask 0x295 is 0 2 4 7 9, and minor pentatonic 0x4A9 is 0 3 5 7 10 (include\SmartHarmony.h:28-29).
- Default chords in C, with nothing outside the scale: C, Dsus4 (D G A), E quartal (E A D G), Gsus4 (G C D), Am. The chosen add9 on the home note (C D E G) also fits the scale.
- With range set to in-key, off-scale keys use the nearest scale key, and ties go down (SmartChordMap.h:169).
- No tuning table is shipped, which matches the tuning plan. The name carries "(approx.)" and the description says "approximated".
- The four main qenet (tizita, bati, ambassel, anchihoye) and the variants (tizita minor, bati major, bati minor) are named correctly: Wikipedia "Qenet" and "Music of Ethiopia", the latter citing Shelemay, New Grove 2001, vol. 8 p. 356.
- Note: WebFetch saved a 3.1 MB thesis PDF from pergamos.lib.uoa.gr on its own, as a by-product of reading the page. I did not open it.
