# Leia: chords on the PC, for any music program

The same help is in Leia itself: MENU > HELP, the last button, above QUIT. It opens at its first part, "Start here". Its part "Connect a music program" has the cable steps. In this guide, a path such as MENU > HELP means: click MENU, then click HELP. The text of that help window lives in `include\HelpText.h`. When you change one, change the other to match.

![Leia window, sketch open, 1.2X](images/leia-app.png)

## 1. What Leia is

Leia is a small Windows program (`Leia.exe`). MIDI is the language keyboards and music programs use to pass notes to each other. Leia turns each key of your MIDI keyboard into a chord and sends the chords on to your music program. It only reads the keyboard and never sends anything back to it, so the keyboard keeps its own settings and firmware (the program built into the keyboard). Any music program that can take MIDI input works with Leia. No plugin is needed.

```
MIDI keyboard (USB)  ->  Leia  ->  virtual MIDI cable  ->  your music program
                         reads it   (for example            (reads the cable as
                         only       loopMIDI Port)          its MIDI input)
```

Your music program reads the cable instead of the keyboard. This matters because Windows lets only one program at a time use a MIDI keyboard, and Leia is using yours.

## 2. Make a virtual MIDI cable with loopMIDI

Leia sends its chords through a virtual MIDI cable. This is a MIDI connection inside your PC: Leia writes to one end, and your music program reads from the other. You make the cable once, with a small free program called loopMIDI. Each end of a cable is called a port; you will see the word in lists of MIDI connections.

1. Download loopMIDI from the website of its maker, Tobias Erichsen: https://www.tobias-erichsen.de/software/loopmidi.html
2. Run the installer and follow its steps. It adds a small driver, the part of Windows that carries the MIDI.
3. Open loopMIDI. Type a name in the box under the list of ports, or keep the one it offers, `loopMIDI Port`. Leia looks for `loopMIDI Port` by itself, so keeping that name saves you a step later.
4. Press the **+** button. The new port appears in the list.
5. Leave loopMIDI running. The port is only there while it runs. You can set loopMIDI to start with Windows from its icon by the clock.

If the page has moved, search the web for loopMIDI Tobias Erichsen.

Another free cable is LoopBe1, from Nerds.de: https://www.nerds.de/en/loopbe1.html. Its page says it is free for personal use only; for paid work its maker asks you to buy a licence after a 30-day trial. It gives you one cable. Pick it in **SEND TO**, and in your music program, as you would the loopMIDI port.

Leia can also send to its own cable, the **Leia** port, when the Leia MIDI driver is installed (see `D:\000 software projects\MPK225 OpenKlave\docs\LEIA_MIDI_DRIVER.md`). Then you do not need loopMIDI. When both are there, Leia uses the Leia port.

## 3. Connect the keyboard

1. Plug your MIDI keyboard into the PC, then start `Leia.exe`. Leia can live in any folder.
2. In **KEYBOARD IN**, at the top of the window, pick your keyboard. Until you do, Leia takes the first keyboard it finds and shows **(AUTO)** after its name. It always prefers an MPK225. It keeps looking while ports come and go, so it finds a keyboard you plug in later. Leia remembers a keyboard you pick yourself.
3. If your PC has no MIDI keyboard, pick **NONE (PLAY PAD ONLY)**, the last choice in KEYBOARD IN. Then you play from the PC keyboard with the play pad (section 6).

KEYBOARD IN never offers the cable Leia sends to, or Leia's own port. Reading back its own chords would make a loop.

## 4. SEND TO: where the chords go

1. In **SEND TO**, pick the cable, for example `loopMIDI Port`. Until you do, Leia uses the Leia port if it is installed, or else `loopMIDI Port`. Your own choice always wins, and Leia remembers it.
2. **NEVER SEND TO THE INPUT KEYBOARD** is ticked at first. It refuses any output with the same name as your keyboard, so chords never go back into it by mistake. Leave it ticked.
3. Check IN and OUT in the display. Ticks mean both are ready. A connection error stays in red at LATEST; click it for the relevant help.

## 5. The music program's MIDI input

1. Open your music program's MIDI settings.
2. Choose the cable, for example `loopMIDI Port`, as a MIDI input.
3. Untick the keyboard itself as an input. Untick it as a clock source too: the clock is the tempo signal some programs follow. If your music program also has the keyboard open, one of the two programs cannot open it.
4. When IN and OUT show ticks, you are ready to play.

Your music program may say it cannot open the keyboard. That is expected, because Leia is using it. If Leia does not connect within a few seconds, close your music program and open it again.

Clock, start and stop, the pitch and mod wheels, the sustain pedal and all other knobs and buttons pass through Leia unchanged, so your music program still gets them. Only the keys that make chords are changed.

## 6. Every control, in window order

### Title bar

- **The logo**: a click switches between the dark and the light look.
- **PRESET: <NAME>** opens the preset panel (see "Presets" below).
- **MENU** opens the menu (see "MENU" below).

### Ports

- **KEYBOARD IN**, **SEND TO** and **NEVER SEND TO THE INPUT KEYBOARD**: sections 3 and 4.
- Connection indicators IN and OUT are in the display; errors appear at LATEST (section 7).

### Key row

- **KEY**: the home note.
- **SCALE**: the scale the SMART chords come from.
- **OFF**, **SMART**, **FREE**, **SKETCH**: the mode.
  - **OFF**: every key and control passes through unchanged. The display names held notes and recognized chords, including inversions; `?` means no known chord matches.
  - **SMART**: each key plays a chord that belongs to the key and scale.
  - **FREE**: every key plays the same chord shape, built on its own note.
  - **SKETCH**: eight assigned white MIDI keys play the eight visible sketch cells. The chord palette remains available for composing. See "Sketch" below.

### Play row

An octave is the distance from a note to the next note of the same name, 12 keys higher or lower. The root of a chord is the note it is named after, such as C in C major.

- **VOICING**: how the notes of a chord are spread. Close packs them together, Drop-2-and-4 moves the second and fourth notes from the top down an octave, Wide plays the chord an octave higher above the bass, Voice leading moves as little as possible from the last chord, Drop-2 drops the second-highest note an octave (a common guitar and piano spread), and Rootless leaves the root out for a bass player or for BASS to play. Very high extra notes (9ths, 11ths and 13ths) are kept well above the bass so the low end stays clear.
- **KEYS**: ALL KEYS lets every key play its own note; WHITE KEYS makes the white keys play the scale. In SKETCH mode this becomes **SKETCH KEYS**, the eight-key playback range.
- **BASS** adds the lowest note an octave below the chord when possible, or supplies the root for a rootless voicing. In a full six-note voicing it lowers the bottom note instead. MENU > MIDI > BASS CH can route that bass note to a separate instrument; SAME keeps it with the chord. Stored sketch chords and pins retain their notes.
- **LATCH** keeps a chord sounding until the next one.
- **HUMANIZE** is off by default. It adds a small timing spread (up to 6 ms), varies velocity and emphasizes the highest note. MIDI-clock-tick placement is preserved; OFF still passes notes through unchanged.
- **STRUM** plays the notes one after another. The row under FAMILY sets **RATE** (the gap between notes), **DIRECTION** (UP, DOWN or ALTERNATE) and **LENGTH** (RING, or ONE STEP so each note stops when the next starts). The **SYNC** switch beside RATE (SYNC TO TEMPO) picks its unit: off, RATE lists milliseconds (VELOCITY: harder is faster); on, it lists 27 note values, 1/1 DOTTED down to 1/256 TRIPLET (1/128 TRIPLET by default), short forms such as 1/16T in the box and full words in the list.

#### Following your music program's tempo

1. In loopMIDI, make a second cable, for example "Leia Clock".
2. In your music program, send MIDI clock to Leia Clock only, and switch Leia Clock off as an input there. Never send clock to the SEND TO cable.
3. MENU > MIDI > **CLOCK IN**: pick Leia Clock. CLOCK IN never offers SEND TO's cable, KEYBOARD IN's port or Leia's own port, and nothing received on it is passed on.

While the clock runs, note values of one clock tick (1/64 TRIPLET) or longer are placed on the clock's ticks, so a slow arpeggio follows tempo changes; shorter ones are timed from the measured tempo. The display's fourth line shows `CLOCK 120.0 BPM` (running), `CLOCK STOPPED` (the host stopped: its last tempo is kept), `CLOCK --` (open, no tempo yet) or `CLOCK X` (the cable is missing; Leia reopens it by name). All of this needs **SYNC** on; with SYNC off, RATE is in milliseconds and the clock does not change strums. With no clock running, strums use **TEMPO** (MENU > MIDI, 20 to 300 BPM, 120 at first, picked or tapped with **TAP** four times). TEMPO and TAP are Leia's own (internal) clock, and Leia sends no clock of its own, so whenever CLOCK IN is set to a port they are greyed, running or not: they can be changed only with CLOCK IN at NONE. While greyed, TEMPO shows the clock's tempo while it runs, and the last clock tempo after it stops or is lost; strums use that tempo until the clock runs again. ALTERNATE starts again at UP after one beat with SYNC on, else after 500 ms. Older settings files load their millisecond gap (`strumms=`) as RATE's milliseconds; `tempo=off` loads as 120 BPM with SYNC off. The help part "Follow the tempo" has the steps for Ableton Live, FL Studio and Bitwig Studio, checked against their online manuals on 2026-11-29; Reaper and Cubase were not checked.

### Mode row

SMART and FREE have different chord-generation controls. In SKETCH, the SMART chord palette remains available for composition. BASS, LATCH, STRUM and HUMANIZE are inactive for sketch MIDI playback; their settings are kept for SMART and FREE.

- **EXTENSIONS** (SMART): how rich the chords are. Triads have three notes; 7ths add a fourth and 9ths a fifth, for a fuller, jazzier sound; 11ths & 13ths add more.
- **RANGE** (SMART): in key, in key + chromatic, or anything.
- **LEAD TO** (SMART): aims the chord lists at one chord of the key. Pick a step of the scale, for example vi (Am) in C major, and every note that can lead into it gets a group of chords that move into it: its dominant (E7), a richer dominant, the chord a half step above that slides down into it (Bb7), and the diminished chord a half step below (G#dim7). Set to OFF, the lists are as usual. A key set to a lead chord plays it only while LEAD TO points at that target.
- **FAMILY** (FREE): the kind of chord shape: major, minor, dominant, altered, sus, diminished and augmented, 6ths and add9, quartal and power chords. Then pick the shape from the list.
- **SNAP TO KEY** (FREE): moves notes outside the key onto the nearest key note first.

### The 12 note tiles

They show the available chord choices for each note, with Roman numerals. In SKETCH mode, they are the composing palette, not the assignments of the eight MIDI trigger keys. The notes of the scale are counted as steps, from 1 on KEY up to 7. The numeral names a chord by the step of the scale it starts on: I is the home chord, V the chord on the fifth step. Capitals are major chords, which sound bright; small letters are minor chords (ii, vi), which sound darker; a small circle means diminished, a tense chord that wants to move on. Grey tiles are notes outside the scale, the coloured edge marks the home note, a star marks a chord you chose yourself, and a small mark means the key you last played on that note is pinned.

### The chord list

Click a tile, or play a key, and the list shows every chord that note can play:

- **MAIN**: chords built on that note.
- **BASS**: other chords with that note at the bottom.
- **LEAD TO**: chords that move into the chord LEAD TO aims for (secondary dominants, tritone substitutes, leading-tone chords), only when LEAD TO is set.
- **CHROMATIC**: chords with a note from outside the scale (borrowed, Neapolitan, passing diminished), with RANGE set to IN KEY + CHROMATIC or ANYTHING.
- **OTHER**: outside the key, only with RANGE set to ANYTHING.

Each row names the chord's job with the standard music-theory word: tonic (home, I), subdominant (IV), dominant (V, pulls home), supertonic or predominant (ii, often before V), mediant and submediant (iii and vi, tonic substitutes), relative major or minor, leading-tone chord (vii°), subtonic (major chord on the lowered 7th), #IV (raised fourth: a major chord on the 4th raised by a half step, listed under CHROMATIC), secondary dominant (the V of another chord), tritone substitute, passing diminished, borrowed chord (from the other key on the same home note) and Neapolitan (major chord on the lowered 2nd). "3rd, 5th or 7th in bass" means that note, not the root, is at the bottom.

Click a row to make it that note's chord. Every note keeps its own choice, also the notes outside the scale.

### The action row

- **RESET NOTE** and **RESET ALL**: back to the default chords, for this note or for all. In SKETCH mode, RESET ALL resets the chord palette without clearing the sketch or pins.
- **PANIC** (all notes off): ends every note and the sustain pedal on all 16 channels. Use it when a note is stuck.
- **PIN LAST**: pins the chord you just played to the exact key you played it on.
- **UNDO PIN**: undoes the last pin change.
- **UNPIN ALL**: press it, then **CONFIRM UNPIN**, to unpin every key. Esc cancels.

In SMART or FREE, a pinned key plays exactly the same notes, whatever you change later: key, scale, voicing, BASS, CHORD SELECT. A pin is for one exact key, not every octave of the note; the bottom line names the pinned keys. Pins are kept in the settings file and come back next time. Presets do not keep them.

**PIN versus SKETCH:** PIN builds a personalized chord keyboard: play C4 with a Cmaj7 voicing and press PIN LAST, and C4 keeps those pitches even if the scale changes. C5 remains independent. SKETCH builds an ordered progression, for example Cmaj7 - Am7 - Dm7 - G7. It can be rearranged and played with assignable trigger keys, without changing the original chord keyboard. Choose PIN for a fixed key assignment, SKETCH for composing or performing a sequence. Entering SKETCH disables pin playback and editing; it does not erase any pins. Returning to SMART or FREE restores them.

### LAST PLAYED

The row under the buttons shows your last five chords, newest on the left. In SMART or FREE, click one, or move to it and press Enter or Space, to pin it to the key it was played on; nothing plays. Click a pinned one to unpin it. In SKETCH, pin editing is inactive, but dragging a chord from this row into the sketch still works.

### Sketch

The sketch collects chords in the order you add them. You play the timing. It holds up to 9999 chords and is kept in the settings file; presets never change it.

#### Playing the sketch on MIDI keys

1. Collect the chords you want, in order, for example Cmaj7, Am7, Dm7 and G7.
2. Choose **SKETCH** in the MODE row.
3. Open **SKETCH KEYS** and choose a range starting on any available white MIDI key. With C4-C5 selected, the assignments are:

| Cell | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| MIDI key | C4 | D4 | E4 | F4 | G4 | A4 | B4 | C5 |
| Example | Cmaj7 | Am7 | Dm7 | G7 | Empty | Empty | Empty | Empty |

C5 is the eighth trigger, not a repetition of the first slot. Choose another range, such as D4-D5, to suit your keyboard. The display lists the actual assigned keys.

4. Play the occupied cells. MIDI uses the stored pitches at the incoming key velocity; it does not regenerate chords, transpose them to the trigger, add BASS or apply STRUM, LATCH or HUMANIZE. Empty cells, black keys and keys outside the range are silent on the chord input channel. Other channels follow the normal routing rules.
5. PAGE < and PAGE > change which eight chords those keys access. The display shows the latest held sketch chord and marks its original cell when it is still present on the visible page.

Multiple MIDI keys can be held together. Shared pitches remain sounding until their last owner releases them. Page changes and edits do not change the notes of keys already held; the next press uses the current page. Sustain is routed to the chord output. PANIC (all notes off) releases notes and sustain. Switching mode releases generated notes. SMART and FREE restore the original chord keyboard, including pins.

#### Composing and editing

- **The sketch status line** says where the sketch stands, for example `SKETCH 3/11`. The eight cells are always visible.
- **ADD TO SKETCH** (also Insert or Ctrl+Enter, wherever the focus is) adds the chord you played last, exactly the notes you played, under the name the window showed. Nothing is added before you have played something.
- **PLAY PREVIOUS** and **PLAY NEXT** play the chord before or after the current one while you hold them, and turn the page when needed. At the ends they go round from the last chord to the first, unless you untick MENU > SKETCH > WRAP AT THE ENDS.
- **UNDO SKETCH** and **REDO SKETCH** (Ctrl+Z and Ctrl+Y) step back and forward through every change, so nothing asks first. Ctrl+Z and Ctrl+Y work everywhere in the window except while you type a preset NAME.
- **The eight cells** show eight chords at a time; **PAGE <** and **PAGE >** turn the page. Hold a cell, or press 1 to 8 on the number row or the number pad, to sound its chord. It stops when you let go.
- **Drag and drop**: drag from a note tile, chord list, LAST PLAYED or TRY NEXT onto a sketch cell to insert. Drag a sketch chord to another cell to move it, or outside the sketch to remove it. Hover PAGE < or PAGE > to change pages, or scroll while dragging over the sketch. The lifted cell follows the mouse, keeping its name visible while the destination highlights. Nothing changes until drop. Esc cancels; UNDO SKETCH reverses an edit and REDO SKETCH repeats it. Tile/list chords use the displayed pitch class in the MIDI middle-C octave and the current voicing; LAST PLAYED retains its pitches and uses the current velocity (the trail does not store per-note velocities).
- **Changing it**: right-click a cell (or press Shift+F10 or the menu key on it) for INSERT LAST PLAYED HERE, REPLACE WITH LAST PLAYED, MOVE LEFT, MOVE RIGHT and REMOVE FROM SKETCH. From the keyboard, Delete removes the cell with the focus, and Ctrl+Left and Ctrl+Right move it one place. MENU > SKETCH > CLEAR SKETCH empties the sketch; UNDO SKETCH brings it back.
- **TRY NEXT**: five suggestions below the main chord tiles, based on the last played or selected sketch chord. RANGE chooses whether suggestions stay in key or explore outside chords. Each shows its name first, then its Roman numeral, for example Dm7 ii. Hold one to hear it. Right-click and choose ADD TO SKETCH to save that chord without playing it, or drag it into a sketch cell. Change the key or scale and the row follows. Before anything is played it says `PLAY A CHORD TO SEE SUGGESTIONS`.

### The bottom line

It says what the control under the mouse, or the one with the focus, does. For a grey control it says why it cannot be used yet.

### Presets

A preset keeps the key, scale and sound under a name, one per song. **PRESET: <NAME>** in the title bar opens the preset panel:

- At the top: **NAME** and **SAVE PRESET**, then **INIT PRESET**, **UNDO PRESET LOAD** and **DELETE PRESET**, followed by **COPY AS TEXT** and **PASTE PRESET**.
- At the left, **GROUPS**: **USER** for your own presets, then the built-in groups (JAZZ, GOSPEL, MELANCHOLY and others), each with its number of presets.
- At the right, the chosen group's presets. The list scrolls with the mouse wheel, its scroll bar, Page Up, Page Down, Home and End; a typed letter goes to the next preset starting with it.
- The chosen group is filled in the title bar's colour and joined to its list on the right, like a tab. A group with more than one kind of preset shows each kind (MAJOR, DORIAN, LEAD-INS ...) as a filled heading, its presets indented under it; the keys step over the headings. The chosen preset has a light band across its row, and a lamp marks the loaded preset and its group. The arrow keys move a ring from preset to preset; the ring shows only once you use them. The mouse only lights the row under it, and the light goes the moment the mouse leaves.
- A click on a preset loads it and the panel stays open, so you can try one after another. Enter loads it and closes the panel. Esc, or a click outside, closes it.

To save: click NAME, type a name, then press SAVE PRESET or Enter. Choose **WITH KEY** (it always plays in the key it was saved in) or **WITHOUT KEY** (it plays in whatever KEY is set when you load it). When the name is already saved, the button reads REPLACE PRESET, then CONFIRM REPLACE, and only that replaces it. **DELETE PRESET** deletes the chosen preset, if it is one of your own, once you press CONFIRM DELETE; anything else, or Esc, keeps it. **INIT PRESET** restores the default musical settings and clears the active preset name. It keeps OFF as it was, along with pins, sketch contents, saved presets, MIDI connections and channels, local timing preferences, learned controls and appearance settings. **UNDO PRESET LOAD**, immediately after INIT PRESET, restores the exact prior musical setup and preset name. After browsing presets consecutively, it restores the setup before the browse. Undo is available until you change a setting.

A preset brings back the key (unless saved without), scale, SMART or FREE, extensions, range, voicing, LEAD TO, family and shape, and the chord chosen for every note. Ordinary selection preserves KEYS, SNAP TO KEY, BASS, LATCH, HUMANIZE, STRUM, LENGTH, DIRECTION, RATE and SYNC TO TEMPO. It also leaves alone the pins, the sketch, the learned MIDI controls, the MIDI ports and channels, OFF, the look and the size. Loading or initializing a preset releases generated notes first. Saving a preset in SKETCH saves the SMART palette, not the sketch sequence or playback mode. Presets are plain text files in the `presets` folder next to the settings file.

### MENU

MENU, the tray menu, the preset panel and every drop-down list are drawn by Leia itself. Inside any of them the arrow keys move a ring, Page Up, Page Down, Home and End jump, a typed letter goes to the next row starting with it, Enter or Space picks the row with the ring, and Esc or a click outside closes. The ring shows only after you use an arrow key. The mouse only lights the row under it, and the light goes the moment the mouse leaves that row; it never moves the ring. A click picks. A setting applies at once and the menu stays open, so you can change more.

- **VIEW**: **DARK** or **LIGHT**, then the window sizes 1X, 1.2X, 1.5X, 2X, 3X and 4X. Every size stays sharp. A chosen size is retained even if the window exceeds the screen. Dragging the window's edge snaps it to the nearest size that fits.
- **TOOLS**: **PLAY PAD** opens the play pad (below). **SWITCH KEY** picks the key that flips the pad's KEYS switch from any window: F9 (the default), F8, SCROLL LOCK or NONE.
- **SKETCH**: **WRAP AT THE ENDS**, **CLEAR SKETCH**, **EXPORT SKETCH .MID**, **EXPORT SKETCH SHEET** and **OPEN EXPORTS FOLDER**. The two exports open a panel: set **TEMPO** (20 to 300), **STEP** (how long each chord lasts: 1 beat to 4 bars) and **MIDI CHANNEL**, then press **SAVE AS**. The .MID file can be dragged into your music program; the sheet is a text list of the chords.
- **MIDI**: MIDI has 16 channels, like separate lanes on one cable. **INPUT CH** (1 to 16, or ANY): only notes on this channel make chords; notes on other channels pass straight through, so drum pads on channel 10 keep playing drums. **SEND CH** (1 to 16, or SAME): the channel generated chords use; SAME follows the selected input channel (channel 1 when INPUT CH is ANY). **BASS CH** (1 to 16, or SAME) routes the generated bass note; SAME follows SEND CH. All three are local settings, not shared presets. One row: **CLOCK IN** (NONE or a MIDI input), **TEMPO** (20 to 300 BPM) and **TAP** (four taps set TEMPO); TEMPO and TAP are greyed whenever CLOCK IN is a port: see STRUM above. CLOCK IN, TEMPO and SYNC are kept in the settings file, never in presets. Tuning: some scales, such as the Arabic maqams and Indian thaats, use notes between the piano's keys. Leia always sends ordinary piano notes and keeps a tuning table (cents for each scale key above KEY) for your instrument to play. **LOAD .SCL...** reads a Scala scale file (.scl, the common tuning format; a .kbm beside it is checked too; an invalid companion is ignored with a warning) and puts each note on the nearest key; a file that does not read changes nothing and the status line says why. **SAVE .SCL** writes the table as a .scl and a .kbm that puts the scale's first note on KEY: load both in your instrument to hear the exact tuning. SAVE .SCL is greyed while there is no table. Changing SCALE clears an old tuning table; selecting the same SCALE or changing KEY retains it. Presets can carry a table too (Rast, Bayati, Saba and the six thaats); their names keep "(approx.)", since Leia's own notes stay 12 equal steps.
- **MIDI CC**: see below.
- **APP**: **REMEMBER SETTINGS** (on at first) loads your settings at start and saves them as you go. **X HIDES TO TRAY** makes the window's X button hide Leia to the tray instead of quitting. **OPEN LEIA ON STARTUP** starts Leia, hidden in the tray, when you log in.
- **HELP**, always the last button, opens the help window at its first part, "Start here". The tray menu's HELP does the same. A click on a red connection error in LATEST opens it at the part that matters now instead (the cable steps while the keyboard or the cable is not working). The help is written for someone new to Leia who knows little about MIDI: plain words, every technical word explained where it first comes in, and in ordinary sentence case, about 66 letters to a line, with bold headings and numbered steps; button names stay in capitals, as on screen. Pick a part on the left with a click, Up and Down, or Enter. The text on the right scrolls with the mouse wheel, Page Up, Page Down, Home and End. Esc or CLOSE closes it.
- **QUIT**, alone on the last row, quits.

### MIDI CC

Your music program gets every knob, pedal and button until you teach one to Leia. The one exception: on an MPK225, CHORD SELECT takes the K5 knob the first time you turn it.

1. MENU > MIDI CC > **CONTROL**: pick the job.
2. Press **LEARN** (it reads CANCEL while it waits), then send a MIDI CC from any controller (or press a note-sending button or pad for a discrete action). **SET TO** shows the control that does the job now.
3. **CLEAR** forgets it, and the control reaches your music program again.

The jobs:

- **CHORD SELECT** steps the chord of the note played last through its list. Any knob, slider, wheel or pedal can do it.
- **PIN LAST**, **UNDO PIN**, **ADD TO SKETCH**, **PLAY NEXT**, **PLAY PREVIOUS**, **PAGE <** and **PAGE >**: a press does what the button of the same name does. A pedal, a button, a key or a pad can do it.

- **CHORDS ON/OFF**: each press toggles chord generation; notes pass through unchanged while OFF. The same action is available on F10 in play pad modes, unless assigned to PANIC.

A learned control no longer reaches your music program. Other learned controls pass in OFF, but CHORDS ON/OFF remains active. Learned controls are kept in the settings file, never in presets.

### Play pad

The play pad plays notes from the PC keyboard into Leia, as MIDI keys would, with the same mode, chords and pins. Open it with MENU > TOOLS > PLAY PAD or with F9.

- **The keys go by position**, so any keyboard language works. Lower row (Z X C V B N M , . / on a US keyboard): white keys from C; the row above it (S D G H J L ;): the black keys. Upper row (Q W E R T Y U I O P [ ]): white keys an octave higher; the number row (2 3 5 6 7 9 0 =): its black keys. The pad shows the letters of your own layout and where each row starts.
- Number pad - and + (or Page Down and Page Up) move both rows an octave; number pad / and * change the velocity. Shift plays a key at the accent velocity. Pause or Escape ends all notes. On the pad, Up and Down step CHORD SELECT, Enter is PIN LAST, Backspace is UNDO PIN, Insert is ADD TO SKETCH and number pad 1 to 8 play the sketch chords in view.
- **The KEYS switch**: PAD IN FRONT, how the pad starts, plays only while the pad is the window in front, so typing in other programs is never affected. ALL WINDOWS lets the two note rows and number pad - and + play in every window, so your music program can stay in front. Those keys do not type there while it is on; every other key, and every Ctrl, Alt or Windows shortcut, works as usual. The tray icon then gets a coloured corner.
- F9 (or the key set in MENU > TOOLS > SWITCH KEY) flips the switch from any window; with the pad closed it opens the pad on ALL WINDOWS. A click on the switch, or the tray menu, flips it too. While Leia runs, that key is Leia's alone.
- Switching it off ends every note. So do closing the pad, locking the PC, sleep and quitting, so nothing is left hanging. Leia always starts on PAD IN FRONT.
- A program run as administrator does not pass its keys to Leia: in that window the note rows type as usual.
- Some music programs stop listening to MIDI while another window is in front. If yours does, turn on its setting to keep listening in the background.

### Tray icon

The tray is the row of small icons by the clock, at the bottom right of the screen. Leia's icon there shows the mode by its shape: a chord with a sparkle for SMART or SKETCH, the plain chord for FREE, one note for OFF. The tray menu shows the selected mode.

- A left click shows or hides the window.
- A right click opens the tray menu: MODE, KEY, SCALE, MIDDLE C NAME, PLAY PAD, KEYS: ALL WINDOWS, ALL NOTES OFF, then **SHOW WINDOW**, **HELP** and **QUIT** on the last row.
- **MIDDLE C NAME** (C3, C4 or C5): makers number their octaves differently, so the C in the middle of a piano (MIDI note 60) is called C3, C4 or C5. Pick the name your music program uses. It changes only the names shown, never the notes sent.
- Minimise keeps the chords running in the tray. X quits, unless MENU > APP > X HIDES TO TRAY is ticked. When Windows shows no tray icon, X always quits.

### Keys in the window

- Tab and Shift+Tab move to the next and the previous control; the arrow keys move to the nearest control that way; Up and Down move inside the chord list.
- Enter or Space presses the control with the focus.
- Esc cancels a sketch drag, a CONFIRM, a LEARN, or the typing of a preset name.
- Insert or Ctrl+Enter: ADD TO SKETCH. Ctrl+Z and Ctrl+Y: UNDO SKETCH and REDO SKETCH, everywhere except while typing a preset NAME.

## 7. Connection and activity messages

IN and OUT show ticks when ready, crosses otherwise. LATEST displays a persistent red connection error until the port recovers, then returns to ordinary activity. Click the error for relevant HELP; with no output it opens at "Connect a music program".

| LATEST says | What it means and what to do |
|---|---|
| `KEYBOARD IN MISSING` | The keyboard is not plugged in or not found. Plug it in and Leia connects by itself, or pick another keyboard, or NONE (PLAY PAD ONLY). |
| `KEYBOARD IN IN USE` | Another program has the keyboard open. Untick it there as a MIDI input (and as a clock source). Leia tries again every two seconds. |
| `KEYBOARD IN REFUSED` | Windows would not open the keyboard. Unplug it and plug it in again. |
| `NO OUTPUT: <cable> NOT FOUND ... (MENU > HELP)` | The cable is not there. Make one (section 2), start loopMIDI if it is closed, or pick another output in SEND TO. |
| `SEND TO IN USE` | Another program has the output open. Close it there, or pick another. |
| `SEND TO REFUSED: ... IS THE INPUT KEYBOARD` | The output is your keyboard itself. Pick the cable instead. |
| `SEND TO REFUSED: ... COULD NOT BE OPENED` | Pick another output. |
| `SEND TO LOST` | The output stopped working. Leia reconnects by itself. |
| `CLOCK IN MISSING: <cable> NOT FOUND` | The CLOCK IN cable is not there. Start loopMIDI, or pick another in MENU > MIDI > CLOCK IN. Strums use TEMPO meanwhile. A click opens the help at "Follow the tempo". |
| `CLOCK IN IN USE` | Another program has the clock cable open as an input. Switch it off there. |
| `CLOCK IN REFUSED` | The cable is SEND TO, KEYBOARD IN or Leia's own port, or Windows would not open it. Pick another. |
| Notes stuck | Press PANIC in the window or ALL NOTES OFF in the tray menu. |

Unplugging and plugging back in is fine: Leia notices, lets go of the lost port and reconnects by name when it comes back, also after the PC wakes from sleep. Notes that were sounding are ended, and a held sustain pedal and moved pitch and mod wheels are put back, so nothing hangs in your music program. Only one copy of Leia runs; starting it again shows the open window.

## 8. Settings file

Settings are saved by themselves to `leia.ini` next to `Leia.exe`, written in full to a temporary file first so a crash never leaves it half written. If saving fails, the status line says so once. `--ini PATH` uses another file. A `leia.ini` missing while an `mpk225-chords-app.ini` (the earlier version's file) is there is read once from that file. The `presets` and `exports` folders sit next to the settings file. With REMEMBER SETTINGS off, only the APP ticks and the sketch are written.

## 9. Testing

`Leia.exe --selftest` runs without touching any MIDI device: it uses stand-in ports only, a temporary settings folder (never your own presets), and a stand-in for the keyboard hook and the startup entry. It prints `PASS` and exits 0. It covers pass-through, SMART, FREE and SKETCH playback, INIT PRESET and its undo, the window and every drawn menu (MENU, PRESET, the tray menu, the sketch-cell menu, the export panel and the help window at 1X, 1.2X and 1.5X), pins, the sketch, the play pad and its KEYS switch, learned MIDI controls, the MIDI channels, presets and the settings file. `--selftest --snapshot DIR` also writes pictures of every window in both looks; `node tools\chords_gui\check_palette.js DIR` checks that each uses only its look's 16 colours.

Source: `tools\leia_app_win.cpp`; the window in `include\ChordsGui.h` and `include\ChordsGuiModel.h`; the menus and the help window in `include\PopupMenuGui.h`; the help text in `include\HelpText.h`; chord routing in `include\PcChordRouter.h`. Tests: `tests\test_pc_chord_router.cpp`, `tests\test_chords_gui.cpp`.


### Sharing presets as text

Open PRESET and choose COPY AS TEXT to copy the current chord setup, including unsaved changes. Choose WITH KEY or WITHOUT KEY as when saving. Paste the text into a message or a UTF-8 text file.

To receive a preset, copy its complete text and choose PASTE PRESET. Leia checks it and saves a new preset in USER without loading it. A name already in use receives a numbered suffix. Select the imported preset when ready to play it. Invalid text is refused; newer-format presets report unrecognized lines.

Preset text is limited to 64 KB. Ports, pins and the sketch are not shared.


### Frequently asked questions

**Do I need an MPK225?** No. Any MIDI keyboard recognized by Windows can be used, and SEND TO can select a suitable MIDI output. The play pad also works without a keyboard.

**Is Leia a plugin?** This release is a standalone Windows application. A virtual MIDI cable connects it to your music program.

**How do I record?** Select Leia's output cable as a MIDI track input in your music program, arm the track, and record the generated notes. Avoid recording the original keyboard on that same track.

**How do I use an arpeggiator?** Place your music program's arpeggiator after Leia.
