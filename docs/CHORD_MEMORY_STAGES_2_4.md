# Chord memory, Stages 2 to 4: the saved list, what fits next, and export

Stage 1 (the Trail of the last six chords, and Pin) is already in Leia. Stages 2 to 4 add a saved
list the user builds while playing, a ranked short list of chords that fit after the current one, and
export of the list as a standard MIDI file and as a plain text chord sheet.

This stage is core logic and tests only. Nothing is wired into the Leia window yet; the plan for that
is at the end of this document.

| Part | File |
|---|---|
| Saved list, paging, stepping, edits, undo and redo, save and load | D:\000 software projects\MPK225 OpenKlave\include\ChordMemory.h |
| What fits next (Stage 3) | D:\000 software projects\MPK225 OpenKlave\include\ChordFit.h |
| .mid file and chord sheet (Stage 4) | D:\000 software projects\MPK225 OpenKlave\include\MidiFileExport.h |
| Tests | D:\000 software projects\MPK225 OpenKlave\tests\test_chord_memory.cpp |

All three headers are header-only C++17, use no Windows calls, touch no files and send no MIDI. They
reuse the existing chord vocabulary (ChordEngine.h), scales (SmartHarmony.h), chord colours
(SmartChordMap.h), chord names (SmartChordDisplay.h) and function labels (ChordFunctionLabel.h)
unchanged.

## Stage 2: the saved list (ChordMemory.h)

### What an item holds

Each saved item is exactly what was played: one to six MIDI notes, each with the velocity it was
played with, in the order they were played, plus an optional name of up to 24 characters (the chord
name shown at the time, or one the user types). One note makes a melody step; several make a chord;
a list can mix both.

An item is valid when it has 1 to 6 different notes, every note is 0 to 127, every velocity is 1 to
127, and the name has no control characters and no `|`. `makeMemoryItem()` gives an empty item
(count 0) for anything else, and the list refuses empty items. `memoryFromTrail()` turns a Trail entry
into an item.

### The view of 8

The list has no fixed size. A safety stop at 9999 items keeps every number short in the window.

The window shows one row of 8 cells, one page of the list:

- Page p shows items 8p to 8p+7. A page that is not full shows empty cells after the last item.
- An empty list still has one page, with 8 empty cells.
- PAGE LEFT and PAGE RIGHT move one page and stop at the first and last page. Paging never wraps,
  so the user always knows which way the start is.
- Keys 1 to 8 play the cell in that position on the page in view and make that item the current
  one. An empty cell plays nothing and changes nothing. A key never moves the view.

### Stepping: NEXT and PREVIOUS

NEXT and PREVIOUS step through the whole list, one item per press, at the user's own timing.
Each step plays the item, makes it the current one and moves the view to the page that holds it.

Before the first press (and after REWIND) there is no current item: NEXT plays the first item and
PREVIOUS plays the last.

**The rule at the ends: wrap is the default.** NEXT on the last item plays the first; PREVIOUS on the
first plays the last. Wrap suits a progression played round and round, which is the usual case.
**Stop is selectable** (`memwrap=off`): NEXT on the last item plays the last item again, PREVIOUS on the
first plays the first again. In both modes a press is never silent, so the user is never left
wondering whether the press was taken.

### Edits, undo and redo

| Edit | What it does | The current item |
|---|---|---|
| STORE | adds an item at the end and shows its page | unchanged |
| INSERT at i | puts an item before item i (i = size adds at the end) and shows its page | stays on the same item |
| REPLACE i | swaps item i for another; no edit if they are the same | unchanged |
| DELETE i | removes item i | see below |
| MOVE from, to | takes the item out and puts it at position to; shows that page | follows its item |
| CLEAR | empties the list | none |

On DELETE: if the removed item is before the current item, the current item keeps its place in the
list (its number goes down by one); if the current item itself is removed, the one before it
becomes current (none if it was the first). Removing an item after the current one changes nothing.
When the last page goes away the view moves back to the new last page.

Every edit that changes the list can be undone and redone, 64 steps deep. Undo puts back the list
and the current item as they were. A new edit after an undo drops the redo steps, as in any editor.
Edits that change nothing (a refused item, a move to the same place, clear on an empty list) are not
recorded.

### Save and load

The list is saved in the same `key=value` settings file Leia already uses (leia.ini), one line per
item, in list order:

```
# Chord memory: one item per line, note:velocity pairs in played order, then |name if any
memwrap=on
memitem=60:100,64:100,67:100|C
memitem=62:80
memitem=55:127,62:127,67:127,71:127,74:127,78:127|Lorelei
```

`ChordMemory::saveLines()` writes these lines. Reading follows the settings reader's rules: lines are
trimmed, `#` and `;` lines are comments, keys are not case sensitive, and Windows line ends are fine.
`loadText()` reads a whole settings file, picks out the `mem` lines, ignores all other lines, and
returns the number of bad `mem` lines. Bad lines are skipped and the good ones still load:

- a note given twice, a note above 127, a velocity of 0 or above 127, a missing velocity;
- more than six notes, an empty part (`60:100,,62:100`), a number of more than three digits;
- an empty name after `|`, or a name with a second `|` or a control character;
- `memwrap=` with anything but `on` or `off`, an unknown `mem` key, a `mem` line with no `=`.

Loading replaces the list, clears undo and redo, and leaves no current item.

## Stage 3: what fits next (ChordFit.h)

### The rule: the key changes, the saved chord does not

Changing KEY or SCALE never changes a saved item. The notes stay as they were played; only the
ranking of what fits next changes, because it is worked out against the key and scale now set.
`outsideCount()` says how many of an item's notes are outside the key and scale now set, so the
window can mark a saved chord that no longer sits in the key.

### Naming a saved item

`identifyChord()` finds the chord an item's notes make, using the existing chord shapes in their
existing order. When the same notes make more than one chord (C6 and Am7, Csus4 and Fsus2) the one
whose root is the lowest note wins, the way most players hear it. Otherwise the first match in the
shape list is used and the lowest note is written as a bass (`C/E`). `itemLabel()` gives the label
the window and the sheet show: the stored name if there is one, else a note name for one note
(`D4`, where 60 is C4, or C3 when the window is set that way), else the identified chord, else `?`.

### The ranking

`rankNext()` takes the previous item (the last one played, or the selected saved item) and lists
chords for the current key, scale and COLOUR setting, best first. Candidates are every chord shape
that COLOUR allows (Triads: the eight triad shapes, Sevenths adds the seventh shapes, and so on) on
all twelve roots. A candidate with notes outside the key and scale is left out unless outside notes
are allowed. A candidate with exactly the previous chord's notes is left out.

Each candidate is placed as close as possible to the previous notes (each new note goes to the
nearest place to one of the old notes; a tie goes lower), and scored:

| Term | Points | Why |
|---|---|---|
| start | 100 | |
| each note outside the key and scale | -30 | scale fit |
| each note shared with the previous chord | +6 | common tones |
| each semitone of movement | -3 | smooth voice leading; counted both ways, so a note that has to come from far away costs too |
| root a fifth below the previous root (C to F, G to C) | +10 | the strongest root movement |
| same root as the previous chord | -12 | a different colour on the same root is rarely the next step |
| root is the key's home note | +4 | function: a small pull home |

The two root terms count only when the previous item is a chord that can be named. Ties are broken
by the root counted up from the key's home note, then by the shape order. Shapes with the same notes
(Csus4 and Fsus2) are listed once, under the name ranked higher.

Each suggestion carries its notes (placed as above), its name, its scale-degree numeral and purpose
from the existing function labels, and the counts behind its score, so the window can explain it.
`FitSuggestion::item(velocity)` turns a suggestion into an item ready to store.

### A worked example (checked by hand, and in the tests)

C major, COLOUR Triads, after C (C4 E4 G4):

| Rank | Chord | Placed as | Shared | Moves | Score |
|---|---|---|---|---|---|
| 1 | Fsus2 | C4 F4 G4 | G, C | E to F, and F from E: 2 | 100 + 12 - 6 + 10 = 116 |
| 2 | Em | B3 E4 G4 | E, G | C to B, and B from C: 2 | 100 + 12 - 6 = 106 |
| 3 | F5 | C4 F4 | C | 4 | 100 + 6 - 12 + 10 = 104 |
| 4 | Dquartal | | G, C | 4 | 100 |
| 5 | Gsus4 | | | | 100 |
| 6 | Am | | | | 100 |
| 7 | F | | | | 98 |

Bb and D are not listed (outside C major). Change KEY to F with the same saved C: Em and G drop out,
Bb comes in, and Fsus2 rises to 120 because F is now home. The saved C is unchanged.

## Stage 4: export (MidiFileExport.h)

Both exports give bytes or text only. The window saves them to a file or hands them to a drag-out
(GUI work for later).

### The .mid file

`midiFileBytes(list, options)` gives a standard MIDI file:

- one item per step, every step the same length, in list order;
- all notes of an item start together at the start of their step, in played order with their played
  velocities, and stop after the gate (the whole step unless a shorter gate is set); note-offs use
  velocity 64;
- a marker with the chord's label on every chord step (not on single notes), so chord names show in
  any program that reads markers; markers can be turned off;
- 4/4, the chosen tempo, no key signature (a saved list may change key);
- format 0: one track; format 1: track 0 holds the name, tempo, metre and markers, track 1 the notes;
- no running status, so every event is written in full.

| Option | Range | Default |
|---|---|---|
| ticks per quarter note | 24 to 960 | 480 |
| tempo | 20 to 300 BPM | 120 |
| step length | 1 tick to 16 quarter notes | 1920 (one 4/4 bar) |
| gate | 0 (whole step) up to the step length | 0 |
| channel | 1 to 16 | 1 |
| format | 0 or 1 | 0 |
| track name | printable text, up to 64 characters | Chord memory |
| markers | on or off | on |

Any option out of range, or an item that is not valid, gives no bytes at all, so a half-written file
can never be saved. An empty list gives a valid file with no notes.

### The chord sheet

`chordSheet(list, options)` gives plain text:

```
Lorelei
120 BPM, 4/4, 2 steps of 1 beat each

C  D4

1  C   C4 E4 G4
2  D4  D4
```

The title is the track name. The step length is written as beats or bars when it is a whole number
of them, otherwise in ticks. The progression line holds 8 labels to a line, matching the 8 cells of
the window. Step numbers are right-aligned and the note column lines up. No line ends in a space.

## The tests

D:\000 software projects\MPK225 OpenKlave\tests\test_chord_memory.cpp covers: items and names; paging
with 0, 1, 8, 9 and 20 items and keys 1 to 8 on every page; stepping with wrap and with stop, across
pages; insert, move, delete, replace and clear with the current item, undo and redo, the 64-step depth;
melody items with their own velocities; chord naming; the ranking above, a key change that keeps the
item, outside notes allowed, Sevenths, a single-note previous item; a byte-exact format 0 file, format
1, a short gate, channel and tempo bytes, every bad option; the chord sheet text; save and load round
trip, a whole settings file, every kind of bad line.

Build and run (output to a scratch folder, never into the repository):

```
cl /nologo /std:c++17 /EHsc /Od /W4 /WX /MT /Iinclude tests\test_chord_memory.cpp /Fe<scratch>\test_chord_memory.exe /Fo<scratch>\
```

## Plan for the GUI wiring (later session)

The Leia main window grid is 12 tile columns, or 6 cells of 2 columns, at every ZOOM size. The memory
section goes below the PRESET row, as three new rows on the same row pitch, so nothing above moves.

```
 column   1     2     3     4     5     6     7     8     9    10    11    12
          MEMORY  (caption: page 2 of 3, item 11 of 20, WRAP)
 row A   [ <  ][  1  ][  2  ][  3  ][  4  ][  5  ][  6  ][  7  ][  8  ][  >  ][   STORE    ]
 row B   [ fit 1    ][ fit 2    ][ fit 3    ][ fit 4    ][ fit 5    ][ fit 6    ]
 row C   [ STORE    ][ NEXT     ][ PREVIOUS ][ PAGE <   ][ PAGE >   ][ WRAP     ]
```

- **Row A, the 8 cells.** One column each, so the 8 memory cells sit on columns 2 to 9, with PAGE LEFT
  and PAGE RIGHT on columns 1 and 10 and STORE as one 2-column cell on 11 and 12. The row fills the
  12 columns exactly. A cell shows `itemLabel()` (up to 8 characters fit at 1X; the full name shows in
  the foot lines on hover). The current item is lit like a Trail cell that is on; empty cells are
  drawn as empty Trail cells. Click plays the cell; drag between cells is MOVE; the right-click menu
  (the drawn menus) holds INSERT HERE, REPLACE WITH LAST, RENAME, DELETE.
- **Row B, what fits.** Six 2-column cells, the top six of `rankNext()` after the last item played or
  the selected cell. Click plays the suggestion; STORE then saves it. Hover shows its numeral,
  purpose and the score terms in the foot lines.
- **Row C, MIDI-learn targets.** Six 2-column radio cells, laid out like the existing LEARN row
  (CHORD SELECT, KEEP LAST, UNDO PIN): choose one, then LEARN or CLEAR on the existing row sets or
  removes the control for it. STORE, NEXT, PREVIOUS, PAGE < and PAGE > are learnable; WRAP is a
  plain on/off. This needs five new `LearnTarget` values in MidiLearn.h.
- **Keys.** In the main window the top-row keys 1 to 8 play the cells in view. In the play pad window
  the top-row digits are already black keys, so there numpad 1 to 8 play the cells (numpad 1 to 8
  work in both windows). Undo and redo of list edits use the window's existing undo keys while the
  memory row has focus.
- **Settings.** The window's settings reader passes `mem` lines to `ChordMemory::applyLine()` (after
  one `beginLoad()`), and the writer appends `saveLines()`. `memitem` and `memwrap` are added to
  `presetSkipsKey()` in ChordPresets.h so a chord preset does not carry or replace the saved list.
- **Export.** EXPORT .MID and EXPORT SHEET go in the drawn menus with the step length, tempo, gate and
  format as menu choices; drag-out to the host comes after.
- **Sizes.** The window grows by three row pitches at each ZOOM size; the grid test in ChordsGui.h
  (tiles and cells fill the content width) holds unchanged because no column widths change.

### As built (2026-11-28)

The wiring follows the plan with these changes (full description: `design/chords-gui/DESIGN.md`,
"Saved list"; how to use it: `docs/PC_CHORDS_GUIDE.md`, "Saved list"):

- **Three rows, in a different order.** Row 1 (y 542 at 1X): a sunken two-cell state readout ("ITEM 3
  OF 11, PAGE 1 OF 2") instead of a caption line, then PREVIOUS, NEXT, UNDO, REDO. Row 2: `<`, the eight
  cells, `>`, STORE, as planned. Row 3: WHAT FITS NEXT. The MIDI-learn row C is not built; WRAP AT THE
  ENDS and CLEAR LIST are in MENU > MEMORY with EXPORT .MID and EXPORT SHEET. The window is 640 px tall
  at 1X, 741 at 1.2X, 975 at 1.5X, so 1.2X no longer fits a 1024 x 768 screen.
- **Sound while held.** A cell, a fit cell, PREVIOUS and NEXT play from press to release (mouse, Enter
  or Space, keys 1-8), not on a click; key repeat never retriggers; capture or focus loss ends the
  hold. Fit cells sound but store nothing; STORE stores the chord played last.
- **Editing** is Delete and Ctrl+Left / Ctrl+Right on a focused cell, with UNDO / REDO (Ctrl+Z / Ctrl+Y
  outside the NAME field). Drag to move, the right-click menu (INSERT HERE, REPLACE WITH LAST, RENAME)
  and numpad 1-8 in the play pad are not built.
- **Export** has fixed choices (one 4/4 bar per item, 120 BPM, channel 1) and writes timestamped files
  into `exports` next to the settings file; no step, tempo, gate or format choices yet, and no drag-out.
- **Settings** as planned: `memitem` and `memwrap` are skipped by presets (`kSkip` in ChordPresets.h);
  the settings reader strips them (`withoutMemLines`) before the window's own lines are read and passes
  them to `ChordMemory::loadText()`.
- **Tests**: `test_chords_gui` checks the three rows on the grid at 1X, 1.2X and 1.5X and the MENU
  labels; `Leia.exe --selftest` step 34 drives the list end to end with fake ports; the mockups
  `chords-memory-*` show a filled list.
