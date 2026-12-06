# Leia: MIDI chord generation on Windows

> **For the Windows standalone app (`Leia.exe`).** These steps use Windows MIDI ports to connect software or external hardware; a virtual MIDI cable may be needed for software on the same PC. The VST3/AUv2 plugin routes notes inside its DAW instead; use the [plugin DAW MIDI routing guide](../plugin/DAW_MIDI_ROUTING.md) and the plugin's own HELP section.

Leia also has built-in HELP: MENU > HELP, at the bottom of MENU, beside QUIT. It opens at its first part, "Start here". Its part "Standalone MIDI routing" covers software and external hardware setup. For paths such as MENU > TOOLS > PLAY PAD, open MENU and choose PLAY PAD under the TOOLS heading.

![Leia window, sketch open, 1.2X](images/leia-app.png)

## 1. What Leia is

Leia is a small Windows program (`Leia.exe`). MIDI is the language keyboards and music programs use to pass notes to each other. Leia turns each key of your MIDI keyboard into a chord and sends the chords to a MIDI destination of your choice: a DAW, MIDI sequencer, or external device such as a synthesizer. Leia itself produces no audio. It reads notes from the keyboard. The NEVER SEND TO THE INPUT KEYBOARD box starts ticked, so Leia blocks output to that keyboard. Choose any suitable MIDI output recognized by Windows. No plugin is needed.

```
MIDI keyboard (USB)  ->  Leia  ->  virtual MIDI cable  ->  your music program
                         reads it   (for example            (reads the cable as
                         only       loopMIDI Port)          its MIDI input)
```

Your music program reads the cable instead of the keyboard. Some Windows MIDI drivers let only one program at a time use a keyboard. If Leia has opened yours, another program may report that it is busy.

## 2. Make a virtual MIDI cable with loopMIDI

If you are sending MIDI to external hardware, skip to sections 3 and 4. If you already have a suitable virtual port, skip to section 3.

For software on the same PC, Leia sends its chords through a virtual MIDI cable. This is a MIDI connection inside your PC: Leia writes to one end, and your music program reads from the other. You make the cable once, with a small free program called loopMIDI. Each end of a cable is called a port; you will see the word in lists of MIDI connections.

1. Download loopMIDI from the website of its maker, Tobias Erichsen: https://www.tobias-erichsen.de/software/loopmidi.html
2. Run the installer and follow its steps. It adds a small driver, the part of Windows that carries the MIDI.
3. Open loopMIDI. Type a name in the box under the list of ports, or keep the one it offers, `loopMIDI Port`. Leia looks for `loopMIDI Port` by itself, so keeping that name saves you a step later.
4. Press the **+** button. The new port appears in the list.
5. Leave loopMIDI running. The port is only there while it runs. You can set loopMIDI to start with Windows from its icon by the clock.

If the page has moved, search the web for loopMIDI Tobias Erichsen.

Another free cable is LoopBe1, from Nerds.de: https://www.nerds.de/en/loopbe1.html. Its page says it is free for personal use only; for paid work its maker asks you to buy a licence after a 30-day trial. It gives you one cable. Pick it in **SEND TO**, and in your music program, as you would the loopMIDI port.

If a **Leia** port is already available in SEND TO, you can choose it instead of loopMIDI. The driver is optional and is not included with this standalone download.

## 3. Connect the keyboard

1. If you have a MIDI keyboard, plug it in first. Start `Leia.exe` from a folder you can write to so Leia can save your settings and sketch.
2. In **KEYBOARD IN**, at the top of the window, pick your keyboard. Until you do, Leia takes the first keyboard it finds and shows **(AUTO)** after its name. It prefers an available MPK225 over other suitable inputs. It keeps looking while ports come and go, so it finds a keyboard you plug in later. With REMEMBER SETTINGS on, Leia remembers your choice.
3. If your PC has no MIDI keyboard, pick **NONE (PLAY PAD ONLY)**, the last choice in KEYBOARD IN. Then you play from the PC keyboard with the play pad (section 6).

KEYBOARD IN never offers the cable Leia sends to, or Leia's own port. Reading back its own chords would make a loop.

## 4. SEND TO: where the chords go

1. In **SEND TO**, pick the device or interface output for hardware, or the virtual cable for software, for example `loopMIDI Port`. Until you do, Leia looks for the Leia port if it is installed, or else `loopMIDI Port`. Your own choice normally wins. If a saved output is refused by NEVER SEND TO THE INPUT KEYBOARD at startup, Leia returns to the automatic output choice. With REMEMBER SETTINGS on, Leia remembers it.
2. **NEVER SEND TO THE INPUT KEYBOARD** is ticked at first. It refuses any output with the same name as your keyboard, but different-named MIDI return routes can still loop. Keep it ticked unless deliberately routing to that keyboard's built-in sound engine. If you do, turn it off, choose the corresponding output port in SEND TO, and prevent MIDI echo and doubled notes (check Local Control).
3. Check IN and OUT in the display. Ticks mean the ports are ready; IN also ticks with NONE (PLAY PAD ONLY). A connection error stays in red at LATEST; click it for the relevant help.

### External MIDI hardware

1. Connect the instrument by USB MIDI, or connect a Windows-compatible MIDI interface's MIDI OUT to the instrument's MIDI IN. No virtual cable is needed.
2. Choose the device or interface in **SEND TO**. Choose **SMART** in MODE. In MENU under MIDI, set **INPUT CH** to ANY, **SEND CH** to the instrument's receive channel, and **BASS CH** to SAME.
3. Connect the instrument's audio output and hold a key. If using the PC keyboard, follow the Play pad steps below. The OUT tick confirms that Leia opened the port. Check for notes at OUT: and listen.

If no sound is heard, check power, MIDI cables and receive channel. Test in SMART with INPUT CH set to ANY. OFF and notes on unselected input channels keep their original channel. If the device has a MIDI activity indicator, check it. If MIDI arrives but there is no sound, check patch, volume, audio cables and mixer/headphones. If the port disappears, reconnect the device/interface; Leia retries. For doubled notes or feedback, disable direct keyboard routing or MIDI echo and check Local Control on keyboards with a built-in sound engine. Use PANIC if notes remain held.

To record chords, choose Leia's output as the MIDI input in a DAW or sequencer and record a MIDI track. External sequencers can record MIDI if supported; alternatively record the hardware instrument's audio.

## 5. The music program's MIDI input

1. Open your music program's MIDI settings.
2. Choose the cable, for example `loopMIDI Port`, as a MIDI input.
3. Set an instrument track to receive from the cable. Load a software instrument and enable input monitoring or arm the track as your program requires.
4. Avoid sending keyboard notes directly to the receiving instrument as well as through Leia; it can cause doubled notes.
5. Check the IN and OUT ticks in Leia and choose **SMART**. Hold a MIDI key. With a PC keyboard, open **MENU**, choose **PLAY PAD** under **TOOLS**, click the pad title bar and hold the physical key shown after LOWER ROW, FROM (Z on a US keyboard). Check OUT: while holding it and listen to the receiving instrument.

Some Windows MIDI drivers let only one program use a keyboard at a time. If the keyboard is busy, disable its input in the music program so Leia can open it.

Unassigned controls such as the pitch and mod wheels can pass through to the instrument. Controls assigned to Leia can be consumed by it. The dedicated CLOCK IN port supplies tempo to Leia and does not forward its clock to the instrument.

## 6. Every control, in window order

### Title bar

- **The logo**: a click switches between the dark and the light look.
- **PRESET** shows the last loaded or saved preset name (or NONE) and opens the preset panel (see "Presets" below).
- **MENU** opens the menu (see "MENU" below).

### Ports

- **KEYBOARD IN**, **SEND TO** and **NEVER SEND TO THE INPUT KEYBOARD**: sections 3 and 4.
- Connection indicators IN and OUT are in the display; errors appear at LATEST (section 7).

### Key row

- **KEY**: the tonal centre, or home note, of the harmony. With KEY set to C, C is the note the harmony is centred on.
- **SCALE**: the notes SMART uses to organise its chord choices. For example, C MAJOR uses C, D, E, F, G, A and B. RANGE controls choices with notes outside the scale.
- **OFF**, **SMART**, **FREE**, **SKETCH**: the mode.
  - **OFF**: original note pitches and channels, without chord generation. Shared raw-note owners are coalesced. Controls normally pass through except CHORDS ON/OFF and messages captured during learning. Release held keys and play again when switching modes. The display names held notes and recognized chords, including inversions; `?` means no known chord matches.
  - **SMART**: chooses chords from KEY and SCALE; RANGE and LEAD TO can allow outside notes.
  - **FREE**: plays the selected chord shape from each played or mapped note. WHITE KEYS and SNAP TO KEY can change the note used.
  - **SKETCH**: eight assigned white MIDI keys play the eight visible sketch cells. An empty sketch is silent. The chord palette remains available for composing. See "Sketch" below.

### Play row

An octave spans 12 semitones, from one note to the next of the same name. The root of a chord is the note it is named after, such as C in C major; it need not be the lowest sounding note.

- **VOICING**: how the notes of a chord are spread. Close packs them together, Drop-2-and-4 drops alternating voices (a triad doubles the bass on top), Wide spreads the upper notes an octave higher, keeping the bass low; Voice leading tries to minimise movement from the previous voicing (SMART keeps the required bass note name; FREE can use inversions), Drop-2 opens a close inversion by dropping its second-highest note an octave, keeping the required bass low, and Rootless removes the root when enough notes remain, replacing the fifth with a 13th on some dominant chords (which may be outside the scale: G7 in C harmonic minor substitutes E natural for D); simple chords use Close and a required slash bass stays, and Original uses the written note spacing of the chord definition when the root is the bass; a different required bass uses Close. If no voicing fits near a MIDI limit, the mapped note plays (plus BASS if possible).
- **KEYS**: ALL KEYS lets every key play a chord according to the selected mode and mapping; WHITE KEYS maps white keys to scale notes in order and black keys to other notes, before SMART chord selection or FREE scale snapping. With five scale notes the sixth white key enters the next octave. CHROMATIC leaves the keyboard unchanged. In SKETCH mode this becomes **SKETCH KEYS**, the eight-key playback range.
- **BASS** adds the lowest note an octave below the chord when possible, or supplies the root for a rootless voicing. A five-note voicing may drop a doubled bass or the highest note to make room; in a full six-note voicing it lowers the bottom note instead. MENU > MIDI > BASS CH can route that bass note to a separate instrument; SAME keeps it with the chord. Pins and sketch chords keep their pitches, not separate bass routing.
- **LATCH** keeps a released chord sounding until the next one. Turning it off releases latched chords, not keys still held. The receiving instrument may sustain notes longer.
- **HUMANIZE** is off by default. It adds a small timing spread (up to 6 ms), varies velocity and emphasizes the highest note. MIDI-clock-tick placement is preserved; OFF uses original pitches without humanizing them.
- **STRUM** plays the notes one after another. The row under FAMILY sets **RATE** (the gap between notes), **DIRECTION** (UP, DOWN or ALTERNATE) and **LENGTH** (RING holds the notes; ONE STEP ends the previous note as the next starts unless that pitch is also in use elsewhere; the last note stays held). The **SYNC** switch beside RATE (SYNC TO TEMPO) picks its unit: off, RATE lists milliseconds (VELOCITY: harder is faster); on, it lists 27 note values, 1/1 DOTTED down to 1/256 TRIPLET (1/128 TRIPLET by default), short forms such as 1/16T in the box and full words in the list.

#### Following your music program's tempo

For your own tempo, select CLOCK IN: NONE, switch SYNC on and choose TEMPO (20-300 BPM in 5-BPM steps) or tap TAP four times. A pause over two seconds restarts TAP; choose very slow tempos directly. A RATE of 1/4 means one beat between notes. For a hardware clock source, choose a separate MIDI input in CLOCK IN. Clock received on KEYBOARD IN is forwarded, not used for strum timing. To follow your DAW instead:

1. In loopMIDI, make a second cable, for example "Leia Clock".
2. In your music program, send MIDI clock to Leia Clock only, and switch Leia Clock off as an input there. Never send clock to the SEND TO cable.
3. MENU > MIDI > **CLOCK IN**: pick Leia Clock. CLOCK IN never offers SEND TO's cable, KEYBOARD IN's port or Leia's own port, and nothing received on it is passed on.

Once running clock timing is established, note values of one clock tick (1/64 TRIPLET) or longer are timed relative to the clock, so a slow arpeggio follows tempo changes; shorter ones use the measured tempo at attack. The first newly needed note starts immediately, not snapped to a beat. The display's fourth line shows `CLOCK 120.0 BPM` (clock ticks arriving, measured tempo), `CLOCK STOPPED` (the source sent Stop or clock ticks stopped arriving; the last tempo is kept), `CLOCK --` (open, no tempo yet) or `CLOCK X` (the clock port is unavailable; check LATEST; missing or busy ports retry, refused ports need another selection). Clock reception and readout work independently of SYNC. With SYNC off, new strums use milliseconds or VELOCITY; an existing tick-timed strum keeps following the clock. With no clock running, new synced strums use **TEMPO** (MENU > MIDI, 20 to 300 BPM, 120 at first, picked or tapped with **TAP** four times). TEMPO and TAP are Leia's own (internal) clock, and Leia sends no clock of its own, so whenever CLOCK IN is set to a port they are greyed, running or not: they can be changed only with CLOCK IN at NONE. While greyed, TEMPO shows the clock's tempo rounded to a whole BPM (20-300). After stop or loss it keeps that value; new synced strums use it until clock runs again. Stop, restart or loss of clock leaves scheduled notes at their existing times; they stop following further clock changes rather than pausing or being cancelled. If NONE has no effect for a missing or refused port, make that port available and eligible again, or select another eligible port before choosing NONE. ALTERNATE starts again at UP after all chord keys have been released for one beat with SYNC on, else 500 ms. A new strummed chord cancels waiting notes; already-sounding shared pitches are not struck again. Releasing its key cancels waiting notes unless LATCH is on. Changing STRUM on or off cancels waiting notes (including delayed HUMANIZE notes) but does not end notes already sounding. Release held keys and play again if a chord remains incomplete. RATE, DIRECTION and SYNC affect new strums; changing LENGTH can affect queued steps. A held CHORD SELECT replay keeps its direction. Older settings files load their millisecond gap (`strumms=`) as RATE's milliseconds. The help part "Tempo and STRUM" has the steps for Ableton Live, FL Studio and Bitwig Studio.

### Mode row

SMART and FREE have different chord-generation controls. In SKETCH, the SMART chord palette remains available for composition: EXTENSIONS, RANGE and LEAD TO shape the palette, not the saved pitches. With SCALE set to CHROMATIC, RANGE and LEAD TO are inactive. BASS, LATCH, STRUM, SYNC and HUMANIZE are inactive for sketch MIDI playback; their settings are kept for SMART and FREE.

- **EXTENSIONS** (SMART): sets the preferred richness of automatic chords, from triads (three notes) through 7ths, 9ths, 11ths and 13ths. These numbers name intervals from the root, not the number of pitches. Leia chooses a simpler chord where needed to fit the scale. Other shapes can still be offered in CHORDS FOR. EXTENSIONS also guides FITS NEXT.
- **RANGE** (SMART): IN KEY offers scale chords; a note outside the scale uses the nearest scale note's chord list (ties go down), but keeps its own choice. IN KEY + OUTSIDE also offers selected chords with notes outside the scale; ANYTHING adds the wider vocabulary. An A7 chord in C MAJOR, for example, contains C-sharp, which is outside the scale. LEAD TO can add chords outside the scale even with IN KEY. RANGE filters chord definitions, not every pitch in the final voicing. If no chord matches, Leia still offers a simple chord so the key can play.
- **LEAD TO** (SMART): aims the chord lists at one chord of the key. Pick a step of the scale, for example vi (Am) in C major, and every note that can lead into it gets a group of chords that move into it: its dominant (E7), a richer dominant, the chord a half step above that slides down into it (Bb7), and the diminished chord a half step below (G#dim7). Set to OFF, the lists are as usual. A chosen lead chord remains selected while it is offered; otherwise Leia uses the default until it is available again. After changing SCALE, an old target can stay active even when not offered, or show OFF until its degree exists again. In a non-chromatic scale choose OFF or an available target again.
- **FAMILY** (FREE): the kind of chord shape: major, minor, dominant, altered, sus, diminished and augmented, 6ths and add9, quartal and power chords. Choosing a family selects its first shape. The list contains all families; pick any shape for every unpinned key. With Close and ALL KEYS, and BASS and SNAP TO KEY off, Major gives C-E-G on C and D-F#-A on D.
- **SNAP TO KEY** (FREE): moves the played note to the nearest scale note (ties go down), not the other chord notes.

### The 12 note tiles

They show configured chords with Roman numerals; pins can override them. In SKETCH mode, they are the composing palette, not the assignments of the eight MIDI trigger keys. Roman numerals usually identify the chord root relative to KEY using major-scale intervals. Some labels instead name a target chord (V7/ii); a flat fifth can read bV. A slash in an actual chord name (C/E) denotes the bass. I is the home chord; V is a chord on the fifth above the home note. For example, C major is bIII in A minor. Lowercase numerals mark minor, diminished or half-diminished types; a small circle indicates a diminished chord. The chord name and suffix identify its exact type. Unselected tiles are shaded outside the scale or dimmed in OFF. An arrow such as C# > C shows a mapped note. The triangle marks KEY; bright corners mark the selected tile. In SMART or FREE a lamp marks a held chord. An asterisk marks a custom chord; a small square beside a tile's lamp means the most recently played key mapped to that tile is pinned. Other pinned octaves may not be marked; it can be absent until a pinned key is replayed after reopening.

### The chord list

Click a tile to see its choices; in SMART, playing the key also selects its tile. The list groups its options:

- **MAIN**: chords built on that note.
- **BASS**: other chords with that note at the bottom.
- **LEAD TO**: chords that move into the chord LEAD TO aims for (secondary dominants, tritone substitutes, leading-tone chords), only when LEAD TO is set.
- **OUTSIDE**: selected outside choices with RANGE set to IN KEY + OUTSIDE or ANYTHING; also some raised-fourth (#IV) chords whose notes fit the scale.
- **OTHER**: outside the key, only with RANGE set to ANYTHING.

Function labels can include: tonic (home, I), subdominant (IV), dominant (V, pulls home), supertonic or predominant (ii, often before V), mediant and submediant (iii and vi, tonic substitutes), relative major or minor, leading-tone chord (vii°), subtonic (major chord on the lowered 7th), #IV (raised fourth: a major chord on the 4th raised by a half step, grouped under OUTSIDE), secondary dominant (the V of another chord), tritone substitute, passing diminished, borrowed chord (from the other key on the same home note) and Neapolitan (major chord on the lowered 2nd). "3rd, 5th or 7th in bass" means that note, not the root, is at the bottom.

Click a row to make it that note's chord. The > marks the chosen chord, not sounding notes. The right column lists the chord definition's notes without octaves, not necessarily the sounding pitches; DEFAULT marks the automatic choice. Each note keeps its own choice. Custom choices transpose with KEY, and unavailable choices temporarily fall back to their default until offered again.

### The action row

- **RESET NOTE** and **RESET ALL**: in SMART or SKETCH, restore the default chord for this note or all notes; in FREE, RESET NOTE chooses the family's first shape and RESET ALL the first Major shape. Neither clears the sketch or pins.
- **PANIC** (all notes off): clears Leia's tracked notes and queues and attempts note-off, sustain-off, All Notes Off and All Sound Off on all 16 channels. It can also silence other notes on that output. If sound persists or the output is lost, stop it at the receiving instrument.
- **PIN LAST**: pins the newest LAST PLAYED chord to its exact key; it never unpins.
- **UNDO PIN**: undoes the last pin change for the key of the newest LAST PLAYED chord. To target an earlier key, play that exact key again first. Each key has one undo level, not saved across sessions.
- **UNPIN ALL**: press it, then **CONFIRM UNPIN**, to unpin every key. This cannot be undone; Esc cancels before confirmation.

In SMART or FREE, a pinned key keeps up to five exact pitches despite changes to key, scale, voicing, BASS, CHORD SELECT or presets. A chord with six distinct pitches loses the highest when pinned; use SKETCH to keep all six. Replay uses the new key velocity; STRUM, LATCH and HUMANIZE can still affect playback. A pin is for one exact MIDI note number across chord-generating channels, not every octave. Hover the tile for pinned keys in HINT, as space permits; if cut off, play the exact key in SMART or FREE and check its square or history. With REMEMBER SETTINGS on, pins are kept in the settings file and come back next time. Presets do not keep them.

**PIN versus SKETCH:** PIN builds a personalized chord keyboard: play C4 with a Cmaj7 voicing and press PIN LAST, and C4 keeps those pitches even if the scale changes. C5 remains independent. SKETCH builds an ordered progression, for example Cmaj7 - Am7 - Dm7 - G7. It can be rearranged and played with assignable trigger keys, without changing the original chord keyboard. Choose PIN for a fixed key assignment, SKETCH for composing or performing a sequence. Entering SKETCH disables pin playback and editing; it does not erase any pins. Returning to SMART or FREE restores them.

### LAST PLAYED

The row under the buttons shows up to five recent SMART or FREE chords, newest on the left. Repeating the newest key and pitches does not add another entry. Click one, or move to it and press Enter or Space, to pin it to the exact key it was played on; nothing plays. Click a matching pinned entry to unpin it; after pinning a six-note chord, replay the key before pinning or unpinning again. Repeating PIN LAST can overwrite its undo. LAST PLAYED and pin undo history are not saved. PIN LAST follows this history, not the recent OFF note or audition that ADD TO SKETCH would save. If no voicing fits and Leia falls back to a note, ADD TO SKETCH captures that result; PIN LAST still follows the previous history. In OFF the editor can still edit pins from earlier SMART or FREE history. In SKETCH, pin editing is inactive, but dragging a chord from this row into the sketch still works.

### Sketch

The sketch collects chords and single notes in order. It stores pitches and velocities, not timing. It holds up to 9999 entries and is kept in the settings file; presets never change it.

#### Playing the sketch on MIDI keys

1. Choose SMART, FREE or OFF. Play a chord or note, release it, and press **ADD TO SKETCH**. Repeat for each entry. You can also drag palette tiles directly into empty cells while in SKETCH (no ADD TO SKETCH needed).
2. Choose **SKETCH** in the MODE row.
3. Open **SKETCH KEYS** and choose a range starting on any available white MIDI key. With C4-C5 selected, the assignments are:

| Cell | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| MIDI key | C4 | D4 | E4 | F4 | G4 | A4 | B4 | C5 |
| Example | Cmaj7 | Am7 | Dm7 | G7 | Empty | Empty | Empty | Empty |

C5 is the eighth trigger, not a repetition of the first slot. Choose another range, such as D4-D5, to suit your keyboard. The display lists the actual assigned keys.

4. Play the occupied cells. MIDI uses the stored pitches at the incoming key velocity; it does not regenerate chords, transpose them to the trigger, add BASS or apply STRUM, LATCH or HUMANIZE. Empty cells, black keys and keys outside the range are silent on the chord input channel. Other channels follow the normal routing rules.
5. PAGE < and PAGE > change which eight chords those keys access. The display names the latest held MIDI chord (or AUDITIONING during preview), and marks every held cell still in its original visible position.

Multiple MIDI keys can be held together. Shared pitches remain sounding until their last owner releases them. Page changes and edits do not change the notes of keys already held; the next press uses the current page. An unassigned sustain pedal on INPUT CH is also routed to the chord output. PANIC clears Leia's notes and attempts to silence the output. Entering OFF or entering or leaving SKETCH releases generated notes. SMART to FREE or FREE to SMART need not release held notes. SMART and FREE restore the original chord keyboard, including pins.

#### Composing and editing

- **The sketch status line** says where the sketch stands, for example `SKETCH 3/11`. The eight cells are always visible.
- **ADD TO SKETCH** (also Insert or Ctrl+Enter in the main window, with no menu open) adds the last played or auditioned chord or single note, with its exact pitches and displayed name. The new chord becomes current; the displayed page stays put. Nothing is added before you have played something. In OFF, raw playing captures only the last note on INPUT CH, not a chord formed by holding several notes. A strummed chord is saved in full even if you release it early.
- **PLAY PREVIOUS** and **PLAY NEXT** play the chord before or after the current one while you hold them, and turn the page when needed. MIDI sketch triggers also select the current item for stepping. At the ends they go round from the last chord to the first, unless you untick MENU > SKETCH > WRAP AT THE ENDS; then stepping past either end replays that end chord. After restarting with a saved sketch, PLAY NEXT starts at the first chord and PLAY PREVIOUS starts at the last (first if WRAP is off).
- **UNDO SKETCH** and **REDO SKETCH** (Ctrl+Z and Ctrl+Y) step back and forward through up to 64 edits in the current session. Focus the SKETCH row before using Ctrl+Z or Ctrl+Y. A new edit clears redo history.
- **The eight cells** show eight chords at a time; **PAGE <** and **PAGE >** turn the page. Hold a cell, or press 1 to 8 on the number row or the number pad, to sound its chord at the saved velocities. It stops when you let go. Hover cells for pitch details.
- **Drag and drop**: drag from a note tile, chord list, LAST PLAYED or FITS NEXT onto a sketch cell to insert before it (or append at an empty cell). In OFF, tiles supply single notes and the list cannot supply chords. If the last page is full but the sketch has room, drop onto its last cell then MOVE RIGHT to append. Drag a sketch chord to another position (an empty destination means the end), or outside the sketch to remove it. Hover PAGE < or PAGE > to change pages, or scroll while dragging over the sketch. The lifted cell follows the mouse, keeping its name visible while the destination highlights. The list stays unchanged until drop, but starting a cell drag auditions it. Esc cancels the edit, not page or selection changes; UNDO SKETCH reverses an edit and REDO SKETCH repeats it. Tile/list chords use the displayed pitch class in the MIDI middle-C octave and current chord settings (including retained BASS), ignoring pins and WHITE KEYS. To copy a pin, play its key in SMART or FREE then ADD TO SKETCH; LAST PLAYED retains its pitches and uses the current velocity (the trail does not store per-note velocities).
- **Changing it**: right-click a saved cell (or press Shift+F10 or the menu key on it) for INSERT LAST PLAYED HERE, REPLACE WITH LAST PLAYED, MOVE LEFT, MOVE RIGHT and REMOVE FROM SKETCH. The LAST PLAYED commands use the last played or auditioned chord or note, not just the history row. From the keyboard, Delete removes the cell with the focus, and Ctrl+Left and Ctrl+Right move it one place. Insert and replace need a played or auditioned item. At 9999 entries no new cell can be added, even if the last page shows an empty cell. Remove an entry first; replacing or moving existing cells still works. MOVE LEFT and MOVE RIGHT stop at the ends. MENU > SKETCH > CLEAR SKETCH acts immediately; UNDO SKETCH brings it back.
- **FITS NEXT**: up to five in-scale chords after the latest played (not just auditioned) chord or note, or a changed sketch selection, ranked by shared pitch classes (note names), pitch distance and harmonic preferences. Re-selecting the same cell can keep the previous played-note context; select another cell and return, or play the intended chord again. RANGE does not widen these suggestions. Each shows its name first, then its Roman numeral, for example Dm7 ii7. The named root need not be the lowest sounding note. Hover for pitch details. Hold one to hear it without changing the suggestions; drag it into the sketch, or hear it and press ADD TO SKETCH. Change the key or scale and the row follows. Suggested pitches stay close to the preceding notes, independent of VOICING. With no played or selected chord or note, the row says `PLAY A CHORD TO SEE FITS NEXT`; if none fits it says `NOTHING IN THIS SCALE FITS AFTER` and the chord name.

### The bottom line

HINT describes the control under the pointer, or the keyboard focus when the pointer is clear of controls. Tab also reaches grey controls. For a grey control it may explain why it is unavailable. A connection error replaces the hint with CLICK LATEST FOR CONNECTION HELP.

### Presets

A preset keeps chord generation settings, such as scale, chord choices and voicing, with or without the key, under a name. **PRESET** in the title bar opens the preset panel:

- At the top: **NAME** and **SAVE PRESET**, then **INIT PRESET**, **UNDO PRESET LOAD** and **DELETE PRESET**, followed by **COPY AS TEXT** and **PASTE PRESET**.
- At the left, **GROUPS**: **USER** for your own presets, then the built-in groups (JAZZ, GOSPEL, MELANCHOLY and others), each with its number of presets.
- At the right, the chosen group's presets. The list scrolls with the mouse wheel, its scroll bar, Page Up, Page Down, Home and End; a typed letter goes to the next preset starting with it.
- The chosen group is filled in the title bar's colour and joined to its list on the right, like a tab. A group with more than one kind of preset shows each kind (MAJOR, DORIAN, LEAD-INS ...) as a filled heading; the keys step over headings. A light band marks the chosen row; > marks the last loaded or saved preset and its group, not whether settings still match. Keyboard navigation moves a ring from preset to preset; the ring shows once you navigate with the keyboard. The mouse only lights the row under it, and the light goes the moment the mouse leaves.
- Point at or navigate to a built-in preset for its description in HINT. Left reaches the groups; use Up or Down, then Right or Enter to choose a group. Up past the first preset reaches the actions. A click on a preset loads it and the panel stays open, so you can try one after another. Enter loads it and closes the panel. Esc, or a click outside, closes it. While typing NAME, Esc first ends typing and keeps the text; Esc again closes. Up or Down also ends typing and navigates.

To save: click NAME, erase an existing name with Backspace, and type a name (up to 32 characters: unaccented English letters, numbers, spaces or punctuation; not filename symbols like / or :, or names like CON). Use a name different from built-in presets. Press SAVE PRESET (or Enter while typing). For an existing name, press REPLACE PRESET, then CONFIRM REPLACE. Choose **WITH KEY** to restore the saved key on load, or **WITHOUT KEY** to keep the current key. When replacing a USER preset, Leia starts with its saved key option. **DELETE PRESET** deletes the selected USER row, not NAME or the hovered row. Highlight it by keyboard if you do not want to load it (a click loads it). Press CONFIRM DELETE; another pick or Esc cancels. **INIT PRESET** restores the default musical settings and clears the active preset name. It keeps OFF as it was, along with pins, sketch contents, saved presets, MIDI connections and channels, millisecond RATE, SYNC, CLOCK IN, TEMPO, learned controls and appearance settings. It resets note-value RATE, LENGTH and DIRECTION. **UNDO PRESET LOAD**, immediately after INIT PRESET, restores the earlier chord setup and preset name, not deleted USER files. After browsing presets consecutively, it restores the setup before the browse. Undo is available during the current session until saved router settings change. If a preset added a previously unassigned CHORDS ON/OFF binding, undo may leave it assigned; use MENU > MIDI CC > CHORDS ON/OFF > CLEAR if needed.

A preset brings back the key (unless saved without), scale, SMART or FREE, extensions, range, voicing, LEAD TO, family and shape, and the chord chosen for every note. Ordinary selection preserves KEYS, SNAP TO KEY, BASS, LATCH, HUMANIZE, STRUM, LENGTH, DIRECTION, RATE and SYNC TO TEMPO. It also leaves alone the pins, the sketch, most learned MIDI controls, MIDI ports and channels, OFF, the look and size. Pins still override the new chord choices. The learned CHORDS ON/OFF assignment can be included in a preset; check it after loading. An untuned preset clears the tuning table. Loading or initializing a preset releases generated notes first. Saving a preset in SKETCH saves the SMART palette, not the sketch sequence or playback mode. Presets are plain text files in the `presets` folder next to the settings file.

#### Sharing presets as text

Open PRESET and choose COPY AS TEXT to copy the current chord setup, including unsaved changes. Choose WITH KEY or WITHOUT KEY as when saving. Paste the text into a message or a UTF-8 text file. You can share it between standalone Leia and the plugin.

To receive a preset, copy its complete text and choose PASTE PRESET. Leia checks it and saves a new preset in USER without loading it. A name already in use receives a numbered suffix. Select the imported preset when ready to play it. PASTE checks all stored choices, including dormant SMART choices. If PASTE PRESET says A chosen chord is unavailable, restore the SCALE, RANGE or LEAD TO settings that offer the chord, then copy again. If the choices cannot be offered together, save a backup, choose SMART, then use RESET NOTE on affected tiles or RESET ALL; then copy again. Newer-format presets may skip unknown or invalid lines and report them. Check the loaded settings.

Copy the complete, unedited preset text (at most 64 KB when saved as UTF-8). Ports, pins and the sketch are not shared. Standalone learned toggle assignments are not DAW parameter mappings. Use validated PASTE PRESET rather than copying arbitrary files into the presets folder.

### MENU

MENU, the tray menu, the preset panel and every drop-down list are drawn by Leia itself. Inside these ordinary menus the arrow keys, not Tab, move a ring. Help has its own Tab navigation. In drop-down lists and the preset panel, Page Up, Page Down, Home and End jump and a typed letter goes to the next row starting with it. Enter or Space picks the row with the ring, and Esc or a click outside closes (Esc first ends NAME typing in PRESET). The ring shows after keyboard navigation. The mouse only lights the row under it, and the light goes the moment the mouse leaves that row; it never moves the ring. A click picks. Main MENU stays open for toggles, size and drop-down changes; other actions may close it.

- **VIEW**: **DARK** or **LIGHT**, **COLOUR-CODED CONTROLS** (turn off to remove control-group colours), then the window sizes 1X, 1.2X, 1.5X, 2X, 3X and 4X. Every size stays sharp. A chosen size is retained even if the window exceeds the screen. Choose a smaller VIEW size if it does not fit; Esc closes Help even if CLOSE is off-screen. Dragging the window's edge snaps it to the nearest size that fits.
- **TOOLS**: **PLAY PAD** opens the play pad (below). **SWITCH KEY** picks the key that flips the pad's KEYS switch from any window: F9 (the default), F8, SCROLL LOCK or NONE.
- **SKETCH**: **WRAP AT THE ENDS**, **CLEAR SKETCH**, **EXPORT SKETCH .MID**, **EXPORT SKETCH SHEET** and **OPEN EXPORTS FOLDER**. The two exports require at least one saved chord or note and open a panel: set **TEMPO** (20 to 300), **STEP** (how long each chord lasts: 1 beat to 4 bars, each bar four beats) and, for MIDI export only, **MIDI CHANNEL**, then press **SAVE AS...**. OPEN EXPORTS FOLDER opens the default export folder. The .MID exports all chords at the chosen STEP with their saved velocities, one channel and no strum timing or separate bass routing. The sheet lists names, pitches, tempo and step length without velocities. Neither export can be imported as editable sketch cells; keep the settings file.
- **MIDI**: MIDI has 16 channels, like separate lanes on one cable. **INPUT CH** (1 to 16, or ANY): only notes on this channel make chords; notes on other channels retain their channels, except learned controls. ANY accepts all channels; SMART/FREE share identical MIDI note numbers from different channels as one key, so avoid overlapping them. SKETCH keeps separate channel owners. **SEND CH** (1 to 16, or SAME): the channel generated chords use; SAME follows the selected input channel (channel 1 when INPUT CH is ANY). **BASS CH** (1 to 16, or SAME) routes the generated bass note; SAME follows SEND CH. Choose another channel for the bass note; a separate bass instrument needs a music program that can route MIDI channels separately. All three are local settings, not shared presets. Changing them releases generated notes; held raw notes keep their original channel. Unassigned sustain, modulation, pitch bend and keyboard All Notes Off normally pass on incoming channels; route controllers to SEND CH or BASS CH if necessary. SKETCH also routes unassigned sustain and All Notes Off on INPUT CH to the chord output. One row: **CLOCK IN** (NONE or a MIDI input), **TEMPO** (20 to 300 BPM) and **TAP** (four taps set TEMPO); TEMPO and TAP are greyed whenever CLOCK IN is a port: see STRUM above. CLOCK IN, TEMPO and SYNC are kept in the settings file, never in presets. Tuning: some scales, such as the Arabic maqams and Indian thaats, use notes between the piano's keys. Leia always sends ordinary piano notes and keeps a tuning table (cents for each scale key above KEY) for your instrument to play. The tuning table does not change SCALE or chord generation. **LOAD .SCL...** reads a Scala scale file (.scl, the common tuning format; a .kbm beside it is checked for warnings only; Leia keeps 1/1 on KEY) and puts each note on the nearest key. It accepts octave-repeating scales of up to 12 notes fitting separate keys; an invalid .scl changes nothing and the status line says why. **SAVE .SCL** writes the table as a .scl and a .kbm that puts the scale's first note on KEY: load both in your instrument to hear the exact tuning. SAVE .SCL is greyed while there is no table. Choose a fresh filename or back up both files first. They are saved separately; if saving fails, one may already have changed. Changing SCALE in the menu clears an old tuning table; selecting the same SCALE or changing KEY retains it. A legacy scale-knob assignment may retain it. Presets can carry a table too (Rast, Bayati, Saba and the six thaats); their names keep "(approx.)", since Leia's own notes stay 12 equal steps.
- **MIDI CC**: see below.
- **APP**: **REMEMBER SETTINGS** (on at first) loads your settings at start and saves them as you go. **X HIDES TO TRAY** makes the window's X button hide Leia to the tray instead of quitting, if the tray icon is available. **OPEN LEIA ON STARTUP** registers Leia to run when you log in, hidden in the tray when available. If you move Leia.exe, enable this option from its new location; the old path no longer matches. Registration is not proof of a successful launch.
- **HELP**, beside QUIT on the final row, opens the help window at its first part, "Start here". The tray menu's HELP does the same. A click on a red connection error in LATEST opens it at the part that matters now instead (the cable steps while the keyboard or the cable is not working). See Keys in the window below for Help navigation.
- **QUIT** exits Leia.

### MIDI control assignments (MENU > MIDI CC)

Unassigned controller messages can reach your MIDI destination; assigned controls are used by Leia. On an MPK225, if SET TO says TURN K5, turn K5 first to assign CHORD SELECT automatically; other nonstandard controls may be taken instead.

1. MENU > MIDI CC > **CONTROL**: pick the job.
2. Press **LEARN** (it reads CANCEL while it waits; press CANCEL to stop), then send a MIDI CC from the selected MIDI input (or press a MIDI note-sending button or pad for a discrete action). **SET TO** shows the assigned message and channel or K knob name; while OFF it shows OFF: PASSES or OFF: TOGGLES. Release and press again to use the assignment. Esc closes MENU first; Esc in the main window cancels learning. CCs 0-119 can be learned, but not pitch bend or pressure. Check LATEST if LEARN does not finish.
3. **CLEAR** forgets the assignment and restores normal MIDI handling. To prevent automatic K5 learning, choose CHORD SELECT and CLEAR. Reassigning the same MIDI control to another job removes its old assignment.

The jobs:

- **CHORD SELECT** steps through the last played note's choices in SMART, or changes the shared chord shape in FREE. A CC knob or slider steps through choices; a switch pedal sending 0/127 advances one choice per press. Choices stop at either end, without wrapping. Holding an unpinned chord lets you change it immediately.
- **PIN LAST**, **UNDO PIN**, **ADD TO SKETCH**, **PLAY NEXT**, **PLAY PREVIOUS**, **PAGE <** and **PAGE >**: a press does what the button of the same name does. A CC above 63 counts as a press; return to 63 or below before pressing again. A MIDI key or pad works too. PLAY NEXT and PLAY PREVIOUS sound the chord while held.

- **CHORDS ON/OFF**: each press toggles chord generation; OFF uses original pitches and channels. The same action is available on F10 in play pad modes, unless assigned to PANIC.

Learned controls match their assigned channel even outside INPUT CH. MIDI note buttons press at any positive velocity and release on note-off or zero velocity; PC pad notes are not learnable. In SKETCH, learned chord-select and pin actions remain assigned but inactive. Lift sustain before learning it, because assigning a pedal takes it away from normal sustain while chords are on. Release held controls before switching into or out of OFF, clearing or reassigning. If a learned action stops responding after a mode change or reconnect, return to a chord mode, release it and try a complete press/release cycle before pressing again. Use PANIC for stuck notes, sustain or auditions; if output is unavailable, stop sound at the instrument. OFF normally passes other learned controls, except messages captured during learning. With REMEMBER SETTINGS on, learned controls survive restarting Leia. Most are excluded from presets; CHORDS ON/OFF can be included.

### Play pad

The play pad plays notes from the PC keyboard into Leia, as MIDI keys would, with the same mode, chords and pins. Open it with MENU > TOOLS > PLAY PAD or with F9.

- **The keys go by position**, so any keyboard language works. Lower row (Z X C V B N M , . / on a US keyboard): white keys from C; the row above it (S D G H J L ;): the black keys. Upper row (Q W E R T Y U I O P [ ]): white keys an octave higher; the number row (2 3 5 6 7 9 0 =): its black keys. The pad shows the letters of your own layout and where each row starts. The pictured keys are indicators, not mouse-playable.
- Number pad - and + (or Page Down and Page Up) move both rows an octave; number pad / and * change the velocity. Shift plays a key at the accent velocity. Pause or Escape ends all notes. On the pad, Up and Down step CHORD SELECT, Left and Right change EXTENSIONS in SMART or FAMILY in FREE (selects the first shape), Enter is PIN LAST, Backspace is UNDO PIN, Insert is ADD TO SKETCH, and Ctrl+Z/Y undo/redo sketch edits if the main window's focus is in SKETCH. Number pad 1 to 8 play sketch chords in view, even with Num Lock off. With the default pad octave and C4-C5 sketch range, Q W E R T Y U I also play cells 1-8 on a US keyboard. F10 toggles chords unless assigned to PANIC.
- **The KEYS switch**: PAD IN FRONT, how the pad starts, plays only while the pad is the window in front, so note-row keys type normally in other programs; the switch key still works if available. ALL WINDOWS lets the two note rows and number pad - and + play in other programs, so your music program can stay in front. Leia keeps its own window shortcuts. Those keys do not type in other programs while it is on; other keys normally pass through, including Ctrl, Alt and Windows shortcuts; the switch, chord toggle and panic shortcuts still work. The tray icon then gets a coloured corner.
- F9 (or the key chosen in MENU > TOOLS > SWITCH KEY) can flip the switch from any window. With the pad closed it opens the pad in ALL WINDOWS. A chosen key is not proof it was registered. If it does not work, use the pad switch or tray menu, or choose another key, even if LATEST says it was selected.
- Switching it off, closing the pad, locking the PC or sleep releases notes played from the PC keyboard. Moving focus away from the pad releases its notes, including latched chords; in ALL WINDOWS you can play new notes in the other window. Quitting releases Leia's own notes and attempts to silence the connected output. Leia always starts on PAD IN FRONT.
- A program run as administrator does not pass its keys to Leia: in that window the note rows type as usual.
- Some music programs stop listening to MIDI while another window is in front. If yours does, turn on its setting to keep listening in the background.

### Tray icon

The tray is the row of small icons by the clock, at the bottom right of the screen. Leia's icon there shows the mode by its shape: a chord with a sparkle for SMART or SKETCH, the plain chord for FREE, one note for OFF. The tray menu shows the selected mode.

- A left click shows or hides the window.
- A right click opens the tray menu: MODE, KEY, SCALE, MIDDLE C NAME, PLAY PAD, KEYS: ALL WINDOWS, ALL NOTES OFF, then **SHOW WINDOW**, **HELP** and **QUIT** on the last row.
- **MIDDLE C NAME** (C3, C4 or C5): makers number their octaves differently, so the C in the middle of a piano (MIDI note 60) is called C3, C4 or C5. Pick the name your music program uses. It changes only the names shown, never the notes sent.
- Minimise keeps the chords running and hides Leia in the tray when available (otherwise it stays on the taskbar). X quits unless X HIDES TO TRAY is ticked and Leia's tray icon is registered; check the hidden-icons area if it is not in view.

### Keys in the window

- Tab and Shift+Tab move to the next and the previous control; the arrow keys move to the nearest control that way; Up and Down move inside the chord list; Page Up, Page Down, Home and End jump.
- Enter or Space presses the enabled control with focus; Tab can also reach grey controls without enabling them.
- Esc cancels a sketch drag, a CONFIRM or a LEARN; while typing a preset name it ends typing and retains the text.
- With menus closed, Insert or Ctrl+Enter: ADD TO SKETCH. Ctrl+Z and Ctrl+Y: UNDO SKETCH and REDO SKETCH when focus is in the SKETCH row.
- Hold 1 to 8 to play a visible sketch cell. Hold Enter or Space on a focused sketch cell, FITS NEXT suggestion, PLAY PREVIOUS or PLAY NEXT to hear it; release to stop. With focus on a cell, Delete removes it; Ctrl+Left or Ctrl+Right moves it; Shift+F10 opens its edit menu.
- In Help, click a topic or use Up and Down in the list; Left returns to the list. Page Up, Page Down, Home, End or the wheel scroll. Tab and Shift+Tab cycle through the topic list, links and CLOSE; Enter opens a link or closes Help when on CLOSE. Press Left to return from a link before selecting the same topic again. Esc closes Help. Drag to select text or Ctrl+A to select the entire current topic; Ctrl+C copies the selection. Right-click text for COPY or SELECT ALL, or a link for OPEN LINK or COPY LINK.

## 7. Connection and activity messages

IN and OUT ticks indicate whether MIDI ports are ready (IN also ticks for PLAY PAD ONLY), not whether a receiving instrument sounds. SENT in SMART or FREE lists the intended chord when the last played chord matches the selected tile, even if a strum was interrupted. It can be blank. OUT: combines distinct pitches across all channels successfully sent to the output and not yet turned off (OUT: -- means none, OUT: ? means unknown, +N means N more distinct pitches did not fit). This is MIDI delivery, not a measurement of sounding audio; sustained audio can continue after OUT: clears. LATEST displays a persistent red connection error until the port recovers. If several ports fail, it shows only the first: KEYBOARD IN, SEND TO, then CLOCK IN. Correct each as it appears. Click the error for relevant HELP; with no output it opens at "Standalone MIDI routing". Hold a note in SMART to test the route. If OUT: -- stays, check KEYBOARD IN. If the play pad keys are dim, click its title bar. If OUT: ? persists, check LATEST and SEND TO. If OUT: lists notes but you hear nothing, check the receiving track's input, monitoring, instrument and audio, or the external device's MIDI receive channel and audio. An empty SKETCH is silent. Build it in SMART with ADD TO SKETCH, or drag a chord tile into a cell and hold that cell to test it.

| LATEST says | What it means and what to do |
|---|---|
| `KEYBOARD IN MISSING` | The keyboard is not plugged in or not found. Plug it in and Leia connects by itself, or pick another keyboard, or NONE (PLAY PAD ONLY). |
| `KEYBOARD IN IN USE` | Another program has the keyboard open. Untick it there as a MIDI input (and as a clock source). Leia tries again every two seconds. |
| `KEYBOARD IN REFUSED` | Windows would not open the keyboard. Unplug it and plug it in again. |
| `NO OUTPUT: <port> NOT FOUND` | The output is missing. Reconnect a hardware device or interface. For loopMIDI, start it and use + if the cable is missing. Select the same cable in SEND TO and as the music program's MIDI input. |
| `SEND TO IN USE` | Another program has the output open. Close it there, or pick another. |
| `SEND TO REFUSED: ... IS THE INPUT KEYBOARD` | The selected output matches your input keyboard. Choose a different output in SEND TO, or follow section 4 for intentional routing to its sound engine. |
| `SEND TO REFUSED: ... COULD NOT BE OPENED` | Pick another output. |
| `SEND TO LOST` | The output stopped working. Leia reconnects by itself. |
| `CLOCK IN MISSING: <cable> NOT FOUND` | The CLOCK IN port is not there. Reconnect the device or start the virtual cable, or pick another in MENU > MIDI > CLOCK IN. New synced strums use TEMPO meanwhile. A click opens the help at "Tempo and STRUM". |
| `CLOCK IN IN USE` | Another program has the clock cable open as an input. Switch it off there. |
| `CLOCK IN REFUSED` | The cable is SEND TO, KEYBOARD IN or Leia's own port, or Windows would not open it. Pick another. |
| Notes stuck | Press PANIC in the window or ALL NOTES OFF in the tray menu; release held keys and play again. If chords keep sounding on every release, turn LATCH off and lift the sustain pedal. |

Leia retries lost explicitly selected ports by name, including after sleep; automatic selection may choose another port. Losing the keyboard releases its tracked notes and attempts to reset its passed sustain, bend and modulation; PC pad holds may remain. A learned PLAY NEXT/PREVIOUS audition may need PANIC. Losing the output clears tracked note holds, but a failed route cannot silence the receiving instrument. Clock loss leaves held notes in place and preserves already scheduled wall-clock times for queued strum notes. If notes remain sounding, stop them at the receiving instrument. Release keys and play again after reconnecting. Only one copy of Leia runs; starting it again shows the open window.

## 8. Settings file

Settings are saved by themselves to `leia.ini` next to `Leia.exe`, written to a temporary file first, then replaced after a successful write. If saving fails, Leia logs SETTINGS NOT SAVED once per failure, but another notice or red connection error may hide it. Verify the file after resolving disk or permission issues. `--ini PATH` uses another file. If `leia.ini` cannot be read, Leia tries the earlier `mpk225-chords-app.ini` and attempts to write a new settings file. A readable but malformed or empty file does not trigger this fallback. Back up the settings file and presets folder before opening a changed version or edited file: autosave can drop unknown or invalid lines. Use MENU > QUIT before restoring a known-good backup. The `presets` and `exports` folders sit next to the settings file. With REMEMBER SETTINGS off, prior settings remain in the file but are not loaded or updated; APP ticks and the sketch still save. Turning REMEMBER SETTINGS on saves the current setup, not the old one; back up the settings file before doing this if you want to retain the older settings.

## 9. Testing

`Leia.exe --selftest` runs without touching any MIDI device: it uses stand-in ports only, a temporary settings folder (never your own presets), and a stand-in for the keyboard hook and the startup entry. On success it exits 0; a nonzero exit code means a check failed. In PowerShell, use `(Start-Process -FilePath .\Leia.exe -ArgumentList '--selftest' -Wait -PassThru).ExitCode` from the extracted folder. It covers pass-through, SMART, FREE and SKETCH playback, INIT PRESET and its undo, the window and every drawn menu (MENU, PRESET, the tray menu, the sketch-cell menu, the export panel and the help window at 1X, 1.2X and 1.5X), pins, the sketch, the play pad and its KEYS switch, learned MIDI controls, the MIDI channels, presets and the settings file. `--selftest --snapshot DIR` also writes pictures of every window in both looks. Developers with the source tree can run `node tools\chords_gui\check_palette.js DIR` from its root to check the permitted theme colours; the checker is not included in the closed-source downloads.

### Frequently asked questions

**Do I need a particular MIDI keyboard?** No. Use a MIDI keyboard or controller that Windows recognizes as a MIDI input and Leia can open. The built-in play pad also works without a MIDI keyboard.

**Is Leia a plugin?** This guide covers the standalone Windows application. The VST3/AUv2 plugin is a separate edition; it routes MIDI inside its DAW and does not need a virtual MIDI cable. Use the [plugin routing guide](../plugin/DAW_MIDI_ROUTING.md).

**How do I record?** Select Leia's MIDI output as the input of a track in a DAW or sequencer and record the generated notes. Avoid recording the keyboard directly on that same track. Replay recorded chords straight into the receiving instrument, not through Leia again. An external device with a sequencer can record MIDI; to capture the sound of a hardware instrument, record its audio output.

**How do I use an arpeggiator?** Route Leia's output to a software or hardware arpeggiator so it receives the chords.
