# MPK225 Chords window: design

The window of `MPK225-Chords.exe` (`tools/mpk225_chords_app_win.cpp`) is one hand-drawn pixel canvas,
drawn by `include/ChordsGui.h`. No Windows controls, no system fonts, no images from other products:
every pixel is placed by our own code, from our own font and our own icon grids. The same code draws the
live window, the mockups in `mockups/` and the self-test snapshots, so the mockups are what you get.

## Canvas and grid

- 720 x 536 canvas pixels, 16 colours (indexed). Shown at 1x, 1.5x or 2x (ZOOM button, saved as `zoom=`
  in the settings file; 0 = 1x, 1 = 1.5x, 2 = 2x). Zoom is a plain nearest-neighbour stretch
  (StretchDIBits, COLORONCOLOR); zooms that do not fit the screen's work area are skipped.
- One declared grid (the constants at the top of `include/ChordsGui.h`); `layout()` builds every row from
  it and `controls()` takes each control's box from `layout()`. Rules (TECH-WIKI
  `design/USER_DESIGN_PRIORITIES_ERA_GRID_UX_20261101.md`, section 2): one size per kind of control, text
  exactly centred, every row filled edge to edge with equal gaps, equal margins, no 1 px drift.
- Text is 6n-1 px wide (always odd) and capitals are 7 rows tall, so every box that centres text is odd
  in both directions. The canvas width stays a multiple of 4 (DIB rows).

| Number | Value | Meaning |
|--------|-------|---------|
| kMargin | 8 | Left, right and bottom margin; content runs from x 8 to x 711 (704 wide) |
| kGap | 4 | Between controls side by side, between rows, between tiles |
| kSectionGap | 12 | Before a text label inside a row |
| kLabelGap | 6 | From a text label to its box |
| kCtlH | 15 | Every control's height; capitals at y+4 have 4 px above and 4 below |
| kPitch | 19 | One row of controls to the next |
| kButtonW | 71 | Every push button (THEME LIGHT sets it) |
| kToggleW | 91 | Every check-box button (kept at the width PAD CONTROLS set, so no row moved when it went) |
| kRadioW | 45 | OFF / SMART / FREE (SMART sets it) |
| Tiles | 55 x 52 | Twelve tiles with 4 px gaps fill the 704 px exactly |

Rows, top to bottom (y of the row's top edge):

| y | Row |
|---|-----|
| 0-24 | Title bar: icon, title, then THEME, ZOOM, HIDE flush to the right margin |
| 29 | KEYBOARD IN and SEND TO port pickers |
| 48 | Status line with its lamp |
| 67-137 | Display: big dot-matrix chord name, function, mode, key, ports, PLAYING |
| 142 | OFF / SMART / FREE, KEY, SCALE, KEYS (layout) |
| 161 | COLOUR, RANGE, VOICING, FAMILY, SNAP TO KEY |
| 180 | Caption line |
| 199 | Twelve note tiles |
| 255 | List title |
| 274 | Chord list, 704 x 160: 14 rows of 11 px, 10 px scroll bar on the right |
| 438 | RESET NOTE, RESET ALL, PANIC, SHORTCUT (one push-button width), LEAD TO picker to the right margin |
| 457 | KNOB box, LEARN, CLEAR, BASS, LATCH, STRUM |
| 476 | PRESET picker, NAME field, SAVE / OVERWRITE, DELETE / CONFIRM |
| 495-519 | Last event line, focus help line, legend (12 px pitch); bottom margin 8 |

- Each row is justified: the first box sits on the left margin, the last on the right margin, gaps are
  kGap between boxes and kSectionGap before a label; pickers, the NAME field and the knob box share the
  spare width (the last ones take any odd pixel). Shared edges: RANGE ends where SCALE starts, FAMILY
  and LATCH end together, SNAP TO KEY and STRUM share one column, and SNAP TO KEY, LEAD TO and STRUM all
  end on the right margin; SAVE sits under ZOOM and DELETE under HIDE. Neighbouring rows' box edges either
  line up or are at least kGap apart.
- The tools row is four push buttons of one width, flush from the left margin, then LEAD TO, whose picker
  takes the rest of the row. PAD CONTROLS used to end this row; it was removed (pads always pass straight
  through), and the picker grew to fill its place. Tab order is the `Ctl` enum order.
- Arrow keys prefer a control level with the current one (no sideways gap) over one that is not; ties go
  to the closer centre, then to tab order. So Left from LEAD TO goes to SHORTCUT; LEAD TO ends its row, so
  Right from it goes to LATCH just below (the nearest control whose centre is further right).
- Labels inside buttons, radios (lamp + label) and toggles (check box + label) are centred as a group.
- Exceptions, each marked "Exception:" in the code: the title-bar buttons (odd 15 px in the 24 px bar,
  4 px above and 5 below); the check mark inside the 9 x 9 box (1 px above, 2 below: the mark has an even height);
  tile names of 9 letters squeezed to fit 55 px; and 1.5x zoom, where nearest-neighbour rounding moves
  odd edges by up to 1 px.
- `tests/test_chords_gui.cpp` checks all of this at 1x and 2x (`checkGrid`) and checks by pixels that every
  enabled button's text and marks are centred inside its bevel (`testCentred`).

- Buttons are 1 px LINE outline with a 1 px bevel (FACE_HI top-left, FACE_LO bottom-right; swapped when
  pressed). Disabled controls are a FACE/BG checker dither. Radios show a 5 x 5 lamp, toggles a 9 x 9 check box.
- Keyboard focus is a marching 2-on/2-off ACCENT/LINE rectangle 2 px outside the control, always drawn,
  and the line "FOCUS: ..." at the bottom says what the focused control does.

## Palettes

Each theme has exactly 16 colours; every pixel of a theme uses only that theme's 16
(`tools/chords_gui/check_palette.js` enforces it on the mockups and on the app's snapshots).

| # | Role | Dark | Light | Used for |
|---|------|------|-------|----------|
| 0 | LINE | `#000000` | `#141414` | outlines |
| 1 | BG | `#101215` | `#9c988c` | window background |
| 2 | FACE | `#1f2227` | `#c9c4b6` | button faces, panels |
| 3 | FACE_HI | `#3a3f47` | `#eae6da` | bevel light edge |
| 4 | FACE_LO | `#0a0b0d` | `#7a766a` | bevel dark edge |
| 5 | TEXT | `#c4c8ce` | `#18181a` | labels |
| 6 | TEXT_DIM | `#6e747c` | `#5e5a50` | hints, disabled text |
| 7 | HEAD | `#5c1812` | `#24306a` | title bar, list group headers |
| 8 | HEAD_TEXT | `#f0ece4` | `#f2eee2` | text on HEAD |
| 9 | DISP_BG | `#050807` | `#a8b86a` | display background |
| 10 | DISP_OFF | `#102620` | `#98a85e` | unlit display dots |
| 11 | DISP_MID | `#2f9c84` | `#4a5628` | dim display text |
| 12 | DISP_ON | `#72f2d2` | `#1c2410` | lit display text |
| 13 | ACCENT | `#f0a032` | `#c8501a` | focus, selection, current chord |
| 14 | OK | `#58d068` | `#2e8a3a` | status LED: running |
| 15 | ERR | `#ff4a36` | `#b82418` | status LED: problem |

Dark is a graphite panel with an oxblood title bar and a teal vacuum-fluorescent display. Light is a
warm grey panel with a navy title bar and a green reflective LCD. The Windows title bar follows the theme
(DWM dark-mode attribute). First run follows Windows' own app theme (`AppsUseLightTheme`); after the user
switches, the choice is saved as `theme=dark|light`.

## Type

- One font, `font/mpk-5x9.txt`: 5 x 9 glyphs on a 6 px advance (7 rows above the baseline, 2 below),
  codes 32-126 plus five app glyphs (127 degree, 128 half-diminished o-slash, 129/130 triangles,
  131 check). Drawn by hand for this project on 2026-11-21, not derived from any other font; licence: the
  project's own. `tools/chords_gui/gen_font.js` turns it into `include/ChordsGuiFont.h`.
- Big display text reuses the same glyphs as a dot matrix: each font pixel becomes a 2 x 3 dot on a 3 x 4
  pitch (18 px per character, 36 px tall), and unlit dots are drawn in DISP_OFF like a real tube.

## Icon

No letters: the mode is the shape. The icon is a stylized chord glyph, noteheads stacked on one stem in a
display-coloured frame. SMART = a triad on one stem plus a sparkle at top left (the app icon), FREE = the
same triad without the sparkle, OFF = a single dim note on its stem.
Hand-drawn grids at 16, 24 and 32 px in `icon/icon-<mode>-<size>.txt`; `tools/chords_gui/gen_icon.js`
builds the PNGs in `icon/png/`, one .ico per mode in `tools/chords_gui/` (16, 24, 32, 48, 256 px) and
`include/ChordsGuiIcon.h` (the logo in the title bar). `tools/chords_gui/mpk225-chords.rc` puts them in
the exe as icons 1 (SMART), 2 (OFF), 3 (FREE); the tray swaps between them with the mode, the window,
taskbar and desktop shortcut use icon 1.

## Controls

| Control | What it does |
|---------|--------------|
| Logo, THEME | Switch between the dark and the light theme |
| ZOOM | Window size: 1x, 1.5x or 2x |
| HIDE | Hide to the tray; the chords keep running |
| KEYBOARD IN | The keyboard to read (MIDI input) |
| SEND TO | Where chords go: the loopMIDI port your music program reads (never offers the MPK225 itself) |
| OFF | Every key and control passes through unchanged |
| SMART | Each note plays a chord that fits the key and scale |
| FREE | Every key plays the same chord shape on its own note |
| KEY | Home note of the key |
| SCALE | Scale the SMART chords come from |
| KEYS | Every key plays its own note, or the white keys play the scale |
| COLOUR | How rich SMART chords are: triads, 7ths, 9ths or lush (SMART only) |
| RANGE | Which chords SMART offers: in key, with spice, or anything (SMART only) |
| VOICING | How the chord notes are spread |
| FAMILY | FREE: the family of chord shapes |
| SNAP TO KEY | FREE: move notes outside the key onto the nearest key note |
| Note tiles | Show each note's chord and function; click or Enter to list its chords below |
| Chord list | Chords for the chosen note, grouped; Up/Down to move, Enter or click to choose |
| RESET NOTE | The chosen note plays its default chord again |
| RESET ALL | Every note plays its default chord again |
| PANIC | Stop every sounding note |
| SHORTCUT | Make a desktop shortcut to this app |
| LEAD TO | SMART: add chords that lead into this chord of the key to each note's list |
| Knob box | Which knob is the chord knob: "K5: turn it once to learn", "K5 (CC 16, ch 1)", "CC 20 ch 2" or "None" |
| LEARN | Press, then turn any knob: that knob steps the last note's chord (Esc cancels) |
| CLEAR | No chord knob: every knob goes to your music program |
| BASS | Add the root an octave below |
| LATCH | Chords keep sounding after you let go, until the next one |
| STRUM | Play chord notes one after another, low to high |
| PRESET | Load a saved preset (the list of files in the presets folder) |
| NAME | Type a preset name; Enter saves |
| SAVE / OVERWRITE | Save under the typed name; reads OVERWRITE when that name is already saved, and only then replaces it |
| DELETE / CONFIRM | Delete the preset of the typed name: the first press turns it into CONFIRM, the second deletes; any other button cancels |

Keyboard: Tab / Shift+Tab move through every control, arrows move to the nearest control in that
direction (Up/Down move inside the list when it has focus), PgUp/PgDn/Home/End page the list,
Enter or Space presses. Mouse wheel scrolls the list or steps a picker (not KEYBOARD IN, SEND TO or PRESET).
In the NAME field, keys type the name (letters, digits, spaces and most punctuation; not `< > : " / \ | ? *`),
Backspace deletes, Space types a space and Enter saves.

The NAME field is the one edit box: an inset box like the knob box, the name's last characters always
visible, an ACCENT caret when focused, and a TEXT_DIM placeholder "type a name" when empty.

## Chord knob

The chord knob is never guessed. On a fresh start it waits for K5: the first knob CC that is not one of
the stock K1-K4 CCs (7, 8, 14, 15 on channel 1) or a standard controller (bank, mod wheel, breath, volume, pan, expression, sustain and the other pedals, data entry, RPN/NRPN, channel mode) is taken as K5. LEARN takes the next knob
of any kind. The learned channel and CC are saved in the settings file. That one learning move still
passes through to your music program; after it, the chord knob no longer reaches it.

## Presets

A preset is the chord setup in the settings file's own lines, saved as `presets\<name>.ini` next to the
settings file (`include/ChordPresets.h`): key, scale, colour, range, voicing, LEAD TO, mode, family and
shape, snap, keys layout, bass, latch, strum, every note's chosen chord. Not the chord knob or the pads, which belong to the keyboard. Left out on purpose: the MIDI ports and OFF (a preset never changes where notes come
from or go to, and never switches the chords on or off) and the window lines (theme, zoom). Names are
made file-safe (forbidden characters dropped, spaces and trailing dots trimmed, at most 32 characters,
Windows device names such as CON or NUL refused). Loading first releases every sounding and latched
note on the window thread, so nothing hangs. The settings file remembers the last preset as
`preset=<name>`; it is shown again at start if the file still exists.

## Checking

- `MPK225-Chords.exe --selftest --snapshot DIR` writes every mockup plus `chords-live-dark.png` and
  `chords-live-light.png` (the real window after the self-test's steps) into DIR.
- `node tools/chords_gui/check_palette.js DIR` checks each file against its theme's 16 colours.
- `tests/test_chords_gui.cpp` tests the drawing, layout, focus order, list, settings lines and knob learn
  without Windows.
