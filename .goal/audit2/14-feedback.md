# 14 - Feedback: does the window say what just happened?

Reviewer 14, angle: feedback after SAVE, STORE, a saved cell, LEARN, PIN. Read-only; sources are code lines and mockups.

## 1. Findings, ranked

**F1 BLOCKS - The answer to every action is erased by the next note you play.** All action results go to `router.note()` (`include\PcChordRouter.h:383`), and the LAST line shows only `log.back()` (`include\ChordsGui.h:1635`). Every played chord also calls `note()` (`PcChordRouter.h:561-574`, "SMART: A4 plays Am7 ..."). STORE is something you press *between* chords, often from a learned pedal, so "Stored as 4 of 4" is gone before you look down. A new user never sees whether STORE worked. Fix: two kinds of line. Action results are *sticky*: they stay for 4 seconds and are not replaced by played chords. Played-chord text goes only to the display, which already shows the chord and its notes.

**F2 BLOCKS - SAVE never says what a preset holds.** The result is "Preset saved: Song1" (`tools\leia_app_win.cpp:845`). Yet `presetSkipsKey` (`include\ChordPresets.h:79-83`) leaves out pins (`pin`) and the whole saved list (`memitem`). This is exactly the owner's question, "does it save presets? and then there is saved list". Fix: `PRESET SONG1 SAVED: KEY, SCALE, MODE, SOUND AND YOUR CHORD PICKS. NOT IN IT: PINS AND THE SAVED LIST (KEPT ON THEIR OWN)`. The "without KEY" form says `... SAVED WITHOUT KEY: PLAYS IN THE KEY SET WHEN LOADED`.

**F3 BLOCKS - On first run the status line hides the fix.** With loopMIDI missing, the line reads "SEND TO MISSING: loopMIDI Port not found: start loopMIDI (a free program that makes a virtual MIDI cable), or pick another port in SEND TO" (`leia_app_win.cpp:519-522`). That is 138 characters. At 1X the status line holds about 115 (691 px / 6 px), so it is cut off in the middle of "or pick another". With the input missing as well, two messages are joined with "   |   " and the second one is never seen. Fix: show one problem at a time, worst first, in at most 100 characters: `NO OUTPUT PORT: INSTALL LOOPMIDI (MENU > HELP SHOWS HOW), OR PICK ONE IN SEND TO`.

**F4 CONFUSES - Holding a saved cell, NEXT or PREVIOUS writes nothing.** `memoryHoldStart` (`leia_app_win.cpp:2055-2080`) and `auditionOn` (`PcChordRouter.h:733`) call no `note()`, so LAST still names the chord played before. When NEXT reaches the end with wrap off, it plays the last chord again without a word (`include\ChordMemory.h:175-182`). Fix: `PLAYING SAVED 3 OF 11: EM7 (E4 G4 B4 D5)`. At the end: `11 OF 11 IS THE LAST. MENU > SAVED LIST > WRAP STARTS AGAIN AT 1`.

**F5 CONFUSES - STORE after a cell or a WHAT FITS cell stores a copy, and nothing says so.** `auditionOn` sets `lastPlayed` (`PcChordRouter.h:743`), so STORE adds the auditioned chord. This is a good feature that is invisible. Fix: after an audition, say `... STORE ADDS IT AS 12`. After STORE, say `ADDED TO SAVED LIST AS 12 OF 12: EM7. HOLD KEY 4 OR ITS CELL TO HEAR IT`. Use the same noun as the header.

**F6 CONFUSES - STORE with the list shut flashes only a 7 px triangle.** The triangle turns orange for 1 second (`ChordsGui.h:1147-1148`, `leia_app_win.cpp:2508-2511`). Fix: for 2 seconds the header text itself reads `ADDED 12 OF 12: EM7` in ACCENT, then goes back to `SAVED LIST 12`.

**F7 CONFUSES - Nothing reaches you when Leia is behind another window.** With play-anywhere, a pedal STORE, PIN LAST or learned NEXT gives no sign anywhere. Fix: the thin pad strip (already decided) shows the last sticky result. The tray tooltip shows it too.

**F8 CONFUSES - FOCUS follows keyboard focus only.** There is no mouse hover help: `WM_MOUSEMOVE` at `leia_app_win.cpp:3054` handles only dragging. A mouse user sees help only for what they last clicked, which is after the click has already done its job. Fix: rename the line ABOUT, and have it follow the pointer while the pointer is over a control, falling back to keyboard focus.

**F9 CONFUSES - STORE, SAVE and SAVED all appear in one panel, and the result lines mix "Stored", "Saved list" and "Preset saved".** Fix (text only): result lines always name where the thing went: `ADDED TO SAVED LIST ...` or `PRESET ... SAVED`. Never say just "Stored".

**F10 CONFUSES - A full list gives a misleading message.** If the list is full (9999 items), STORE fails and reports "Nothing stored: play a chord or a note first" (`leia_app_win.cpp:2506`, `ChordMemory.h:211`). Fix: `SAVED LIST FULL (9999)`.

**F11 POLISH - Every message breaks the all-capitals rule.** Every `note()` string, the status line and the FOCUS and HELP lines are in mixed case, against the all-capitals decision. Fix: write them in capitals at the source, and keep the notes such as Em7 as they are.

**F12 POLISH - Some toggles answer with a lamp only.** BASS, LATCH, STRUM and SNAP change only a lamp (`leia_app_win.cpp:2446, 2487-2492`). Fix: one line each, for example `LATCH ON: CHORDS RING UNTIL THE NEXT ONE`.

**What already works and should be kept:** LEARN success ("STORE learned: ... no longer reaches the output", `:975`) and PIN ("PIN: C4 now always plays Am7 (...)", `PcChordRouter.h:355`). The two-step CONFIRM prompts and "Saved list hidden: keys 1-8, Insert (STORE) and Ctrl+Z still work" teach well. One addition for LEARN: after it is learned, add `PRESS IT NOW TO TRY`.

**Teaching while you go (first run).** When there are no sticky results to show, the message line shows the next step from the current state, one at a time:
1. No output: install loopMIDI.
2. Nothing played yet: `PLAY A KEY: LEIA TURNS IT INTO A CHORD`.
3. A chord played and the saved list empty: `PRESS STORE TO ADD THIS CHORD TO THE SAVED LIST`.
4. Two chords stored: `HOLD KEY 1-8 TO PLAY THEM BACK; NEXT STEPS THROUGH`.
5. A chord in the last-chords row: `CLICK A LAST CHORD TO PIN IT TO ITS KEY`.

Each hint disappears for good once the user has done that step.

## 2. Proposed lower panel (feedback rows only; other rows as other reviewers decide)

Top of the window: remove the status row (row 1). The display already shows `IN ✓` and `OUT ✓`. A port problem turns that mark red, and the message line below carries the text. **-1 row.**

Lower part, from top to bottom:
1. RESET NOTE / RESET ALL / PANIC / PIN LAST / UNDO PIN / CLEAR PINS (unchanged)
2. Last-chords row. Its caption row is removed: "CLICK TO PIN" moves to ABOUT and the first-run hint, and the PINNED list moves to the ABOUT text for the cells. **-1 row.**
3. PEDAL OR KNOB row (unchanged)
4. PRESET row (unchanged)
5. SAVED LIST header (flashes `ADDED 12 OF 12: EM7`)
6. Saved cells (open)
7. WHAT FITS NEXT (open)
8. Foot line 1, MESSAGE: lamp plus the sticky result, a port problem or the next hint.
9. Foot line 2, ABOUT: follows the pointer, then the keyboard focus.

The HELP foot line is removed, because its tray-icon text moves to the help window. **-1 foot line.**

Saving at 1.2X: 2 × 22 + 14 = 58 px, against the 44 px needed. **This saves two rows**, one of them taken from above the lower part.

## 3. Remove or hide

- The HELP foot line: it is constant text and belongs in the help window.
- The top status row while all is well: "Running: IN -> chords -> OUT ..." repeats what the display shows.
- The trail caption row: its words are instructions, which belong in hover help and the first-run hints.
