# Audit 2: saved list, what fits next, export

1. BUG: WHAT FITS NEXT stops following the player: ranks from the current item (ChordsGui.h:1594-1595), falls back to last played only while no item is current. After any saved cell / key 1-8 / NEXT, new chords and STOREs no longer change the row; STORE never makes the new item current (ChordMemory.h:200-207); nothing calls rewind(). Breaks "store, then see what fits after it". Fix: STORE selects the added item; rank from whichever happened last (compare lastPlayedCount).
2. BUG: turning REMEMBER SETTINGS back on wipes the saved list: with it off the list is not loaded (leia_app_win.cpp:543-546); switching on writes settingsText() with the empty list (519, 1802-1810), overwriting memitem= lines. Stores while off silently not saved. Fix: always load/save the list, or its own file (it is the user's work, not a setting).
3. BUG: shown chord name thrown away: PcChordRouter.h:477 stores the item with empty name though `name` is available (ChordMemory.h:3-5 promises it). Cells/sheets show identifyChord guess (ChordFit.h:94-101): slash chord or "?". Fix: pass name.
4. CONFUSING: ranking leaves out obvious next chords: after C in C major Triads, top six Fsus2, Em, F5, Dquartal, Gsus4, Am; F is 7th, G absent (CHORD_MEMORY_STAGES_2_4.md:158-168). Fix: one suggestion per root; penalty for sus, power, quartal.
5. CONFUSING: row re-ranks under the pointer while a fit cell is held (PcChordRouter.h:631; ChordsGui.h:1595). Fix: freeze row during a hold.
6. CONFUSING: WRAP-off message "NEXT after the last item does nothing" (leia_app_win.cpp:1792) is wrong: NEXT replays last item (ChordMemory.h:14-16).
7. CONFUSING: STORE jumps the view to the last page (ChordMemory.h:207), so keys 1-8 change mid-play. Fix: keep the page.
8. CONFUSING: saved chords outside the current key look unchanged; outsideCount (ChordFit.h:6-7, 80) unused. Fix: dotted cells like tiles (ChordsGui.h:1307).
9. ROUGH: export path only on LAST line (leia_app_win.cpp:1718), replaced by the next chord (PcChordRouter.h:504, ChordsGui.h:1528), and long lines cut at the end where the file name is (ChordsGui.h:466, 1328). Fix: OPEN EXPORTS FOLDER menu cell; file name first.
10. ROUGH: after a single note, WHAT FITS NEXT offers only chords crowded within 6 semitones (ChordFit.h:153-168). Fix: when the item is one note, suggest scale notes.
11. NIT: MENU help omits MEMORY (ChordsGui.h:995).
12. NIT: STORE after a fit cell described three ways (PC_CHORDS_GUIDE.md:104, DESIGN.md:337, code: holding it makes it what STORE saves). Fix: "hold it, then STORE".
Keep: undo/redo restore the current item; holds never retrigger on key repeat and end on capture/focus loss; export writes nothing rather than a broken file, never replaces an existing file.
