# chords-jazz-build: jazz chords, voicings, sent notes, lead-to chords (presets handed on)

Branch development/v0.2-chord-pipeline, local commits only (nothing pushed):
- 95d18bd: 13 jazz chord types; the old maj7#11 is renamed maj9#11
- e34b22a: Drop-2 and Rootless voicings, with tensions on top
- b1942ac: the app shows the notes being sent
- ae01759: LEAD TO target chords
- d655576: docs for the rename

All four checks pass with /W4 /WX: build tests, test_chords_gui, app --selftest, palette check. test_panel_buttons, test_embedded_smart and test_mpk225_full_path also pass. The new exe is at D:\000 software projects\MPK225 OpenKlave\local-test\MPK225-Chords.exe (the app was not running when it was copied).

**Presets are not done here.** They were handed to the session chords-presets, brief D:\000 software projects\MPK225 OpenKlave\.handoffs\2026-11-21-1834-chords-presets.md. It reports separately.

## How to try each one on the keyboard
1. **Jazz chords.** Click a key tile and open its chord list. New shapes:
   - 13sus4, 7b9sus4, 7b9b13, 7b9#11, 9#5, 13#11
   - maj13, m11b5, 6/9#11, m7add11, add11, madd11
   - a true maj7#11 (C E G B F#)

   The FAMILY picker adds them at the end of each family. No default chord changed.
2. **Voicings.** Set VOICING to Drop-2 or Rootless and play a 7th or 9th chord.
   - Rootless leaves the root out (A/B forms, with the 13 on dominants). Turn BASS on to add the root underneath.
   - Drop-2 and Rootless put the tensions on top.
3. **Sent notes.** Play any chord. The chord panel and the LAST line now show the exact notes sent, e.g. "notes=C3 G3 E4 B4". This includes the BASS note and strummed notes.
4. **LEAD TO.** It is on the bottom row, next to SHORTCUT.
   - Pick a degree, e.g. "vi (Am)". Each key's list then gains a group "Lead to vi (Am)" with the chords that move into it:
     - V7/vi (E7) and V7b9/vi (E7b9), with E7/B on B;
     - subV7/vi (Bb7);
     - vii°7/vi (G#dim7).
   - The purpose column says "pulls into Am", "slides down into Am" or "steps up into Am".
   - When the target chord is major you get V9 instead of V7b9.
   - Off (the default) leaves the lists exactly as before. The setting is saved as target=off or target=1..7.

## Questions / notes for you
1. **maj7#11 rename.** Before this work, "maj7#11" was the shape C E B D F# (1 3 7 9 #11). That shape is now called maj9#11, and maj7#11 is now C E G B F# (1 3 5 7 #11).
   - Settings files now start with a `chordnames=2` line.
   - A file without that line (any file written before today) reads maj7#11 as maj9#11, so old files load the same chords.
   - Is that alias what you want? The alternative is to treat old files as the new maj7#11.
2. **Octave numbering.** The app names notes with middle C = C4 = MIDI 60. One constant, kMiddleCOctave in the GUI code, changes this.
   - Renoise forum posts disagree. Some say Renoise shows MIDI 60 as C-4, while most other programs put middle C at C3. An older thread lists note 60 as C-5 on a C-0 = note 0 scheme.
   - Sources:
     - https://forum.renoise.com/t/why-are-notes-in-renoise-one-octave-higher-than-user-expect/40843
     - https://forum.renoise.com/t/renoise-octave-notation/17551
     - https://forum.renoise.com/t/keyboard-pattern-note-octave-correlation-display/31138
   - Please check what Renoise 3.5 shows for a note the app reports as C4. If it differs, the constant is a one-line change.
3. **Firmware panel knob.** The new voicings also reach the firmware's panel knob cycling: Mpk225PanelControls clamps over VoicingStyle::Count. So a full turn up now ends at Rootless instead of Smooth. test_panel_buttons was updated to match. This is code only; no firmware was built or flashed.
4. **Drop-2 on small chords.** With the bass fixed, Drop-2 gives the same notes as Open for 3- and 4-note chords. It differs on 5-note chords.
5. **Firmware stack size.** The LEAD TO data (CandidateKind::Lead and the `target` field in SmartChordMap.h) is shared with the firmware code and off by default. SmartChordMap::build() now uses an extra ChordCandidate lead[8] array on the stack. Keep this in mind for the firmware's stack size if it ever uses build().
