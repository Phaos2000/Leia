# Preset dump findings (smart-chords-impl, 2026-11-21)

Source: github.com/dobemad/MPK249 (Python, tested on MPK249 only; MPK225 untested). Read as data, nothing run.

## How to get the user's preset 25 off the keyboard (no SysEx sent by us)
- On the keyboard: Global settings -> SysEx -> Send program -> pick preset 25 (not "All") -> push Enter.
- The keyboard sends one single-preset SysEx dump; the PC only listens. dobemad listens on "MIDIIN4 (MPK...)" = WinMM input 10 here.
- Never use dobemad's "Send to Keyboard" (writes to the device).
- Not built yet: our bridge's --monitor ignores SysEx. Needs a listen-only capture mode using WinMM long-message input buffers (midiInPrepareHeader / midiInAddBuffer / MIM_LONGDATA), saving to D:\000 software projects\MPK225 OpenKlave\device-backup\.
- Unknown: whether global settings are in that dump. If not, write them down from the LCD.

## Format (SysEx offset = firmware record offset + 8)
- sysex[3] model (0x23 = MPK225), sysex[7] preset number, name at sysex[8:16].
- Pads: record 0x35, 11 bytes x 64: type, channel (0 Common, 1-16 USB A, 17-32 USB B), note, din, toggle, aftertouch, prog, msb, lsb, off colour, on colour.
- Knobs: record 0x2F5, 9 bytes x 24. Faders 0x3CD (6 x 24). Switches 0x45D and DAW buttons 0x595 (13 bytes each).
- Colours: 0 Off, 1 Red ... 0x10 Grey.

## Decoder written (untracked, not committed)
D:\000 software projects\MPK225 OpenKlave\tools\mpk2_preset_decode.js
- node, offline, reads a .syx dump or the raw 1,546-byte firmware record; with two files prints only the differences.

## Factory Generic (Bank B slot 25, from the v1.02 image)
File: D:\000 software projects\MPK225 OpenKlave\vendor-downloads\akai-mpk2-fw-1.02\extracted\bankB_preset25.bin
- Pads: notes 36 upward, USB A10 (channel 10), momentary, channel aftertouch. Off (resting) colour is coloured in groups of 4 (Red, Green, Blue, Pastel_Purple, Orange, ...). Hit colour is Grey for every pad.
- Knobs K1-K4: CC 3, 9, 14, 15 on the Common channel. On hardware the keyboard sends CC 7, 8, 14, 15 on ch1, so the user changed K1 and K2.
- The user's "pads dark, white when hit" most likely means off colour = Off (0) and on colour = Grey (0x10). The user changed it from factory.

## Next steps (need the user's go-ahead)
1. Add a listen-only --capture-sysex to the bridge, plus a selftest, then rebuild.
2. The user triggers Send program for preset 25 while it runs.
3. Decode the dump and diff it against factory to get the exact list of the user's settings to keep in any replacement firmware.
