# 16 - First run and error states

Angle: a brand-new user with no loopMIDI, no keyboard, keyboard taken by the music program, or pad only. Sources: `design\chords-gui\mockups\chords-disconnected-dark.png`, `-1.2x-light.png`; `tools\leia_app_win.cpp` 437-537, 1169-1179, 2339-2367; `include\PcChordRouter.h` 1409-1439; `include\ChordsGuiModel.h` 212-218; `docs\PC_CHORDS_GUIDE.md`.

## 1. Findings, ranked

1. **BLOCKS: the most common first run (no loopMIDI) never shows its fix.** `statusText` (leia_app_win.cpp:498-531) joins every problem on one line with `"   |   "`, and the line is cut to the window width with "..." (ChordsGui.h:1392, 472). At 1X about 112 letters fit. With no keyboard and no loopMIDI the line reads: `KEYBOARD IN MISSING: plug a MIDI keyboard in, or pick NONE (PLAY PAD ONLY)   |   SEND TO MISSING: loopMIDI Port...`. The words "start loopMIDI" are never seen. Even alone, the SEND TO message (138 letters) loses its ending. Fix: show one problem at a time, the output first because nothing works without it, with a short text: `NO VIRTUAL MIDI PORT: INSTALL LOOPMIDI AND ADD A PORT (MENU > HELP)`.
2. **BLOCKS: "start loopMIDI" is not enough.** A freshly installed loopMIDI has no ports until you press its **+** button. The message and the guide (step 1, line 30) both assume the port already exists. Guide lines 22 and 26 say "already installed and running on this PC" and "nothing new needs installing here". That is the owner's PC, not the reader's. Fix for HELP, step 1: "Download loopMIDI (free). Open it, leave the name `loopMIDI Port`, press **+**. Tick its tray option to start with Windows."
3. **BLOCKS: a port with another name is missed, or taken as the keyboard.** The default output is only the exact name `loopMIDI Port` (PcChordRouter.h:1410). The automatic keyboard pick skips only names that contain "loopmidi" (1423). If a user names the port `CHORDS`, Leia can open it as the KEYBOARD IN. `pickOutput` (2360) then hides that port from SEND TO as "the input keyboard", so the user's own port cannot be chosen. Fix: by default, send to any loopMIDI-made port; skip, in the automatic keyboard pick, every port that also appears as an output; name the problem plainly (finding 7).
4. **BLOCKS (trap): picking the wrong SEND TO is permanent.** With no loopMIDI, SEND TO offers only `Microsoft GS Wavetable Synth`. Picking it gives sound and a green line (`Running`), but the music program records nothing. It also sets `outputChosen` (2364) for good: installing loopMIDI later no longer switches over, and no menu item brings back the automatic choice (none sets `outputChosen = false` outside the self-test and 5114). The same applies to KEYBOARD IN and its (AUTO) choice. Fix: first row of each picker, `AUTOMATIC`. Below it, a divider and `NOT A VIRTUAL PORT: YOUR MUSIC PROGRAM CANNOT RECORD IT` greys out hardware synths, but they can still be picked.
5. **CONFUSES: the picker says MISSING when the port is IN USE.** `v.input` adds ` (MISSING)` whenever `g.in` is null (1172), so a keyboard held by the music program reads `MPK225 (MISSING)` while the status line says IN USE. The picker is also too narrow to show it: the mockup reads `USB MIDI Keyboard (...`. SEND TO says `(NOT RUNNING)` for the same state the line calls `MISSING`. Fix: one word per state in both places (`NOT FOUND`, `IN USE`, `REFUSED`), shown as a red lamp inside the picker instead of a suffix, so the name is never cut.
6. **CONFUSES: the display pretends to play.** With nothing connected, the readout still shows `Cmaj7`, `FUNCTION Imaj7` and a `PLAYING` lamp. The only sign of trouble is a tiny `IN X`. Fix: while a port is missing, the big letters say `NO PORT` or `NO KEYBOARD` and the small line says `SEE THE LINE BELOW`.
7. **CONFUSES: the words of the IN USE message.** `KEYBOARD IN IN USE` stumbles on "IN IN". Fix: `KEYBOARD TAKEN BY ANOTHER PROGRAM: TURN IT OFF AS A MIDI INPUT THERE; LEIA CONNECTS BY ITSELF`. HELP should add: "Your music program may warn that the keyboard cannot be opened. That is expected, because Leia has it. If Leia does not connect within a few seconds, restart the music program."
8. **CONFUSES: pad only is red until you find a hidden item.** With no MIDI input at all, the lamp stays red. The text says `pick NONE (PLAY PAD ONLY)` but not where (the last row of KEYBOARD IN). Picking it does not start the pad. Fix: when no MIDI input exists, say so with a calm lamp (not red): `NO MIDI KEYBOARD: PLAY ON THE PC KEYS (SCROLL LOCK), OR PLUG ONE IN`. Choosing NONE turns on play-anywhere and its strip (as already decided). Rename the item `NONE: PC KEYS ONLY`.
9. **CONFUSES: in the tray, errors are hidden.** With START WITH WINDOWS on, Leia starts hidden. The tray icon shows only the mode, and the tooltip shows only the first problem (ChordsGuiModel.h:215). With NONE picked, the tooltip says `(keyboard not connected)` although that was the user's choice. Fix: an error version of the tray icon, a single Windows notice the first time a port is missing after startup, and no keyboard warning when NONE is picked.
10. **POLISH: the status line breaks two decided rules.** It is in mixed case (`Running:`, `plug it in`) while the rest of the window is in capitals, and it names loopMIDI. The port name has to appear, but a capitalised brand needs a decision. Fix: all capitals; name loopMIDI only in HELP and in the port name.
11. **POLISH: the bottom HELP line is wasted on first run.** It explains tray icons to someone who cannot get sound out. Covered by the layout below.

## 2. Proposed change (top and foot; height for the lower panel)

My angle does not touch the pins, presets or saved list rows. It frees height elsewhere for them:

| Row | Today | Proposed |
|---|---|---|
| Ports | KEYBOARD IN / SEND TO / NEVER SEND tick | Same. The pickers carry a state lamp; NEVER SEND moves to MENU (it is on by default and rarely changed). |
| Status | Full row, one long line | **Removed.** Problems go to the display (finding 6) and to the message line. |
| Foot | LAST / FOCUS / HELP (3 lines) | **One message line**, in this order of priority: the port problem with a red lamp; otherwise the help for what has focus; otherwise the last event. HELP is in MENU (decided). |

Height saved at 1.2X: status row 22 px plus two foot lines 2 x 14 = **50 px, more than the 44 needed (two rows)**. At 1X: 19 + 24 = 43 px, against two rows of 38. Total: two rows fewer, in the same structure.

First-run order shown on the message line, step by step: (1) `NO VIRTUAL MIDI PORT ...` until a port exists; (2) `NO MIDI KEYBOARD ...` or `KEYBOARD TAKEN ...`; (3) green: `READY: IN YOUR MUSIC PROGRAM, CHOOSE LOOPMIDI PORT AS THE MIDI INPUT`, shown until the first chord is played, then the normal line.

## 3. Remove or hide

- The `"   |   "` joining of problems: show one at a time, the most important first.
- The `(MISSING)`, `(AUTO)` and `(NOT RUNNING)` suffixes on picker text: replace them with a lamp and the `AUTOMATIC` item.
- The `HELP` foot line and the separate status row (above).
- In the guide: "already installed and running on this PC" and "nothing new needs installing here" (lines 22, 26), and the build path in step 2. A new user needs download, **+**, and start-with-Windows steps instead.
