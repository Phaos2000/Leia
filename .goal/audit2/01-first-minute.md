# 01 first-minute: a brand-new user's first 60 seconds, from the rendered images only

First run is SMART with the saved list shut (`include\ChordsGui.h:722`, `:1871`), so the first picture is `chords-smart-list-closed-dark.png`.

What the newcomer does: reads the top row, presses a key, sees "Am7" in big letters, clicks a mode button, clicks a tile, clicks a line in the big list. All of that works. Trouble starts with "I like this chord, how do I keep it?" and with every control under the big list.

## 1. Findings, ranked

1. **BLOCKS: no control explains itself before it is clicked.** The FOCUS line describes only the control that has keyboard focus. The main window ignores the mouse pointer (`tools\leia_app_win.cpp:3054`: WM_MOUSEMOVE only handles edge drags). A mouse user learns what PANIC, CLEAR, DELETE or RESET ALL does only after pressing it. The HELP line meanwhile always shows tray-icon text, which is no use inside the window. Fix: the second footer line shows the text for the control under the pointer, or for the focused control when the pointer is outside the window. Drop the label FOCUS and call that line HELP. Move the tray-icon text to the help window. This also saves one text line.
2. **BLOCKS: four "keep it" words in one place.** The words are PIN, SAVE, STORE and SAVED LIST. On first run SAVE is the only visible keep-button (STORE stays hidden while the list is shut). SAVE is greyed and nothing says why. Directly under it sits "SAVED LIST EMPTY", so the user reads SAVE as "put a chord in the saved list". That is the owner's "does it save presets?". Fix: give each its own word for what it keeps:
   - PRESET row: SAVE becomes **SAVE PRESET**, DELETE becomes **DELETE PRESET**. When greyed, the help text says "TYPE A NAME FIRST".
   - SAVED LIST becomes **CHORD SHEET** ("a song's chords"). STORE becomes **ADD TO SHEET**.
   - PIN LAST becomes **PIN TO KEY** ("this key always plays this chord", which "pin" alone does not say).
3. **BLOCKS: five places show chords, and nothing says how they differ.** They are the tiles, the big list, LAST CHORDS, the saved cells and the fit row. On first run the last three are rows of blank grey boxes. Each needs a name that says what it is for:
   - **RECENT**: shown as the empty-row text "RECENT CHORDS SHOW HERE: CLICK ONE TO PIN IT TO ITS KEY".
   - **CHORD SHEET**.
   - **FITS NEXT: HOLD TO HEAR**: the first cell of the fit row. Drawer decision 21 is not visible in `chords-keep-dark.png`.
   - Fit cells still put the Roman numeral first ("II7sus4 D7sus4"). Earlier finding C10 said to put the name first, and that is still not done.
4. **CONFUSES: "TURN K5" reads as an order.** On any keyboard other than the MPK225, turning K5 does nothing. The newcomer also cannot guess what "CHORD SELECT" selects, or what CLEAR clears. This row is a one-time setup job sitting in prime space. Fix: remove the row (see section 3).
5. **CONFUSES: PREVIOUS and NEXT look like page buttons.** The header says "PAGE 1/2", and the page arrows "<" and ">" sit one row below. In fact PREVIOUS and NEXT play chords. Rename them **PLAY PREVIOUS** and **PLAY NEXT**. Also grey them while the sheet is empty: today they are lit on an empty list (`chords-smart-list-closed-dark.png`) and do nothing when clicked.
6. **CONFUSES: the status line names a port that does not exist.** It says "use OUT as the MIDI input", but no control is called OUT. It also never warns that the music program will record the keyboard twice if it listens to all inputs. Fix: "IN YOUR MUSIC PROGRAM, PICK <SEND TO port name> AS MIDI INPUT AND TURN THE KEYBOARD ITSELF OFF THERE". This is outside my angle, but it is the most likely first-minute failure.
7. **CONFUSES (top half, outside my angle):**
   - "KEYS: Every key plays its own note" reads as "chords off". Rename it "EVERY KEY ITS OWN CHORD".
   - "RANGE: Spice" and "LEAD TO" are unreadable without the guide.
   - "FAMILY: Major" sits beside "SCALE: Major".
   - The display's OFF/SMART/FREE lamps repeat the three buttons right below them.
8. **POLISH: mixed case breaks the all-capitals rule.** Examples: "Close", "Spice", "Running: ...", "Chords for E: click one ...", "soft stand-in for home", and every LAST and FOCUS text. Mixed case against all-capitals labels reads as two different programs.
9. **POLISH:** "NO KEY IS PINNED" / "PINNED: E4 Em7, A4 Am7" repeats the pin marks on the tiles and the lit cells in the RECENT row. Drop it.

## 2. Proposed lower panel (6 columns, top to bottom)

| Row | Contents |
|---|---|
| 1 | RESET NOTE / RESET ALL / ALL NOTES OFF (was PANIC) / PIN TO KEY / UNDO PIN / CLEAR PINS (left three = this note and sound; right three = pins, sitting over their row) |
| 2 | RECENT: 6 chord cells; empty text "RECENT CHORDS SHOW HERE: CLICK ONE TO PIN IT TO ITS KEY" (caption row removed) |
| 3 | PRESET: (none) ▾ / NAME: TYPE A NAME / SAVE PRESET / DELETE PRESET |
| 4 | ▸ CHORD SHEET 3 OF 11: Em7, PAGE 1/2 (header button) / PLAY PREVIOUS / PLAY NEXT / UNDO SHEET / REDO SHEET |
| 5 | < / 8 sheet cells / > / ADD TO SHEET |
| 6 | FITS NEXT: HOLD TO HEAR / 5 fit cells, name first |
| foot | LAST: what just happened. HELP: the control under the pointer (two text lines, not three) |

- **List open:** 6 rows (today 8: action row, caption row, recent cells, pedal row, preset row, header row, sheet cells, fit row). That saves two rows, which is the 1.2X target. Dropping the third text line adds about one more text line of margin.
- **List shut:** 4 rows (today 6).

At 1.2X, rows are 22 px: 741 - 44 = 697 canvas + 29 title bar = 726, which fits within the 728 px usable height. That is 2 px to spare before the footer line is dropped. I have not checked the row-pitch padding at the canvas edges.

## 3. Remove or hide

- **PEDAL OR KNOB FOR row** (picker, readout, LEARN, CLEAR). A newcomer never needs it in the first minute and misreads it. Replace it with:
  - right-click on any learnable button (PIN TO KEY, UNDO PIN, ADD TO SHEET, PLAY NEXT, PLAY PREVIOUS, the page arrows, the chord list for CHORD SELECT) gives "LEARN A PEDAL OR KNOB FOR THIS" and "FORGET ITS PEDAL OR KNOB". This is the same right-click pattern the sheet cells already use.
  - MENU > MIDI > **PEDALS AND KNOBS** lists what is learned, each line with FORGET.
  - the hover HELP line names the learned control ("PEDAL: CC 64 CH 1").
  - the MPK225 K5 auto-take stays.
- **The "LAST CHORDS, NEWEST LEFT..." caption row.** Its words move into the empty-row text and the hover help.
- **The tray-icon HELP text.** It belongs in the help window.
- **Outside my angle:** NEVER SEND TO THE INPUT KEYBOARD is a set-once safety tick box that takes two prime cells in the top row. It could move to MENU > MIDI.
