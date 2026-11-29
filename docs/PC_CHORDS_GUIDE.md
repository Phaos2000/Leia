# Leia: chords on the PC (any music program; Renoise as the example)

This is the recommended way to play SMART and FREE chords from your MIDI keyboard. The keyboard keeps its own firmware. A small Windows program, **Leia** (`Leia.exe`), reads the keyboard, turns keys into chords and sends the result to a virtual MIDI port. Your music program listens to that port instead of the keyboard. Nothing in the app is specific to Renoise: any DAW that can take MIDI input from loopMIDI works. The setup steps below use Renoise as the example. No plugin and no firmware change are needed. Work on replacement firmware is paused.

![Leia window](images/leia-app.png)

## How it fits together

```
Keyboard (USB)  ->  Leia  ->  Leia port (or loopMIDI Port)  ->  your music program
               reads only    virtual cable                    MIDI input
```

- The program only **reads** the keyboard. With the tick box **NEVER SEND TO THE INPUT KEYBOARD** ticked (the default, saved as `protectinput=on` in the settings file) it refuses any output that has the same name as the chosen input (an "N- " prefix and upper or lower case do not matter), so chords can never go back into the keyboard they came from. Untick it only if you really want that. A missing or unreadable `protectinput` line means ticked.
- **First start:** with no saved choice Leia takes the first MIDI input that is not loopMIDI, not the Leia port and not the chosen output. The Leia input is never offered in KEYBOARD IN and never opened as the keyboard (it carries Leia's own chords; reading it back would loop), even if a settings file names it. If there is none the window says "No input chosen: pick a keyboard in KEYBOARD IN".
- A Windows (WinMM) MIDI input can be opened by **one program at a time**. If Renoise also has the keyboard selected, whichever program opens it second gets "already allocated" (`MMSYSERR_ALLOCATED` in the `midiInOpen` documentation, [Microsoft](https://learn.microsoft.com/en-us/windows/win32/api/mmeapi/nf-mmeapi-midiinopen)). That is why Renoise must use the virtual port and not the keyboard. The status line in the app says so in red when this happens.

## The virtual port: the Leia port when installed, otherwise loopMIDI

Leia sends to the output named **Leia** when the Leia MIDI driver is installed (see `D:\000 software projects\MPK225 OpenKlave\docs\LEIA_MIDI_DRIVER.md`; it is built but not installed on this PC yet), and to `loopMIDI Port` otherwise. It checks at start and whenever ports appear or go, so installing the driver later switches over by itself. A port you pick yourself in **SEND TO** always wins and is remembered (`output=` plus `outputchosen=on` in the settings file); `outputchosen=off` means "follow the default". Settings files from earlier versions that say `output=loopMIDI Port` follow the default; any other saved name counts as your pick.

loopMIDI, the fallback: **loopMIDI** by Tobias Erichsen ([product page](https://www.tobias-erichsen.de/software/loopmidi.html), [Windows 10 notes](https://www.tobias-erichsen.de/category/loopmidi)). It is free, creates any number of named loopback ports, and is already installed and running on this PC with the default port name `loopMIDI Port`.

Considered and not chosen: **LoopBe1** from nerds.de ([product page](https://www.nerds.de/en/loopbe1.html)). It gives a single fixed port and is free for private use only; its feedback detection can mute the port. loopMIDI's named ports are easier to recognise.

Both are virtual MIDI drivers; nothing new needs installing here because loopMIDI is already present.

## Setup, once

1. With the Leia port installed, nothing to do here. Otherwise start loopMIDI and keep the port `loopMIDI Port` (loopMIDI can start with Windows from its tray menu). Below, read `Leia` for `loopMIDI Port` when the Leia port is installed.
2. Copy `Leia.exe` anywhere (it is built into `D:\000 software projects\MPK225 OpenKlave\local-test\`). Run it. To start it with Windows, put a shortcut in the Startup folder (Win+R, `shell:startup`) and add `--tray` to the shortcut's target so it starts hidden.
3. In Renoise: **Edit > Preferences > MIDI**, group **MIDI Master Keyboard/Mapping**: set **In Device A** to `loopMIDI Port` and set any slot that names the keyboard to none ([Renoise manual, Preferences](https://tutorials.renoise.com/wiki/Preferences)). If you use the keyboard as MIDI clock source under **MIDI Clock Slave > In-Device**, choose `loopMIDI Port` there too: clock and transport pass through.
4. The app's status line turns green: `Running: <your keyboard> -> chords -> Leia` (or `-> loopMIDI Port`).

## Everyday use

- **OFF / SMART / FREE** at the top, or right-click the tray icon. The tray icon shows the mode by its shape, with no letters: a three-note chord with a sparkle for SMART, the plain chord for FREE, a single note for OFF.
- **Key** and **Scale** are in the window and in the tray menu.
- **Middle C name** (tray menu only): what MIDI note 60 is called in every note name the app shows (the notes under the chord list, the LAST line): **C3**, **C4** (the default) or **C5**. Renoise calls note 60 C5, so Renoise users will likely want **C5**. It only changes the names shown, never the notes sent. Saved in the settings file as `middlec=3`, `4` or `5` (anything else reads as 4); presets do not keep it.
- **MENU** (top right) opens three groups. **VIEW**: **DARK** or **LIGHT** (a click on the logo switches too; the first run follows Windows' own light/dark app setting), then the window sizes 1X, 1.2X, 1.5X, 2X, 3X and 4X: the current size is lit and sizes too big for the screen are greyed. **TOOLS**: **PLAY PAD** (see "Playing from the PC keyboard" below). **APP**: two tick options, **REMEMBER SETTINGS** and **STAY IN TRAY**. Every size is sharp, never stretched or blurred: 1.2X and 1.5X are drawn at their own size, and 2X to 4X show each pixel as a block. Dragging the window's left, right or bottom edge does the same: the window snaps to the nearest size that fits. The first run opens at the biggest size that fits the screen. Theme and size are saved.
- Everything works from the keyboard: Tab / Shift+Tab move through the controls, arrows move to the nearest one, Up/Down move inside the chord list, Enter or Space presses. The dotted orange frame shows where you are, and the bottom line says what that control does.
- MENU, PRESET and the tray menu are drawn by Leia in its own colours and font. Inside one: arrows move, Enter or Space picks, Esc closes; in PRESET, Right (or hovering) opens a group and Left goes back. A click outside closes the menu. A setting (the theme, a size, the two MENU options; MODE, KEY, SCALE or MIDDLE C NAME in the tray menu) applies at once and the menu stays open so you can change more; PLAY PAD, PANIC, SHOW WINDOW, QUIT and a preset close it.
- Minimise keeps chords running in the tray. Left-click the tray icon to show or hide the window. Closing the window (X) quits and saves, unless MENU > **STAY IN TRAY** is ticked: then X hides the window to the tray like minimise, and the tray menu's **QUIT** quits.
- MENU > **REMEMBER SETTINGS** (ticked by default) loads your settings at start and saves them as you go. Untick it to start from the defaults every time; nothing but the two MENU options is written to the settings file then, so the file keeps what it had when you unticked it. Both options are saved (`remember=on|off`, `trayclose=on|off`).
- Settings are saved automatically to `leia.ini` next to the exe. `--ini PATH` uses another file. If `leia.ini` does not exist but `mpk225-chords-app.ini` (the file of the earlier version, same folder) does, Leia reads it once and saves it as `leia.ini`; the old file stays. The `presets` folder sits next to the settings file under both names, so presets need no move.
- **Presets**, one per song: type a name in **NAME** and press **SAVE** (or Enter). Pick one from **PRESET** to load it. A preset keeps the whole chord setup: key, scale, colour, range, voicing, LEAD TO, SMART or FREE, family and shape, keys layout, bass, latch, strum, every note's chosen chord. It does not keep CHORD SELECT, KEEP LAST, UNDO PIN, the pins or the pads, which belong to the keyboard, so loading a preset leaves them as they are (older presets that still list them load fine; those lines are ignored). It does not keep the MIDI ports or OFF either, so loading never changes where notes come from or go to; theme and zoom stay as they are too. When the name is already saved, the button reads **OVERWRITE** and only then replaces it. **DELETE** turns into **CONFIRM**; press it again to delete, or any other button to keep the preset. Loading stops every sounding and latched note first. Presets are plain text files in the `presets` folder next to the settings file (`presets\Ballad in A.ini`); names lose the characters Windows does not allow in file names and are at most 32 characters. The last preset you loaded or saved is shown again next time. With `--no-ini` there are no presets.
- Unplug and replug: the app notices, closes the lost port, and reconnects by name when the keyboard comes back. Same for the Leia or loopMIDI port. Notes that were sounding are released.
- Only one copy runs; starting it again shows the open window.

### SMART

Each key plays one chord that belongs to the key and scale. The 12 tiles show what every note plays now, with its Roman numeral (Imaj7, vi7, V7/V ...). Grey tiles are notes outside the scale; the orange edge marks the home note; `*` marks a chord you chose yourself.

Click a tile, or just play a key, and the list below shows every chord that note can play, grouped:

- **Main**: chords built on that note.
- **Bass**: other chords that keep that note in the bass.
- **Spice**: borrowed, leading and passing chords (V7/x, subV7/x, bVII ...), each with a short note on what it does.
- **Other**: outside the key (only with Range "Anything").

Click a row to make it that note's chord. **RESET NOTE** and **RESET ALL** go back to the defaults. Colour (triads to lush) and Range change what the lists offer; Voicing changes how the notes are spread: Close (packed together), Open, Wide, Smooth (moves as little as possible from the last chord), Drop-2 (the second-highest note dropped an octave, a jazz guitar and piano spread) and Rootless (leaves the root out for a bass player or the BASS switch to supply; it plays 3-5-7-9 or 7-9-3-5, whichever moves less, and uses the 13th in place of the 5th on dominant chords). With Rootless and BASS on, BASS plays the root just under the chord. Drop-2 and Rootless keep 9ths, 11ths and 13ths at least a seventh above the bass so they do not muddy the low end.

**LEAD TO** (in the mode row) aims the lists at one chord of the key. Pick a scale degree, for example vi (Am) in C major, and every note that can lead into it gets a group "Lead to vi (Am): chords that move into it" in its list: the dominant (V7/vi, E7), a richer dominant (V9/vi, or V7b9/vi when the target is minor or diminished), the tritone substitute (subV7/vi, Bb7, which slides down a half step) and the diminished seventh a half step below (vii°7/vi, G#dim7). A note shows a lead chord when it is that chord's root or one of its other notes (then the chord plays with that note in the bass, for example E7/B on B). The purpose column says what it does, for example "pulls into Am". With LEAD TO set to Off (the default) the lists are exactly as before. A key you set to a lead chord plays it only while its target is set; with LEAD TO off that key plays its default again. The settings file keeps it as `target=off` or `target=1` to `target=7`.

### FREE

Every key plays the same chord shape built on its own note: pick a family (Major, Minor, Dominant, Altered, Sus, Dim/Aug, 6ths/add9, Quartal/power) and a shape from the list. **SNAP TO KEY** moves out-of-scale keys to the nearest scale note first.

## What passes through unchanged

Everything except the keys that make chords:

- Pads: notes 36-43 on channel 10 and their channel pressure.
- Knobs K1-K4: CC 7, 8, 14, 15 on channel 1.
- Pitch bend, mod wheel, sustain pedal, all other CCs, program changes.
- MIDI clock, start, stop, continue, and transport messages.
- SysEx, as whole messages, from any input.

## Controls the app can take, only if you ask

Your music program gets every control until you learn one here. The one exception: when the keyboard input is an MPK225, CHORD SELECT takes K5 the first time you turn it.

Pick the job with the **CHORD SELECT**, **KEEP LAST** or **UNDO PIN** radio in the MIDI row; the box next to them shows the control that does it.

- **CHORD SELECT** (K5 on an MPK225, none on other keyboards): changes the last-played note's chord, stepping through its list. Any knob, slider, wheel or pedal can do it. The box shows `K5: turn it once to learn` until you turn K5 once; the app then stores that knob's CC and channel. Stock K1-K4 and standard controllers (mod wheel, sustain, volume ...) are never taken as K5. To use another control, press **LEARN** and move it (`CC 20 ch 2`; Esc or LEARN again cancels). **CLEAR** means none. A switch pedal (only 0 and 127) steps once per press, and an endless (relative) encoder works too. The box shows the last value it sent (`CC 20 CH 2 =100`), so you can see it arrive. In **OFF** the box says `OFF: PASSES`: chords are off, so every control, this one too, goes straight to your music program. The control no longer reaches your music program; the one move that teaches it still passes through. Saved in the settings file, not in presets.
- **KEEP LAST** and **UNDO PIN**: learn a pedal or button for them the same way. A press does what the button of the same name does. These controls never reach your music program, except in OFF.

## Keeping chords you like

- **Trail**: the row under the buttons shows the last six chords you played, newest on the left (the app remembers the last 64 until it closes). Click one, or move to it and press Enter or Space, to **pin** it; nothing plays.
- **Pin**: a pinned key always plays exactly the same notes, in SMART and FREE, whatever you change afterwards (key, scale, voicing, BASS, CHORD SELECT). Its note tile gets a small orange mark and the line above the Trail lists the pinned keys. Click a lit Trail cell to unpin it.
- **KEEP LAST** pins the chord you just played. **UNDO PIN** puts the last chord's key back to what it was before its last pin or unpin (one step). **CLEAR PINS** unpins every key after you press **CONFIRM**.
- Pins are saved in the settings file and come back next time. Presets do not keep them.

## Saved list (chord memory)

The saved list keeps chords in order, for finding a chord, changing the scale to find what fits next, and playing the result back as a melody of chords. It holds up to 9999 items.

- **STORE** (right of the cells) adds the chord you played last to the end of the list, exactly the notes you played. Nothing is stored before you have played something.
- **The cells**: one row of 8 shows eight items at a time; **<** and **>** turn the page (a hatched arrow means there is no page that way). The readout on the left of the row above says where the list stands, for example `ITEM 3 OF 11, PAGE 1 OF 2`, or `MEMORY EMPTY: PLAY, THEN STORE`.
- **Playing an item**: hold a cell with the mouse, or press **1** to **8** on the PC keyboard for the eight cells in view, while the Leia window is in front. The chord sounds while you hold and stops when you let go; a held key does not repeat. The item becomes the current one (lit).
- **NEXT** and **PREVIOUS** play the item after or before the current one, for as long as you hold them, and turn the page when needed. At the ends they wrap round (after the last item comes the first). MENU > MEMORY > **WRAP AT THE ENDS** switches wrapping off, so they stop at the first and last item.
- **Editing**: move to a cell with Tab or the arrow keys, then **Delete** removes the item and **Ctrl+Left** / **Ctrl+Right** move it one place. **UNDO** (Ctrl+Z) and **REDO** (Ctrl+Y) step back and forward through stores, deletes, moves and clears. MENU > MEMORY > **CLEAR LIST** empties the list at once; UNDO brings it back.
- **WHAT FITS NEXT**: the row under the cells shows six chords of the current key and scale that fit after the current item (or after the chord you played last), each as its scale degree and name. Hold one to hear it; it is not stored until you play it and press STORE. Change the key or scale and the row follows, so you can look for a next chord in another scale.
- **Export**: MENU > MEMORY > **EXPORT .MID** writes the list as a MIDI file, one 4/4 bar per item at 120 BPM on channel 1, for dragging into your music program. **EXPORT SHEET** writes a text chord sheet (number, name, notes). Both go to the `exports` folder next to the settings file, named `chord-memory-<date>-<time>`, and never replace an existing file. The status line names the file written.
- The list is saved in the settings file (Remember settings on) and comes back next time: `memitem=` lines, one per item, and `memwrap=on|off`. Presets never keep it, and loading a preset leaves the list alone.

## Playing from the PC keyboard (PLAY PAD)

For when the MIDI keyboard is not at hand, or for sketching: MENU > **PLAY PAD** opens a small window, the play pad. While the pad is the window in front, two rows of the PC keyboard play notes into Leia exactly as MIDI keys would, with the same SMART, FREE or OFF mode, the same chords and pins, out through the same virtual port. Any music program that records from that port records them; nothing here is specific to one program.

- **Keys count only while the pad is in front.** Leia does not listen to the keyboard anywhere else, so typing in your music program or anywhere else is never affected. Click the pad (or Alt+Tab to it) to play; click your music program to use its own keys again. Your music program must keep recording MIDI while it is not the window in front (most do; check its MIDI or recording settings if it does not).
- **Layout**, by key position, so it works with any keyboard language: the lower row **Z X C V B N M , . /** is white keys from C (Z) up to the E above the next C, with **S D G H J L ;** as the black keys above it; the upper row **Q W E R T Y U I O P [ ]** is white keys from the C an octave higher (Q) up to G, with **2 3 5 6 7 9 0 =** as its black keys. The pad shows where each row starts (for example `Z = C3  Q = C4`, named with your Middle C setting).
- **Other keys on the pad:** Up/Down step CHORD SELECT, Left/Right move between the chord list's groups, Enter is KEEP LAST, Backspace is UNDO PIN, numpad -/+ move both rows an octave, Shift plays a key at the accent velocity, Pause (or a second key you set) stops all notes. Alt+F4 closes the pad.
- **PLAY KEYS** on the pad switches the keys off without closing it; **OCTAVE -** and **OCTAVE +** do what numpad -/+ do. Notes end when you let go of the key, when the pad loses focus, when you switch PLAY KEYS off and when you close the pad, so nothing is left hanging.
- **Velocity** is fixed: 100 normally, 127 with Shift. Both can be changed in the settings file.
- The pad follows THEME and ZOOM, stays on top, and opens again at start if it was open when you quit.
- Settings file lines (kept only with Remember settings on, never in presets): `keys=off|pad`, `keyslayout=piano`, `keysoctave=0-8` (3: Z plays MIDI note 48), `keysvelocity=1-127` (100), `keysaccent=1-127` or `off` (127), `keyspanic=` and `keyspanic2=` (pause, scrolllock, escape, insert, delete, home, end, pageup, pagedown or f1-f12; `none` for no second key).

Playing with the music program in front (a system-wide keyboard mode) is designed but not built; see `docs\QWERTY_MODE_DESIGN.md`.

## Troubleshooting

| Status line shows | Do this |
|---|---|
| `<keyboard> not found: plug the keyboard in` | Plug the keyboard in; the app reconnects by itself. |
| `<keyboard> is in use by another program` | In Renoise Preferences > MIDI, remove the keyboard from In Device A-D (and Clock In-Device). Close other MIDI programs. |
| `loopMIDI Port not found: start loopMIDI, or install the Leia port` | Start loopMIDI and make sure the port is named `loopMIDI Port`, install the Leia port, or pick your port in **SEND TO**. |
| `Leia not found: the Leia port is not installed` | You picked `Leia` in **SEND TO** but the driver is missing: install it, or pick another port. |
| `No input chosen: pick a keyboard in KEYBOARD IN` | Pick your keyboard in **KEYBOARD IN**. |
| Notes stuck | Click **Panic** (or the tray menu's **PANIC**). |

## Testing

`Leia.exe --selftest` runs without touching any MIDI device (fake ports only): pass-through, never send to the input keyboard, first input, old settings file, SMART chord, SysEx forwarding, the window (tiles, list, choosing a chord, reset, FREE, OFF), the CHORD SELECT option, tray text, the settings file and presets (in a temporary folder, never your own presets). It prints `PASS` and exits 0. It also tests CHORD SELECT (learn K5, LEARN, CLEAR), KEEP LAST, UNDO PIN, the Trail and pins, the keyboard controls, both themes and the icons, the play pad (keys, focus, Alt, latch, panic, settings), the drawn MENU and PRESET menus (keys, clicks on a cell's last pixel and just past it, a greyed size, a click outside, a PRESET group opening its list), and the saved list (STORE, pages, hold to sound with the mouse and keys 1-8, NEXT and PREVIOUS with and without wrapping, Delete, UNDO and REDO, WHAT FITS NEXT, the settings file, presets that leave the list alone, both exports into a temporary folder, CLEAR LIST). `--selftest --snapshot DIR` also writes every mockup and the live window in both themes into DIR; `node tools\chords_gui\check_palette.js DIR` checks that each picture uses only its theme's 16 colours. CI builds the icons and the app, and runs the self-test with snapshots and the palette check (job `windows-live-bridge`).

Source: `tools\leia_app_win.cpp`, shared logic in `include\PcChordRouter.h` and `include\ChordFunctionLabel.h`, window drawing in `include\ChordsGui.h` and `include\ChordsGuiModel.h`, the pop-up menus in `include\PopupMenuGui.h` (design notes: `design\chords-gui\DESIGN.md`), tests in `tests\test_pc_chord_router.cpp` and `tests\test_chords_gui.cpp`.
