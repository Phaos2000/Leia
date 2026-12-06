# 15 - pad-strip: the play pad and the play-anywhere strip

Sources: include\PlayPadGui.h, pad-playing/behind/off-dark.png, include\QwertyKeys.h, tools\leia_app_win.cpp:114-115, docs\QWERTY_MODE_DESIGN.md.

## 1. Findings, ranked

1. **BLOCKS - typing dies in every program and nothing says why.** Ways a new user gets there: Leia starts with Windows while the Scroll Lock lamp is already on; the strip is hidden; the tray icon sits in the Windows 10 overflow (the default for new icons); most laptops have no Scroll Lock key or lamp. Fix: Leia never turns play anywhere on at start; if the lamp is on at start, Leia puts it out. The strip shows by default whenever play anywhere is on. Hiding it is opt-in (MENU > TOOLS > SHOW STRIP), and while it is hidden each toggle flashes the strip for 2 s with ON or OFF.
2. **BLOCKS - shortcuts in the music program.** If Ctrl+Z, Ctrl+S, Alt+F or Win+D are taken, the user cannot undo or save in the sequencer. Fix: a note key held with Ctrl, Alt or Win passes through untouched (AltGr is Ctrl+Alt, so it passes too). Only plain keys and Shift (accent) play notes.
3. **BLOCKS - the strip must never take focus.** The pad window today is `WS_EX_TOPMOST | WS_EX_TOOLWINDOW` (leia_app_win.cpp:115) and takes focus when clicked. That is the owner's complaint itself. Fix: give the strip `WS_EX_NOACTIVATE` and answer `WM_MOUSEACTIVATE` with `MA_NOACTIVATE`, as the pop-up menus already do (:1810, :1860). A click on OCTAVE + leaves the sequencer in front.
4. **CONFUSES - "the two note rows" are four rows of keys.** The keys taken are Z to /, S D G H J L ;, Q to ], and 2 3 5 6 7 9 0 =. So 1, 4 and 8 still type but 2, 3 and 5 do not. Typing a tempo of 120 gives "1". Fix: the first-use lines below name every key; the HELP window shows the pad's key picture.
5. **CONFUSES - two switches for one idea.** The pad has PLAY KEYS (works only while the pad is in front) and the new mode adds PLAY ANYWHERE. A new user cannot tell them apart, and PLAY KEYS off does nothing that closing the pad does not. Fix: remove PLAY KEYS. Pad row 0 becomes [PLAY ANYWHERE, 2 columns][OCTAVE -][OCTAVE +], which is exactly the strip's left part (section 2).
6. **CONFUSES - Scroll Lock is offered as a panic key** (QwertyKeys.h:63, `keyspanic2=scrolllock`, used in self-test step 33 at leia_app_win.cpp:4695). One press would then stop all notes and also toggle the mode. Fix: the key that switches play anywhere is never offered as a panic key; the settings reader drops it with a status-line note. Also: Insert is both STORE and a panic choice.
7. **CONFUSES - the pad's "behind" text sends the user the wrong way.** "ANOTHER WINDOW HAS THE KEYBOARD: CLICK THE PAD" (PlayPadGui.h:172) appears at the very moment the user wants the sequencer in front. Fix: "BEHIND ANOTHER WINDOW. SCROLL LOCK PLAYS ANYWHERE" (49 characters, fits the 56 the display holds).
8. **CONFUSES - Leia's own keys while play anywhere is on.** Top-row 1-8 play saved cells in the main window, but 2 3 5 6 7 are now notes, so 1, 4 and 8 pick cells and the rest play notes. Fix: with play anywhere on, only the number pad picks saved cells, as on the pad already. Typing in Leia's NAME field: while a Leia text field has focus, keys type and the strip readout says "TYPING IN LEIA".
9. **CONFUSES - no panic key while playing anywhere** (Pause and Esc belong to the front program). Fix: turning off, by key or by click, sends note-off for every note the PC keys hold. Say so in HELP.
10. **POLISH.** The pad help is in lower case ("chord select", PlayPadGui.h:144-149), against the all-capitals rule. The chord-name upper-casing bug (B11) must not reach the strip readout. A KVM switch's double press of Scroll Lock toggles twice: ignore a second press within 300 ms. Ignore auto-repeat in the hook.

## 2. The strip (the main window's lower panel is unchanged by this angle)

**What it is:** the pad's top row, kept when the pad shrinks. It is one window, at one remembered place (`padwindow=x,y`). The PLAY ANYWHERE cell has the same screen spot on the pad and on the strip, so clicking it toggles back and forth without moving the mouse.

**Grid:** the pad's own column unit (3 key pitches: 86 px at 1X), one control row, the pad's margins. There is no Windows title bar (one would be taller than the strip): a 1 px LINE frame, drawn in ACCENT while on. The readout is the drag handle.

| col | 1X x | contents |
|---|---|---|
| 0-1 | 8, 176 wide | toggle **PLAY ANYWHERE**, lamp lit (on) |
| 2 | 188 | **OCTAVE -** |
| 3 | 278 | **OCTAVE +** |
| 4-5 | 368, 176 wide | display-style readout: `Z = C3` in DISP_MID, then the last chord in DISP_ON, name exactly as the main window shows it (`Am7`, not `AM7`); `--` before any note |

**Size:** 1X 552 x 31; 1.2X 664 x 38 (key 32, gap 4, column 104, margin 10); 1.5X 812 x 49. It follows the chosen size, like the pad.

**First use only:** two text lines on the 12 px foot pitch under the row (1X height 58), in TEXT and TEXT_DIM. They stay until the user first turns it off; Leia then saves `anywhereseen=on`.
- `Z TO /, S D G H J L ;, Q TO ], 2 3 5 6 7 9 0 = NOW PLAY NOTES IN EVERY PROGRAM.`
- `THEY DO NOT TYPE UNTIL SCROLL LOCK OR A CLICK ON PLAY ANYWHERE. CTRL AND ALT STILL WORK.`

(With another arming key chosen, its name replaces SCROLL LOCK.)

**On/off:** the strip exists only while play anywhere is on, so the rule for a new user is: if you see the strip, the letters play notes. Off: the strip goes and the pad grows back if it was open; if not, nothing is left on screen. The tray icon changes and the lamp goes out. Mouse ways in: MENU > TOOLS > PLAY ANYWHERE and the tray menu, both ticked while on. The main window status line says `PLAY ANYWHERE ON: NOTE KEYS PLAY IN EVERY PROGRAM (SCROLL LOCK: OFF)`.

**Where:** the pad's place. If the pad has never been placed: under the main window as today, or, with the main window in the tray, the bottom right of the work area, 1 margin in from the edges, beside the tray icon that shows the same state.

**Row count:** this angle adds no row to the main window and removes none. It does take the 298 px pad out of the way while playing, which also takes away most of the pad-over-drawer collision (DRAWER_REVIEW item 12).

## 3. Remove or hide

- **PLAY KEYS** toggle on the pad: replaced by PLAY ANYWHERE (finding 5).
- **Pad key help in strip form:** none. Up/Down, Enter, Insert and PgUp work only while a Leia window is in front, so listing them on the strip would be false.
- **Scroll Lock and the arming key** in the panic-key list (finding 6).
