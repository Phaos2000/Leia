# 02 - music-program user, new to chord tools

Angle: someone fluent in sequencers, synths and plugins. They read every label through habits learned there. Images: `design\chords-gui\mockups\chords-memory-dark.png`, `chords-presets-dark.png`, `chords-memory-closed-dark.png`, and the owner's `img-M54-1.png`.

## 1. Findings, ranked

**F1 BLOCKS: SAVE, SAVED LIST and STORE share one word family but name two unrelated things, and STORE means the opposite of what it means on hardware.** On every hardware synth, STORE (or WRITE) saves the current patch to a memory slot, so a synth user expects STORE to save the preset. In Leia it adds one chord to the list (ChordsGui.h:1024). SAVE (:1013) saves a preset, but it sits in the row just above SAVED LIST, so a new user reads SAVE as "put something in the saved list". That is the owner's question exactly. When the list is shut, STORE is not visible at all, yet PREVIOUS and NEXT still are, so a mouse user cannot add a chord. Fix: give each thing one word, and use no word from the save family anywhere outside presets.
- SAVED LIST becomes **PROGRESSION**. Sequencer users already know it as an ordered run of chords that can be exported as MIDI.
- STORE becomes **ADD LAST PLAYED** (Insert stays its key). It moves to the header row so it stays visible when the list is shut.
- SAVE becomes **SAVE PRESET** inside the preset menu (see F6).

**F2 BLOCKS: PREVIOUS and NEXT sit straight under the PRESET box.** In every plugin, the arrows beside the preset name step through presets. Here they play chords from the list and sound while held (:1026), so pressing NEXT to try the next preset plays a chord instead. Fix: rename them **PLAY PREVIOUS** and **PLAY NEXT**, and keep them on the progression header row, away from presets.

**F3 CONFUSES: there are three different undo actions, and Ctrl+Z only covers the list.**
- After a bad chord change or a preset load, a sequencer user presses Ctrl+Z out of habit. It silently removes their last added chord.
- UNDO PIN changes its label to UNDO LOAD (:996), and a button that renames itself reads as broken.
- "UNDO LIST" reads as the undo history list, the way the History panel works in a graphics or recording program.

Fix: one **UNDO** and one **REDO** for every edit (chord choice, lock, preset load, progression edit), with the status line naming what changed, for example "UNDONE: LOCK ON E". This retires UNDO PIN, UNDO LOAD, UNDO LIST and REDO LIST. It is more work than a rename because the three undo stacks have to merge into one.

**F4 CONFUSES: the trail cells behave differently from every other chord cell.** In every chord tool, clicking a chord block plays it. In the trail row ("CLICK TO PIN OR UNPIN", :1406), a click silently pins it. A hold on a progression cell or a fit cell, one row lower, plays the chord. Two strips of identical cells with opposite meanings breaks like-with-like. Fix: remove the trail and its caption row (see section 3).

**F5 CONFUSES: in software, PIN means "keep visible" or "keep on top"** (pin a tab, pin a track, pin a window). Leia's pin freezes a key's exact notes. Fix: rename it to **LOCK**: LOCK LAST, UNLOCK ALL, and LOCK ON ITS KEY in the cell and tile menus. The tile mark becomes a lock-style mark, and the help text says "A LOCKED KEY ALWAYS PLAYS THESE EXACT NOTES".

**F6 CONFUSES: the preset controls are in the wrong place and keep the wrong things.**
- Plugin users look for presets in a bar at the top of the window, not in the middle of the lower controls.
- The guide says "one per song", but a preset leaves out the song's progression and locks, which are the most song-specific parts.

Fix:
- Put **PRESET: Ballad in A** in the title strip between the logo and PANIC/MENU.
- Its drawn menu holds SAVE PRESET (it reads OVERWRITE "NAME" when the name exists), SAVE AS NEW..., DELETE "NAME" (with confirm), then the preset list. SAVE AS NEW turns the box into an inline name field (Enter saves, Esc cancels), the way a track is renamed in a sequencer.
- Either a preset keeps the progression (a "WITH PROGRESSION" choice beside the key choice), or the guide drops "one per song" and the status line after a load says "PROGRESSION AND LOCKS UNCHANGED".

**F7 CONFUSES: the MIDI learn row takes up permanent space for set-and-forget mappings, and its dropdown hides seven of the eight.** Sequencer users expect MIDI learn in a settings page that shows every mapping as a list. They also expect a mapping that does not take the control away from the music program, but here a learned control stops reaching it. Fix: add **MENU > MIDI > CONTROLS**, a panel drawn in MENU's place the way the export panel is. It has eight lines (STEP CHORD, LOCK LAST, UNDO, ADD LAST PLAYED, PLAY NEXT, PLAY PREVIOUS, PAGE <, PAGE >), each with its control readout and LEARN and NONE, and the heading "LEARNED CONTROLS NO LONGER REACH YOUR MUSIC PROGRAM".

**F8 POLISH:** rename the job "CHORD SELECT" (MidiLearn.h) to **STEP CHORD**, since it sounds like a mode. Rename the save choices "With KEY / Without KEY" to **KEEP ITS KEY / USE CURRENT KEY**. There are three different buttons called CLEAR (CLEAR, CLEAR PINS, CLEAR LIST); after the moves, only UNLOCK ALL and CLEAR PROGRESSION (in the menu) are left.

## 2. Proposed lower panel (below the chord list)

The six-column grid is unchanged.
- Title strip: logo | **PRESET: (name)** box | **PANIC** | MENU (PANIC moves here, as a transport-bar panic button does in a sequencer)
- Row 1: RESET NOTE | RESET ALL | LOCK LAST | UNLOCK ALL (asks to confirm) | UNDO | REDO
- Row 2: PROGRESSION header, 2 columns wide (for example "PROGRESSION 3/11: Em7, PAGE 1/2") | PLAY PREVIOUS | PLAY NEXT | ADD LAST PLAYED, 2 columns wide
- Row 3 (open only): < | 8 cells | >. The cells are wider because STORE has left this row.
- Row 4 (open only): WHAT FITS NEXT

Total: **4 rows open and 2 shut, against 8 and 6 today. That saves 4 rows**; the target needs 2. If the owner wants a smaller change, removing the trail and its caption alone (2 rows) meets the target. Moving the learn row and the preset row are the other 2.

## 3. Remove or hide

- **The trail row and its caption** ("LAST CHORDS..." / "NO KEY IS PINNED"): its click meaning clashes with the other cells (F4). The LAST status line already shows the last chord, and locked keys are marked on the tiles. Locking stays possible through LOCK LAST, a right-click on a tile (LOCK / UNLOCK), and LOCK ON ITS KEY in the progression cell menu. A sequencer user keeps a chord by adding it to the progression, not by digging through a history strip.
- **The PEDAL OR KNOB FOR row** moves to MENU > MIDI > CONTROLS (F7).
- **The NAME, SAVE and DELETE cells** move into the preset menu (F6).
- **UNDO LIST, REDO LIST and UNDO PIN / UNDO LOAD** are replaced by one UNDO and one REDO (F3).
