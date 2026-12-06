# Reviewer 1: keyboard player with an MPK225, hands on the keys (Fable, highest setting)

1. **Arming is silent and never times out.**
   - Situation: I press ASSIGN TO KEY, or its pad, with my eyes on the keys. I forget, then play.
   - Problem: the first note I play is silent, and that key now holds the old chord. If the key was already occupied, my puzzled second press confirms "replace". With LATCH or the pedal down, the old chord just keeps ringing.
   - Fix: disarm after a few seconds, and when the window loses focus. The press that captures the key plays the new chord. A first press on an occupied key plays the chord already there.
2. **Note boxes hide exact keys.**
   - Situation: I play E4, arm, and press E3.
   - Problem: the E box stays unfilled except for "+1", so it looks as if the assignment failed. Or I assign E4 and later play E5: the filled box empties. "+1" reads as "up an octave", and it does not fit beside a long name such as "bIIImaj7".
   - Fix: the captured key becomes the box's key, so the box fills at once. Any box with an assignment stays marked and names its keys ("E3 E4").
3. **SKETCH mode.**
   - In SKETCH mode assignments are ignored and only eight white keys sound. In OFF, an assigned key plays a plain note (checked in the code).
   - Problems: filled boxes still claim "E4 plays Em7". ASSIGN is grey exactly where 5.4 promises "ASSIGN TO KEY on a SKETCH cell". A refused pad press shows nothing at all.
   - Fix: allow assigning there ("E4 WILL PLAY Em7 IN SMART AND FREE"). Show filled boxes as paused in SKETCH and OFF. Write every refusal to LATEST.
4. **A second press means opposite things.**
   - Pressing the button twice cancels, but Enter twice assigns.
   - In the main window, Enter presses the focused button (checked). After clicking ASSIGN TO KEY, Enter is the cancelling "second click". On CONFIRM UNASSIGN, Enter wipes every key.
   - If I am still holding the chord, I am already "pressing a key", and nothing happens.
   - Fix: the same control twice (button, pad or Enter) always means "where I played it". Only Esc or the time-out cancels. Enter never confirms a clear.
5. **The selection moves by itself.**
   - Situation: I click an older LAST PLAYED chord. Before I reach the button, my other hand plays.
   - Problem: playing selects the new chord and shifts the row, so I assign the wrong one. A chord six back cannot be reached.
   - Fix: the armed button names its chord ("Em7: PLAY ANY KEY"). LAST PLAYED stops moving while the pointer is over it, and it can scroll back.
6. **The click rules contradict themselves.**
   - The list title still says "CLICK ONE TO MAKE IT A'S CHORD". That click changes every A and is outside UNDO.
   - Cells sound while held today, but 5.5 says 250 ms. Under LATCH, the preview piles onto the ringing chord (checked).
   - Fix: a list click only selects; the every-octave choice becomes a separate action that UNDO covers. Previews sound while held (at least 250 ms) and release the latched chord first.
7. **Layout 5.6.**
   - Each verb sits beside its own destructive ALL button, and a double-click (two presses, checked) is the whole confirmation.
   - Eight full-width cells are 1.5 times wider, not twice, and leave the note boxes' grid (checked).
   - "SKETCH 3/8" reads as a time signature.
   - Fix: order the row ASSIGN TO KEY, ADD TO SKETCH, UNDO, REDO, UNASSIGN ALL, CLEAR SKETCH. The confirming press must come at least half a second after the first, and must show a count. Keep the cells on the grid. Write "SKETCH: 3 CHORDS".
8. **"PRESS A KEY" misreads.**
   - Under "CHORDS FOR A", it reads as "press the A key", or as any computer key.
   - Fix: "PLAY ANY PIANO KEY".

**Verdict: yes, with fixes.** Two verbs, one selection and one undo are right. Arming, the exact-key note box and SKETCH mode need the fixes above before a newcomer can trust it.
