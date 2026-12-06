# Reviewer 05, clashes: name for the saved list

Two checks hit every candidate:
- **Header length.** It is name + 25 characters at "3/11 ... PAGE 1/2" with an 8-letter chord such as Cmaj7#11. So names over 10 letters overflow 35 early.
- **Counter after a singular name.** "SKETCH 3/11" can read as "sketch 3 of 11 sketches". Write the count as "3 OF 11".

## 1. SKETCH
- Header: "SKETCH: 3 OF 11 Em7, PAGE 1/2" (29/35); with Cmaj7#11 it is 34/35.
- Empty: "SKETCH EMPTY: PLAY, THEN ADD" (28). Shut: "SKETCH EMPTY: CLICK TO SHOW" (27).
- Buttons: UNDO SKETCH 11, REDO SKETCH 11, CLEAR SKETCH 12, EXPORT SKETCH 13.
- A new user thinks: my rough draft of music. It says nothing about chords or notes, so melodies and mixes fit.
- It clashes with no Leia word and no common host word.
- **Worst weakness:** it sounds unfinished, and some may expect a recorded take with timing. HELP must say "what you add, in order; you play the timing".

## 2. PROGRESSION
- Header: "PROGRESSION 3/11: Em7, PAGE 1/2" (31). With Cmaj7#11 it is **36, over**.
- Empty: "PROGRESSION EMPTY: PLAY, THEN ADD" (33).
- Buttons: UNDO 16, CLEAR 17 (no spare), **EXPORT PROGRESSION 18, over**.
- A new user thinks: chords in order. It pairs well with FITS NEXT.
- **Worst weakness:** it is wrong for a melody. "PROGRESSION: C4 D4 E4" reads as a mistake to musicians, and a non-musician may read "progress".

## 3. IDEAS
- Header: "IDEAS 3/11: Em7, PAGE 1/2" (25). Empty: "NO IDEAS YET: PLAY, THEN ADD" (28).
- Buttons: UNDO IDEAS 10, CLEAR IDEAS 11, EXPORT IDEAS 12.
- A new user thinks: things I liked. It is neutral about contents.
- **Worst weakness:** it suggests separate, unordered items, not one piece that PLAY NEXT steps through. Also, one host calls its clip area "Ideas".

## Rejected, with the clash
- **SEQUENCE, STEPS:** 8 cells with PAGE < > looks exactly like a step sequencer, so users expect it to run on a clock. Renoise, which the export note targets, has a pattern sequence, and Akai calls songs sequences. STEPS also collides with the export panel's "STEP (EACH SAVED CHORD)".
- **PHRASE, LINE, SONG, CHAIN:** each is a Renoise term (phrase, pattern lines, song file, device chain). LINE is also Leia's status, hint and foot lines.
- **PLAYLIST:** one host's main arranger is called the Playlist. Next to LAST PLAYED it also reads as a history.
- **MEMORY:** synths call presets "memories", and hardware chord memory holds one chord.
- **CHORD SHEET:** collides with EXPORT SHEET. EXPORT CHORD SHEET is 18 characters.
- **STORED or SAVED CHORDS:** the SAVE/STORE family is being removed. UNDO STORED CHORDS is 18.
- **CHORD LIST, LIST:** collide with the chord list offered for a note.
- **NOTEBOOK, NOTEPAD, MOTIF, SET, TRACK, PATTERN, CLIP, TAKE:**
  - NOTEBOOK contains NOTE (as in RESET NOTE).
  - NOTEPAD is a program name and contains PAD (PLAY PAD).
  - MOTIF is a brand.
  - SET is also a verb.
  - The rest are host words.
- **Any name:** "123/456: Cmaj7#11, PAGE 57/57" overflows. Drop "PAGE" when it does not fit.
