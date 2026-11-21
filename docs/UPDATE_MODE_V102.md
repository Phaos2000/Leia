# MPK225 update mode: v1.02 decode and the replacement firmware's copy

Date: 2026-11-21. Source: static decode of the stock MPK225 v1.02 application image
(loaded at 0x08006000). Nothing here has been run on a keyboard. No SysEx was sent.

The owner's rule (Q14): the replacement firmware must always accept Akai's own
firmware-update request, so the official updater can put stock firmware back without an
ST-Link.

## What v1.02 does

### Packet path (USB-MIDI OUT endpoint)

| Address | Role |
|---|---|
| 0x08018C3C | Packet loop: up to 16 four-byte packets per 64-byte transfer. The OUT endpoint is re-armed only while no complete SysEx message is waiting. |
| 0x080147FC | Universal filter, cables 0-3 only, checked first. A CIN 4 packet starting `F0 7E` is swallowed and so is the next packet on that cable. If that next packet is `06 01 F7` (CIN 7) it is an identity request and v1.02 answers it. |
| 0x08018BBC | Cable filter. Cable 2 goes to MIDI DIN and never reaches the SysEx buffer. Cables 0 and 1 go to 0x08017658, which handles realtime F8-FC, F2 and all channel messages itself. Everything else (SysEx CINs 4-7, CIN 0xF single bytes that are not realtime, cable 3 and up) is fed on. |
| 0x08018CB0 | CIN dispatcher. One SysEx state for all cables (bytes from different cables can mix, as in stock). CIN 4 starts or continues, CIN 5/6/7 end with 1/2/3 bytes, CIN 0xF appends one byte while inside SysEx or starts on `F0`. |
| 0x08018C14 / 0x08018BEC | Start-or-continue / end helpers. An end with no `F0` while idle appends nothing but still marks the buffer complete. |
| 0x08018A20 | Append into the 0x800-byte buffer at 0x200035B8. If the new length would exceed 0x800 the length is reset to 0 (the bytes are dropped). |

### Parser 0x0800E078

Runs on a complete buffer. Message layout: `F0 47 dd mm cmd lenHi lenLo payload... F7`.

- Byte 3 must be 0x23, 0x24 or 0x25 (MPK225, MPK249, MPK261), with `F0 47` in front.
  Otherwise the whole buffer is consumed.
- payload length = (byte5 << 7) + byte6.
- Another model's byte: consume payload + 8 bytes if the buffer is long enough and the
  payload is all 7-bit (0x080188D4), otherwise consume everything.
- This model's byte with command 0x72, payload 0 and total length >= 8: hand over to the
  bootloader (below). The device byte (byte 2) is not checked.
- Every other command (0x70, 0x76, ...) has its own handler in v1.02. The replacement
  firmware implements none of them and consumes the whole buffer.
- Consume is 0x08012B4C: shift the rest down; the buffer stays complete only if an `F7`
  remains.

The MPK225 model byte is 0x23: 0x0800D3A2 maps pin-strap model code 1 to 0x23, and the USB
product ID is 0x0023. (0x25 is the MPK261.)

So the exact request is `F0 47 00 23 72 00 00 F7` (any device byte), on USB cable 0, 1 or 3.

### Handover 0x08010D68

1. USB disconnect: PD2 driven low (output push-pull, 2 MHz). Assumed to drop the USB D+
   pull-up so the PC sees the keyboard leave.
2. Boot token: read the 2 KiB page at 0x08033800. If it already starts with `01 03 02 04`,
   skip the write. Otherwise overlay those 4 bytes on the copy, unlock flash, clear the
   status flags (0x35), erase the page, program it back halfword by halfword, lock.
   (0x08008B78 then 0x08008C30.) If the erase fails the page is left erased.
3. Wait 10000 SysTick periods (0x08007CC6). SysTick LOAD is 0x12BF, so one period is 4800
   core cycles and the wait is 48,000,000 core cycles (1 s at 48 MHz).
4. NVIC: ISER = 0, ICER = all ones, ICPR = all ones.
5. VTOR = 0x08000000.
6. Jump to the address held at 0x08000004 (the Akai bootloader's reset vector).

The handover writes nothing to the LCD.

### Vendor updater sequence (from the .upd file, not run)

`F0 47 00 23 72 00 00 F7` (the .upd also carries the 0x24 and 0x25 versions for the other
models), a 5000 ms wait, then 0x70 messages carrying Intel HEX records to the bootloader.

## The replacement firmware's copy

- `include/Mpk225UpdateMode.h`: `V102SysExAssembler` (packet path, dispatcher, append,
  parser, consume, byte for byte), `writeBootToken` and `performHandover` (handover step
  for step), `UpdateModeHandler<Hal>` (main-loop service, 16 packets per pass, packets taken
  only while no complete message waits), and `Stm32UpdateHal` (raw STM32F10x registers).
  C++17, no heap, no exceptions, includes only `<stddef.h>` and `<stdint.h>`, no LCD, pad,
  knob or chord dependency.
- `integration/patch_openklave.py` adds `Mpk225UpdateModeService()` to the generated
  kernel and calls it first in every main-loop pass, ahead of the chord/keybed work, in
  every MPK225 factory build (plain, chord, SMART, panel, DIN lab). It pops host packets
  with interrupts masked, then feeds and parses with interrupts on.
- The 2 KiB buffer is `Mpk225UpdateModeBuffer`, in its own NOLOAD section `.mpk225_update`
  at 0x2000A000-0x2000A7FF (does not fit below the inherited DMA buffer at 0x20000C00; the
  region 0x20006000-0x2000AFFF appears unused; the event queue starts at 0x2000B000). The
  linker asserts it is at most 0x800 bytes. Its contents at boot do not matter (tested).
- The jump is in its own function `Mpk225EnterAkaiBootloader` so the CI guard can find it.

### Tests

- `tests/test_update_mode.cpp` (plain, CHORD+SMART, and panel builds, in CI and MSVC):
  exact request triggers; the handover writes exactly v1.02's register/flash sequence;
  token already present means no flash write; erase and program failures; near misses
  (wrong model byte, wrong command, non-zero payload, short message, cable 2, universal
  SysEx, other models' messages); messages split across packets and interleaved with
  realtime; buffer overflow and back-pressure; stale RAM; SMART and FREE play modes.
- `tests/arm_update_mode.cpp`: Cortex-M3 compile of the handler exactly as wired, with a
  check for any heap symbol.
- CI step "Guard firmware-update handler is linked into every MPK225 build": in each linked
  MPK225 build it checks that `Mpk225UpdateModeService` and `Mpk225EnterAkaiBootloader` are
  defined, the buffer is at 0x2000A000 with size 0x800, and `main` calls the service.
  `tools/check_candidate_elf.py` allows exactly that NOBITS section and nothing else new.

### Differences from v1.02 (known, deliberate or unavoidable)

- Our USB layer only has cables 0-3; packets for cables 4-15 are dropped before the handler.
- Commands other than 0x72 (0x70, 0x76, ...) are discarded, not handled.
- No identity reply to `F0 7E .. 06 01 F7`.
- A "transfer" is up to 16 queued packets, not one USB transfer.
- The 48,000,000-cycle wait is timed with the DWT cycle counter (SysTick is not ours).
- The assembler is not reset on a USB bus reset (v1.02's behaviour there was not traced).
- Before the jump ours stops SysTick (and clears its pending flag) and loads the stack
  pointer from 0x08000000; v1.02 does neither. Both give the bootloader its power-on core
  state (brick-risk audit, `docs/BRICK_RISK_AUDIT_2026-11.md` row 9). Clock and peripheral
  state may still differ from v1.02's; the bootloader's needs here are unknown.
- MPK249-reference builds (`MPK225_FACTORY_KEYBED=0`) have an empty service: update mode is
  not reachable there. Those are not MPK225 builds.
- In factory builds without DIN, the service now drains the host OUT queue (before, it
  filled to 64 packets and back-pressured the host).

## Not known (needs a nonessential keyboard)

- That the Akai bootloader really enters update mode on this token and accepts the vendor
  updater after our handover.
- That PD2 is the USB pull-up.
- The core clock (48 or 72 MHz), which also sets the real SysTick tick length.
- Which USB cable Windows uses for the updater's SysEx (0, 1 and 3 work; 2 does not).
- Whether the updater needs the identity reply.
- That 0x2000A000-0x2000A7FF is unused by the inherited code at run time.

## Recovery facts (plain)

- There is no documented power-on button combination that starts the MPK225 bootloader.
- Akai's bootloader (0x08000000-0x08005FFF) is in no download, so a hidden combination
  cannot be ruled out.
- If our firmware fails to boot far enough to run the main loop, update mode cannot be
  reached. Then only an ST-Link (SWD) or ST's built-in USART1 ROM loader (BOOT0 high,
  PA9/PA10, AN2606) can recover the keyboard.
