# 04 keyboard-access: keyboard-only use and accessibility

Read-only review of the code: `include\ChordsGui.h` and `tools\leia_app_win.cpp`, plus the mockups. Nothing was run.

## 1. Findings, most serious first

**F1 BLOCKS: greyed controls cannot be reached or explained.** `canFocus()` (ChordsGui.h:1466) needs `enabled`, so Tab and the arrow keys skip every greyed control. A click on one returns before focus is set (leia_app_win.cpp:2733), and nothing updates on hover (there is no hover code). The FOCUS line is the only place a control is explained, so a greyed control can never be explained to anyone. At first start that covers PIN LAST, UNDO PIN, CLEAR PINS, all six last-chord cells, SAVE, DELETE, STORE, the eight saved cells and the six WHAT FITS NEXT cells: most of the lower panel the owner calls "not clear". **Fix:** make greyed controls focusable (Enter does nothing on them). The help line should start with the reason it is greyed: "SAVE: TYPE A NAME FIRST", "STORE: PLAY A CHORD FIRST", "PIN LAST: PLAY A CHORD FIRST". The help line should also follow the mouse pointer.

**F2 BLOCKS: when a control greys out, focus jumps and the next Enter does something else.** leia_app_win.cpp:1191 moves the focus forward when the focused control becomes greyed. Some examples:
- UNDO LIST pressed until there is nothing left to undo: focus moves to REDO LIST, so the next Enter redoes.
- DELETE, then CONFIRM: focus moves to the SAVED LIST header, so the next Enter shuts the list and the window shrinks.
- CLEAR PINS, then CONFIRM: focus moves to the first last-chord cell, so the next Enter pins that chord again.

**Fix:** with F1's fix in place, focus stays on the control that greyed out.

**F3 BLOCKS for screen-reader users: nothing can be read.** There is no `WM_GETOBJECT` or `NotifyWinEvent` anywhere, and the whole window is one bitmap, so Narrator or NVDA reads only "Leia". **Fix:** add a minimal accessibility object (the standard Windows MSAA interface, IAccessible) for the client area. Its focused child gives "<name>: <value>, <on/off/greyed>. <help>". Send focus and name-change events whenever focus, a value or the status line changes.

**F4 CONFUSES: the status line promises the Insert key, but the main window ignores it.** The message at leia_app_win.cpp:2408 says "Insert (STORE) ... still work". `onKey` (2815-2900) has no `VK_INSERT`. Insert only works on the play pad (the test at 4636). Test 34 calls `act(C_STORE)` directly, so the missing key went unnoticed. **Fix:** handle Insert in `onKey`, or take it out of the message.

**F5 CONFUSES: Ctrl+Z and Ctrl+Y always undo the saved list.** This holds wherever the focus is, and even while the list is shut (2826). Someone who has just pinned a chord, loaded a preset or changed KEY presses Ctrl+Z and silently loses a saved chord they cannot see. **Fix:** Ctrl+Z and Ctrl+Y act only while focus is in the saved-list group (or on the pad). Anywhere else, the status line says "CTRL+Z UNDOES THE SAVED LIST: MOVE THERE FIRST".

**F6 CONFUSES: the same keys mean different things in different places.**
- In the main window, digits 1-8 play saved chords. On the pad, 2, 3, 5, 6 and 7 are notes (QwertyKeys.h:53).
- Under the agreed play-anywhere rule the note rows are taken in every window, so "press key 3" (help text at ChordsGui.h:1047-1054) becomes wrong.
- Arrows and Enter move and press in the main window, but step CHORD SELECT and pin on the pad.
- Escape ends all notes on the pad, but does nothing in the main window unless a pedal or knob is being learned (2880).

**Fix:**
- Number pad 1-8 plays saved chords everywhere; digits do so only while play-anywhere is off. The help text then says "NUMBER PAD 3".
- Escape in the main window cancels CONFIRM, learning, and typing a name.
- Laptops often have no Scroll Lock or Pause key, so play-anywhere also needs a MENU item and a tray menu item.
- Insert is the modifier key for Narrator, NVDA and JAWS. Offer a second STORE key, for example Ctrl+Enter.

**F7 CONFUSES: too many Tab stops and no way to jump between groups.** There are about 73 Tab stops; the 12 tiles alone are 12. From the starting focus (SMART), SAVED LIST is 31 Tabs away. The Down arrow stops at the chord list, because Up and Down move inside it (2885), so a keyboard user cannot get past the list with arrows. **Fix:** Tab moves from group to group and the arrow keys move inside a group (tiles, last chords, saved cells, what fits next, each button row). Down from the bottom row of the chord list leaves the list. That makes about 22 Tab stops.

**F8 CONFUSES: the focus ring is weak, and amber means two things.** `drawFocus` (1366) draws a 1 px ring of 2 px dashes alternating between ACCENT and LINE.
- Dark theme: the LINE dashes (000000) on FACE (1f2227) have a contrast of 1.3:1, so they are invisible and only the amber dashes show.
- Light theme: ACCENT (b44817) on FACE (c9c4b6) is 3.1:1, just over the usual 3:1 minimum.
- Amber already means "on": lit squares, CONFIRM, the learning lamp, pins and the corners of the tile that is playing. A focused tile that is also playing shows two amber frames.

**Fix:** a solid 2 px ring in TEXT colour (11.5:1 dark, 10.2:1 light). It fits in the 4 px gap between boxes, and it leaves amber for "on" only.

**F9 POLISH: the help text is small and dim.**
- The 1X font has 7 px capitals; the standard Windows font has about 9. 1X is the only size a 1024 x 768 screen gets.
- The FOCUS line, the only explanation, is drawn in TEXT_DIM, and a help line of 109 characters is cut at 107 (memory-dark mockup).
- `SetProcessDPIAware` (5105) ignores the Windows text-scaling setting.
- Both themes pass the usual 4.5:1 minimum for text: TEXT_DIM is 7.0:1 dark and 5.7:1 light.

**Fix:** draw the help line in TEXT. On first start (with no size saved yet), pick a size from the Windows scaling setting.

**F10 POLISH: the status lamp is told only by colour.** Green against red (1390) is hard for red-green colour-blind users. **Fix:** add the check mark or X glyph the display already uses for IN and OUT.

**F11 POLISH: the help for saved cells names only the mouse.** It says "Right-click to ..." and never mentions the menu key, Shift+F10, Delete or Ctrl+Left/Right. **Fix:** see the HELP line in section 2, which describes the keys for whatever is focused.

## 2. Proposed lower panel (rows are also Tab groups)

| # | Row | Contents |
|---|-----|----------|
| 1 | Notes | RESET NOTE, RESET ALL, PANIC (one group) / PIN LAST, UNDO PIN, CLEAR PINS (second group) |
| 2 | Last chords | the six cells. The caption row is removed: an empty first cell reads "PLAY A CHORD". The help line says "LAST CHORDS: ENTER PINS OR UNPINS". The pinned keys already show as squares on the tiles, and the full list goes on the help line. |
| 3 | Presets | PRESET, NAME, SAVE AS PRESET, DELETE PRESET |
| 4 | Saved list header | SAVED LIST header, PREVIOUS, NEXT, UNDO LIST, REDO LIST |
| 5 | Saved cells (open only) | <, eight cells, >, STORE |
| 6 | What fits next (open only) | six cells |
| foot | three lines | LAST; ABOUT (was FOCUS: follows the mouse pointer, otherwise the focus); KEYS (was HELP: the keys for the focused group, for example "SAVED CELL: HOLD ENTER = PLAY, DELETE = REMOVE, CTRL+ARROWS = MOVE, MENU KEY = MORE") |

The pedal-or-knob row moves to MENU > PEDAL OR KNOB, a Leia-drawn panel with the same picker, readout, LEARN and CLEAR. From MENU it is one Tab and an Enter away, instead of about 26 Tabs today.

Today there are 8 rows (open), counting the caption row; this proposal has 6, so it **saves two rows**.

## 3. Remove or hide

- The last-chords caption row ("LAST CHORDS, NEWEST LEFT..."): its job moves to the empty cell text and the help line.
- The fixed HELP sentence about the tray icon: it never changes and teaches nothing about keys. The tray-icon explanation belongs in the HELP window.
- The pedal-or-knob row: it is set once, then only gets in the way; it goes into MENU.
