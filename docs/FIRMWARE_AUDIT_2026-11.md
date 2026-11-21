# MPK225 replacement firmware audit — 2026-11-21

Branch `development/v0.2-chord-pipeline`, on top of b867b07. Scope: every subsystem the
replacement firmware must handle before it can be installed on the owner's MPK225.

**Bottom line: the firmware is not ready to install, and nothing in this audit was sent to
the keyboard.** The music code (chords, SMART, FREE, MIDI queues, USB packet logic, pad
light model) is implemented and passes every offline test. Most hardware drivers are either
inherited from the MPK249 OpenKlave code without MPK225 proof, or missing. Gate 6 (a
verified backup and restore) has not been done, and every physical test depends on it.

"Tested" below always means **offline tests on a PC**. No subsystem has been tested on the
physical keyboard with replacement firmware.

## How this was checked

| Check | Result |
|---|---|
| MSVC 19 (VS 18), `/std:c++17 /W4 /WX`, every `tests/test_*.cpp` plus the SMART, CHORD_ON_BOOT and PANEL_BUTTONS variants CI builds, plus the Windows bridge self-test | 44 builds, all pass |
| MSVC, same flags, SMART + CHORD_ON_BOOT defines on 6 tests CI only builds plain (bulk MIDI, four cables, factory keybed, DIN round trip, host backpressure, MIDI pipeline) | all pass |
| LLVM clang++ `-std=c++17 -Wall -Wextra -pedantic -Werror -fsyntax-only`, every test, default and SMART defines | 76 checks, no warnings |
| LLVM clang++ `--target=armv7m-none-eabi -mcpu=cortex-m3 -mthumb -O2 -Wall -Wextra -ffreestanding -fno-exceptions -fno-rtti`, compile only: `tests/arm_usb.cpp`, `arm_smart.cpp`, `arm_compile.cpp`, `arm_syntax.cpp`, `arm_panel.cpp` (plain and SMART+PANEL_BUTTONS), and a scratch file using `EmbeddedSmartChordController` (SMART and FREE) and `Mpk225PadLeds` | all compile, no warnings |
| Full firmware link, ELF load-range guard, patch tool tests | **not run locally**: this PC has no `arm-none-eabi-gcc`, and the Python launchers (`py`, `python3`) are broken. These run only in GitHub CI (`.github/workflows/offline-verify.yml`). |

Fixes made during the audit:

- MSVC `/W4 /WX` errors in `include/Mpk225UsbHardware.h`, `include/Mpk225DinMidiTx.h` and
  `include/KeybedReferenceDecoder.h` (pointer-to-integer casts and a signed/unsigned
  comparison). Behaviour unchanged.
- `tests/test_bulk_midi.cpp`, `tests/test_usb_four_cables.cpp` and `tests/test_midi_pipeline.cpp`
  failed when built with the SMART defines, because they assumed one note per key. They now
  switch chord mode off where they test plain transport, and check SMART behaviour where the
  build has it.
- `tests/test_embedded_smart.cpp` (SMART build) failed at the top-key case, in the committed
  code too, since commit 65d6147. The test expected key 127 to fall back to one note, but the
  voicing planner documents that it moves the whole chord into the octave that fits, so key
  127 plays a full in-key G7 (notes 115, 119, 122, 125). The test now checks that documented
  behaviour.

## Subsystem status

Status words: **implemented + tested** (code and offline tests exist), **implemented**
(code exists, no meaningful offline test), **inherited** (MPK249 OpenKlave code, not proven
on MPK225), **missing** (no code).

### 1. Keybed (25 keys, note on/off, velocity)

- **Status:** note decoding implemented + tested; velocity implemented (provisional).
- **Evidence:** `include/Mpk225FactoryKeybedDecoder.h` reproduces the v1.02 scan-byte rule at
  0x080171C4 (50 accepted scan bytes, exactly 25 notes, base note 48 from 0x0800D88C);
  `tests/test_mpk225_factory_keybed.cpp` checks all 256 bytes. `include/KeybedContactVelocity.h`
  uses the two contact-time bytes the factory parser reads, but its curve is invented, not
  the factory curve (0x080076EC / 0x0800EB96 are only partly decoded). See
  `docs/MPK225_FACTORY_KEYBED.md`.
- **Risk if wrong:** wrong or missing notes; stuck notes if key-up (0xFE) is misread; velocity
  that feels different from stock (the owner's settings would not be matched).
- **Hardware test:** with replacement firmware, play every key slowly and fast; a MIDI monitor
  must show 25 notes 48–72, one note-on and one note-off per press, nothing stuck, and
  velocity across the full range that tracks the stock firmware's readings for the same touch
  (record stock first with the read-only probe, `tools/mpk225_usb_probe.py monitor-all`).

### 2. Pads (notes, velocity, pressure)

- **Status:** MIDI output side implemented + tested; pad scanning inherited.
- **Evidence:** `include/MpkMidiPipeline.h` handles pad events 900 (down), 901 (up) and 905
  (pressure, sent as polyphonic aftertouch 0xA0) with separate note ownership, so a pad and a
  key on the same pitch do not cut each other off (`tests/test_midi_pipeline.cpp`). Those event numbers come from the MPK249 OpenKlave
  scanner; the MPK225 pad scan, pad velocity curve and pressure source have not been decoded
  from v1.02.
- **Risk if wrong:** pads silent, wrong notes, or pressure flooding the USB queue.
- **Hardware test:** hit all 8 pads in all 4 banks soft and hard, then press and hold; expect a
  note-on/off per hit with velocity tracking force, and aftertouch only while held.

### 3. Pad RGB lights

- **Status:** light model implemented + tested (new); hardware output **missing**.
- **Evidence:** new `include/Mpk225PadLeds.h` (no heap, C++17) reproduces the v1.02 light
  path decoded from the official shared application:
  - 48-bit LED chain (6 bytes) sent over SPI2 by DMA; 8 software-PWM frames of 11 bytes at
    RAM 0x200019D8; active-low (a cleared bit lights the LED); boot fills the frames with 0xFF.
  - Light ids from the table at 0x0801E37C: pad p red = chain bit 3p, green = 3p+1,
    blue = 3p+2. Bits 24–47 are panel-button lights and are left untouched.
  - The write routine at 0x080122A8 uses level patterns `00 01 22 94 55 6B DD FE FF`
    (table at 0x080321CA), rotated by bit position so channels do not all flash in the same
    frame.
  - The 17-colour table at 0x080321D3 (Off, Red, …, Grey) gives red/green/blue levels 0–8.
  - The pad handlers at 0x080081E4 read an off colour, an on colour and a lit flag per bank and
    pad (4 banks × 8 pads, bank = setting 0x18).
  - **Default for the first preset, as the owner asked:** off colour = Off (dark at rest),
    on colour = Grey (levels 3/3/3, white) when hit, dark again on release.
  - `tests/test_pad_leds.cpp` checks the tables and the exact frame bits, dark at boot and
    rest, white on hit and dark on release for all 8 pads × 4 banks, banks not shown stay
    hidden, and toggle mode.
- **Not reproduced:** the SPI2/DMA/timer code that clocks the frames out; the condition at
  0x080067C4 that lets the handler skip updates (not decoded); the byte order DMA sends to
  the chain. `integration/patch_openklave.py` does not copy `Mpk225PadLeds.h` yet, so the
  firmware build does not use it.
- **Risk if wrong:** pads lit when they should be dark, wrong colours, or flicker. That would
  break the owner's stated condition that replacement firmware must match their settings.
- **Hardware test:** after boot all pads dark; hit each pad in each bank, it shows white only
  while held; no flicker; panel-button lights unchanged.

### 4. Q-Link knobs

- **Status:** decoded from v1.02 and modelled (`include/Mpk225KnobReader.h`); **not in the
  build**; mux slots unproven.
- **Evidence:** ADC1 scans channels 0-7 by DMA into 0x20002C96. K1-K4 reach ADC channel 6
  (PA6) through an analogue mux addressed by PE4-PE6 (PE7 low). Task 0x08009000 (every 10
  ticks) reads one mux slot per pass, so each knob is read every 80 ticks (8 ms; see the
  tick note under subsystem 12). Task 0x0800DEAC
  (every 100 ticks) applies the stock hysteresis (threshold 0x40 for knobs) to a 14-bit value;
  0-127 = held value >> 7. `tests/test_panel_input.cpp` reproduces the step exactly.
  Stock output confirmed on the user's keyboard: absolute CC 7, 8, 14, 15 on channel 1.
- **Not known:** which mux slots K1-K4 use (the model assumes 0-3), the core clock (48 or
  72 MHz, which sets the real tick length), and the exact MIDI scaling inside 0x08016CB0
  (assumed the same >> 7). Correction: an earlier version of this audit assumed a 1 ms
  tick. v1.02 programs SysTick with LOAD 0x12BF, so one tick is 4800 core cycles (0.1 ms
  at 48 MHz, about 0.067 ms at 72 MHz).
- **Risk if wrong:** knobs swapped, dead, or stepping at the wrong rate.
- **Hardware test:** turn each knob end to end on stock firmware with the listen-only capture
  running; one CC stream per knob, in K1-K4 order, 0 to 127.

### 5. Data encoder (turn; no push switch)

- **Status:** decoded from v1.02 and modelled (`include/Mpk225Encoder.h`); **not in the
  build**; direction unproven.
- **Evidence:** task 0x08006D08 (every 5 ticks) reads PD3/PD4 (GPIOD IDR 0x40011408) into
  0x20000C33; 0x08014038 is a full-cycle quadrature decoder (arm word 0x20000DB8): one count
  per complete cycle, bounces between neighbouring states cannot double-count. The counter is
  at 0x20003DE0. The data knob sends no MIDI on stock firmware (confirmed).
- **Not known:** which physical direction is +1; the GPIO pin-mode setup.
- **Risk if wrong:** chord stepping runs backwards (harmless, swap the sign).
- **Hardware test:** one detent each way must give exactly one step; note which way is +1.

### 6. Panel buttons and button lights

- **Status:** scan decoded from v1.02 and modelled (`include/Mpk225PanelButtons.h`); the
  on-keyboard chord controls (`include/Mpk225PanelControls.h`) are in the lab build
  `PANEL_BUTTONS=1` only; button lights **missing** (chain bits 24-47 identified, not driven).
- **Evidence:** task 0x08009408 (every 50 ticks) builds an active-low image at 0x20000C2C:
  4 bytes (32 buttons) from buffer 0x20000C00, most likely the SPI shift-register chain, plus
  5 direct inputs PD5-PD7, PC8, PC9. Edge task 0x0800DD98 handles the lowest changed bit per
  pass; no debounce beyond sampling every 50 ticks (5 ms at 48 MHz, not 50 ms as first
  written). Function-to-button table 0x0801E2A4 (54
  entries) copied. Lab controls: encoder/K1 = chord step, K2 = colour/family, K3 = voicing,
  K4 = scale, pads 1-8 = SMART, FREE, KEY, RESET, BASS, LATCH, STRUM, PANIC (pads send no
  notes in that build; BASS/LATCH/STRUM are flags only). Tests: `tests/test_panel_input.cpp`,
  `tests/test_panel_buttons.cpp`; Cortex-M3 compile `tests/arm_panel.cpp`.
- **Not known:** the name of each button function; which code writes and latches 0x20000C00.
- **Risk if wrong:** buttons change the wrong setting, or none.
- **Hardware test:** press every panel button once on stock firmware and note what it does;
  in the lab build each must produce exactly one matching action.

### 7. LCD (16 × 2)

- **Status:** status text implemented + tested; LCD driver inherited.
- **Evidence:** `include/SmartChordDisplay.h` builds 16-column lines without allocation
  (`tests/test_smart_display.cpp`, `tests/test_chord_display.cpp`). The bus driver is the
  MPK249 OpenKlave one; the MPK225 LCD wiring is unverified.
- **Risk if wrong:** blank or garbled display. Music still works.
- **Hardware test:** boot screen readable; changing tonic or mode updates the text within a
  frame.

### 8. USB MIDI (4 cables) and HID

- **Status:** implemented + tested.
- **Evidence:** factory descriptors (`Mpk225UsbDescriptors.h`, VID:PID 09E8:0023 as seen on
  the owner's PC), endpoint/PMA layout, reset and reconfigure, NAK backpressure without
  dropping events, four cable FIFOs, HID change-only reports with SET_IDLE timing
  (`tests/test_usb_*.cpp`, `test_factory_usb_descriptors.cpp`, `test_hid_keyboard.cpp`,
  `test_stm32_usb_gate.cpp`). ARM compile of `tests/arm_usb.cpp` passes locally.
- **Risk if wrong:** keyboard not seen by Windows, or MIDI drops under load.
- **Hardware test:** plug in; Windows lists the same devices as stock (`usbccgp`, `usbaudio`,
  `HidUsb`); four MIDI ports; hammer keys and pads for a minute with no lost or stuck notes;
  unplug and replug three times.

### 9. DIN MIDI IN / OUT

- **Status:** implemented + tested, lab flags only (`DIN_TX_*`, `DIN_RX_LAB`), off by default.
- **Evidence:** USART1 on PA9 (TX) / PA10 (RX) from the service schematic; baud divider
  0x0600 for the 48 MHz bus the upstream clock code actually sets; running status, SysEx,
  realtime, serial-loss recovery (`tests/test_din_midi_tx.cpp`, `test_din_midi_rx.cpp`,
  `test_din_usb_roundtrip.cpp`). Which USB cable maps to DIN on stock firmware is still
  unknown (`docs/DIN_ROUTE_PASSIVE_AUDIT.md`).
- **Risk if wrong:** no DIN output, or DIN data on the wrong USB port.
- **Hardware test:** loop DIN OUT to another device's IN and back; send notes, clock and a
  SysEx from the PC; all arrive unchanged and on the expected port.

### 10. Chords: FIXED, SMART, FREE

- **Status:** implemented + tested. SMART is in the guarded firmware build; FREE is now in
  the firmware controller too, but cannot be selected on the keyboard.
- **Evidence:** `include/EmbeddedSmartChordController.h` now has `setPlayMode(Smart|Free)`,
  `setFamily`, `setFamilyShape` and `setFreeSnap`. FREE plays the chosen family shape with the
  pressed (optionally scale-snapped) key as root and bass, the same rule the Windows bridge
  uses. `tests/test_embedded_smart.cpp` checks FREE (E minor on E, F# minor on an off-scale
  F#, C# snapped to C minor in C major, every release balanced). The patch tool already
  copies the needed headers, and `SMART_ON_BOOT=1` turns SMART on in the build.
- **What blocks FREE on hardware:** the firmware boots in SMART and nothing on the keyboard can
  switch to FREE or choose a family or shape, because the encoder, knob, panel-button and
  LCD drivers for the MPK225 do not exist or are unproven (subsystems 4–7). A compile-time
  "FREE on boot" flag would be possible, but was not added: without a way to pick the
  family on the keyboard it would only ever play one shape.

### 11. Presets and global settings

- **Status:** **missing** in the replacement firmware.
- **Evidence:** v1.02 keeps 30 preset records at 0x08034040 + slot × 0x60A, plus global
  settings, in the flash pages above the application. The replacement firmware neither
  reads nor writes them; its linker stops the application at 0x08034000, so it cannot
  overwrite them. The owner said their presets are not important; the first preset only
  needs dark pads that light white when hit, which `Mpk225PadLeds.h` uses as its defaults.
- **Risk if wrong:** settings made under stock firmware (velocity curve, knob CCs, pad
  colours, transposition) are ignored. The preset pages are kept, so going back to stock
  firmware gets them back.
- **Hardware test:** after installing and later restoring stock firmware, the stock presets
  are still there and byte-identical to the backup.

### 12. Bootloader, boot token and update mode

- **Status:** guard implemented + tested in CI; **update mode implemented in every MPK225
  build** and tested; CI fails if it is missing from any linked MPK225 build. Bootloader
  behaviour not proven on MPK225.
- **Evidence (boot token):** the Akai bootloader (0x08000000–0x08006000) is never touched by
  the build; the application must carry `AD4A_Richard` at 0x08033800 (from OpenKlave's MPK249
  research and the official image); the CI ELF guard checks load ranges. The 4 bytes
  `00 00 00 76` at 0x08033FFC are still unexplained and might be a check value the
  bootloader tests (`docs/BOOTLOADER_RECOVERY_PREFLIGHT.md`).
- **Evidence (update mode):** decoded from v1.02 with addresses in
  `docs/UPDATE_MODE_V102.md`. The request is `F0 47 dd 23 72 00 00 F7` (parser 0x0800E078);
  the handover 0x08010D68 pulls PD2 low, writes `01 03 02 04` at 0x08033800 if not already
  there, waits 48,000,000 core cycles, disables and clears all interrupts, sets VTOR to
  0x08000000 and jumps to the bootloader's reset vector. `include/Mpk225UpdateMode.h`
  reproduces this byte for byte; the patch tool calls it first in every main-loop pass in
  the plain, chord, SMART, FREE/panel and DIN lab builds. Tests:
  `tests/test_update_mode.cpp` (exact trigger, near misses, all builds and play modes,
  exact handover writes), `tests/arm_update_mode.cpp` (Cortex-M3 compile, passes locally
  with Clang), and the CI link guard. Known differences from v1.02 are listed in that doc
  (no identity reply, other update commands discarded, cables 4-15 dropped).
- **Tick note:** v1.02 programs SysTick with LOAD 0x12BF, so one scheduler tick is 4800 core
  cycles: 0.1 ms at 48 MHz, about 0.067 ms at 72 MHz. Earlier panel notes assumed 1 ms.
- **Plain statements:** there is no documented power-on button combination for the MPK225
  bootloader. Akai's bootloader is in no download, so a hidden one cannot be ruled out. If
  our firmware fails to boot far enough to run its main loop, update mode is unreachable and
  only an ST-Link, or ST's built-in USART1 ROM loader (BOOT0 high, PA9/PA10), can recover
  the keyboard.
- **Risk if wrong:** the bootloader may erase or refuse the new application, or may not
  accept the update after our handover.
- **Hardware test:** on a nonessential unit only, after gate 6, install and power-cycle five
  times; the application must start every time. Then run the official updater with stock
  v1.02 against the replacement firmware; the keyboard must return to stock.
- **Brick-risk audit (2026-11-21):** full failure-mode table, go/no-go checklist for the
  first hardware test and residual risk in `docs/BRICK_RISK_AUDIT_2026-11.md`. Two deliberate
  differences from v1.02 were added to the handover: SysTick is stopped (pending flag
  cleared) and the stack pointer is loaded from 0x08000000 before the jump, so the
  bootloader starts in power-on core state.

### 13. Recovery

- **Status:** **missing** (gate 6 not done).
- **Evidence:** no backup of the owner's flash or option bytes exists. Checked during this
  audit: the stock v1.02 application does not turn off the SWD debug pins. Its only two
  calls to the pin-remap routine at 0x08008DF8 (ST library `GPIO_PinRemapConfig`) remap TIM4
  (0x00001000) and USART3 (0x00140030). So an ST-Link should be able to reach the chip while
  stock firmware runs, unless read-out protection is on. Connecting under reset avoids
  depending on that. The Akai bootloader has not been examined.
- **Risk if wrong:** a failed install with no backup could leave the keyboard unusable.
- **Hardware test:** the gate 6 steps below.
- **What can and cannot be recovered without an ST-Link**, stage by stage, and the order of
  the first hardware test: `docs/BRICK_RISK_AUDIT_2026-11.md`.

## Remaining gaps, most important first

Brick risks for each gap are rated in `docs/BRICK_RISK_AUDIT_2026-11.md`.


1. **Gate 6: no backup or proven restore.** Blocks every physical test and any install.
2. **Keybed packet and key-up on the real MPK225**, and the factory velocity curve. Without
   these, playing feel will not match stock.
3. **Pad lights not in the build:** SPI2/DMA output code, the skip condition at 0x080067C4, the
   DMA byte order, and adding `Mpk225PadLeds.h` to the patch tool's copy list. Until then,
   the owner's "dark at rest, white on hit" condition is not met on hardware.
4. **Pad scan, pad velocity and pressure** are MPK249 assumptions.
5. **Encoder, knobs and panel buttons** decoded and modelled from v1.02, but not in the build;
   K1-K4 mux slots, encoder direction, button names and the button-chain writer need a hardware check.
6. **LCD wiring** unproven (music works without it).
7. **Boot token check value** `00 00 00 76` unexplained; the bootloader may test more than the
   token.
8. **DIN-to-USB cable mapping** unknown (needs the read-only probe on stock firmware).
9. **Presets/global settings** not read by the replacement firmware (acceptable per owner for
   now).
10. **Local toolchain:** no `arm-none-eabi-gcc` and broken Python on this PC, so the full link,
    ELF guard and patch tool tests only run in CI. Clang compiles the Cortex-M3 checks
    (`arm_update_mode.cpp` included) locally.
11. **Update mode on hardware:** implemented in every MPK225 build, but unproven: the
    bootloader's reaction to the token, PD2 as the USB pull-up, the core clock, which cable
    Windows uses, whether the updater needs the identity reply, and that RAM
    0x2000A000-0x2000A7FF is free at run time. If our firmware does not boot, only an
    ST-Link or the USART1 ROM loader recovers it.
12. **Fixed-RAM guard limit: fixed 2026-11-21.** The ELF guard's static-RAM end is now
    0x20000C00 (was 0x20001000), the start of the inherited DMA button buffer, and the guard
    now also checks the vector table at 0x08006000. Tests in `tests/test_elf_guard.py`
    (CI only). If CI now fails here, static data really overlaps the DMA buffer.
13. **Unlinked code:** the commits on `development/v0.2-chord-pipeline` are not pushed, so
    CI has not linked or guard-checked them. See `docs/BRICK_RISK_AUDIT_2026-11.md` row 14.
14. **No fault fallback:** a fault before or in the main loop loops forever
    (`Default_Handler`), which makes update mode unreachable. A fault handler that enters
    update mode is listed as an owner decision in `docs/BRICK_RISK_AUDIT_2026-11.md`.

## Gate 6 recovery plan (for the owner to run; nothing here has been run)

Goal: two identical, verified copies of the whole flash and option bytes, read without
changing anything. Restoring is a separate, later step, first proven on a keyboard that does
not matter.

**Never, at any step:** choose "remove protection", "unlock", "disable read-out protection",
"erase chip" or "reset option bytes"; change the RDP or write-protect option bytes; accept
an offer to update the keyboard; send update-mode SysEx; run OpenKlave `make burn` or
`wipe_os.py`. On this chip, lowering read-out protection from level 1 to 0 **erases the
whole flash** (ST AN5156).

What you need: a genuine ST-Link V2 or V3, ST's own STM32CubeProgrammer from st.com (its
command-line tool is `STM32_Programmer_CLI`), four or five thin wires, and the MPK225
service schematic (manualslib page 30 shows the STM32F103VC, U12) to find SWDIO (PA13),
SWCLK (PA14), NRST, GND and 3.3 V.

1. **Unplug the keyboard. Open the case** and find the SWD pads or the MCU pins. Photograph
   them. Do not solder to the MCU legs directly if there are pads or a header.
2. **Wire the ST-Link:** GND to GND, SWDIO to PA13, SWCLK to PA14, NRST to NRST, and the
   ST-Link's target-voltage sense pin (VTref / VAPP) to the board's 3.3 V. Do **not** let the
   ST-Link power the board.
3. **Power the keyboard from its own USB cable** and confirm it works normally.
4. **Identify the chip:**
   ```powershell
   STM32_Programmer_CLI -c port=SWD mode=UR
   ```
   Expect device id 0x414 (STM32F10x high density) and 256 KB flash. If the connection fails,
   stop. Do not try "unlock" options.
5. **Read the option bytes (read only):**
   ```powershell
   STM32_Programmer_CLI -c port=SWD mode=UR -ob displ
   ```
   RDP must read **0xA5 (level 0, no protection)**. If it shows anything else, **stop here**:
   the flash cannot be read without erasing it. Write down the WRP values.
6. **Make a folder** `D:\000 software projects\MPK225 OpenKlave\device-backup\swd-YYYYMMDD`
   and `cd` into it.
7. **Read the whole flash twice and the option bytes twice:**
   ```powershell
   STM32_Programmer_CLI -c port=SWD mode=UR -u 0x08000000 0x40000 flash_A.bin
   ```
   ```powershell
   STM32_Programmer_CLI -c port=SWD mode=UR -u 0x08000000 0x40000 flash_B.bin
   ```
   ```powershell
   STM32_Programmer_CLI -c port=SWD mode=UR -u 0x1FFFF800 0x10 ob_A.bin
   ```
   ```powershell
   STM32_Programmer_CLI -c port=SWD mode=UR -u 0x1FFFF800 0x10 ob_B.bin
   ```
   Also save the chip's unique id (12 bytes at 0x1FFFF7E8) the same way as `uid.bin`.
8. **Check the copies match:**
   ```powershell
   Get-FileHash flash_A.bin,flash_B.bin,ob_A.bin,ob_B.bin -Algorithm SHA256
   ```
   flash_A and flash_B must have the same hash, and so must ob_A and ob_B. If they differ,
   read again; never keep a backup that did not repeat exactly.
9. **Check the contents offline** (a Claude session can do this from the files, no device
   needed): flash size 262,144 bytes; bytes 0x6000–0x326CF equal the official v1.02 image; the
   token `AD4A_Richard` is at offset 0x33800; preset pages from 0x34000 are not blank.
10. **Store two more copies** on another drive and off the PC, with the hash list.
11. **Unplug the ST-Link, close the case,** and check the keyboard still works on stock
    firmware.

**Verified restore (gate 4, later):** only on a nonessential MPK225, never the owner's,
and only after a yes typed in session chat. Back it up with steps 1–11 first, then write its
own backup back with `STM32_Programmer_CLI -c port=SWD mode=UR -w flash_A.bin 0x08000000 -v`,
read it back as in step 7 and compare hashes, and check it boots and plays. Only after that
works is a backup of the owner's keyboard proven restorable. Restoring over SWD does not
depend on the Akai bootloader, which is why this path, and not update SysEx, is the recovery
route. ST's built-in serial bootloader on USART1 (ST AN2606) is a last resort only; it needs
the BOOT0 pin and the MIDI UART pins, and has not been looked at on this board.
