# Keeping chords in Leia: workflow audit 01

Date: 2026-12-04. Audit only: no prototype code, Help, settings or SKETCH was changed.

- **Prototype A:** `D:\000 software projects\MPK225 OpenKlave\work\fits-next-native`, branch `feature/leia-fits-next`, commit `f613d3f`. All file paths in this note are inside this folder unless marked B.
- **Prototype B:** `D:\000 software projects\MPK225 OpenKlave\work\shared-bank-native`, branch `feature/leia-shared-bank`, commit `d2fb481`.
- **Evidence images**, copied into `D:\000 software projects\MPK225 OpenKlave\work\shared-bank-native\docs\review-ux-01\`:
  - `A-chords-keep-light.png`: the A window after one chord was assigned.
  - `A-sketch-drag-0-light.png`: A while dragging a chord into SKETCH.
  - `B-bank-0-light.png`: the B window with the BANK tab open.
- **Inputs:** the user's hands-on findings of 2026-12-04, the A and B source, and `D:\000 software projects\MPK225 OpenKlave\work\shared-bank-native\docs\SHARED_BANK_REVIEW_03.md`.

## 1. The loop this audit judges

1. Play chords.
2. Like one? Either keep it on a key (that key now always plays it), or save it somewhere so the key stays free for more exploring.
3. Keep exploring, and get kept chords back easily.

The test throughout: could someone who has never seen Leia do this loop without reading Help?

## 2. Verdict in one paragraph

A has three different ways of keeping a chord:

- **YOUR CHOICE** (`*`): one note name, every octave, still re-voiced by the settings.
- **ASSIGN**, still called "pin" in most text: exact notes frozen on one exact key.
- **SKETCH**: an ordered list of exact chords.

Each one has its own words, its own place on the screen and its own undo. The two that the loop needs, "keep it on a key" and "save it for later", are never shown as the two answers to one question. They sit in different rows, use different words, and look almost alike once done: a kept key shows only a 3 x 3 pixel square. Most of the user's findings follow from this. The fix:

- two verbs, always shown as a pair and always named the same way;
- one selected chord that both verbs act on;
- press-the-key to choose the key;
- a kept key that looks kept;
- one undo for both kinds of keeping;
- the same set of gestures on every chord on the screen.

## 3. Walk-through of A

Each confusion has a number (C1, C2, …) so the change list and the review can point to it. "Sees / expects / happens" follows the task brief.

### Step 1: play chords

| # | What the user sees | What they expect | What happens |
|---|---|---|---|
| C1 | Chords keep sounding after the keys are released. | Each chord stops when they let go, so the one they liked is easy to tell apart. | LATCH was on in the build handed over for testing. The code default is off (`include\PcChordRouter.h:414`, `include\ChordsGui.h:935`), and all eight built-in presets say `latch=off`. But the settings file that came with the test build has `latch=on` on line 24 (`fits-evidence\testable\fits-next-user-settings.ini`, and the same in `fits-evidence\try-next-release\leia.ini`). The user's finding "LATCH must be off by default" is about what a person meets on first start, so a settings file shipped with a build must not turn it on. |
| C2 | Twelve note boxes, each naming a chord, and a LAST PLAYED row naming exact keys ("A4 Am7"). | The note box for A tells them what the A key plays. | It does for the octave they last played. It does not if an assigned key exists in another octave (see C5). |

### Step 2a: keep it on a key

| # | What the user sees | What they expect | What happens |
|---|---|---|---|
| C3 | A button **ASSIGN LAST** in the row RESET NOTE · RESET ALL · PANIC · ASSIGN LAST · UNDO ASSIGN · UNASSIGN ALL (`include\ChordsGui.h` `controls()`, line 1256; layout lines 1151-1156). | "Assign the last … what, to where?" They expect to be asked which key. | It silently assigns the newest chord to the exact key it was played on (`PcChordRouter::pinNewest`, `include\PcChordRouter.h` lines 604-649). Choosing another key needs the right-click menu. The user called this "kind of weird". |
| C4 | The LATEST line says `PIN: E4 NOW ALWAYS PLAYS Em7 (E4 G4 B4 D5)`. The HINT says `CLICK TO PIN OR UNPIN THIS CHORD`. Help has a section "# PIN: customize your keyboard". MIDI Learn and the PC keys call the jobs PIN LAST and UNDO PIN. | One word for one action. | Buttons say ASSIGN / UNASSIGN. Everything else says PIN / UNPIN / PINNED / CLEAR PINS / CONFIRM UNPIN: `PcChordRouter.h` 604-649, `ChordsGui.h` `greyReason` 1323-1356, `controlHelp` 1362 onward, `hintText` 1888-1910, `include\HelpText.h` 161, 306-318, 414, 468, `include\MidiLearn.h` 6-7 and 45-46, `include\QwertyKeys.h` 92-93. |
| C5 | After assigning, the E note box looks the same, apart from a 3 x 3 accent square beside its lamp and a small square in the LAST PLAYED cell. | The E box changes clearly and names the kept chord. | The square is "Exception 15" in the tile drawing (`ChordsGui.h` 1649-1656). The box's chord name still shows the scale chord or YOUR CHOICE. It only changes colour if the names happen to match. The square only shows while the most recently played E is the assigned one ("Bug 1", view building, lines 2365-2402). Play E3 after assigning E4 and every sign disappears. |
| C6 | A LAST PLAYED cell, with the HINT `CLICK TO PIN OR UNPIN THIS CHORD`. | A click selects it or lets them hear it. | A click toggles the assignment (`tools\leia_app_win.cpp`, click handler about line 3975, `r.pinTrail(i)`). First click: the key is assigned, silently. Second click: unassigned. Nothing sounds either way. Clicking around to find the chord they liked changes their keys. |
| C7 | Right-click › ASSIGN TO KEY... | Press the key they want. | Two lists: first the octave, then the note (`savedCellMenu`, `leia_app_win.cpp` 4286-4321). The user "stopped and thought". They have since confirmed the wanted way: press a key. |
| C8 | UNDO ASSIGN. | It undoes the assignment just made. | Only while that chord is still the newest one. Play anything and it greys out with `UNDO ASSIGN: NO ASSIGNMENT TO UNDO` (`greyReason` line 1334), although the assignment is still there. |
| C9 | UNASSIGN ALL, then CONFIRM CLEAR. | Undoable, like every other edit. | It cannot be undone (Review 03). Its confirmation word, CLEAR, is the word used for SKETCH, not for keys. |
| C10 | The chord list title: `CHORDS FOR A: CLICK ONE TO MAKE IT A'S CHORD.` | This is how to keep a chord on A. | It sets YOUR CHOICE: every A in every octave, re-voiced by VOICING and RANGE, so the notes can differ from what was heard. An assigned key overrides it, and nothing on screen says which one is in force. Two features both promise "this key plays this chord". |
| C11 | SKETCH mode (mode row OFF · SMART · FREE · SKETCH). | Assigning still works. | ASSIGN LAST, UNDO ASSIGN, LAST PLAYED clicks and the right-click item are all off. The grey reason says `PIN EDITING: RETURN TO SMART OR FREE. YOUR PINS ARE KEPT.`, using a word the buttons never use. |
| C12 | ASSIGN LAST on a key that already holds a chord. | A warning, or a way back. | It replaces the chord silently. Undo works only while the chord is still the newest (C8). |

### Step 2b: save it so the key stays free

| # | What the user sees | What they expect | What happens |
|---|---|---|---|
| C13 | ADD TO SKETCH, two rows below ASSIGN LAST, with the header `SKETCH EMPTY: PLAY, THEN ADD`. | "Saved for later" sits next to "keep on a key" as its alternative. | It works, but nothing presents it as the other answer. "Sketch" means a rough draft, not "saved". SKETCH is also a play mode. The user: "SKETCH vs ASSIGN is confusing". |
| C14 | They drag a chord towards a SKETCH cell. The chord's name floats in a box. | The box is what they aim with. Dropping it anywhere on the SKETCH strip adds it. | The box is drawn above the pointer (`sketchLiftRect`, `ChordsGui.h` 1475-1486), but only the pointer counts (`sketchDropCell`, `leia_app_win.cpp` 4443). In `A-sketch-drag-0-light.png` the box floats over the PLAY PREVIOUS row while the red target is on cell 1. The highlighted cell can also differ from where the chord lands, because drops past the end are pulled back to the end (`updateSketchDrag`, 4470-4504). The user: "counter intuitive". |
| C15 | They move an existing SKETCH cell, aiming with the floating box. | The cell moves. | If the pointer ends outside the SKETCH area, the cell is removed (`finishSketchDrag`, 4505 onward: "removed; UNDO SKETCH brings it back"). Aiming with the box makes this likely. |
| C16 | They drag a note box into SKETCH. | They get the chord they heard. | They get it at the middle-C octave (`sketchSourceItem`, 4400-4433: key 60 plus the note), not the octave they played. |
| C17 | A key holds a chord, and they want the key back without losing the chord. | "Move to SKETCH". | There is no such action. Unassigning throws the chord away. Undo works only while the chord is newest (C8). |

### Step 3: keep exploring and get kept chords back

| # | What the user sees | What they expect | What happens |
|---|---|---|---|
| C18 | Which keys are kept? | A visible answer. | Only the hover hint `PINNED: C4 Am7, ...` lists them. Note boxes show the square only for the most recently played octave (C5). |
| C19 | They want to empty the SKETCH. | CLEAR SKETCH beside UNASSIGN ALL. | It exists only in MENU › SKETCH › CLEAR SKETCH (`include\PopupMenuGui.h` line 242). |
| C20 | UNDO ASSIGN in one row, UNDO SKETCH and REDO SKETCH in two others. | One undo. | There are two separate undo histories, and the assignment one is limited to the newest chord. |
| C21 | They hold a SKETCH cell to hear it. | The suggestions stay as they were. | Moving the SKETCH cursor re-ranks TRY NEXT (Review 03, rule 2). |
| C22 | They save a preset. | Their kept keys and SKETCH are in it. | Presets skip `pin`, `pinname` and `memitem` (`include\ChordPresets.h` 91-92). Kept chords do survive a restart in the app's own settings file, but not inside a preset. |

## 4. Prototype B, briefly

B (`B-bank-0-light.png`) puts one store, the **BANK**, under everything. Every chord you assign, save or add to SKETCH becomes a BANK record. Keys and SKETCH cells only point at records (B `include\DesktopBankEdits.h`: `save`, `assign`, `store`). On screen:

- Two tabs: `BANK 10` and `SKETCH 1/2`. They swap the same eight cells.
- `SAVE LAST` saves a chord without assigning or adding it. This is literally "save it so the key stays free".
- The keep button names its target: `ASSIGN C4`.
- One history: UNDO MEMORY and REDO MEMORY cover the BANK, keys and SKETCH.
- A BANK cell's menu counts its uses (`2 KEY ASSIGNMENTS / 1 SKETCH USES`). DELETE FROM BANK only works on unused records.

**Better than A:** the button names where the chord goes; nothing is lost when a key is freed; one undo.

**Worse than A:**

- A third place and a third word (BANK) on top of keys and SKETCH. UNDO MEMORY adds a fourth word.
- The same eight cells mean two different things depending on a tab. The MIDI keys and 1-8 still play SKETCH while BANK is showing, and the HINT has to warn about it.
- It still says PIN in SKETCH mode.

**Take from B:** the single history, the named target, and "freeing a key never loses the chord".
**Leave in B:** the BANK as a separate visible place. For this loop SKETCH can be the "saved for later" place (open decision D2).

## 5. Recommended workflow

### 5.1 Two verbs, one selected chord

Every chord on screen can be **selected**: a note box, a LAST PLAYED cell, a TRY NEXT cell, a list row, a SKETCH cell. Playing a chord selects it. Clicking one selects it and sounds it briefly (about 250 ms). The selected chord is drawn inverted, so the user always knows what the buttons will act on.

Two verbs act on the selected chord:

| Verb | Meaning | Result looks like |
|---|---|---|
| **ASSIGN TO KEY** | "This key always plays exactly this." | The key's note box is filled and names the chord and the key (5.3). |
| **ADD TO SKETCH** | "Keep it for later; my keys stay free." | A new numbered SKETCH cell (5.3). |

Each verb has exactly one way to undo it singly and one way to undo it all:

| | Single | All |
|---|---|---|
| Keys | **x** on the filled note box, or right-click › UNASSIGN E4 | **UNASSIGN ALL** (press twice) |
| SKETCH | right-click › REMOVE FROM SKETCH, or Delete on the selected cell | **CLEAR SKETCH** (press twice) |

**UNDO** and **REDO** (Ctrl+Z and Ctrl+Y) step back and forward through every change to keys and SKETCH, in order. That includes UNASSIGN ALL and CLEAR SKETCH. Undo is no longer tied to the newest chord.

**Words.** Use only ASSIGN / UNASSIGN / ASSIGNED, ADD TO SKETCH / REMOVE FROM SKETCH, CLEAR SKETCH, UNDO / REDO, SELECTED. Retire PIN, UNPIN, PINNED, PIN LAST, CLEAR PINS, CONFIRM UNPIN, KEEP and STORE, everywhere: buttons, HINT, LATEST, grey reasons, Help, MIDI Learn names, PC-key list and docs. The confirmation word is CONFIRM for both clears: `CONFIRM UNASSIGN`, `CONFIRM CLEAR`.

### 5.2 ASSIGN TO KEY: press the key

This is the flow the user confirmed:

1. Press **ASSIGN TO KEY**. It acts on the selected chord, which is the newest played chord unless you picked another.
2. The button reads `PRESS A KEY` and stays lit. LATEST reads `PRESS A KEY TO ASSIGN Em7. ENTER: E4, WHERE YOU PLAYED IT. ESC CANCELS.`
3. Press any MPK225 key or any PC chord key. It is silent: nothing plays and nothing else changes. That key now plays exactly the selected chord, and LATEST reads `E4 NOW PLAYS Em7 (E4 G4 B4 D5)`.
4. If that key already holds a chord: `C4 ALREADY PLAYS Am7. PRESS C4 AGAIN TO REPLACE IT, OR ANOTHER KEY.` The second press replaces it, and UNDO brings Am7 back.
5. Esc, or a second click on the button, cancels: `ASSIGN CANCELLED`. Any other click cancels too.

- **Quick case.** Enter means "the key I played it on", which replaces the old one-press ASSIGN LAST. On the PC keyboard, Enter starts ASSIGN TO KEY and a second Enter puts the chord on its own key.
- **MIDI Learn.** The learned button does the same as the on-screen button. Press the pad, then the key.
- **Fallback.** Right-click › ASSIGN TO KEY › CHOOSE FROM LIST... keeps the octave and note lists for anyone without a keyboard at hand.
- **SKETCH mode.** The keys play the SKETCH there, so ASSIGN TO KEY stays grey with the reason `ASSIGN: SWITCH TO SMART OR FREE. IN SKETCH MODE THE KEYS PLAY YOUR SKETCH.`

### 5.3 What each note box shows

A note box stands for one note name. An assignment belongs to one exact key (open decision D1). The box shows **its key**: the key of that note in the octave you most recently played that note, which is A's current rule. The box now always names that key when it matters.

| State of the box's key | Look | Top line | Bottom line |
|---|---|---|---|
| Follows the settings | As today | chord name | function (`vi7`) |
| YOUR CHOICE (from the list) | As today, `*` after the name | chord name `*` | function |
| **Assigned** | **Filled** in the accent colour, small **x** in the top-right corner | the **assigned** chord's name | the key, e.g. `E4` |
| Not assigned, but this note is assigned in another octave | As "follows" or "YOUR CHOICE" | chord name | function, then a small `+1` (count of other assigned octaves) |

- Hovering a filled box: HINT `E4 PLAYS Em7 (E4 G4 B4 D5). x UNASSIGNS. RIGHT-CLICK FOR MOVE TO SKETCH.`
- Hovering a `+1`: HINT `E3 PLAYS Em7. THIS BOX SHOWS E4 BECAUSE YOU PLAYED E4 LAST.`
- The 3 x 3 square (Exception 15) is no longer needed and is removed.

### 5.4 "Kept on a key" and "saved for later" look different

| | Kept on a key | Saved in SKETCH |
|---|---|---|
| Where | In the note boxes, the top half of the window | In the numbered SKETCH strip, at the bottom |
| Look | Filled box, chord name, key name, x | Outlined numbered cell (`1` … `8`), chord name |
| Plays from | That one key | Hold the cell, PC keys 1-8, or the white keys in SKETCH mode |
| Remove one | x | right-click › REMOVE FROM SKETCH, or Delete |
| Remove all | UNASSIGN ALL | CLEAR SKETCH |

Two moves connect the places:

- **MOVE TO SKETCH** (right-click on a filled box): adds the chord to the end of SKETCH and frees the key, in one step. `Em7 MOVED FROM E4 TO SKETCH 3. E4 IS FREE AGAIN.`
- **ASSIGN TO KEY** on a SKETCH cell puts a copy on a key. The SKETCH cell stays.

### 5.5 Gestures, the same for every chord on screen

- **Click:** select, and hear it briefly. A click never assigns, unassigns, replaces or removes anything.
- **Right-click:** a menu whose first two items are always ASSIGN TO KEY... and ADD TO SKETCH. Items that only make sense for that source come after them (EXPLORE FROM HERE, MOVE TO SKETCH, INSERT HERE, MOVE LEFT/RIGHT, REMOVE FROM SKETCH, UNASSIGN E4).
- **Drag:** silent. The floating box is centred on the pointer, so the pointer is always inside what you aim with.
  - Drop on the SKETCH strip: inserts at the gap nearest the box's centre. Dropping anywhere past the last cell adds at the end.
  - The highlight always shows exactly where the chord will land: an insert bar between cells, or the first empty cell.
  - Drop on a note box: assigns to that box's key. While you hover, the box shows `DROP: E4` and the HINT says `DROP TO ASSIGN Em7 TO E4` (open decision D5).
  - Drop anywhere else, or press Esc: nothing happens. A drag never deletes. Removing a SKETCH cell is done with REMOVE FROM SKETCH or Delete.
- **A note box drag** carries the chord as it sounds on that box's key, not at middle C.

### 5.6 Panel layout (one group for keeping)

The keeping controls move into one block directly above LAST PLAYED and SKETCH. Things that act on a key sit on the left, things that act on SKETCH on the right, and history in the middle. Everything stays on the existing 6-column grid.

Revised after the review (section 8); this replaces the first draft.

```
list title row   CHORDS FOR A: CLICK TO HEAR AND SELECT.     [RESET NOTE] [RESET LIST CHOICES]
row 24           [ASSIGN Em7 TO KEY] [ADD Em7 TO SKETCH] [UNDO: ASSIGN E4] [REDO] [UNASSIGN ALL KEYS] [CLEAR SKETCH]
row 25           LAST PLAYED:   [A4 Am7] [G4 G7] [E4 Em7] [F#4 D7/F#] [F4 Fmaj7]   (pages back with PAGE <)
row 26           SAVED CHORDS: 9, PAGE 2 OF 2   [PLAY PREVIOUS] [PLAY NEXT] [PAGE <] [PAGE >]
row 27           [1 Em7] [2 Am7] [3 G7] [4] [5] [6] [7] [8]       (one grid column each, under the note boxes)
title bar        ... PRESET [............] [PLAY SKETCH] [PANIC] [MENU]
```

- The two verbs sit side by side at the left; the destructive ALL buttons sit at the right, away from them.
- RESET NOTE and RESET LIST CHOICES clear YOUR CHOICE, so they sit beside the list that sets it.
- PANIC (stop all sound) moves to the title bar, where it can be reached from anywhere.
- The SKETCH cells stay one grid column wide, in line with the note boxes. Eight cells across the full width would be 1.5 columns each and off the grid.
- The mode button formerly called SKETCH is named PLAY SKETCH, so it does not read as "show my saved chords".

### 5.7 The loop again, with the recommendation

1. **Play** E4. You hear Em7. It is selected (inverted) in LAST PLAYED.
2. **Keep it on a key:** ASSIGN TO KEY, then press E4, or press Enter. The E box fills: `Em7 / E4 / x`.
   **Or save it:** ADD TO SKETCH. Cell 1 shows `1 Em7`, and E4 still follows the settings.
3. **Explore:** play on. The filled boxes show what is kept. The SKETCH strip shows what is saved. Click a LAST PLAYED cell to select and hear an older chord, then use either verb on it.
4. **Get it back:** press the kept key, or hold SKETCH cell 1, or press 1.
5. **Changed your mind:** x on the box or UNDO. A key you want back without losing its chord: right-click › MOVE TO SKETCH.

## 6. Changes, in order of impact (all in A)

| # | Change | Fixes | Where |
|---|---|---|---|
| 1 | **Press-the-key ASSIGN TO KEY** replaces ASSIGN LAST: armed state, silent key capture from the MPK225 and the PC keys, Enter for "its own key", Esc cancels, an occupied key needs a second press. Keep the octave/note lists as CHOOSE FROM LIST... | C3, C7, C12 | `include\ChordsGui.h` `controls()` (C_KEEP label, new `v.assignArmed`), `greyReason`, `controlHelp`; `tools\leia_app_win.cpp` `act()` case C_KEEP, the MIDI-in note handler, `savedCellMenu`; `include\QwertyKeys.h` (Enter = arm or confirm); `include\PcChordRouter.h` reuse `assignExact`, retire `pinNewest` |
| 2 | **Filled note box for an assigned key**, with chord name, key name, x, and `+1` for other octaves. Remove Exception 15. | C2, C5, C18 | `include\ChordsGui.h` tile drawing (lines 1649-1656), view building (2365-2402: new tile fields for the assigned name, key and other-octave count), `controlHelp`; `tools\leia_app_win.cpp` click hit-test for the x |
| 3 | **One vocabulary**: ASSIGN everywhere; PIN gone. | C4, C11 | `include\PcChordRouter.h` `pinTrail`, `assignExact`, `pinNewest`, `undoNewest`, `clearPins` (LATEST text); `include\ChordsGui.h` `greyReason`, `controlHelp`, `hintText`; `include\HelpText.h` (161, 306-318, 414, 468); `include\MidiLearn.h` names (45-46; keep the settings keys `keepcc`/`undocc`); `include\QwertyKeys.h` comments; `docs\PC_CHORDS_GUIDE.md` |
| 4 | **Selection instead of toggling**: a click on LAST PLAYED, TRY NEXT, a list row or SKETCH selects and sounds it briefly; both verbs act on the selection. | C6 | `tools\leia_app_win.cpp` click handler (about line 3975, `r.pinTrail` → select); `include\ChordsGui.h` new `v.selected` source and inverted drawing |
| 5 | **One UNDO / REDO** for keys and SKETCH, including UNASSIGN ALL and CLEAR SKETCH, not tied to the newest chord. B already has this design. | C8, C9, C12, C20 | `include\PcChordRouter.h` (`undoNewest`, `pins.canUndo` → one shared history with the SKETCH history); `include\ChordsGui.h` `v.canUndo`; `tools\leia_app_win.cpp` C_UNDO, C_MEM_UNDO, C_MEM_REDO |
| 6 | **CLEAR SKETCH on the panel** beside UNASSIGN ALL, both pressed twice (`CONFIRM CLEAR`, `CONFIRM UNASSIGN`), both undoable. | C9, C19 | `include\ChordsGui.h` `controls()` and layout (lines 1150-1156); `tools\leia_app_win.cpp` `act()` (reuse the MC_MEM_CLEAR action) |
| 7 | **Drag that does what it shows**: box centred on the pointer; target chosen by the box's centre; the whole strip accepts; the highlight equals the landing place; a drop outside cancels and never removes. | C14, C15 | `include\ChordsGui.h` `sketchLiftRect`; `tools\leia_app_win.cpp` `sketchDropCell`, `updateSketchDrag`, `finishSketchDrag` |
| 8 | **MOVE TO SKETCH** on a filled box (add, then free the key, as one undo step). | C17 | `tools\leia_app_win.cpp` `savedCellMenu` / `savedCellMenuAt`; `include\PopupMenuGui.h` |
| 9 | **Panel regrouping** of 5.6. | C13 | `include\ChordsGui.h` layout (rows 24-27, list title row, title bar) |
| 10 | **Settings shipped with a test build must not turn LATCH on.** The code default is already off. | C1 | the build/hand-over step that copies `fits-evidence\testable\fits-next-user-settings.ini` (line 24) |
| 11 | **Note box drag uses the box's key**, not middle C. | C16 | `tools\leia_app_win.cpp` `sketchSourceItem` |
| 12 | **Drop on a note box assigns** (if D5 is yes). | C3 | `tools\leia_app_win.cpp` `updateSketchDrag`, `finishSketchDrag`; `include\ChordsGui.h` hover drawing |
| 13 | Review 03 rule 2: TRY NEXT does not re-rank when the SKETCH cursor moves. | C21 | as listed in Review 03 |

Help (`include\HelpText.h`) is out of scope for this task. It must be rewritten together with changes 1-5, by whoever is allowed to edit Help.

## 7. Open decisions

**D1. Does an assignment cover one exact key, or the note in every octave?**
- (a) One exact key, as now. Up to 25 different chords on the MPK225. The note box is marked whenever any octave of it is assigned and lists the keys (`E3 E4`); no `+1`. *Recommended.* It matches press-the-key.
- (b) Every octave of that note. The box is always truthful and could replace YOUR CHOICE, but only 12 chords fit.
- (c) One key by default, with an EVERY OCTAVE choice in the press-a-key prompt.

**D2. Where does "save for later" live?**
- (a) SKETCH is the saved place, and its order is your song; presets never touch it (D6 = b). *Recommended:* one place, one word. Changed after review: only safe if D6 is b.
- (b) A separate, always-visible, unordered SAVED row that no preset touches; SKETCH stays the song order. Reviewer 3's choice. See D10.
- (c) SKETCH, renamed to a word that says "saved" (for example SAVED or SHELF).

**D3. What does UNDO cover?**
- (a) Keys and SKETCH only, labelled UNDO, with the HINT naming the step. *Recommended.*
- (b) Everything, including settings such as SCALE and VOICING.
- (c) Two separate undos, one for keys and one for SKETCH, as now but not tied to the newest chord.

**D4. When you free a key with x, where does its chord go?**
- (a) Nowhere. UNDO brings it back, and MOVE TO SKETCH is the way to keep it. Rejected after review: it breaks "freeing a key never loses the chord", and A's undo ends on restart.
- (b) The x moves it to the saved place, unless it is already there (`Em7 IS ALREADY SAVED. E4 IS FREE.`). *Recommended after review.*
- (c) The x asks: MOVE TO SKETCH or UNASSIGN.

**D5. Can you drop a chord on a note box to assign it?**
- (a) Yes, with `DROP: E4` shown while hovering. *Recommended:* "drop it where you want it".
- (b) No. Assigning only by pressing a key or from the menu, so drag means SKETCH only.

**D6. Do presets carry kept keys and SKETCH?**
- (a) Yes, both, as Review 03 recommends. Rejected after review: loading a preset would wipe chords saved an hour ago.
- (b) No, as now. Kept chords stay with the app, whatever preset loads. *Recommended after review.*
- (c) Ask when saving a preset.

**D7. YOUR CHOICE and ASSIGN: keep both?**
- (a) Keep both, drawn differently (`*` against a filled box). *Recommended for now.*
- (b) Merge them (needs D1 = b).

**D8. A or B?**
- (a) A, plus the parts of B named in section 4. *Recommended.*
- (b) B, with this workflow applied to its BANK.

**D9. Is the LAST PLAYED history kept and paged?** (added after review)
- (a) Yes: PAGE < and PAGE > page it back, duplicates are skipped, it survives a restart, and it includes chords you only auditioned. *Recommended.*
- (b) Page it back during the session only, as A's 64-chord history is today.
- (c) Leave it at the five visible chords.

**D10. One saved place, or a SAVED row beside SKETCH?** (added after review)
- (a) One place: SKETCH, untouched by presets (D2 = a, D6 = b). *Recommended:* fewest words and rows.
- (b) A separate unordered SAVED row above SKETCH; ADD TO SKETCH becomes SAVE, and the song order is built from it. Costs one panel row.
- (c) Start with (a); add (b) only if testers lose saved chords in the song.

## 8. Adversarial review

Three Fable reviewers at the highest setting attacked the first draft of sections 5-7 from three viewpoints. Their reports are in `D:\000 software projects\MPK225 OpenKlave\work\shared-bank-native\docs\review-ux-01\`:
- `reviewer-1-keyboard-player.md`: MPK225 player, hands on the keys.
- `reviewer-2-pc-only-user.md`: no MIDI keyboard, PC keys and mouse only, impatient.
- `reviewer-3-literal-reader.md`: first-time literal reader over a long evening with restarts and preset loads.

All three said **"yes, with fixes"**: two verbs, one selected chord, press-a-key and one UNDO are right. None proposed going back to the current design or to B.

### 8.1 Objections and resolutions

| Objection (reviewers) | Resolution |
|---|---|
| Arming is silent and never ends: a key played minutes later is silent and gets reassigned; a puzzled second press confirms a replacement (1, 2, 3) | Arming ends after about 10 seconds and when the window loses focus. The capturing press sounds the new chord. A first press on an occupied key sounds the chord already there and asks for the second press. While armed, only note keys, Enter and Esc act. |
| Press-a-key assumes one window: PC keys only play while the play pad window is in front; clicking ASSIGN moves focus to the main window, where letters do nothing and Enter cancels (2) | While armed, the main window also reads the PC note rows. Clicking the play pad never cancels. Clicking a note box counts as pressing that box's key. The pad shows the prompt too. |
| `PRESS A KEY` reads as "press the A key" or any PC key; `PRESS C4` sends a PC user to the letter C (1, 2) | Prompt reads `PLAY ANY PIANO KEY`. Prompts and filled boxes also name the PC key (`Q = C4`). |
| A second press means opposite things: button twice cancels, Enter twice assigns, Enter on CONFIRM UNASSIGN wipes all (1) | The same control pressed twice (button, pad or Enter) always means "its own key, where I played it". Only Esc or the time-out cancels. Enter never confirms a clear. |
| The selection moves by itself: playing selects, so the verb takes the newest chord, not the one you liked; chords six back are unreachable (1, 2, 3) | Buttons name their chord (`ASSIGN Em7 TO KEY`, `ADD Em7 TO SKETCH`). A clicked selection holds until Esc; playing only selects when nothing was clicked. LAST PLAYED stops moving while the pointer is over it and pages back (D9). |
| A heard-but-not-kept chord is lost: history is five chords, lost on close, never records auditions (3) | New decision D9; recommended: paged, kept across restarts, auditions included. |
| Note box empties or shows `+1`, which reads as "add one" or "octave up"; nothing is filled after a restart (1, 2, 3) | Box is marked whenever any octave is assigned and lists its keys (`E3 E4`). `+1` dropped. The captured key becomes the box's shown key at once. D1 text updated. |
| The fill is already taken: "list open" is a filled box with accent corners, accent means "held", selected is inverted; text on amber reads poorly (3) | Kept keys are marked by shape, a bar along the box carrying the key name, not by fill. Order of precedence: held, then list open, then kept, then selected. Both themes and the control colours must be checked before building. |
| The x is easy to hit by accident on a box clicked constantly (2) | The x shows only when hovering a box that is already selected, and only when it holds one key. With several keys, use right-click › UNASSIGN E3. |
| The x loses chords, against "freeing never loses"; MOVE TO SKETCH duplicates (3) | D4 now recommends (b): the freed chord goes to the saved place unless it is already there (`Em7 IS ALREADY SAVED. E4 IS FREE.`). |
| List click contradicts "a click never assigns"; YOUR CHOICE and its resets are outside UNDO (1, 2, 3) | A list click only selects and sounds. Setting YOUR CHOICE becomes a named action (right-click › MAKE THIS A'S CHORD, or Enter on the list), and UNDO covers it, RESET NOTE and RESET LIST CHOICES. UNDO names its step (`UNDO: ASSIGN E4`). After a settings change such as SCALE, the first Ctrl+Z only says what it would undo. |
| Previews: 250 ms disagrees with today's "sound while held"; under LATCH they pile onto the ringing chord (1) | Previews sound while held, at least 250 ms, and release the latched chord first. |
| PLAY SKETCH mode and OFF: assignments are ignored but boxes still claim them; ASSIGN is grey where 5.4 promises it; refusals are silent (1, 3) | Assigning is allowed there, with `E4 WILL PLAY Em7 IN SMART AND FREE`. Filled boxes are drawn paused in PLAY SKETCH and OFF. Every refusal is written to LATEST. Help text says "in SMART and FREE". |
| An assignment holds five notes, so six-note chords break "always plays exactly this" (3) | Raise the limit to six notes (`ChordPins`). |
| Two-press clears: a double-click is two presses; CONFIRM never lapses; no count (1, 2, 3) | The second half of a double-click is ignored; the confirming press must come at least 0.5 s after the first; CONFIRM lapses after 4 s; the label shows the count (`CONFIRM: UNASSIGN 5 KEYS`, `CONFIRM: CLEAR ALL 25`). |
| Layout 5.6 is off the grid: 8 cells over 12 columns are 1.5 columns each; verbs at opposite ends next to destructive buttons (1, 3) | 5.6 rewritten: one-column cells under the note boxes; row order ASSIGN, ADD, UNDO, REDO, UNASSIGN ALL KEYS, CLEAR SKETCH. |
| `SKETCH 3/8` reads as a time signature or "full at eight"; the ninth save turns the page and the first eight seem gone; the mode button SKETCH reads as "show saved" (1, 2, 3) | Strip title `SAVED CHORDS: 9, PAGE 2 OF 2`; the cell being played shows `CELL 3 OF 8`. Mode button renamed PLAY SKETCH. |
| RESET ALL reads as "wipe everything"; UNASSIGN ALL reads as also clearing list choices (3) | Labels `RESET LIST CHOICES` and `UNASSIGN ALL KEYS`. |
| Number keys: top-row digits are notes on the pad; laptops have no number pad (2) | Write NUMBER PAD 1-8 in Help and hints, and add Ctrl+1-8. |
| Drag: the centred floating box hides its target; a sloppy click becomes a drag onto itself; a drop on an occupied box replaces silently (2) | The floating box is drawn as an outline only. A drop on the source does nothing. A drop on an occupied box uses the same replace guard as the key press. |
| "Saved for later" lands in the song order, and D6(a) presets would wipe it (3) | D2 and D6 are now decided together: one place (SKETCH) that presets never touch (D6 = b). A separate SAVED row is offered as D10. |

### 8.2 Revised rules (these override section 5 where they differ)

1. ASSIGN arms for about 10 seconds; focus loss, Esc or the time-out cancel; the capturing press sounds the chord.
2. While armed, the main window and the play pad both accept note keys; the pad shows `PLAY ANY PIANO KEY`.
3. The same control twice means "its own key". Enter never confirms a clear.
4. Buttons name their chord. A clicked selection holds until Esc.
5. A note box is marked by a key-name bar whenever any octave is assigned and lists its keys; no `+1`.
6. The x appears only on hover of a selected box holding one key; a freed chord goes to the saved place unless already there.
7. A list click only selects. YOUR CHOICE is set by a named action and covered by UNDO.
8. UNDO names its step; after a settings change the first Ctrl+Z only warns.
9. Clears need a second press 0.5-4 s after the first and show a count.
10. Assigning is allowed in PLAY SKETCH and OFF with a notice; boxes are drawn paused there; every refusal goes to LATEST.
11. Six notes per assignment.
12. Presets never touch kept keys or saved chords.

### 8.3 What this adds to section 6

- Change 1 (press-a-key) grows: time-out, focus loss, sounding the capture, the main window reading note rows (`tools\leia_app_win.cpp` key handlers around lines 1905-1979 and 4684-4794; `include\QwertyKeys.h`), PC key names in prompts.
- Change 2 (note box) uses a key-name bar instead of a fill and drops `+1` (`include\ChordsGui.h` tile drawing and view building).
- Change 4 (selection) adds chord names on the buttons and the held click selection (`include\ChordsGui.h` `controls()`).
- Change 5 (UNDO) adds YOUR CHOICE, RESET NOTE and RESET LIST CHOICES, and step names (`include\PcChordRouter.h`, `include\ChordsGui.h`).
- Change 6 (clears) adds the double-click filter, 0.5 s minimum, 4 s lapse and counts (`tools\leia_app_win.cpp` `act()`).
- New: LAST PLAYED paging and a saved history file (D9); six-note assignments (`ChordPins`); NUMBER PAD and Ctrl+1-8 (`include\QwertyKeys.h`); outline-only drag box and replace guard on drop (`tools\leia_app_win.cpp` `updateSketchDrag`, `finishSketchDrag`).

## 9. Decisions (user, 2026-12-04)

The user accepted the core model and every recommended answer:
D1 (a) one exact key, the box lists its keys; D2 (a) and D10 (a) SKETCH is the one saved place; D3 (a) UNDO covers keys, SKETCH and list choices and names its step; D4 (b) freeing a key moves its chord to SKETCH unless already there; D5 (a) dropping on a note box assigns; D6 (b) presets never carry kept keys or saved chords; D7 (a) keep YOUR CHOICE and ASSIGN, drawn differently; D8 (a) build on A plus B's single history and "freeing never loses"; D9 (a) LAST PLAYED paged, kept across restarts, auditions included.
Build order (accepted with "accept all"): the core first (changes 1-8, 10, 11 and the data-loss guards from section 8), tested with the user; the finer timing rules only where testing shows a need. Help owner: still open.
