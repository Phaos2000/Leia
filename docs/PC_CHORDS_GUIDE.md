# Leia: chords on the PC, for any music program

This is the recommended way to play SMART and FREE chords from your MIDI keyboard. The keyboard keeps its own firmware. A small Windows program, **Leia** (`Leia.exe`), reads the keyboard, turns keys into chords and sends the result to a virtual MIDI port. Your music program listens to that port instead of the keyboard. Nothing in the app is specific to one music program: any program that can take MIDI input from a virtual port works. No plugin and no firmware change are needed. Work on replacement firmware is paused.

![Leia window, sketch open, 1.2X](images/leia-app.png)

## How it fits together

```
Keyboard (USB)  ->  Leia  ->  Leia port (or loopMIDI Port)  ->  your music program
               reads only    virtual cable                    MIDI input
```

- The program only **reads** the keyboard. With the tick box **NEVER SEND TO THE INPUT KEYBOARD** ticked (the default, saved as `protectinput=on` in the settings file) it refuses any output that has the same name as the chosen input (an "N- " prefix and upper or lower case do not matter), so chords can never go back into the keyboard they came from. Untick it only if you really want that. A missing or unreadable `protectinput` line means ticked.
- **Choosing the keyboard:** until you pick one in **KEYBOARD IN**, Leia picks by itself and shows the name with **(AUTO)**: the first MIDI input that is not loopMIDI, not the Leia port and not the chosen output, and an MPK225 whenever one is plugged in. It keeps picking each time ports appear or go, so plugging your keyboard in later is noticed. Once you pick one it is remembered (`inputchosen=on`). The port Leia sends to, and the Leia input (it carries Leia's own chords; reading it back would loop), are never offered in KEYBOARD IN and never opened as the keyboard, even if a settings file names them. **NONE (PLAY PAD ONLY)**, the last row, is for a PC with no MIDI keyboard: play from the PC keyboard with the play pad.
- A Windows (WinMM) MIDI input can be opened by **one program at a time**. If your music program also has the keyboard selected as an input, whichever program opens it second gets "already allocated" (`MMSYSERR_ALLOCATED` in the `midiInOpen` documentation, [Microsoft](https://learn.microsoft.com/en-us/windows/win32/api/mmeapi/nf-mmeapi-midiinopen)). That is why your music program must use the virtual port and not the keyboard. The status line in the app says so in red when this happens.

## The virtual port: the Leia port when installed, otherwise loopMIDI

Leia sends to the output named **Leia** when the Leia MIDI driver is installed (see `D:\000 software projects\MPK225 OpenKlave\docs\LEIA_MIDI_DRIVER.md`; it is built but not installed on this PC yet), and to `loopMIDI Port` otherwise. It checks at start and whenever ports appear or go, so installing the driver later switches over by itself. A port you pick yourself in **SEND TO** always wins and is remembered (`output=` plus `outputchosen=on` in the settings file); `outputchosen=off` means "follow the default". Settings files from earlier versions that say `output=loopMIDI Port` follow the default; any other saved name counts as your pick.

loopMIDI, the fallback: **loopMIDI** by Tobias Erichsen ([product page](https://www.tobias-erichsen.de/software/loopmidi.html), [Windows 10 notes](https://www.tobias-erichsen.de/category/loopmidi)). It is free, creates any number of named loopback ports, and is already installed and running on this PC with the default port name `loopMIDI Port`.

Considered and not chosen: **LoopBe1** from nerds.de ([product page](https://www.nerds.de/en/loopbe1.html)). It gives a single fixed port and is free for private use only; its feedback detection can mute the port. loopMIDI's named ports are easier to recognise.

Both are virtual MIDI drivers; nothing new needs installing here because loopMIDI is already present.

## Setup, once

1. With the Leia port installed, nothing to do here. Otherwise start loopMIDI and keep the port `loopMIDI Port` (loopMIDI can start with Windows from its tray menu). Below, read `Leia` for `loopMIDI Port` when the Leia port is installed.
2. Copy `Leia.exe` anywhere (it is built into `D:\000 software projects\MPK225 OpenKlave\local-test\`). Run it. To start it with Windows, tick MENU > APP > **START WITH WINDOWS** (it then starts hidden in the tray; untick it to stop).
3. In your music program's MIDI settings: choose `loopMIDI Port` as a MIDI input, and untick the keyboard itself as an input. If you use the keyboard as a MIDI clock source, choose `loopMIDI Port` there too: clock and transport pass through.
4. The app's status line turns green: `Running: <your keyboard> -> chords -> Leia` (or `-> loopMIDI Port`).

## Everyday use

- **OFF / SMART / FREE** at the top, or right-click the tray icon. The tray icon shows the mode by its shape, with no letters: a three-note chord with a sparkle for SMART, the plain chord for FREE, a single note for OFF.
- **Key** and **Scale** are in the window and in the tray menu.
- **Middle C name** (tray menu only): what MIDI note 60 is called in every note name the app shows (the notes under the chord list, the LAST line): **C3**, **C4** (the default) or **C5**. Some programs call note 60 C5; pick the name yours shows. It only changes the names shown, never the notes sent. Saved in the settings file as `middlec=3`, `4` or `5` (anything else reads as 4); presets do not keep it.
- **MENU** (top right) opens six groups, each under its own label and rule:
  - **VIEW**: **DARK** or **LIGHT** (a click on the logo switches too; the first run follows Windows' own light/dark app setting), then the window sizes 1X, 1.2X, 1.5X, 2X, 3X and 4X: the size picked is lit. Every size can be picked: one too big for the screen still opens with the title bar on screen, and the status line says by how many pixels it is too tall or too wide. A size that fits only with the sketch shut shows as 1X while the sketch is open and comes back when it is shut; the size picked is the one saved.
  - **TOOLS**: **PLAY PAD** and **SWITCH KEY** (see "Playing from the PC keyboard" below).
  - **SKETCH**: **WRAP AT THE ENDS**, **CLEAR SKETCH**, **EXPORT SKETCH .MID**, **EXPORT SKETCH SHEET** and **OPEN EXPORTS FOLDER** (see "Sketch" below).
  - **MIDI**: the **KEYBOARD CHANNEL** and **SEND CHANNEL** drop-downs (see "MIDI channels" below).
  - **PEDALS AND KNOBS**: the **CONTROL** drop-down, the **SET TO** readout, **LEARN** and **CLEAR** (see "Controls the app can take, only if you ask" below).
  - **APP**: **REMEMBER SETTINGS**, **X HIDES TO TRAY**, **START WITH WINDOWS** and **QUIT**.

  Every size is sharp, never stretched or blurred: 1.2X and 1.5X are drawn at their own size, and 2X to 4X show each pixel as a block. Dragging the window's left, right or bottom edge does the same: the window snaps to the nearest size that fits. The first run opens at the biggest size that fits the screen. Theme, size and the window's place are saved; a place that is off every screen now comes back on the nearest one.
- Everything works from the keyboard: Tab / Shift+Tab move through the controls, arrows move to the nearest one, Up/Down move inside the chord list, Enter or Space presses. The dotted frame shows where you are, and the bottom line says what that control does. A button that is on is drawn pressed in, with a small lit square before its name.
- MENU, PRESET, the tray menu, the sketch-cell menu and every drop-down list (KEY, SCALE, VOICE and the others, also the ones inside MENU) are drawn by Leia in its own colours and font; none is a Windows menu. A drop-down list opens flush under its box, at least as wide, with the current value lit; a long list scrolls and always stays on the screen. Inside one: arrows move, Page Up/Down and Home/End jump, a typed letter goes to the next row starting with it, Enter or Space picks, Esc closes (the PRESET panel has its own keys, below). A click outside closes the menu. Drop-down values are in capitals; chord names keep their own case (Am7, Cmaj7). A setting (the theme, a size, WRAP AT THE ENDS, a channel, the three APP ticks; MODE, KEY, SCALE or MIDDLE C NAME in the tray menu) applies at once and the menu stays open so you can change more. PLAY PAD, CLEAR SKETCH, OPEN EXPORTS FOLDER, QUIT, ALL NOTES OFF, SHOW WINDOW close it; the two EXPORT cells open the export panel in its place.
- Minimise keeps chords running in the tray. Left-click the tray icon to show or hide the window. Closing the window (X) quits and saves, unless MENU > APP > **X HIDES TO TRAY** is ticked: then X hides the window to the tray like minimise, and **QUIT** (in MENU > APP or the tray menu) quits. When Windows shows no tray icon, X always quits, so the app can never be left running out of reach.
- MENU > APP > **REMEMBER SETTINGS** (ticked by default) loads your settings at start and saves them as you go. Untick it to start from the defaults every time; then only the APP ticks and the sketch are written to the settings file, so every other line keeps what it had when you unticked it. The sketch is your work, not a setting, so it is always kept. The options are saved as `remember=on|off` and `trayclose=on|off`. START WITH WINDOWS is the per-user startup entry itself (written only when you tick it, removed when you untick it), not a line in the file.
- Settings are saved automatically to `leia.ini` next to the exe, through a temporary file that replaces the old one only when it is complete, so a crash or a full disk never leaves it half written. If saving fails, the status line says so once. `--ini PATH` uses another file. If `leia.ini` does not exist but `mpk225-chords-app.ini` (the file of the earlier version, same folder) does, Leia reads it once and saves it as `leia.ini`; the old file stays. The `presets` folder sits next to the settings file under both names, so presets need no move. Folders with letters outside English (for example `Zoë`) work.
- **Presets**, one per song. **PRESET: <NAME>** in the title bar opens the preset panel, hanging from the title bar's bottom line in MENU's place and always the same size:
  - At the top, two rows of two: **NAME** | **SAVE PRESET**, then **UNDO PRESET LOAD** | **DELETE PRESET**.
  - Under them, at the left, **GROUPS**: **USER** (your saved presets) and the 17 built-in groups (JAZZ, GOSPEL, SAD and so on), each with its number of presets at the right. This list never scrolls. Hovering only lights a group; a click (or Enter or Right) chooses it.
  - At the right, **PRESETS IN <GROUP>**: the chosen group's presets as one list, with dim rule rows naming the sub-types (MAJOR, DORIAN, LEAD-INS ...) in the big groups. It scrolls with the mouse wheel (three rows a notch), its scroll bar, Page Up / Page Down and Home / End; a typed letter goes to the next preset starting with it. An empty USER says `NO SAVED PRESETS YET`.
  - It opens on the loaded preset's group with that preset lit and in view. The bottom line describes the preset under the cursor and names it in full.
  - **A click on a preset loads it, and the panel stays open**, so you can try one after another. **Enter** on a preset loads it and closes the panel. Esc, a click on PRESET or a click outside closes it. Left goes from the presets back to the groups; Up from the first group goes to the four buttons.

  Click **NAME** and type a name, then press **SAVE PRESET** (or Enter). SAVE PRESET opens two choices: **With KEY** (the preset always plays in the key it was saved in) or **Without KEY** (it plays in whatever KEY is set when you load it); the preset remembers which, and Enter on the name saves it the same way again. The status line says that pins and the sketch are not kept. When the name is already saved, the button reads **REPLACE PRESET** and then **CONFIRM REPLACE**, and only that replaces it. **DELETE PRESET** deletes the saved preset that is lit; it turns into **CONFIRM DELETE**, press it again to delete, or anything else (or Esc) to keep the preset. Right after a load, **UNDO PRESET LOAD** puts back the chords from before the load, until you change any setting.

  The mouse wheel over the PRESET button steps through the presets in the panel's order (USER first, then the groups top to bottom), only while PRESET has keyboard focus, so scrolling past it never loads one. A preset keeps the whole chord setup: key (unless saved without), scale, colour, range, voicing, LEAD TO, SMART or FREE, family and shape, keys layout, bass, latch, strum, every note's chosen chord. It does not keep CHORD SELECT, the learned pedals and knobs, PIN LAST, UNDO PIN, the pins or the pads, which belong to the keyboard, so loading a preset leaves them as they are (older presets that still list them load fine; those lines are ignored). It does not keep the MIDI ports, the two MIDI channels, OFF or the sketch either, so loading never changes where notes come from or go to; theme and zoom stay as they are too. Loading stops every sounding and latched note first. Presets are plain text files in the `presets` folder next to the settings file (`presets\Ballad in A.ini`); names lose the characters Windows does not allow in file names and are at most 32 characters. A saved preset with a built-in preset's name wins over the built-in one. The last preset you loaded or saved is shown again next time. With `--no-ini` there are no saved presets.
- Unplug and replug: the app notices, closes the lost port, and reconnects by name when the keyboard comes back. Same for the Leia or loopMIDI port, and after the PC wakes from sleep. Notes that were sounding are released, and a held sustain pedal, a bent pitch wheel and a raised mod wheel are put back, so nothing hangs in your music program.
- Only one copy runs; starting it again shows the open window.

### SMART

Each key plays one chord that belongs to the key and scale. The 12 tiles show what every note plays now, with its Roman numeral (Imaj7, vi7, V7/V ...). Grey tiles are notes outside the scale; the coloured edge marks the home note; `*` marks a chord you chose yourself.

Click a tile, or just play a key, and the list below shows every chord that note can play, grouped:

- **Main**: chords built on that note.
- **Bass**: other chords that keep that note in the bass.
- **Spice**: borrowed, leading and passing chords (V7/x, subV7/x, bVII ...), each with a short note on what it does.
- **Other**: outside the key (only with Range "Anything").

Click a row to make it that note's chord. Every note keeps its own choice, also the notes outside the scale (choosing on C# leaves C alone). **RESET NOTE** and **RESET ALL** go back to the defaults. Colour (triads to lush) and Range change what the lists offer; Voicing changes how the notes are spread: Close (packed together), Open, Wide, Smooth (moves as little as possible from the last chord), Drop-2 (the second-highest note dropped an octave, a jazz guitar and piano spread) and Rootless (leaves the root out for a bass player or the BASS switch to supply; it plays 3-5-7-9 or 7-9-3-5, whichever moves less, and uses the 13th in place of the 5th on dominant chords). With Rootless and BASS on, BASS plays the root just under the chord. Drop-2 and Rootless keep 9ths, 11ths and 13ths at least a seventh above the bass so they do not muddy the low end.

**LEAD TO** (in the mode row) aims the lists at one chord of the key. Pick a scale degree, for example vi (Am) in C major, and every note that can lead into it gets a group "Lead to vi (Am): chords that move into it" in its list: the dominant (V7/vi, E7), a richer dominant (V9/vi, or V7b9/vi when the target is minor or diminished), the tritone substitute (subV7/vi, Bb7, which slides down a half step) and the diminished seventh a half step below (vii°7/vi, G#dim7). A note shows a lead chord when it is that chord's root or one of its other notes (then the chord plays with that note in the bass, for example E7/B on B). The purpose column says what it does, for example "pulls into Am". With LEAD TO set to Off (the default) the lists are exactly as before. A key you set to a lead chord plays it only while its target is set; with LEAD TO off that key plays its default again. The settings file keeps it as `target=off` or `target=1` to `target=7`.

### FREE

Every key plays the same chord shape built on its own note: pick a family (Major, Minor, Dominant, Altered, Sus, Dim/Aug, 6ths/add9, Quartal/power) and a shape from the list. **SNAP TO KEY** moves out-of-scale keys to the nearest scale note first.

## MIDI channels

MENU > MIDI has two drop-downs:

- **KEYBOARD CHANNEL** (1-16 or ANY, default 1): only notes on this channel make chords. Notes on every other channel pass straight through, so pads that send on channel 10 keep playing drums while it is 1.
- **SEND CHANNEL** (1-16 or SAME, default SAME): the channel chords go out on. SAME keeps the channel each note came in on.

A change first ends the chords sounding on the old channel. Saved as `keyboardchannel=` and `sendchannel=`; presets leave both alone; older settings files load the defaults.

## What passes through unchanged

Everything except the keys that make chords:

- Notes on channels other than KEYBOARD CHANNEL, for example the pads (notes 36-43 on channel 10) and their channel pressure.
- Knobs K1-K4: CC 7, 8, 14, 15 on channel 1.
- Pitch bend, mod wheel, sustain pedal, all other CCs, program changes.
- MIDI clock, start, stop, continue, and transport messages.
- SysEx, as whole messages, from any input.

## Controls the app can take, only if you ask

Your music program gets every control until you learn one here. The one exception: when the keyboard input is an MPK225, CHORD SELECT takes K5 the first time you turn it. On any other keyboard nothing is taken until you press LEARN.

Pick the job in MENU > **PEDALS AND KNOBS** > **CONTROL**: **CHORD SELECT**, **PIN LAST**, **UNDO PIN**, **ADD TO SKETCH**, **PLAY NEXT**, **PLAY PREVIOUS**, **PAGE <** or **PAGE >**. The **SET TO** readout beside it shows the control that does that job; **LEARN** (it reads **CANCEL** while waiting) and **CLEAR** act on it.

- **CHORD SELECT** (K5 on an MPK225, none on other keyboards): changes the last-played note's chord, stepping through its list. Any knob, slider, wheel or pedal can do it. On an MPK225 the box shows `K5: turn it once to learn` until you turn K5 once; the app then stores that knob's CC and channel. Stock K1-K4 and standard controllers (mod wheel, sustain, volume ...) are never taken as K5. To use another control, press **LEARN** and move it (`CC 20 ch 2`; Esc or LEARN again cancels). **CLEAR** means none. A switch pedal (only 0 and 127) steps once per press, and an endless (relative) encoder works too. The box shows the last value it sent (`CC 20 CH 2 =100`), so you can see it arrive. In **OFF** the box says `OFF: PASSES`: chords are off, so every control, this one too, goes straight to your music program. The control no longer reaches your music program; the one move that teaches it still passes through. CHORD SELECT learns knobs, sliders and pedals (CCs) only. Saved in the settings file, not in presets.
- The seven button jobs (**PIN LAST**, **UNDO PIN**, **ADD TO SKETCH**, **PLAY NEXT**, **PLAY PREVIOUS**, **PAGE <**, **PAGE >**): learn a pedal, a button, a key or a pad for them the same way. A press does what the button of the same name does; PLAY NEXT and PLAY PREVIOUS sound while it is held. When a CC has just been learned, the app sends it once with value 0 so your music program does not keep the value of the teaching press. These controls never reach your music program, except in OFF. Saved as `keepcc=`, `undocc=`, `storecc=`, `nextcc=`, `prevcc=`, `pageleftcc=` and `pagerightcc=` in the settings file, never in presets.

## Keeping chords you like

- **Trail**: the row under the buttons shows the last six chords you played, newest on the left (the app remembers the last 64 until it closes). Click one, or move to it and press Enter or Space, to **pin** it; nothing plays.
- **Pin**: a pinned key always plays exactly the same notes, in SMART and FREE, whatever you change afterwards (key, scale, voicing, BASS, CHORD SELECT). Its note tile gets a small mark and the line above the Trail lists the pinned keys. Click a lit Trail cell to unpin it.
- **PIN LAST** pins the chord you just played. **UNDO PIN** puts the last chord's key back to what it was before its last pin or unpin (one step). **CLEAR PINS** unpins every key after you press **CONFIRM**.
- Pins are saved in the settings file and come back next time. Presets do not keep them.

## Sketch

The sketch keeps chords in order, for finding a chord, changing the scale to find what fits next, and playing the result back as a melody of chords. It holds up to 9999 chords.

- **Show and hide**: the sketch folds away under its header, a raised button two cells wide that says where the sketch stands, for example `SKETCH 3/11: Am7, PAGE 1/2`, `SKETCH EMPTY: PLAY, THEN ADD` (open) or `SKETCH EMPTY: CLICK TO SHOW` (shut). A triangle at its left points right while shut and down while open; click it, or press Enter or Space on it, to show or hide the sketch. Shut, the window is two rows shorter; ADD TO SKETCH, PLAY PREVIOUS, PLAY NEXT and UNDO SKETCH stay beside the header, and keys 1-8 (they play the page named in the header), the number pad, Insert, Ctrl+Z / Ctrl+Y and learned pedals still work; a chord added while it is shut lights the triangle for a second. Saved as `drawer=open|closed` (a missing line means shut).
- **ADD TO SKETCH** (beside the header, also the Insert key) adds the chord you played last to the end of the sketch, exactly the notes you played (a chord or one note), under the name the window showed, and makes it the current one. The page in view stays where it is. Nothing is added before you have played something.
- **The cells**: one row of 8 shows eight chords at a time; **PAGE <** and **PAGE >** turn the page (a hatched arrow means there is no page that way). A name too long for its cell is squeezed, and cut with "..." only when squeezing is not enough.
- **Playing a sketch chord**: hold a cell with the mouse, or press **1** to **8** on the PC keyboard or the number pad for the eight cells in view, while the Leia window or the play pad is in front. The chord sounds while you hold and stops when you let go; a held key does not repeat. It becomes the current one (lit).
- **PLAY NEXT** and **PLAY PREVIOUS** (in the header's row) play the chord after or before the current one, for as long as you hold them, and turn the page when needed. At the ends they wrap round (after the last chord comes the first). MENU > SKETCH > **WRAP AT THE ENDS** switches wrapping off, so they stop at the first and last chord.
- **Editing**: right-click a sketch cell (or press the menu key on a focused one) for its menu: **INSERT LAST PLAYED HERE**, **REPLACE WITH LAST PLAYED** (both greyed until you have played something; INSERT also when the sketch is full), **MOVE LEFT**, **MOVE RIGHT** (greyed at the ends) and **REMOVE FROM SKETCH**. From the keyboard, move to a cell with Tab or the arrow keys, then **Delete** removes it and **Ctrl+Left** / **Ctrl+Right** move it one place. **UNDO SKETCH** (Ctrl+Z while the focus is in the sketch) and **REDO SKETCH** (Ctrl+Y; right of the cells) step back and forward through adds, inserts, replaces, deletes, moves and clears; none of these asks first, because each can be undone. MENU > SKETCH > **CLEAR SKETCH** empties the sketch at once; UNDO SKETCH brings it back.
- **FITS NEXT**: the row under the cells shows five chords of the current key and scale that fit after whichever happened last: the chord you played, or the sketch chord you chose (added, held, stepped to or undone to). Each shows its scale degree and name. Hold one to hear it; it is not added until you play it and press ADD TO SKETCH. Change the key or scale and the row follows, so you can look for a next chord in another scale. Before anything is played the row says `PLAY A CHORD TO SEE FITS NEXT`.
- **Export**: MENU > SKETCH > **EXPORT SKETCH .MID** writes the sketch as a MIDI file for dragging into your music program; **EXPORT SKETCH SHEET** writes a text chord sheet (number, name, notes). Either opens the export panel in MENU's place:
  - **TEMPO**: **-10**, **-1**, **+1**, **+10**, from 20 to 300 BPM (120 at first).
  - **STEP (EACH SAVED CHORD)**: how long each chord lasts: 1 BEAT, 2 BEATS, 3 BEATS, 1 BAR, 2 BARS or 4 BARS, in 4/4.
  - **MIDI CHANNEL**: 1 to 16 (greyed for the sheet, which has no notes).
  - **SAVE AS...** opens Windows' save dialog in the `exports` folder next to the settings file, with a name `sketch-<date>-<time>` filled in; **CANCEL** (or Esc, or a click outside) closes the panel.

  The options stay open while you change them and are kept in the settings file (`export=`). MENU > SKETCH > **OPEN EXPORTS FOLDER** shows the folder. The status line names the file written.
- The sketch is always saved in the settings file and comes back next time: `memitem=` lines, one per chord, and `memwrap=on|off`. Presets never keep it, and loading a preset leaves the sketch alone.

## Playing from the PC keyboard (PLAY PAD)

For when the MIDI keyboard is not at hand, or for sketching: MENU > TOOLS > **PLAY PAD** (or the KEYS switch key, F9 at first) opens the play pad, a small window of its own. Two rows of the PC keyboard then play notes into Leia exactly as MIDI keys would, with the same SMART, FREE or OFF mode, the same chords and pins, out through the same virtual port. Any music program that records from that port records them; nothing here is specific to one program.

- **KEYS: PAD IN FRONT / ALL WINDOWS**, the switch on the pad, says where the keys play:
  - **PAD IN FRONT** (how the pad starts): the keys count only while the pad is the window in front. Leia does not listen to the keyboard anywhere else, so typing in your music program is never affected. Click the pad (or Alt+Tab to it) to play; click your music program to use its own keys again. When the pad is behind, its display says why it is not playing and its keys are dimmed.
  - **ALL WINDOWS**: the two note rows (Z to / and Q to ]) and number pad - and + play in every window, so you can keep the music program in front, see its tracks and play chords into it. Those keys are taken from the window in front while it is on, so they do not type there; every other key (letters outside the two rows, Space, Enter, the arrows, shortcuts) still goes to that window as usual. Ctrl, Alt and Windows key combinations always pass, so Ctrl+Z, Ctrl+S and Alt+Tab still do what they normally do. The pad stays open at its full size and shows what you play; the tray icon gains a coloured corner and its tooltip starts with `KEYS: ALL WINDOWS`.
  - Your music program must keep recording MIDI while it is not the window in front (most do; check its MIDI or recording settings if it does not).
- **F9** flips the switch from any window. With the pad closed, F9 opens it on ALL WINDOWS. The switch also flips with a click on it, and from the tray menu. MENU > TOOLS > **SWITCH KEY** picks the key: **F9** (the default), **F8**, **SCROLL LOCK** or **NONE** (then use the switch or the tray). While Leia runs, the key you pick is Leia's alone: it no longer reaches other programs. If another program already holds that key, the status line says so; pick another one. With SCROLL LOCK, the Scroll Lock lamp is lit while the switch is on ALL WINDOWS; Excel's own scroll lock follows that lamp, so its arrow keys then scroll the sheet. Leia always starts on PAD IN FRONT.
- **Layout**, by key position, so it works with any keyboard language: the lower row (on a US keyboard **Z X C V B N M , . /**) is white keys from C up to the E above the next C, with the row above it (**S D G H J L ;**) as the black keys; the upper row (**Q W E R T Y U I O P [ ]**) is white keys from the C an octave higher up to G, with the number row (**2 3 5 6 7 9 0 =**) as its black keys. The pad's keys show the letters of your own keyboard layout and follow a layout change. The pad shows where each row starts (for example `Z = C3  Q = C4`, named with your Middle C setting).
- **The display** is the main window's: the first line shows the mode with key and scale (`SMART C MAJOR`) and the notes sent, then the chord in the same large dot-matrix letters, then where each row starts, the velocity and the accent.
- **Other keys on the pad** (also listed on the pad; on ALL WINDOWS only the note rows, number pad - and + and the panic keys work outside the pad):
  - Up/Down step CHORD SELECT; Left/Right move between the chord list's groups.
  - Enter is PIN LAST; Backspace is UNDO PIN.
  - Insert is ADD TO SKETCH; number pad 1-8 play the sketch chords in view; Ctrl+Z / Ctrl+Y are UNDO SKETCH and REDO SKETCH (no note plays while Ctrl is held).
  - Number pad / and * lower and raise the velocity by 10.
  - Number pad - / + and Page Down / Page Up move both rows an octave.
  - Shift plays a key at the accent velocity.
  - Pause and Escape (or the keys you set) stop all notes; F10 works as a panic key too when you set it. On ALL WINDOWS they work from any window, and the key still reaches the window in front too, so Escape still closes a dialog there. Alt+F4 closes the pad.
- **OCTAVE -** and **OCTAVE +** on the pad do what number pad -/+ do.
- **Notes end** when you let go of the key, when the pad loses focus on PAD IN FRONT (latched chords too), when the switch flips and when you close the pad, so nothing is left hanging. The switch goes back to PAD IN FRONT, ending every note, when you close the pad, lock the PC, the PC goes to sleep or Leia quits.
- **Limits of ALL WINDOWS**: a program run as administrator does not let Leia take its keys, so in that window the note rows type as usual. If Windows ever drops Leia's keyboard hook (it can do this to a program that is busy for a long time), Leia notices within a fraction of a second, goes back to PAD IN FRONT, ends the notes and says so on the status line; press the key again to turn ALL WINDOWS back on.
- **Velocity**: 100 at first, 127 with Shift.
- The pad follows THEME and ZOOM, stays on top, stays open when the main window is minimised, and opens again at start if it was open when you quit. It opens below the main window, or beside it when there is no room below, and remembers where you put it.
- Settings file lines (kept only with Remember settings on, never in presets): `keys=off|pad`, `keyslayout=piano`, `keysoctave=0-8` (3: Z plays MIDI note 48), `keysvelocity=1-127` (100), `keysaccent=1-127` or `off` (127), `keyspanic=` and `keyspanic2=` (pause, escape, insert, delete, home, end, pageup, pagedown or f1-f12; `none` for no second key; defaults pause and escape), `keysarm=f9|f8|scrolllock|none` (the SWITCH KEY). An older `keysanywhere=` line is ignored.

## Troubleshooting

| Status line shows | Do this |
|---|---|
| `KEYBOARD IN MISSING: <keyboard> not found` | Plug the keyboard in; the app reconnects by itself. Or pick another in **KEYBOARD IN**, or **NONE (PLAY PAD ONLY)**. |
| `KEYBOARD IN IN USE: <keyboard> is open in another program` | In your music program's MIDI settings, untick the keyboard as a MIDI input (also as a clock source). Close other MIDI programs. |
| `SEND TO MISSING: loopMIDI Port not found` | Start loopMIDI and make sure the port is named `loopMIDI Port`, install the Leia port, or pick your port in **SEND TO**. |
| `SEND TO MISSING: Leia not found` | You picked `Leia` in **SEND TO** but the driver is missing: install it, or pick another port. |
| `SEND TO REFUSED: <port> is the keyboard itself` | Pick a virtual port such as `loopMIDI Port` in **SEND TO**. |
| Notes stuck | Click **ALL NOTES OFF** (or the tray menu's **ALL NOTES OFF**): it ends every note, the sustain pedal and all sound on all 16 channels. |

## Testing

`Leia.exe --selftest` runs without touching any MIDI device (fake ports only): pass-through, never send to the input keyboard, first input, old settings file, SMART chord, SysEx forwarding, the window (tiles, list, choosing a chord, reset, FREE, OFF), the CHORD SELECT option, tray text, the settings file and presets (in a temporary folder, never your own presets). It prints `PASS` and exits 0. It also tests CHORD SELECT (learn K5, LEARN, CLEAR), the seven learned buttons, PIN LAST, UNDO PIN and UNDO PRESET LOAD, the Trail and pins, the MIDI channels, the keyboard controls, both themes and the icons, the play pad (keys, focus, Alt, latch, panic, settings), the KEYS switch (with a stand-in for the keyboard hook, never a real one: PAD IN FRONT and ALL WINDOWS from the pad, the tray and F9, F9 with the pad closed, handed-over keys, panic, sleep, locking the PC, SWITCH KEY and its settings lines), the drawn MENU, PRESET, sketch-cell and export menus (keys, clicks on a cell's last pixel and just past it, a size too big for the screen, a click outside; the PRESET panel's groups, list, scroll bar, wheel and keys, a click that loads and keeps it open), START WITH WINDOWS (on a stand-in, never the real startup entry), and the sketch (show and hide, ADD TO SKETCH, pages, hold to sound with the mouse and keys 1-8, PLAY NEXT and PLAY PREVIOUS with and without wrapping, insert, replace, move, Delete, UNDO SKETCH and REDO SKETCH, FITS NEXT, the settings file, presets that leave the sketch alone, both exports into a temporary folder, CLEAR SKETCH). `--selftest --snapshot DIR` also writes every mockup and the live window in both themes into DIR; `node tools\chords_gui\check_palette.js DIR` checks that each picture uses only its theme's 16 colours and that text and lamps stand out enough from what they are drawn on in both palettes. CI builds the icons and the app, and runs the self-test with snapshots and the palette check (job `windows-live-bridge`).

Source: `tools\leia_app_win.cpp`, shared logic in `include\PcChordRouter.h` and `include\ChordFunctionLabel.h`, window drawing in `include\ChordsGui.h` and `include\ChordsGuiModel.h`, the pop-up menus in `include\PopupMenuGui.h` (design notes: `design\chords-gui\DESIGN.md`), tests in `tests\test_pc_chord_router.cpp` and `tests\test_chords_gui.cpp`.
