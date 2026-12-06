# STRUM redesign: implementation plan (revised after review)

Written 2026-11-29 and revised the same day after five reviews. This is a plan only: no source file was
changed, nothing was built or run. Branch: development/v0.2-chord-pipeline. Line numbers are from commit
579f7a0 plus the working tree of that day.

Another session is applying the preset audit to
`D:\000 software projects\MPK225 OpenKlave\tools\presets\BuiltinPresetGenerator.h` right now. Every step that
touches settings or presets waits until that change is committed.

## What you decided (fixed)

- Leia follows the host's tempo from MIDI clock (24 ticks per quarter note), sent by the host on a second
  loopMIDI cable into Leia.
- The strum speed is a note value from 1/1 to 1/256, with triplet and dotted values.
- With no clock, Leia uses a gap in milliseconds.
- Direction: up, down or alternating.
- Long note values give a slow arpeggio, so melodies can be played.
- A new chord drops the old chord's notes that have not played yet.

One change to these needs your yes: see "Questions for you", question 1. It is what Leia does when the host
stops.

## The work comes in three releases

You can play and test each release on its own.

| Release | What you get | Needs a music program? |
|---|---|---|
| 1 | Millisecond gaps, DIRECTION, NOTE LENGTH (ring or one step), new chord drops old unplayed notes, exact note timing, the STRUM row, HELP | No |
| 2 | CLOCK IN: the gap follows the host tempo as a note value; clock readout; optional typed or tapped TEMPO | Yes, for the clock |
| 3 or later | KEY UP FINISH, the pedal rule, RANDOM, re-striking shared notes, grid-lock, velocity option | No |

**STRUM off must sound exactly like today in every release.** With STRUM off, chords go low to high,
ALTERNATE never flips, RANDOM never draws, a key release cuts, nothing is re-struck and NOTE LENGTH is
ignored. A test compares every message against a frozen copy of today's code (section "Tests").

---

## How STRUM works today (from the code)

- `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h`: `emitBatch` (lines 449-470) sends
  the first note of a chord at once and queues the rest in `pending` (line 314), with a gap of
  `5 + 20*(127-velocity)/127` ms per note (line 462): 5 ms when hit hard, 25 ms when soft, always low to high.
- `PendingNote` (line 229) holds only the time, the note and the velocity. It does not say which key it
  belongs to.
- `ChordEngine` (`D:\000 software projects\MPK225 OpenKlave\include\ChordEngine.h`) counts how many held
  keys use each pitch. It sends a note-on only when a pitch's count goes from 0 to 1, and a note-off only
  when the count goes back to 0. `chordNoteOn` / `chordNoteOff` (lines 436-447) and `sounding[128]` stop the
  output from hearing a note switched on twice or off twice.
- **Today's bug.** At line 456 a note-off removes a waiting note only when the engine sends that note-off.
  If two held keys share a pitch, releasing the first key brings that pitch's count from 2 to 1, so the
  engine sends no note-off. The first key's waiting note is not removed. It plays late, after its own key
  is up, and keeps sounding until the second key is released.
- The STRUM button just flips the setting (`D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp`
  line 3425: `r.strum = !r.strum`). Notes already waiting still play.
- Waiting notes are sent by `tick()`. `timeSetEvent` fires every 2 ms and posts `WM_APP_TICK` to the
  window. So a note can be up to 2 ms late from the timer, plus however long the window is busy drawing.
- The 20-per-second refresh timer stops itself when nothing has changed (line 4040-4042: `KillTimer` when
  `dirty` is false). Nothing that has to keep checking time can rely on it.

---

# Release 1: strumming without a host

## 1.1 Gaps in milliseconds

- RATE values: 2, 3, 5, 8, 10, 15, 20, 30, 40, 50, 75, 100, 150, 200, 300, 500, 750, 1000, 1500,
  2000 MS, and VELOCITY.
- VELOCITY is today's rule (5 ms when hit hard, 25 ms when soft). It is the default, so old settings
  sound as before.
- The long values (500 ms to 2 s) give the slow one-pass arpeggio for melodies.

## 1.2 DIRECTION

| Value in the list | What it does |
|---|---|
| UP: LOW TO HIGH | Today's order. The default. |
| DOWN: HIGH TO LOW | The reverse. |
| ALTERNATE | Each new chord flips between UP and DOWN. It goes back to UP when no chord key has been down for 500 ms (in release 2, once a clock is running: one beat). So a new phrase always starts UP. |

- Each value says which pitch goes first. On a guitar a "down" strum plays low to high, so the words alone
  would mislead.
- The 500 ms rule is checked when a chord starts: no timer is needed. It counts the keys under your fingers
  (both the MIDI keyboard and the PC keyboard play pad). A chord kept on by LATCH does not count as a key
  held down.
- ALTERNATE also goes back to UP when STRUM is switched on, on ALL NOTES OFF and on a preset load.
- The BASS note counts as the lowest note.

## 1.3 NOTE LENGTH

| Value | What it does |
|---|---|
| RING | Every note sounds until its key is released, as today. The default. |
| ONE STEP | Each note ends at the moment the next one starts; the last note ends when you release the key. With a long RATE, one chord shape gives a clean one-note-at-a-time melody. |

- When ONE STEP ends a note, the note-off goes out first and the next note's note-on follows straight
  after it, at the same time.
- ONE STEP ends a note only if no other held key is still using that pitch (the engine's count for it is 1).
  A shared note keeps sounding until the last key using it is released.
- When the engine later sends the note-off for a note that ONE STEP already ended, nothing goes out:
  `chordNoteOff` skips a pitch that is not sounding. So there is still exactly one note-off for each note-on.

## 1.4 A new chord drops the old chord's unplayed notes

This is the smaller of the two possible changes. ChordEngine stays as it is.

1. `PendingNote` gets a `key` field: the key whose chord the note belongs to.
2. When a chord starts on key K, every waiting note of any other key is dropped.
3. When key K is released, K's waiting notes are dropped.
4. The strum is built from the engine's list of notes the key now holds (its accepted voicing, at most 5,
   plus BASS), not only from the batch's note-ons. A note already sounding is skipped. A note not sounding
   (for example one dropped from the old chord) is queued like the others. This closes a trap: without it,
   a note dropped from the old chord but still counted by the engine would never sound in the new chord.
5. Note-offs stay driven by the engine. When the engine sends a note-off for a pitch, any waiting copy of
   that pitch is dropped and `chordNoteOff` runs.

This also fixes the line-456 bug, because releasing the first key now drops its own waiting notes,
whatever the engine's counts.

The scheduler also gets a `repeats` field, fixed at 1 (1 = play the chord once, a strum). A later
arpeggiator can use it without changing the data.

## 1.5 Switching STRUM on and off

- A new `ChordRouter::setStrum(bool on, uint64_t now, Send& send)`. The STRUM button (replacing
  `r.strum = !r.strum` at leia_app_win.cpp:3425) and the MPK225's pad 7 (`PanelPad::Strum`,
  `D:\000 software projects\MPK225 OpenKlave\include\Mpk225PanelControls.h`) both call it.
- Off: waiting notes are dropped; notes already sounding keep sounding until their keys are released.
- On: ALTERNATE starts at UP.

## 1.6 Messages that silence the synth

When a CC 123 (all notes off) or CC 120 (all sound off) passes through on the chord channel, or a system
reset (0xFF) passes through, Leia:

- drops every waiting note,
- marks every chord note as not sounding.

The synth is silent by then, so a later key release must not send a stray note-off for those notes.

## 1.7 Exact timing: the note sender

- The next due note goes out from its own timer callback, not from the window thread. Two ways:
  - a one-shot `timeSetEvent` armed for exactly that note's time (recommended: Leia already uses
    `timeSetEvent`), or
  - a thread waiting on a high-resolution waitable timer.

  Either way the note is sent even while the window is drawing.
- Microsoft marks `timeSetEvent` obsolete (it points to `CreateTimerQueueTimer`), but it still works on
  Windows 10 (timeSetEvent page below). The timing reviewer's point: a multimedia timer callback may call
  `midiOutShortMsg`. Check this against Microsoft's TimeProc page before coding.
- How the two threads hand over:
  1. The window thread puts the next due note's bytes and time into a small slot guarded by a lock, then
     arms the timer.
  2. The callback takes the lock. If the slot was not cancelled, it sends the note and marks the slot sent.
     Then it posts `WM_APP_TICK`.
  3. On `WM_APP_TICK` the window thread updates `sounding[]` from the slot and arms the next note.
  4. To cancel (new chord, key release, STRUM off, panic, port change), the window thread takes the lock
     and marks the slot cancelled. It then calls `timeKillEvent` (the timer is created with
     `TIME_KILL_SYNCHRONOUS`) and reads whether the note had already gone out.

  So `sounding[]` always matches what the synth heard.
- `dirty` (redraw the window) is set only when a note actually plays, not on every timer call.
- Lateness: each sent note records how late it was. The log keeps the largest and the average, and notes
  that went out while a paint was running are counted separately. Goal: under 1 ms, during paints too.

## 1.8 KEY UP

Release 1 has no KEY UP control. Releasing a key always cuts the strum, as today: its waiting notes are
dropped and its sounding notes end.

## 1.9 The STRUM row (main window)

A new row, row 10, directly under the FREE row (FAMILY, SNAP TO KEY). All the strum controls do one job,
so they sit together:

| Cells | Control | Box text, longest | Letters | Room |
|---|---|---|---|---|
| 0-1 | RATE picker | RATE: VELOCITY (release 2: RATE: 1/128 TRIPLET) | 14 (19) | 35 |
| 2-3 | DIRECTION picker | DIRECTION: DOWN: HIGH TO LOW | 28 | 35 |
| 4 | NOTE LENGTH picker | LENGTH: RING / LENGTH: STEP (see below) | 12 | 15 |
| 5 | STRUM toggle (moved from the SMART row's cell 5) | STRUM | 5 | 15 |

- **Room.** The space a picker has for its text is (box width minus the arrow area) / letter step:
  - one cell: 1X (114 - 21) / 6 = 15 letters; 1.2X (134 - 25) / 7 = 15; 1.5X (172 - 31) / 9 = 15.
  - two cells: 1X (232 - 21) / 6 = 35; 1.2X (272 - 25) / 7 = 35; 1.5X (350 - 31) / 9 = 35.
- **LENGTH short form.** "LENGTH: ONE STEP" is 16 letters and does not fit one cell. The box shows
  "LENGTH: STEP" and the list keeps "ONE STEP", as Exception 14 already does for VOICE, RANGE and LEAD TO.
  This is added to Exception 14 in
  `D:\000 software projects\MPK225 OpenKlave\design\chords-gui\DESIGN.md`.
- **Release 3: KEY UP.** Recommended layout:

  | Cells | Control |
  |---|---|
  | 0 | RATE, one cell, with the short form in the box ("RATE: 1/128T", "RATE: 1/8D", "RATE: VELOCITY", "RATE: 2000 MS", 14 letters at most; the list keeps "1/128 TRIPLET") |
  | 1-2 | DIRECTION |
  | 3 | LENGTH |
  | 4 | KEY UP ("KEY UP: FINISH", 14) |
  | 5 | STRUM |

  The row stays one row, STRUM stays at its end and nothing moves to another group. The two rejected
  places:
  - FREE row cell 3: wrong group, since that row chooses chords.
  - A second STRUM row: the window would grow again.
- **Where the row sits.** Cell x positions are the same as every other row:

  | Size | Row 10 top | Cell left edges 0-5 | One / two cells wide |
  |---|---|---|---|
  | 1X | 29 + 10 x 19 = 219 | 8, 126, 244, 362, 480, 598 | 114 / 232 |
  | 1.2X | 33 + 10 x 22 = 253 | 10, 148, 286, 424, 562, 700 | 134 / 272 |
  | 1.5X | 43 + 10 x 29 = 333 | 13, 191, 369, 547, 725, 903 | 172 / 350 |

- **Window heights.** The window grows by one row step. With names above the boxes (mock-up variant F) it
  also grows by one label row, so two row steps. Rechecked:

  | Size | Open now -> new | Sketch shut now -> new | Names above, open | Names above, shut |
  |---|---|---|---|---|
  | 1X | 590 -> 609 | 552 -> 571 | 685 -> 723 | 647 -> 685 |
  | 1.2X | 683 -> 705 | 639 -> 661 | 793 -> 837 | 749 -> 793 |
  | 1.5X | 899 -> 928 | 841 -> 870 | 1044 -> 1102 | 986 -> 1044 |

  2X, 3X and 4X are 1218, 1827 and 2436 px open. They already overflow a 1080p screen (Exception 12) and
  still do. 1.5X at 928 still fits a 1080p screen less its taskbar.
- **The RATE list.** Release 1 has 21 entries; release 2's note-value list has 27. At 1.5X the list shows
  19 rows, so it scrolls. It opens scrolled to the current value.
- **Empty cells, each a numbered exception in DESIGN.md:**
  - Exception 21: the SMART row ends with LEAD TO; its cell 5 is empty, because STRUM moved to its own row.
  - Exception 22: the FREE row's cells 3-5 are empty (FAMILY and SNAP TO KEY fill cells 0-2).
- **Code changes in `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`:**
  - `finishMetrics`: `rowStrum = row(10)`. Then caption 11, tiles 12, list title 15, list 16, actions 24,
    LAST PLAYED 25, sketch header 26, sketch cells 27, FITS NEXT 28, foot 29, foot with the sketch shut 27.
    `HAbove = H + 6 * pitch` (six label rows). Update the static_asserts.
  - The row comments at lines 332-353: line 338 loses STRUM, and a new `kRowStrum` line is added at 219.
    Every later y moves by 19, H becomes 609, and "five label rows" becomes six.
  - The `Ctl` enum and its comment at lines 659-661. The enum follows the row, so Tab does too:
    `C_COLOUR, C_RANGE, C_TARGET` (SMART row), `C_FAMILY, C_SNAP` (FREE row), then
    `C_STRUM_RATE, C_STRUM_DIR, C_STRUM_LENGTH, C_STRUM` (STRUM row), then the tiles. Release 3 adds
    `C_STRUM_KEYUP` before `C_STRUM`.
  - Exception 13, in DESIGN.md line 176 and the code comment, now says that STRUM has its own row. The
    arrow keys skip a row that is greyed out (in SMART, the FREE row), with a test.
  - `controls()`, `View` (`strumRate`, `strumDir`, `strumLength`), `boxText` (the short forms) and the hints
    (about line 1192):
    - RATE: "Time between the strummed notes".
    - DIRECTION: "Which note plays first; ALTERNATE flips every chord".
    - LENGTH: "RING: notes sound until you let go; ONE STEP: each note stops when the next starts".
- **The click handler** in `leia_app_win.cpp` (`act()`, near line 3425): open the three lists with the same
  list popup as the other pickers. STRUM calls `setStrum`.

## 1.10 HELP

`D:\000 software projects\MPK225 OpenKlave\include\HelpText.h`, in "Modes and music" (line 168): replace the
one STRUM line with a short STRUM part covering:

- RATE: VELOCITY means harder playing strums faster.
- DIRECTION, and ALTERNATE's return to UP after a pause.
- NOTE LENGTH, with the melody use: a long RATE plus ONE STEP plays the chord's notes as a tune.
- That a new chord stops the old chord's unplayed notes.
- That releasing the key stops the strum.

"Presets" (line 212) lists STRUM with its DIRECTION and NOTE LENGTH. The new controls open HELP at
"Modes and music".

## 1.11 Settings (release 1)

| Key | Values | Default | Travels in presets |
|---|---|---|---|
| `strum` | on, off (as today) | off | yes (as today) |
| `strumms` | velocity, or one of the listed numbers | velocity | **no**: it is your personal feel |
| `strumdirection` | up, down, alternate | up | yes |
| `strumlength` | ring, onestep | ring | yes |

- Code: `saveIni` / `applySetting` in `PcChordRouter.h`. Add `"strumms"` to `presetSkipsKey`
  (`D:\000 software projects\MPK225 OpenKlave\include\ChordPresets.h`, lines 78-86).
- A bad value is one rejected line that changes nothing, like every other key. A number that is not on the
  list is rejected.
- An old settings file with `strum=on` and no new lines gets VELOCITY, UP and RING, so it sounds as today.
  The one difference is your new rule: a new chord drops the old chord's unplayed notes.
- Presets: `applyPresetText` first resets `strumdirection` and `strumlength` to their defaults, then reads
  the preset. So an old preset sounds as before and never inherits the last preset's DIRECTION. It does not
  reset `strumms`.
- `BuiltinPresetGenerator.h` writes the new lines (after the preset audit is committed). Then regenerate
  `D:\000 software projects\MPK225 OpenKlave\include\BuiltinPresets.h`. Flamenco and Highlife keep
  `strum=on`, UP, RING.

## 1.12 Release 1 steps (each checked on its own)

1. **Freeze today's router.** Copy `PcChordRouter.h` as it is in commit 579f7a0 into
   `D:\000 software projects\MPK225 OpenKlave\tests\legacy\PcChordRouter_579f7a0.h`, in a test-only namespace
   (`legacy579`), with any header it needs that the work below changes. Add the STRUM-off comparison test
   (see "Tests"). Done when it passes against the unchanged router.
2. **Key field, drops, strum from the held list.** `PcChordRouter.h`. Done when the line-456 bug test and
   the drop tests pass, and the step-1 comparison still passes.
3. **DIRECTION, ALTERNATE reset, NOTE LENGTH.** `PcChordRouter.h`, and a small
   `D:\000 software projects\MPK225 OpenKlave\include\StrumScheduler.h` if `play()` grows too long.
4. **setStrum, and CC 123 / 120 / 0xFF clearing.** `PcChordRouter.h`; `act()` in `leia_app_win.cpp`; the
   pad-7 path. `D:\000 software projects\MPK225 OpenKlave\tests\test_panel_buttons.cpp` checks pad 7.
5. **Settings and presets** (after the preset audit commit). `PcChordRouter.h`, `ChordPresets.h`,
   `BuiltinPresetGenerator.h`, `BuiltinPresets.h`.
6. **The note sender.** `leia_app_win.cpp`: one-shot timer, slot, cancel, lateness log, the fake `MidiApi`
   entries (about lines 142-166) and the self-test.
7. **STRUM row, DESIGN.md exceptions 21 and 22, Exception 13 and 14 text, HELP.** `ChordsGui.h`,
   `DESIGN.md`, `HelpText.h`, `leia_app_win.cpp`. Done when `test_chords_gui.cpp` passes and screenshots at
   1X, 1.2X and 1.5X show the row on the grid.
8. **Your check by ear.**
   - VELOCITY strum sounds as before.
   - A 500 ms DOWN strum, then a new chord halfway through: the old chord's top notes never sound.
   - ONE STEP at 300 ms plays a clean tune.
   - ALL NOTES OFF during a 2 s strum leaves nothing hanging.

---

# Release 2: following the host's tempo

## 2.1 MENU > MIDI

One new row under KEYBOARD CHANNEL / SEND CHANNEL
(`D:\000 software projects\MPK225 OpenKlave\include\PopupMenuGui.h`, after line 243):

```
r.picker(0, 3, "CLOCK IN", <port name or NONE>, MC_CLOCK_IN);
r.picker(3, 3, "WITHOUT CLOCK", <ms value or VELOCITY>, MC_WITHOUT_CLOCK);
```

- A three-column MENU picker holds about 25 letters (1X: (173 - 21) / 6). "WITHOUT CLOCK: VELOCITY" is 23.
  A long port name is cut with "...", like the port pickers. `testPickerFit` checks this at every size.
- Add `MC_CLOCK_IN` and `MC_WITHOUT_CLOCK` to `TitleMenuCmd` and `titleMenuDropDown`, and update the MENU
  comment (line 175).
- The CLOCK IN list is NONE, then every MIDI input except these three:
  - the SEND TO port (with loopMIDI, one cable's input and output share its name);
  - Leia's own port;
  - the KEYBOARD IN port (Windows lets only one program open a port, and that one is already open).
- The default is NONE, and the choice is remembered by name. The existing rescan reopens the port by name
  when it comes back.
- Nothing received on CLOCK IN is ever passed on, so no feedback loop can form.

How the main window's RATE behaves:

| CLOCK IN | RATE in the main window | WITHOUT CLOCK in MENU |
|---|---|---|
| NONE | the millisecond list, as in release 1 | shows the same value |
| a port | the note values | the gap used while no tempo is known |

## 2.2 Time stamps

- CLOCK IN is opened with `midiInOpen(..., CALLBACK_FUNCTION)`.
- The callback reads `QueryPerformanceCounter` for every 0xF8, 0xFA, 0xFB, 0xFC and 0xFF, puts the byte and
  the time into a 256-entry ring, and posts `WM_APP_CLOCK` (only if one is not already waiting). The
  driver's own millisecond time stamp (`dwParam2`, MIM_DATA page) is not used.
- Microsoft's MidiInProc page says the callback must call no multimedia function. Reading QPC and posting a
  message are allowed.
- `timeBeginPeriod(1)` is called (from the window thread) for as long as CLOCK IN is open, and
  `timeEndPeriod(1)` when it closes. Reopening the port resets the follower.
- **No tick is ever dropped.** If the ring fills up, the follower restarts its measuring window but keeps
  the tick count, so tick numbers stay right.

## 2.3 The clock follower

A pure header, `D:\000 software projects\MPK225 OpenKlave\include\MidiClockFollower.h`, fed one tick at a
time.

- **Fit time against tick number.** Each tick has a number (0, 1, 2 ...) and an arrival time. A straight
  line through the last 48 ticks (two beats), by least squares, gives:
  - the time of any tick, past or future;
  - the tempo, from the line's slope.

  A delay-locked loop (Fons Adriaensen, "Using a DLL to filter time", the timing reviewer's source; I have
  not read it) does the same job with less arithmetic. Either is fine; the tests decide.
- **Outliers.** A tick whose time lies far from the line is left out of the fit but still counted. "Far" is
  more than 3 times the measured scatter, never less than 2 ms.
- **A real tempo change.** If new ticks sit on the same side of the line, more than 3 times the scatter
  away, for 12 ticks or more, the line restarts from those ticks. 12 ticks is half a beat.
- **The readout's tempo** is the line's slope, to 0.1 BPM, redrawn at most four times a second.
- **Start, stop, continue** (MIDI 1.0 real-time rules, Kent State summary): see the table.

  | Message | What Leia does |
  |---|---|
  | 0xFA start, 0xFB continue | RUNNING. The next tick starts a new line, so time spent stopped is never measured. The tempo is kept. |
  | 0xFC stop | STOPPED. The last tempo is kept (question 1). |
  | 0xFF reset | Forget everything. |
  | Song position, active sensing and anything else | Ignored. |

- **Lost.** `isLost(nowUs)` is worked out when asked: true once no tick has come for
  `max(250 ms, 4 tick lengths)`.
  - It is asked at every chord start. A 100 ms timer of its own also asks, for as long as CLOCK IN is open,
    so the readout updates.
  - It cannot use the refresh timer, because that one stops itself when idle (leia_app_win.cpp:4040-4042).
- **When the host stops (needs your yes, question 1).** This applies after 0xFC, or when ticks stop after a
  tempo was measured. Leia keeps the last tempo and shows CLOCK STOPPED, and strums keep their note values.
  Leia falls back to WITHOUT CLOCK only in these cases:
  - no tempo has been measured since the port opened;
  - after 0xFF;
  - when the port is lost.

## 2.4 Note values

27 values, sorted strictly by length, longest first, written out in the list. In the box they are written
in full in release 2, and shortened in release 3 (see 1.9). "Ticks" means clock ticks; the ms column is at
120 BPM.

| Value | Ticks | ms | Value | Ticks | ms | Value | Ticks | ms |
|---|---|---|---|---|---|---|---|---|
| 1/1 DOTTED | 144 | 3000 | 1/1 | 96 | 2000 | 1/2 DOTTED | 72 | 1500 |
| 1/1 TRIPLET | 64 | 1333.3 | 1/2 | 48 | 1000 | 1/4 DOTTED | 36 | 750 |
| 1/2 TRIPLET | 32 | 666.7 | 1/4 | 24 | 500 | 1/8 DOTTED | 18 | 375 |
| 1/4 TRIPLET | 16 | 333.3 | 1/8 | 12 | 250 | 1/16 DOTTED | 9 | 187.5 |
| 1/8 TRIPLET | 8 | 166.7 | 1/16 | 6 | 125 | 1/32 DOTTED | 4.5 | 93.75 |
| 1/16 TRIPLET | 4 | 83.3 | 1/32 | 3 | 62.5 | 1/64 DOTTED | 2.25 | 46.9 |
| 1/32 TRIPLET | 2 | 41.7 | 1/64 | 1.5 | 31.25 | 1/128 DOTTED | 1.125 | 23.4 |
| 1/64 TRIPLET | 1 | 20.8 | 1/128 | 0.75 | 15.6 | 1/256 DOTTED | 0.5625 | 11.7 |
| 1/128 TRIPLET | 0.5 | 10.4 | 1/256 | 0.375 | 7.8 | 1/256 TRIPLET | 0.25 | 5.2 |

Read the table row by row, left to right. Each length in quarter notes: 1/n is 4/n, TRIPLET is 8/(3n),
DOTTED is 6/n. In ms, with Q = 60000 / BPM: 1/n = 4Q/n, TRIPLET = 8Q/(3n), DOTTED = 6Q/n.

- **Default: 1/128 TRIPLET**, about 10 ms at 120 BPM. The timing reviewer cites patent US7420114 for
  strum gaps of about this size; I have not read it.
- **Values of one tick or longer** (1/64 TRIPLET and everything above it in the table, 1/128 DOTTED
  included) are placed in clock ticks. Note k is due at the time the follower's line gives for tick
  `start tick + k x ticks per note`, where the start tick is the (fractional) tick position at key-down.
  A slow arpeggio therefore follows the host's tempo as it changes.
- **Shorter values** use milliseconds from the current tempo.
- **A strum keeps the gap source it started with** (ticks, tempo ms, or WITHOUT CLOCK ms). Only new chords
  switch. If the host stops in the middle of a tick-placed strum, the line carries on at the last tempo.
- ALTERNATE's return to UP becomes one beat (at the measured tempo) once a tempo is known.

## 2.5 The clock readout

On the display's fourth line, beside IN and OUT, at `xr + 2 * kColPitch` (`ChordsGui.h` lines 1526 and
1558-1561). This is the same column as the FREE mode word above it, so it sits on the grid.

| Text | When |
|---|---|
| (nothing) | CLOCK IN is NONE |
| CLOCK 120.0 BPM | ticks coming, host RUNNING (bright) |
| CLOCK STOPPED | the host sent stop, or ticks stopped after a tempo was known (dim) |
| CLOCK -- | port open, no tempo yet (dim) |
| CLOCK X | the port is missing (dim) |

- Room: about 18 letters at each size, from that column to the display's right text edge. "CLOCK 300.0 BPM"
  is 15. A test checks this.
- The words are RUNNING and STOPPED, never PLAYING: PLAYING already means a key is down (line 1563).
- The full words go on the status or hint line, for example
  "CLOCK IN: Leia Clock, 120.0 BPM, RUNNING".

## 2.6 HELP: "Follow your music program's tempo"

A new part in "Connect a music program":

1. In loopMIDI, make a second cable named "Leia Clock".
2. In your music program, send MIDI clock to "Leia Clock" only, and switch "Leia Clock" off as an input.
3. In Leia, MENU > MIDI > CLOCK IN: pick "Leia Clock". The display shows the tempo.
4. Never send clock to the cable Leia sends chords on (SEND TO). The clock would come straight back into
   your music program.

Per-program steps. These are my draft from general knowledge. Check every line against the scope
reviewer's sources and copy their links in before HELP is written.

- **Reaper:** Preferences > Audio > MIDI Devices (outputs): enable "Leia Clock" and turn on sending
  clock / song position to it. In the inputs, leave "Leia Clock" disabled.
- **Ableton Live:** Settings > Link, Tempo & MIDI > MIDI Ports: Output "Leia Clock" with Sync on, Track
  and Remote off. Input "Leia Clock": everything off.
- **FL Studio:** Options > MIDI Settings > Output: select "Leia Clock" and tick "Send master sync". Do not
  enable "Leia Clock" as an input.
- **Bitwig Studio:** Settings > Synchronization: send MIDI clock to "Leia Clock". Add no controller that
  uses it as an input.
- **Cubase:** Studio > Project Synchronization Setup > MIDI Clock Destinations: tick "Leia Clock". In
  Studio > Studio Setup > MIDI Port Setup, untick "In 'All MIDI Inputs'" for "Leia Clock".

The help window opens at this part from CLOCK IN and WITHOUT CLOCK.

## 2.7 Optional TEMPO (needs your yes, question 2)

A tempo to use with no clock: typed, or tapped by clicking TAP four times.

- It goes in MENU > MIDI on one more row: `r.picker(0, 3, "TEMPO", "120 BPM" or "OFF")` and
  `r.cell(3, 3, Button, "TAP")`.
- While it is set and no clock runs, RATE shows note values worked out from this tempo.
- Saved as `tempo=` (20-300, or off). It does not travel in presets.

Recommended: yes, in release 2.

## 2.8 Settings (release 2)

| Key | Values | Default | Travels in presets |
|---|---|---|---|
| `strumrate` | 1/1d ... 1/256t (the 27 values; `t` = triplet, `d` = dotted, any letter case) | 1/128t | yes |
| `clockin` | a port name, at most 64 characters | none | no |
| `tempo` (if question 2 is yes) | off, 20-300 | off | no |

- `strumms` keeps its meaning and becomes the WITHOUT CLOCK value.
- `applyPresetText` also resets `strumrate` to its default before reading a preset.
- Add `"clockin"` and `"tempo"` to `presetSkipsKey`.

## 2.9 Release 2 steps

1. `MidiClockFollower.h` and its test, with nothing else changed.
2. Note values and tick placement in the scheduler, with tests using a fake follower.
3. The app: CLOCK IN open and close, the QPC ring, `WM_APP_CLOCK`, `timeBeginPeriod`, the 100 ms lost
   timer, rescan by name, the fake `MidiApi` clock port and the self-test.
4. MENU rows, the readout, RATE's two lists, scrolling, and the tests.
5. Settings and presets.
6. HELP, with the checked per-program steps.
7. TEMPO and TAP (if question 2 is yes).
8. **Your check with your music program.**
   - The tempo shown matches the program.
   - 1/16 at 120 BPM, recorded back into the program, lands 125 ms apart.
   - Stop and start the program; remove the cable and add it back.
   - ALL NOTES OFF during a 1/1 arpeggio leaves nothing hanging.

---

# Release 3 or later

- **KEY UP: CUT or FINISH.** FINISH means the strum plays to its end after you let go. The reviewers'
  fixes are part of it:
  - FINISH applies only if notes were still unplayed at key-up.
  - The chord ends at the last note plus the smaller of one gap and about 100 ms.
  - `needsTick()` stays true while any end time is still to come.
  - `engine.noteOff` runs at the physical key-up; the tail is held by the scheduler, not by the engine.
  - `stop()` and `setChannels` end every note in `sounding[]` or the played list before the channel
    changes.
  - `setStrum(off)` ends tails at once.
  - Each key has one record; pressing the key again ends its tail first.
  - With STRUM off, KEY UP and the pedal are ignored.
- **The pedal.** CC 64 down on any channel Leia takes chords from makes a key release act as FINISH.
  Pedal up turns every tail the pedal caused back into CUT.
- **RANDOM direction**, drawn from a seeded generator so tests can fix it.
- **Re-striking a shared note.** When the strum reaches a note that is already sounding, Leia sends
  note-off then note-on. It skips this if that note started less than about 10 ms or one gap ago. The old
  chord's notes end first, then the new chord starts.
- **Grid-lock**, off by default, for values of 1/16 and longer: the strum's first note waits for the next
  matching point in the host's beat.
- **Velocity option:** a hard hit plays the note value at about half its length, a soft hit at about
  1.5 times.
- **Left to a later arpeggiator:** repeating while held (the `repeats` field from release 1), octaves,
  note length as a fraction (gate), and swing.
- The STRUM row for KEY UP: see 1.9.
- Settings: `strumkeyup=cut|finish` (travels), `strumdirection` gains `random`, `strumgrid=on|off`
  (travels), `strumvelocity=on|off` (travels).

---

# Tests (fakes only: no ports, no timers, no running app)

**STRUM off equals today.**
- The frozen router in `tests\legacy\PcChordRouter_579f7a0.h` and the new router run the same seeded random
  event sequences.
- The sequences include: chord keys from both sources, knob steps, 6-note and duplicate pins, BASS, LATCH,
  `setChannels`, bypass, `setStrum` (kept off), a passed-through CC 123 and ALL NOTES OFF.
- In the new router, DIRECTION, NOTE LENGTH, KEY UP, RATE and the pedal are set to values other than the
  defaults.
- Every message sent must match byte for byte.

**Random-sequence tests with STRUM on** (`D:\000 software projects\MPK225 OpenKlave\tests\test_strum_scheduler.cpp`
and `D:\000 software projects\MPK225 OpenKlave\tests\test_pc_chord_router.cpp`):
- 10,000 seeded sequences that mix:
  - key down and up, the same key again, chords sharing notes;
  - LATCH, BASS, both sources, `setChannels`, bypass;
  - `setStrum` on and off, a passed-through CC 123, every DIRECTION and LENGTH;
  - in release 2, tempo changes and clock loss.
- Each sequence ends by releasing every key and running time past every tail. Before any panic, nothing
  may be sounding and `needsTick()` must be false.
- Note-ons and note-offs are counted per channel and pitch at the output: never below 0, never above 1.

**Release 1 router tests** (`test_pc_chord_router.cpp`):
- The line-456 bug. Key A plays C E G with G waiting; key B plays a chord that has G; A is released before
  G plays. G plays at B's time, not A's, and gets exactly one note-off, when B is released.
- A new chord drops the old chord's waiting notes. The old chord's played notes ring until its key is
  released.
- A note dropped from the old chord and still held by the engine sounds in the new chord (the trap).
- A key released mid-strum: its waiting notes never sound.
- DIRECTION UP, DOWN; ALTERNATE over four chords; reset after 500 ms with no key down, on `setStrum(on)`,
  on panic and on a preset load. With STRUM off: no flip.
- ONE STEP: each note's off is at the next note's on, and the last at key-up. A shared note is not cut.
  Every on still has exactly one off.
- `setStrum(off)` mid-strum: waiting notes dropped, sounding notes ring, `needsTick()` false.
- A passed-through CC 123, CC 120 and 0xFF mid-strum: nothing waits, and no stray note-off follows.
- VELOCITY gaps match today's formula at velocity 0, 64 and 127. Every ms value is spaced exactly.
- Settings: round trip of every new key. Bad values, one line each, added to the list at line 322:
  `strumms=0`, `strumms=7`, `strumms=2001`, `strumdirection=sideways`, `strumlength=long`. In release 2:
  `strumrate=1/3`, `strumrate=1/512`, `strumrate=`, `clockin=` with 65 characters, `tempo=19`,
  `tempo=301`.
  - An old file with only `strum=on` gives VELOCITY, UP and RING.
  - An old preset without the new lines resets DIRECTION and LENGTH but keeps `strumms`.
- The existing strum test (lines 366-382) passes unchanged.

**The note sender** (app self-test with the fake `MidiApi` and a fake timer):
- A cancel that races the callback ends with `sounding[]` matching what went out.
- `dirty` is set only when a note plays.

**Release 2** (`D:\000 software projects\MPK225 OpenKlave\tests\test_midi_clock_follower.cpp`):
- Steady ticks give 120.0 BPM.
- Ticks quantised to audio blocks of 512 and 1024 samples (at 44.1 and 48 kHz), plus ±1 ms seeded random
  scatter: within ±0.2 BPM after 48 ticks, and no false tempo change.
- A step from 120 to 140 BPM is followed within 12 to 24 ticks. A slow ramp is followed within 0.5 %.
- A single tick 15 ms late is rejected as an outlier and still counted, so the tick numbers stay right.
- Start, stop and continue: time spent stopped is not measured. STOPPED keeps the tempo; 0xFF and port loss
  forget it.
- `isLost` after 250 ms at 120 BPM and after 500 ms at 20 BPM.
- A ring overflow keeps the tick count.
- Tick-placed notes follow a tempo ramp. A strum keeps its gap source when the clock stops mid-strum.

**Window** (`D:\000 software projects\MPK225 OpenKlave\tests\test_chords_gui.cpp`):
- The heights in the table, at every size, open and shut, and in both label variants.
- Every STRUM-row box on the grid.
- Tab and arrow order (about lines 2017-2034): SNAP TO KEY, RATE, DIRECTION, LENGTH, STRUM, then the tiles.
  The arrow keys skip a greyed-out row.
- `testPickerFit` for every RATE, DIRECTION and LENGTH value (box and list), the MENU rows, and the readout
  texts.
- The RATE list scrolls at 1.5X and opens at the current value.
- Exceptions 21 and 22 are checked as known empty cells.

Build scripts: add the new test files to the lists in
`D:\000 software projects\MPK225 OpenKlave\.handoffs\chords-build-full.bat` (lines 7 and 11) and to any other
script that lists `test_pc_chord_router`.

---

# Risks

- **The frozen copy.** It must be taken before step 2 changes anything. Any header that later work changes
  must be frozen with it, or the comparison test proves nothing.
- **Two threads.** The note sender is the first code in Leia that sends MIDI from outside the window
  thread. The cancel protocol and its race test are the guard.
- **Host clocks quantised to audio blocks.** A host may deliver its ticks bunched to its audio block. The
  fitted line handles this; the block test proves it.
- **loopMIDI timing.** Its page gives no latency or jitter figures. No published measurements were found.
- **The per-program HELP steps** are unchecked until they are compared with the scope reviewer's sources.
- **Feedback loops.** CLOCK IN is never passed on; SEND TO and Leia's own port are not offered as CLOCK IN.
  HELP says to send clock to "Leia Clock" only.

# Questions for you

1. **When the host stops, keep its last tempo (show CLOCK STOPPED) instead of going back to milliseconds?**
   This changes your earlier rule. Recommended: yes. The strum feel stays the same between takes, and Leia
   falls back to milliseconds only when no tempo has ever been measured, after a reset, or when the cable is
   lost.
2. **Add a typed or tapped TEMPO for playing without a clock?** Recommended: yes, in release 2.
3. **Release 3 layout: RATE shrinks to one cell with the short form in the box ("RATE: 1/128T") so that
   KEY UP fits in the same row?** Recommended: yes. The list keeps the full words.
4. **The NOTE LENGTH box reads "LENGTH: STEP" for ONE STEP, because "LENGTH: ONE STEP" does not fit one
   cell?** Recommended: yes. The list keeps "ONE STEP".

Smaller choices, already made above:
- `strumlength` travels in presets, like DIRECTION.
- A latched chord does not count as a key down for ALTERNATE's 500 ms.
- ONE STEP sends the old note's off before the new note's on.
- The timer is a one-shot `timeSetEvent`, not a waitable-timer thread.

---

# Reviewed by

Five reviewers checked the first version, each from one angle. The angle names are as the coordinator
summarised them.

| Angle | What changed |
|---|---|
| Timing | A precise sender on its own timer instead of the 2 ms window-thread tick. QPC stamps only, with `timeBeginPeriod(1)`. A fitted line or DLL instead of a 25-tick average, never dropping ticks. Block-quantised tests. Default 1/128 TRIPLET (US7420114). Values of one tick or longer placed in ticks. A strum keeps its gap source. |
| Note lifetime | Found the line-456 hang. Replaced the full "played claims" rewrite with a `key` field on `PendingNote` plus the held list. `setStrum` instead of a bare toggle (line 3425). CC 123 / 120 / 0xFF clearing. The FINISH fixes, moved to release 3. |
| Scope | Three releases, each playable. KEY UP, the pedal, RANDOM, re-strike, grid-lock and the velocity option moved later. Per-program HELP steps. TEMPO option. |
| Layout | RATE, DIRECTION, LENGTH, STRUM in that order, with Tab following. The readout moved to the display's fourth line. Exceptions 21 and 22. RATE list scrolling. LENGTH's short form. The "lost" check no longer depends on the refresh timer (line 4040). |
| Tests and settings | A frozen copy of today's router from 579f7a0. Random sequences end with every key released and every tail played before any panic. Counting per channel. `strumms` and the clock port do not travel in presets; DIRECTION and the note value do. |

# Sources read

- Microsoft, MIM_DATA message: https://learn.microsoft.com/en-us/windows/win32/multimedia/mim-data
- Microsoft, MidiInProc callback (no multimedia functions inside it):
  https://learn.microsoft.com/en-us/previous-versions/dd798460(v=vs.85)
- Microsoft, timeSetEvent (one-shot and periodic timers; marked obsolete):
  https://learn.microsoft.com/en-us/previous-versions/dd757634(v=vs.85)
- MIDI 1.0 system real-time messages, a summary (24 clocks per quarter note; start, continue, stop; reset):
  https://www.personal.kent.edu/~sbirch/Music_Production/MP-II/MIDI/midi_system_real.htm
- Ableton, MIDI fact sheet (time stamps, jitter on Windows): https://www.ableton.com/en/manual/midi-fact-sheet
- Tobias Erichsen, loopMIDI: https://www.tobias-erichsen.de/software/loopmidi.html

Cited by the reviewers, not read by me: US patent 7,420,114 (strum gap size); Fons Adriaensen, "Using a DLL
to filter time" (2005); the scope reviewer's host manual pages; Microsoft's TimeProc page (what a timer
callback may call).

## Your answers (2026-11-29)
- Q218 A: approved, release 1 first. Q219 A: keep the last tempo when the host stops. Q220 A: TEMPO/TAP in release 2. Q221 A: short forms in boxes, full words in lists.
