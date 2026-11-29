# Leia MIDI driver (stage 1 prototype)

A small Windows MIDI driver that adds one output and one input, both named **Leia**. Whatever any program sends to the Leia output comes out of the Leia input, in every program that has it open. It replaces loopMIDI for WinMM music programs on Windows 10, with no third-party install and no kernel driver.

It is stage 1 of the plan in `D:\000 software projects\MPK225 OpenKlave\docs\LEIA_MIDI_PORT_RESEARCH.md`. It is built and tested, but **not installed**. Installing it is a separate step that needs the user's yes, a registry backup and a restore point (decision Q93).

## Files

| File | What it is |
|---|---|
| `D:\000 software projects\MPK225 OpenKlave\tools\leia_midi_driver\leia_midi_driver.cpp` | The whole driver |
| `D:\000 software projects\MPK225 OpenKlave\tools\leia_midi_driver\leia_midi_driver.def` | Exports: `DriverProc`, `modMessage`, `midMessage`, and `LeiaTestSetNamespace` (tests only) |
| `D:\000 software projects\MPK225 OpenKlave\tools\leia_midi_driver\build.cmd` | Builds `leiamidi64.drv` and `leiamidi32.drv` |
| `D:\000 software projects\MPK225 OpenKlave\tools\leia_midi_driver\install.ps1` | Installs it (never run so far) |
| `D:\000 software projects\MPK225 OpenKlave\tools\leia_midi_driver\uninstall.ps1` | Removes exactly what install.ps1 added |
| `D:\000 software projects\MPK225 OpenKlave\tests\test_leia_midi_driver.cpp` | The test program |

## How it works

**A WinMM user-mode driver** is an ordinary DLL with a `.drv` name.
- Windows lists it under `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Drivers32` as a value `midi1` .. `midi9`.
- When a program first uses the MIDI functions, WinMM (the Windows multimedia library) loads every listed driver *into that program's own process*.
- WinMM then calls `modMessage` for output requests and `midMessage` for input requests.
- 64-bit programs read the key above and load from `C:\Windows\System32`. 32-bit programs read the `WOW6432Node` copy of the key and load from `C:\Windows\SysWOW64`. So there are two builds of the same source.

**A shared ring between processes.** Each music program has its own copy of the driver loaded, so the copies talk through named shared memory in the user's session.
- The shared memory is `Local\LeiaMidi.v1.Ring`.
- It holds a ring of 4096 slots of 64 bytes. Each slot is one short message, or a piece of up to 40 bytes of a SysEx.
- The layout is fixed and the same for 32-bit and 64-bit programs. Compile-time checks enforce it, so a 64-bit sender and a 32-bit reader understand each other.
- **Writing:**
  - Any open Leia output can write.
  - Writers take turns through a named mutex, `Local\LeiaMidi.v1.WriteLock`, held for microseconds.
  - Each slot carries a sequence number that is marked busy while the slot is written. A reader that sees a busy or changed slot knows it lost a race.
- **Reading:**
  - Every open Leia input has a reader slot in the ring header (up to 64) and its own wake-up event.
  - After writing, a writer sets the event of every registered reader.
  - Each reader has its own read position. So any number of programs (up to 64 opens) can read the Leia input at once. A hardware MIDI input on Windows can be opened by only one program at a time.
- **Too slow a reader** (more than 4096 slots behind) skips ahead to the newest data and never blocks the writer. A SysEx it was in the middle of is handed back as an error.
- **Timestamps:**
  - Each slot records the high-resolution clock (QPC) at the moment it was sent.
  - The input reports milliseconds since that input's `midiInStart`, as WinMM requires.
  - Data sent before `midiInStart` is not delivered.

**Output side** (`modMessage`):
- **Short messages:**
  - running status is expanded, so readers always get full messages;
  - real-time bytes (F8 to FF) go through at once, even in the middle of a SysEx.
- **SysEx** may be split over several long buffers. Any non-real-time status byte ends an open SysEx.
- **Held notes and the sustain pedal** are tracked per channel. `midiOutReset` sends a note-off for each held note and sustain-off where the pedal was down. This is the "all notes off" a program sends on stop.
- Long buffers are delivered at once, and the program gets its `MOM_DONE` straight back.

**Input side** (`midMessage`):
- One reader thread per open input waits on its event, with a 50 ms safety timeout.
- **Short messages** arrive as `MIM_DATA`.
- **SysEx** fills the program's buffers and returns each with `MIM_LONGDATA` when it is full or the SysEx ends.
  - With no buffer queued, the SysEx is dropped and reported with `MIM_LONGERROR`.
  - `midiInStop` returns a partly filled buffer.
  - `midiInReset` returns every buffer.
  - `midiInClose` with buffers still queued is refused with `MIDIERR_STILLPLAYING`, as WinMM documents.
- **All five callback kinds** WinMM allows are supported: none, function, window, thread and event.

**Never crash or block the program:**
- `DllMain` does nothing. Shared objects are created on first open, not at load.
- The C runtime is linked in statically (`/MT`), so the driver needs no runtime DLL.
- Every pointer and size from the program is checked. Unknown handles return `MMSYSERR_INVALHANDLE`.
- Every message code is answered: unknown ones return `MMSYSERR_NOTSUPPORTED`, and a device number other than 0 returns `MMSYSERR_BADDEVICEID`.
- **Waits are bounded:**
  - the write lock waits at most 200 ms, then returns `MIDIERR_NOTREADY`;
  - closing an input waits at most 2 s for its thread.
  - The thread keeps the DLL loaded until it has exited, so a program that unloads the driver cannot pull the code out from under it.
- A program that crashed while holding the write lock does not block others: an abandoned lock counts as acquired.
- **Reader slots of crashed processes** are reclaimed when the 64 slots run out.

**Capabilities reported:**
- name "Leia";
- manufacturer and product ID 0xFFFF;
- version 1.0;
- technology `MOD_MIDIPORT` (a port, not a synth), all 16 channels.

## Build and test

Both builds compile with all warnings as errors. The output goes to a folder you choose, never into the repository:

```powershell
cmd /c "D:\000 software projects\MPK225 OpenKlave\tools\leia_midi_driver\build.cmd" "$env:TEMP\leia_midi_driver_build"
```

**The test program** is built twice, as a 64-bit and a 32-bit copy.
- It loads the driver DLL directly with `LoadLibrary` and calls its exports the way WinMM would. It touches no registry, no installed driver and no real MIDI device.
- Each run uses its own object names (through `LeiaTestSetNamespace`), so it cannot disturb an installed copy.
- It needs `user32.lib`. It covers:
  - load and unload messages, and the capability queries (full, partial and bad sizes);
  - open errors and bad arguments;
  - two inputs at once;
  - short messages with running status and real-time bytes;
  - SysEx split across small buffers, and across long buffers;
  - timestamps, and nothing delivered before start;
  - output reset sending note-offs;
  - stop, reset and close returning buffers;
  - all five callback kinds;
  - a reader stuck long enough for the ring to wrap;
  - the 64-reader limit;
  - **other processes:** one child reader, two at once, and a reader of the other bit size (a 64-bit program feeding a 32-bit one and the reverse).

```powershell
test64.exe --dll leiamidi64.drv --child-exe test32.exe --child-dll leiamidi32.drv
```

```powershell
test32.exe --dll leiamidi32.drv --child-exe test64.exe --child-dll leiamidi64.drv
```

Result on 2026-11-28, Windows 10 22H2 (build 19045), Visual Studio 18: both copies passed all 266 checks in three runs in a row.

## Install and remove (tried 2026-11-28: Windows reset the slot at restart)

Run from an **elevated 64-bit PowerShell**:

```powershell
& "D:\000 software projects\MPK225 OpenKlave\tools\leia_midi_driver\install.ps1" -DriverFolder "D:\000 software projects\MPK225 OpenKlave\local-test\leia-midi-driver-build" -WhatIf
```

```powershell
& "D:\000 software projects\MPK225 OpenKlave\tools\leia_midi_driver\install.ps1" -DriverFolder "D:\000 software projects\MPK225 OpenKlave\local-test\leia-midi-driver-build"
```

When all ten names are taken, add `-ReplaceDuplicate` (see step 4).

**install.ps1:**
1. Exports both Drivers32 keys to `.reg` files in `D:\000 software projects\MPK225 OpenKlave\local-test\leia-midi-driver-install`. It does this even with `-WhatIf`.
2. Creates a System Restore point, or stops. Windows makes at most one restore point a day, so the script accepts one from the last 24 hours. `-NoRestorePoint` skips this.
3. Copies `leiamidi64.drv` to `C:\Windows\System32` and `leiamidi32.drv` to `C:\Windows\SysWOW64`. It never overwrites a different file of the same name.
4. Adds `midiN = leiamidi64.drv` and `midiN = leiamidi32.drv`.
   - It uses the first name of `midi1` .. `midi9` free in both keys, and never changes an existing value.
   - Windows reads only ten MIDI driver entries, and `midi` is usually the in-box `wdmaud.drv`.
   - With `-ReplaceDuplicate`, used only when no name is free: it replaces `midi9` (or `-Slot midiN`) in both keys. It does this only while that value is `wdmaud.drv` and another value in the same key is also `wdmaud.drv`, so the in-box driver still loads. `midi` itself is never touched.
   - Why a repeated `wdmaud.drv` is spare: WinMM loads a driver once, however many values name it. On the test PC, ten `wdmaud.drv` values still gave each port exactly once (checked 2026-11-28 by listing devices without opening any).
5. Records each change in `install-state.json` and prints it. For a replaced value, it also records the old data.

Programs started afterwards list "Leia" in their MIDI output and input lists. Programs already open must be restarted.

**uninstall.ps1** (same folder, elevated):
- It backs up both keys again, then removes each recorded value and file, but only if it is unchanged since install.
- A replaced value gets its old data (`wdmaud.drv`) back instead of being removed. If Windows has already put it back, the script says so and goes on.
- `tools\leia_midi_driver\test_install_scripts.ps1` tests both scripts against fake keys under `HKCU:\Software\LeiaDriverTest` and a temporary folder, with no administrator rights. Result on 2026-11-28: 29 passed, 0 failed.
- A `.drv` file still loaded by an open program cannot be deleted. The script says so; close the program and run it again.

**Undo by hand** if the scripts cannot run:
- Delete the two `midiN` values named in `install-state.json`, or import the `.reg` backups.
- Then delete the two `.drv` files.
- Importing a backup brings back the whole key as it was, so prefer deleting the two values.

## Risks

- **A bug can crash a music program, not Windows.**
  - The driver is a plain DLL running inside each program that uses MIDI.
  - A fault in it takes down that program (and any unsaved work), like a faulty plug-in would.
  - It cannot crash Windows or damage other programs. Windows stays bootable even with a broken driver installed.
  - The remedy is uninstall.ps1, or deleting the two registry values.
- **Every WinMM program loads it**, including ones that never use Leia, as soon as they touch MIDI. `DllMain` does nothing, and shared memory is created only when a Leia port is opened, so the cost for those programs is one small DLL load.
- **Driver slots are limited.** Only ten entries (`midi`, `midi1` .. `midi9`) are read. If all are used, install.ps1 stops unless `-ReplaceDuplicate` is given.
- **Windows may rebuild the entries at restart.** Each audio device's driver key (`HKLM\SYSTEM\CurrentControlSet\Control\Class\{4d36e96c-e325-11ce-bfc1-08002be10318}\NNNN\Drivers\midi\wdmaud.drv`, value `Alias`) names the slot it holds. On Windows 10 2004 and later, one report says the Audio Endpoint Builder rewrote a hand-added entry at every boot (https://learn.microsoft.com/en-us/questions/3290557/(19041)-audio-endpoint-builder-removes-custom-midi). If "Leia" is gone after a restart, this is why. uninstall.ps1 then still removes the files cleanly.
  - **Confirmed on the test PC (Windows 10 Pro 19045, 2026-11-28).** The install set `midi9` to `leiamidi64.drv` and `leiamidi32.drv`. After one restart, both values were `wdmaud.drv` again, and the device list showed the same 9 outputs and 8 inputs with no "Leia". So on a PC whose ten slots are all held by audio devices, a Drivers32 entry does not survive a restart. Stage 1 is closed as not installable there, and loopMIDI stays.
- **Windows 11 with Windows MIDI Services.** Microsoft's `midifixreg` tool rewrites the first entries. Old `.drv` drivers still load there, but this has not been tried. On Windows 11 25H2 or later, stage 2 (a MIDI Services Virtual Device) is the intended route.
- **Only WinMM programs see it.** Programs that use only the newer Windows.Devices.Midi interface (store apps) do not. Most desktop music programs use WinMM.
- **Not yet checked:**
  - whether newer WinMM asks for capabilities with an extended structure (`MDEVICECAPSEX`), as for plug-and-play drivers. The driver copies only as many bytes as asked, so a different structure would show a wrong name rather than crash.
  - whether a real installed copy is picked up the same way the tests load it.
  - The first real test is the install.

## How Leia uses it

Stage 0 is done (2026-11-28): Leia's side below is built and tested with fake port lists; it works the same whether the driver is installed or not.

1. **Pick the output.** Leia sends through WinMM, with every MIDI call going through `struct MidiApi` / `kRealMidi` in `D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp`. When an output named **Leia** is listed, Leia opens it instead of "loopMIDI Port" (`defaultOutputPort` / `chooseOutputPort` in `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h`). A port the user picked in SEND TO still wins (`outputchosen=on`). Nothing else changes: short messages and SysEx go in as they do now.
2. **Host side.** Your music program opens the input named **Leia** as a MIDI input. Several programs can listen at once.
3. **Avoid a loop.**
   - Leia's own input list also shows a "Leia" input. Leia never opens it as its keyboard input: KEYBOARD IN does not offer it, the first-start pick skips it like loopMIDI ports, and a settings file that names it is ignored (`isLeiaPort`).
   - Any program that sends to the "Leia" output also feeds the "Leia" input, so the host's MIDI output must not be pointed at Leia.
4. **Fallback.** If the driver is not installed, Leia keeps using loopMIDI.

## Possible next steps

- Install on the user's PC, after a Drivers32 backup and a restore point, and test with a music program: notes, chords, a SysEx dump, a 32-bit host if there is one.
- Teach Leia's port choice to prefer "Leia" and to keep it out of the input list.
- Optional: a second port pair, or a status shown in Leia when the "Leia" output is missing.
