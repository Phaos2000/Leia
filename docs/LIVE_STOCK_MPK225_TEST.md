# First real-keyboard audition — NO firmware installation

**What it proves:** Actual MPK225 key MIDI messages can drive the same 49-chord C++ engine that we intend to embed in firmware, with overlapping-note ownership and note-off cleanup. The keyboard continues running its untouched factory firmware v1.02. This does **not** validate OpenKlave's keybed decoder, USB firmware or bootloader.

## Obtain the program

Use the **MPK225 offline build and tests** workflow on the development branch's [GitHub Actions page](https://github.com/Phaos2000/mpk225-openklave/actions/workflows/offline-verify.yml). Download its `MPK225-Live-Chords-Win64-NOT-FIRMWARE` artifact from a successful run; extract `MPK225-Live-Chords.exe`. There is no updater, firmware `.syx`, driver replacement or installer.

The executable uses Windows' built-in **WinMM MIDI API**; no Python needed. It does not transmit SysEx and **refuses to open an output port whose name includes MPK225**.

## Observe the actual MPK225 keys and controls first (no output)

The same Windows executable has a **read-only MIDI monitor** that does not open a MIDI output port:

```bat
MPK225-Live-Chords.exe --list
MPK225-Live-Chords.exe --monitor --input 0
```

Replace `0` with the input index named **MPK225**. Press two or three keys at different velocities; release them, turn an encoder, move the pitch wheel, and optionally tap a pad. Each short channel-voice message is printed with the channel, event type, note/CC number and 7-bit value. Stop using **Ctrl+C**; the program reports note-on and note-off totals. No SysEx messages are sent or intercepted, and no firmware state changes.

This verifies the keyboard's **factory USB-MIDI output**, not its internal raw keybed wiring. If note-on counts exceed note-off counts after releasing all keys, capture the output for diagnosis. On some devices Note Off is delivered as Note On velocity zero; the monitor counts those correctly. Do not keep a DAW connected exclusively to the same MIDI input during capture.

## Back up a preset from the keyboard (listen-only)

```bat
MPK225-Live-Chords.exe --capture-sysex --input 10 --out "D:\000 software projects\MPK225 OpenKlave\device-backup"
```

Use the input named **MIDIIN4 (MPK225)**; on some systems the dump arrives on the plain **MPK225** input instead. The mode opens that one input and **no MIDI output**, so nothing can be sent to the keyboard. On the keyboard: Global > SysEx > Send program > choose the preset (not All) > press Enter. Each complete F0..F7 message is saved as its own timestamped `.syx` file and its length and header are printed. Ctrl+C stops. Decode a dump offline with `node tools/mpk2_preset_decode.js FILE [OTHER_FILE]` (two files: only the differences). Never use a "send to keyboard" function from any editor.

## Connect MIDI safely

1. Connect your stock MPK225 to Windows by USB, normal mode. Do **not** press update-mode buttons.
2. Create a virtual MIDI port called `MPK225_Chords` using a utility such as [loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html), unless you already have a software synthesizer's MIDI output destination available.
3. Open a Command Prompt in the folder containing the extracted executable.
4. Run `MPK225-Live-Chords.exe --list`. Note the number for **MPK225 under MIDI inputs** and **MPK225_Chords under MIDI outputs**. Input and output numbering are independent.
5. Run, substituting your actual device indices:
   ```bat
   MPK225-Live-Chords.exe --input 0 --output 1 --chord maj7 --channel 1
   ```
6. In your DAW/instrument (e.g. Renoise), enable the `MPK225_Chords` MIDI input port as the note source. **Disable direct MPK225 note input** there while testing, or you'll hear doubled notes.
7. Play notes and listen; the physical key C produces C major seventh, for example. Ctrl+C stops the program and transmits releases for all active generated notes.

The program chords all note events on the selected input MIDI channel (default 1). If your pads transmit on the same channel as the keyboard, pads will also trigger chords. Set pads to a separate channel in the Akai factory preset or leave them unused for this test. Other channel-voice MIDI (pitch wheel, CC, notes on other channels) passes through unchanged.

## Inspect every compatible chord without connecting a keyboard

The Windows program now includes an **offline suggestion query**. It does not open any MIDI ports or transmit messages:

```bat
MPK225-Live-Chords.exe --suggest G --tonic C --scale major --filter strict
MPK225-Live-Chords.exe --suggest all --tonic C --scale major --filter strict
```

The first command lists *every compatible G-rooted chord quality* in C major, ranked by a deterministic heuristic; the second lists all compatible roots and qualities. For comparison try `--filter borrowed` or `--filter any`. The `non-scale` column reports the distinct voiced pitch classes outside the selected scale, not the complete theoretical chord spelling. A score is useful for ordering options, **not proof of musical correctness**.

## Live chord modes: SMART (default), FREE and FIXED

The bridge starts in **SMART** mode. Substitute the real MIDI input/output numbers from `--list`:

```bat
MPK225-Live-Chords.exe --input 0 --output 1 --tonic C --scale major
MPK225-Live-Chords.exe --input 0 --output 1 --free --family minor
MPK225-Live-Chords.exe --input 0 --output 1 --chord maj7
```

- **SMART**: every key plays a chord that fits the chosen key and scale. A scale key plays its normal scale chord (in C major, E plays Em7). A key outside the scale plays a "spice" chord with that key as the lowest note (C# plays A7/C#), not a bare single note. Knob K1 steps through the other chords offered for the last key you touched; the choice is remembered for that scale degree. Scales: `major`, `minor`, `dorian`, `phrygian`, `lydian`, `mixolydian`, `locrian`, `harmonic-minor`, `melodic-minor`, `major-pentatonic`, `minor-pentatonic`, `chromatic`. Tonic examples: `C`, `F#`, `Bb`.
- **FREE**: every key plays the same chord shape from one family (Major, Minor, Dominant, Altered dominant, Sus, Diminished/augmented, Sixths/add9, Quartal/power). K1 picks the shape, K2 the family. `--snap` first moves off-scale keys to the nearest scale note.
- **FIXED**: the original single chord type chosen with `--chord`.

Pads (default: notes 36-43 on MIDI channel 10, the stock pad bank): 1 SMART, 2 FREE, 3 KEY (hold it and press a key to set the tonic), 4 RESET (tap: the last key goes back to its default chord; hold 1 second: all keys), 5 BASS (adds the lowest note an octave lower), 6 LATCH (chords keep sounding after release until the next chord), 7 STRUM (notes start a few milliseconds apart, closer together when played harder), 8 PANIC (all notes off). Pad notes are never turned into chords.

Knobs: K1 chord choice, K2 colour (SMART: triads, 7ths, 9ths, lush) or family (FREE), K3 voicing (close, open, wide, smooth), K4 scale. **Knobs do nothing until the bridge knows their CC numbers**, because the stock MPK225 preset numbers have not been confirmed. Easiest:

```bat
MPK225-Live-Chords.exe --input 0 --learn
```

It asks you to hit each pad and turn each knob (Enter skips one), then saves them. Or give them directly: `--knob-cc 21,22,23,24 --knob-channel 1`, `--pad-notes 36,37,38,39,40,41,42,43 --pad-channel 10`, or `--no-pads`.

Other settings: `--colour 7ths`, `--voicing smooth`, `--range in-key|spice|anything` (`--filter strict|borrowed|any` means the same), `--layout degrees` (white keys always play scale degrees 1-7 of the chosen key, whatever the tonic). To see what SMART offers for one key with no keyboard connected: `MPK225-Live-Chords.exe --candidates E --tonic C --scale major`.

Settings, learned pads/knobs and per-key chord choices are saved to `mpk225-chords.ini` beside the exe when the bridge stops and loaded next time (`--ini PATH` for another file, `--no-ini` to ignore it). It is plain text and can be edited. A status line at the bottom of the console shows mode, key, scale and the current chord, for example `SMART  C Major  7ths  In key + spice  Smooth   E: Em7 (2/21)`.

**Musical honesty:** SMART choices are **rule-based**: scale fit plus a hand-made table of borrowed chords, secondary dominants and passing chords. The bridge does not look at what you played before and does not understand the song; it offers chords that fit the scale and lets you choose. The previous voicing is used only to keep voice movement small.

## Limitations / acceptance checklist

- Source: `tools/mpk225_live_chords_win.cpp`; same `ChordEngine.h` as embedded prototype, but Windows handles MIDI transport.
- `--chord maj7` (or `m9`, `7#9`, ...) gives the original one-fixed-chord mode; `--chord invalid` lists the names. SMART is the default when no `--chord` is given. The keyboard-LCD view exists only as tested text formatting; nothing is drawn on the real MPK225 screen.
- Pad notes 36-43 on channel 10 and the knob CC numbers have **not yet been confirmed on the real keyboard**. Run `--monitor` or `--learn` first.
- The executable's no-device `--selftest` runs in CI. Actual MPK225/DAW latency, MIDI routing, pads, Note Off and Ctrl+C shutdown must be confirmed by the owner.
- The tool will send **only channel-voice short MIDI messages** to the explicitly chosen output, never firmware commands.
- If a DAW has opened the keyboard's WinMM input exclusively, close that input before starting the bridge.
- Once the test succeeds, the next firmware-specific question is mapping real MPK225 keybed events onto those same chord operations. **Do not flash current OpenKlave-derived ELF.**
