# 23 Devil's advocate: the whole scale offer

**Verdict:** "(approx.)" is used inconsistently enough to be a fig leaf: it sits on presets that are exact in 12 equal steps, it is missing from presets that claim exactness, and it hides wrong notes and promised drones that the engine cannot play.

## SERIOUS

1. **Saba (approx.) is Bayati (approx.) under another name.** `tools\presets\BuiltinPresetGenerator.h` lines 371-377. Both use the minor scale, triads, close voicing, bass and in-key. The tables differ only in `4:400` and `5:500`, and both are 12-equal values. `Tuning.h` line 36 leaves unlisted keys at 100 cents per step, so SAVE .SCL writes the same 12 pitches for both. The chords keep the perfect 4th (500), which is the one note Saba does not have. `docs\PRESET_LIBRARY.md` line 140 says the two presets "tune them differently", and that is false. Sources: Wikipedia "Jins" (Saba spans "significantly less than a perfect fourth"); Wikipedia "Saba (music)", citing Farraj and Abu Shumays, *Inside Arabic Music* (Oxford University Press, 2019). Fix: cut Saba, or add a SCALE mask without key 5 (0,2,3,4,7,8,10) so the chords and the synth play the 400-cent 4th.

2. **The raga presets have no drone, play Western triads, and their just tables put an out-of-tune fifth in them.** Lines 399-410. The names say "Sa-Pa drone", but `PRESET_LIBRARY.md` line 114 says a held pedal bass is impossible. Only the home key plays Sa-Pa. The other six keys play triads. In the 5-limit table, 5/3 against 9/8 and 8/3 against 9/5 both come out at 40/27, which is 680 cents, 22 cents short of a pure fifth. Each thaat gets at least one such fifth: the chord on the 2nd in Kalyan, Bilaval, Khamaj and Kafi, and the chord on the flat 7th in Khamaj, Kafi, Asavari and Bhairavi. The description calls the tables "the thaat's notes in just intonation". `.goal\tuning-plan.md` line 127 says "no per-thaat cents were found", and the pick per thaat was the project's own. Sources that intonation is not fixed: Wikipedia "Shruti (music)", citing Jairazbhoy et al. 1963; Jairazbhoy and Stone, BSOAS 26(1), 1963, pages 119-132. Musicians objected to fixed pitch: All India Radio banned the harmonium from 1940 to 1971 (Wikipedia "Harmonium"; Outlook India, "Harmonium In Indian Classical & Notes From A 3-Decade AIR Ban"). Fix: rename to "... thaat colour (approx.)", say "one possible just tuning", and make every key play Sa-Pa or drop the triads.

3. **Byzantine chromatic (approx.) puts seventh chords on monophonic chant.** Lines 359-360. Ison-like fifths (line 356) plays fifths on five steps, and the bass follows each root. An ison is one held note. Sources: Wikipedia "Ison (music)" (chant is monophonic and the ison is a held lower line); Lingas, *Byzantine Chant* (City, University of London open access), and Ignatidou on the 1875 Athens dispute over part-singing. Both show that harmonised chant was fought over as Western. Fix: cut Byzantine chromatic. Rename Ison-like fifths to "Dorian open fifths" and drop the Byzantine claim.

4. **Hijaz (approx.) plays a note Hijaz does not have.** Line 365. The scale is Phrygian, so the chords on the flat 3rd and flat 6th contain the flat 3rd (Eb in KEY C). Hijaz has the major 3rd (0 1 4 5 on its first four notes). Sources: Wikipedia "Jins" (Eb to F# on D); Wikipedia "Phrygian dominant scale". The same flaw applies to Byzantine chromatic and the Flamenco presets. Fix: add a Phrygian dominant mask, 0x5B3 (0,1,4,5,7,8,10).

5. **The approx. marks are inconsistent.** `PRESET_LIBRARY.md` line 109 and `PC_CHORDS_GUIDE.md` line 179 say every non-12-equal preset, including the thaats, carries "(approx.)". The thaats, "Slendro-like, white keys" and "Gamelan quartal shimmer" do not. Kurd and Nahawand carry the mark, and their description says "quarter tones", but `tuning-plan.md` line 123 gives both as 12-equal. maqamworld.com's Hijaz page names no quarter tones. Fix: mark by what is actually wrong.

## MINOR

1. Japanese In (approx.), lines 419-420: the chosen maj7 on step 8 and the Phrygian keys Eb and Bb add notes that In (0 1 5 7 8) does not have. One source only: Wikipedia "In scale".
2. The Mi sheberakh Dorian scale keeps F natural under the raised-4th chords (line 383). Fix: a Ukrainian Dorian mask, 0x6CD.
3. HelpText.h never explains putting chords on maqam or raga. Only the preset descriptions do.

## Fewer, truer

Keep Rast, Bayati, Hijaz (once corrected), Kurd and Nahawand (without the approx. mark), and three thaats as drone presets. Cut Saba and Byzantine chromatic. That is 4 fewer presets, and none left that is false.

## Checked and correct

- Rast at 350 and 1050 cents and Bayati at 150: within the cited ranges.
- The just ratios match the 5-limit set in `tuning-plan.md` line 127.
- Kurd = Phrygian and Nahawand = minor on their first four notes (Wikipedia "Jins").
- Saba's notes are within the 64-cent nudge limit.
