# Reviewer 2: no MIDI keyboard, PC keys and mouse only, impatient (Fable, highest setting)

Checked against `D:\000 software projects\MPK225 OpenKlave\work\fits-next-native\tools\leia_app_win.cpp` (lines 1905-1979 and 4684-4794). Nothing was edited or run.

1. **Press-a-key ignores the play pad window.** PC keys play notes only while the separate play pad window is in front, and the proposal never mentions this window. Clicking ASSIGN TO KEY brings the main window to the front. There, letters do nothing, digits sound SKETCH cells, and Enter presses the button again, which cancels. Clicking back on the pad also cancels.
   - Fix: while armed, the main window reads the note rows too. Clicking the pad never cancels. Clicking a note box counts as pressing that box's key. The pad also shows `PRESS A KEY`.
2. **Key names don't match PC keys.**
   - `PRESS C4 AGAIN`: I press the letter C, which plays E3.
   - "Press 1": on the pad, the top-row digits are black keys or do nothing. Only the number pad plays SKETCH, and laptops have none.
   - Fix: name the PC key (`Q = C4`) in prompts and filled boxes. Write NUMBER PAD 1-8, and add Ctrl+1-8 for keyboards without one.
3. **The armed state is a trap.** I click the button, or brush Enter, then play on. The next key is silent and takes the previous chord. Hearing nothing, I press again, which confirms the replacement. Delete, Ctrl+Z, the number pad and Esc (which also stops all sound) are undefined while armed. So is Enter for a chord picked from the list or from SKETCH.
   - Fix: disarm after ten seconds. Sound the chord when it is assigned. While armed, only note keys, Enter and Esc act.
4. **"Selected" isn't what I liked.** Playing selects, so after I try two more chords, ASSIGN takes the newest one, not the one I liked. The inverted first LAST PLAYED cell reads as "newest", not "selected".
   - Fix: name the chord on the buttons (`ASSIGN Em7 TO KEY`, `ADD Em7 TO SKETCH`).
5. **UNDO undoes the wrong thing.** I change SCALE, or click a list row (still titled CLICK ONE TO MAKE IT A'S CHORD, against "a click never replaces"), then press Ctrl+Z. An older kept chord vanishes, perhaps off-screen.
   - Fix: label the button `UNDO: ASSIGN E4`. Put list choices in the same history. After a settings change, the first Ctrl+Z only warns.
6. **The filled box empties.** I assign on the upper-row E (E4), then play the lower-row E (E3). The box un-fills and shows `+1`, which reads as "add one". My chord looks lost.
   - Fix: fill the box whenever any octave is assigned and list the keys (`E3 E4`). Show the x only when there is one key.
7. **The x is easy to hit by accident.** It is a small corner x on a box I click constantly. One stray click unassigns, against "a click never unassigns".
   - Fix: show the x only when hovering a box that is already selected.
8. **Two-press clears.** Today a double-click counts as two presses, so an impatient double-click clears everything. CONFIRM never times out.
   - Fix: ignore the second half of a double-click. Let CONFIRM lapse after four seconds. Show the count (`CONFIRM: UNASSIGN 5 KEYS`).
9. **Drag.** The centred floating box hides what it aims at: the cell, the insert bar and `DROP: E4`. A sloppy click on a note box becomes a drag onto itself or a neighbour, and assigns. A drop on an occupied box replaces silently.
   - Fix: draw the floating box as an outline only. A drop on the source does nothing. Use the same replace guard as the key press.
10. **SKETCH reads wrongly.**
    - The mode button SKETCH looks like "show my saved chords". Clicking it stops my keys playing normal chords and greys ASSIGN.
    - `SKETCH 3/8` reads as "full at eight". The ninth save turns the strip to page 2, and my first eight seem gone.
    - Fix: name the mode button PLAY SKETCH. Title the strip `SAVED CHORDS: 9, PAGE 2 OF 2`.

**Verdict: yes, with fixes.** Two verbs, visibly kept keys and one undo are right. But press-a-key, Enter and the number keys assume a MIDI keyboard and one window. Settle items 1-3 first.
