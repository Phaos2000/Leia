# Drawer review 4: first-time and occasional users, wording

Read from HEAD. Lengths counted for 1X (header row about 117 characters, foot lines about 107).

1. BUG: keys 1-8 play the page in view (tools\leia_app_win.cpp:1761-1765), which nobody can see while closed. With page 2 in view, key 3 plays item 11 while the header says "3 OF 12". A learned page pedal (Q120 B) would change this invisibly. Fix: when there is more than one page, the header adds "KEYS 1-8 PLAY 9-16". Cell help (include\ChordsGui.h:984) "or its key 1-8" becomes "Hold to play it, or press key 3" (the real key).

2. BUG: invisible edits while closed. Ctrl+Z / Ctrl+Y undo the saved list from anywhere (leia_app_win.cpp:2212-2213); if focus was on a cell when the drawer closed, Delete and Ctrl+Left/Right edit hidden items (2216-2239). Fix: closing moves focus to the header; Tab skips drawer controls; Ctrl+Z / Ctrl+Y only while open, else status "OPEN THE SAVED LIST TO UNDO ITS CHANGES" (39).

3. CONFUSING, DECISION: nothing says the header is clickable. A lone triangle is ambiguous because ▲ already means HOME NOTE (ChordsGui.h:1307); the font has ▲ and ▼ only. Options: (A, recommended) full-width raised button with "SHOW ▼" / "HIDE ▲" at its right end; (B) triangle at the left only; (C) flat caption with hover highlight. FOCUS help: "Show or hide the saved list: stored chords, STORE and WHAT FITS NEXT. Keys 1-8 work either way" (95).

4. CONFUSING: "SAVED LIST EMPTY: OPEN, PLAY, THEN STORE": "OPEN" could mean a file or a port, and the order is wrong (play first; opening is only needed for STORE). Closed: "SAVED LIST EMPTY: PLAY A CHORD, CLICK HERE, PRESS STORE" (55). Open: "SAVED LIST EMPTY: PLAY A CHORD, THEN PRESS STORE" (48).

5. CONFUSING: the empty header must not look switched off. The readout is drawn dim when empty (ChordsGui.h:1317); dim reads as greyed out, so the one clickable thing that teaches the feature looks dead. Draw header text in normal colour always.

6. CONFUSING, DECISION: first run closed hides STORE and WHAT FITS NEXT; the header is the only way in. Options: (A, recommended) closed, header text from finding 4; (B) open on first run, remembered after; (C) closed, but the first chord ever played lights the header once in the accent colour.

7. CONFUSING: "3 OF 12" assumes a "current item". Before any is played there is none (docs\CHORD_MEMORY_STAGES_2_4.md:54). Header forms:
   - none current: "SAVED LIST: 12 SAVED" (20)
   - current: "SAVED LIST 3 OF 12: Am7" (23), plus ", NEXT PLAYS G" when NEXT is learned to a pedal
   - one note: "SAVED LIST 3 OF 12: NOTE D4" (bare "D4" reads like a cell code)
   - unnamed: the notes, "A3 C4 E4 F#4", never "?" (include\ChordFit.h:98)
   - slash chord: "Abmaj7/Eb" whole; never cut (see B10)
   Worst case with keys and SHOW: 95 characters, fits.

8. CONFUSING, DECISION: WHAT FITS NEXT is not "saved"; it also works from the chord played last when the list is empty (ChordsGui.h:1594-1595). Options: (A, recommended) keep it in the drawer, caption "WHAT FITS NEXT AFTER Am7: HOLD TO HEAR" (38), naming its source; (B) leave it outside the drawer; (C) header "SAVED LIST AND WHAT FITS NEXT". Also settle "STORE then saves it" (ChordsGui.h:986) against the guide's "play it and press STORE" (docs\PC_CHORDS_GUIDE.md:104).

9. ROUGH: "UNDO BRINGS IT BACK" points at a hidden button when closed (CLEAR LIST is in MENU). Use "LIST CLEARED - CTRL+Z OR UNDO LIST BRINGS IT BACK" (49). Same for Delete (leia_app_win.cpp:2221).

10. ROUGH: old name "memory" left: "Memory key 3: that cell is empty" (1767), "Memory wraps" (1791), "Memory cleared" (1797), "Memory: change undone" (2032), "The memory is empty" (1697), files "chord-memory-..." (1707), MENU group MEMORY (include\PopupMenuGui.h:120), help "MENU > MEMORY: WRAP" (ChordsGui.h:991-992), "MEMORY EMPTY" (1584), guide heading "Saved list (chord memory)". Replace with SAVED LIST; files "saved-list-...". Key message: "KEY 3: NOTHING SAVED THERE" (26).

11. ROUGH: "ITEM" is not a musician's word ("ITEM 3, Am7: ..." ChordsGui.h:1578; "Stored as item 13" leia_app_win.cpp:2026). Use "3 OF 12: Am7 = A3 C4 E4 G4" and "STORED AS 13 OF 13: Am7" (23). Shown while closed, the header confirms the store.

12. ROUGH: stale names: KEEP LAST / UNDO PIN in learn radios and their help (ChordsGui.h:947-948, 1019-1020, include\MidiLearn.h:35-36); MENU help "stay in tray when closed" (995) also omits SAVED LIST; guide line 114 "Enter is KEEP LAST". Rename all at once.

13. ROUGH: the plan says learned pedals keep working, but HEAD has no saved-list pedal (MidiLearn.h:30: three targets). When Q120 B lands, a pedal STORE while closed must show "STORED AS 13 OF 13: Am7" in status and header.

14. NIT: docs contradict the drawer: docs\AUDIT_2026-11-28.md:99 "Q127 saved list always shown"; guide:100 "the row above"; guide:101 "eight cells in view". Rewrite the guide section to open with "Click SAVED LIST at the bottom to show it".

15. NIT: status line case mixes ("Stored as item" vs "LIST CLEARED - ..."). Pick capitals for saved-list messages, chord names in their case.

Keep: one name, SAVED LIST; header as the last control above the foot lines; keys working while closed; open/closed remembered; UNDO LIST / REDO LIST; CLEAR LIST with no confirm and a clear undo message; the sound-while-held behaviour.
