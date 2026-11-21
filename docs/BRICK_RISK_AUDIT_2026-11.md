# Brick-risk audit of the MPK225 replacement firmware (2026-11-21)

Offline audit only. Nothing was flashed, nothing was sent to the keyboard, no installable
image (.hex, .bin, .upd, update .syx) was built, and nothing was pushed. Branch
`development/v0.2-chord-pipeline`.

"Brick" here means: the keyboard no longer starts a working application **and** cannot be
brought back with Akai's own updater over USB. The owner has one MPK225 and no ST-Link, so
any state that needs an ST-Link is treated as a brick.

## How the keyboard starts, and where we can be recovered

| Flash range | Owner | Touched by our firmware? |
|---|---|---|
| 0x08000000-0x08005FFF | Akai bootloader (in no download) | never written, never read except its vector table at the update-mode jump |
| 0x08006000-0x080337FF | application (ours or stock) | written only by the Akai bootloader during an update |
| 0x08033800-0x08033FFF | boot-token page: `AD4A_Richard 00 01 00 02` at 0x08033800, `00 00 00 76` at 0x08033FFC | our firmware rewrites it only when entering update mode (same as v1.02) |
| 0x08034000-0x0803FFFF | presets and global settings | never; the linker ends the application at 0x08034000 |

Power on: Akai bootloader → checks something (at least the token) → jumps through our vector
table at 0x08006000 → `Reset_Handler` → `SystemInit` → `main` → `start()` → main loop. The
main loop calls `Mpk225UpdateModeService()` first in every pass
(`integration/patch_openklave.py:425`), in every MPK225 build.

**Recovery without an ST-Link exists only while our main loop runs and USB works**: the
official updater sends `F0 47 00 23 72 00 00 F7`, our handler does exactly what v1.02 does
(`include/Mpk225UpdateMode.h:236`), and the bootloader takes over. If our code never reaches
the main loop, or USB never enumerates, update mode is out of reach. The only fallbacks are
then an ST-Link (SWD), or ST's built-in USART1 ROM loader (BOOT0 high, PA9/PA10, ST AN2606),
which needs the case opened and a 3.3 V serial adapter. Both are "needs hardware the owner
does not have" today.

## Failure-mode table

Likelihood is a judgement, with the reason given. "Stock updater" means Akai's official
updater with stock v1.02.

| # | What happens | Stage | Likelihood (reason) | Recoverable without ST-Link? How | Evidence | Status |
|---|---|---|---|---|---|---|
| 1 | Vector table missing, misplaced, or with a bad stack pointer or even (non-Thumb) reset address; the bootloader jumps into garbage and the core faults at once | first boot | low (upstream startup and linker place `.isr_vector` first `>FLASH`; but the current code has never been linked, see #14) | **No** (main loop never runs) | `tools/check_candidate_elf.py` `verify_vector_table`; `tests/test_elf_guard.py` 4 placement cases + 10 vector cases | mitigated, guard tested by a hand mirror only; **runs in CI only** (no Python 3 here) |
| 2 | Static RAM (`.data`/`.bss`) grows over the inherited DMA button buffer at 0x20000C00; DMA1 channel 4 overwrites variables every scan, the firmware misbehaves or faults | first boot / running | low-medium (the old guard allowed up to 0x20001000, so a 1 KiB overlap would have passed) | depends: if it faults before the main loop, **no**; otherwise yes | upstream `kernel.c:1159` and `kernel.c:2029` (DMA1_4CMAR = 0x20000C00); guard `STATIC_RAM_END=0x20000C00`; `tests/test_elf_guard.py` `.bss` 0xBF9 rejected, 0xBF8 accepted | **fixed** (guard was 0x20001000); CI only |
| 3 | Stack overflow: the stack (top 0x2000C000) grows down past 0x2000B650 into the event queue at 0x2000B000 (1616 bytes), about 2.4 KiB of headroom | running | low-medium (no measurement; chord code is small and heap-free, but interrupt nesting is unmeasured) | yes if the main loop keeps running; **no** if a fault loops in `Default_Handler` on every boot | upstream `mpk249start.s:112-114` (`Default_Handler` = endless loop, also HardFault); patch `_estack = 0x2000C000` (`patch_openklave.py:440`) | **open** (needs a stack-paint measurement on hardware, or a link-time call-graph estimate) |
| 4 | Any fault or endless wait before the main loop (clock start, USB init, LCD, keybed init) hangs the keyboard on every power-on | first boot | low (upstream code booted on the MPK249; `start()` has no wait loop except the final one, which the patch replaces with `return 0`) | **No** | upstream `kernel.c` `start()`; patch `while(1)` → `return 0` | mitigated in code review only; untested on MPK225 |
| 5 | USB never enumerates (wrong pull-up pin, wrong clock), so the updater cannot reach the main loop even though it runs | first boot | low-medium (PD2 as the pull-up and 48 MHz from 8 MHz HSE × 6 are read from v1.02, not proven on MPK225) | **No** | `RCC_CFGR=0x11440a`; v1.02 handover 0x08010D68 pulls PD2 low; `docs/UPDATE_MODE_V102.md` "Not known" | open (hardware) |
| 6 | Main loop stalls (USB back-pressure, a blocked queue), so update-mode packets are never read | running | low (tested: the service drains the host OUT queue in every build) | yes after a power cycle if the stall is not permanent; otherwise no | `tests/test_usb_host_backpressure.cpp`, `tests/test_update_mode.cpp` back-pressure cases | mitigated and tested on host; untested on hardware |
| 7 | Update request ignored (wrong model byte, wrong cable, Windows sends on a cable we drop) | update-mode re-entry | low-medium (cables 0, 1, 3 handled; 2 and 4-15 not; which one Windows uses is unknown) | yes if the stock firmware can be put back some other way; otherwise **no** | `include/Mpk225UpdateMode.h`; `tests/test_update_mode.cpp` near misses; `docs/UPDATE_MODE_V102.md:119` | mitigated, untested on hardware |
| 8 | Updater needs the identity reply (`F0 7E .. 06 01 F7`) before it sends the update request, and we do not answer | update-mode re-entry | low-medium (the decoded .upd sequence starts with the update request, then waits 5000 ms; no identity step seen) | **No** without another path | `docs/UPDATE_MODE_V102.md:60-63`, `:120` | open (hardware) |
| 9 | Handover leaves a core state the bootloader does not expect: SysTick still running after VTOR moves, or the stack pointer deep in our RAM | update-mode re-entry | low (v1.02 does the same and works; ours now matches power-on more closely) | yes if the bootloader copes; otherwise the bootloader may crash before USB, **no** | `include/Mpk225UpdateMode.h:243-246` (SYST_CSR = 0, ICSR.PENDSTCLR, MSP = [0x08000000]); `tests/test_update_mode.cpp` `exactHandover`, `tokenAlreadyPresent` (now expect `StopTick`; failed before the change, pass after); Cortex-M3 disassembly `ldr r1,[r0]; ldr r0,[r0,#4]; msr msp,r1; bx r0` | **fixed** (deliberate, documented difference from v1.02); untested on hardware |
| 10 | Power lost during the token rewrite (page erased, not yet reprogrammed) | update-mode re-entry | very low (about 20 ms window) | probably yes: the token is gone, so the bootloader most likely stays in update mode and the stock updater can be rerun; **unproven** | `include/Mpk225UpdateMode.h:208-231` (erase, then program 2 KiB, read-modify-write keeps 0x08033FFC) | open (bootloader behaviour unknown) |
| 11 | Bootloader rejects our image because it checks more than the token (the unexplained `00 00 00 76` at 0x08033FFC may be a check value) | install / first boot | medium (unknown scheme; CRC32 and Adler-32 of simple variants do not match) | probably yes: a rejected image most likely leaves the bootloader in update mode, and the stock updater can be rerun; **unproven** | `docs/BOOTLOADER_RECOVERY_PREFLIGHT.md:46-49` | open (single biggest unknown, see below) |
| 12 | Image is built for medium density (`-DSTM32F10X_MD`, `mpk249start.s`) on a high-density STM32F103VC | first boot / running | low (only IRQs above 42 differ; none are used; the same build ran on the MPK249, which shares the v1.02 application) | n/a unless an unused IRQ fires; then a fault | `patch_openklave.py:463` | accepted risk, untested on MPK225 |
| 13 | Our firmware writes flash or option bytes outside the token page | running | very low (the only flash write in the tree is `writeBootToken`; no option-byte writes anywhere; no watchdog) | n/a | grep of upstream and our tree; `Stm32UpdateHal` only addresses 0x08033800 | mitigated by review and test |
| 14 | The current code has never been linked: 9 local commits are unpushed and CI runs only on push, so the full link, the ELF guard and the update-mode link guard have not seen this code | install | n/a (a process gap, not a fault) | n/a | `.github/workflows/offline-verify.yml` | **open** (needs a push or a local `arm-none-eabi` toolchain: owner decision) |
| 15 | Restoring stock firmware fails: the vendor ZIP has no MPK225 `updatemode.syx`, and the stand-alone .syx image is addressed to model 0x24 | restore to stock | low-medium (the .upd carries all three update-mode requests including 0x23, so the full updater should work; the stand-alone .syx route probably does not) | yes through the full updater; untested | `docs/BOOTLOADER_RECOVERY_PREFLIGHT.md:18`, `:47` | open (hardware rehearsal on stock firmware) |
| 16 | 0x2000A000-0x2000A7FF (update buffer) is used by inherited code at run time and gets overwritten | update-mode re-entry | low (region 0x20006000-0x2000AFFF appears unused) | yes (the parser rejects broken messages; the request can be resent) | `docs/UPDATE_MODE_V102.md:77-80`; stale-RAM tests | mitigated by test, untested on hardware |
| 17 | Hidden or undocumented bootloader button combination exists and is pressed by accident | any | very low | yes | none (bootloader not available) | accepted |

## First hardware test: go/no-go checklist

Every item must be **go** before moving on. Items 1-9 change nothing on the keyboard.

1. **Linked and guarded.** CI (or a local `arm-none-eabi-gcc`) links the exact commit to be
   tested, in the exact build mode, and `tools/check_candidate_elf.py` prints `PASS NOT
   INSTALLABLE` for it, including the new vector-table and 0x20000C00 checks. The update-mode
   link guard passes. No-go on any failure.
2. **Map file read.** `.data` + `.bss` end below 0x20000C00 with at least 256 bytes spare;
   nothing but `.mpk225_update` between 0x20001000 and 0x2000B000. Estimated worst-case
   stack (from `-fstack-usage` or the call graph, interrupts included) below 2 KiB.
3. **Host suites green** on that commit: full MSVC suite plain and SMART, `tests/arm_*.cpp`
   Cortex-M3 compiles, `tests/test_elf_guard.py` and `tests/test_patch_tool.py` in CI.
4. **Settings match.** The build's pads are dark at rest and white on hit (owner condition).
   If the pad-LED output is still not in the build, decide whether a test without it is
   wanted.
5. **Back up what can be backed up without an ST-Link**: preset dump over SysEx from stock
   firmware (read-only, done by the owner with a tool they trust), and the vendor ZIP with its
   SHA-256.
6. **Restore path rehearsed on stock firmware.** Run Akai's full updater with stock v1.02
   on the keyboard as it is now (stock over stock). This proves the PC, cable, driver and
   bootloader path the restore will use. No-go if it fails or needs anything unexpected.
7. **The install format is understood and checked offline**: how our image is wrapped for the
   bootloader (0x70 records carrying Intel HEX), and what goes at 0x08033800 and 0x08033FFC.
   Building that image is a separate owner decision; it must reproduce the token page exactly
   as the stock image does.
8. **Fallback decided.** Either an ST-Link plus the gate 6 backup (`docs/FIRMWARE_AUDIT_2026-11.md`,
   "Gate 6 recovery plan"), or the owner knowingly accepts that a failure at items 11-12 may
   need the case opened.
9. **Session plan written down**: laptop on mains power, short known-good USB cable directly to
   the PC (no hub), no other MIDI software open, the stock updater ready, this checklist at
   hand.
10. **Enter update mode from stock firmware** with Akai's updater. From here the stock
    application may be erased, but the stock updater can still put it back (rehearsed in
    item 6).
11. **Install the replacement image** through the bootloader. Still recoverable with the
    stock updater while the bootloader is in charge.
12. **POINT OF NO RETURN: the first power-on of the replacement firmware.** From this moment,
    recovery without an ST-Link depends on our firmware reaching its main loop and USB
    enumerating (rows 1-5 above). First action after power-on: confirm the keyboard appears in
    Windows, then immediately prove update mode works by restoring stock v1.02 with the
    updater, before any playing test.

## Residual risk, in plain words

If every checklist item is go, the most likely bad outcome is **not** a brick: it is the
bootloader refusing our image or our image playing wrongly, both of which the stock updater
should undo. A true brick needs our firmware to fail before its main loop or before USB works,
on every power-on. The code paths for that were inherited from firmware that ran on the
sibling MPK249, and the new start-up hazards found by this audit (vector table, RAM overlap)
are now caught by the guard. My estimate: a few percent chance of a state that needs an
ST-Link or the USART ROM loader on the first power-on, most of it from the unknowns below,
not from known defects. This estimate is a judgement, not a measurement.

**Single biggest unknown:** what the Akai bootloader checks before it starts an application,
and what it does when the check fails. It is in no download, the value `00 00 00 76` at
0x08033FFC is unexplained, and whether a failed check leaves the keyboard in update mode
(safe) or does something else is unproven. Reading the bootloader needs an ST-Link.

## What would make it safer

| Item | Needs |
|---|---|
| Fault handler that enters update mode: on HardFault (or any default exception), clear the boot token and jump to the bootloader, so a crashing build stays updatable instead of looping | **owner decision** (it writes flash from a fault, a new behaviour v1.02 does not have); then host tests |
| Independent watchdog plus a boot counter in the token page: after N failed starts, drop to update mode | **owner decision**; then **hardware** to prove it |
| Push the branch (or install `arm-none-eabi-gcc` locally) so the linked ELF, guards and Python tests run on this code | **owner decision** |
| Measure stack use: paint the stack at boot and read the low-water mark over USB in a lab build | **hardware** |
| Rehearse stock-over-stock update with the full updater before anything else | **hardware** (owner runs Akai's tool) |
| An ST-Link and the gate 6 read-only backup; it also allows reading the bootloader to answer the biggest unknown | **hardware** and **owner decision** (purchase) |
| Decode the `00 00 00 76` check value (try more checksum schemes over the vendor image offline) | neither: offline follow-up |
| Answer the identity request `F0 7E .. 06 01 F7` as v1.02 does, in case the updater asks first | **owner decision** (more code in the update path); offline-implementable |
| Accept packets on cable 2 and 4-15 for the update request | offline-implementable; low value until hardware shows which cable Windows uses (**hardware**) |

## Changes made by this audit

- `include/Mpk225UpdateMode.h`: before the jump, SysTick is stopped and its pending flag
  cleared, and the stack pointer is loaded from the bootloader's vector table (power-on core
  state). Test: `tests/test_update_mode.cpp` (failed before, passes after); Cortex-M3
  disassembly of `tests/arm_update_mode.cpp` checked.
- `tools/check_candidate_elf.py`: static RAM must end at or below 0x20000C00 (was 0x20001000);
  new vector-table check (one `.isr_vector` at 0x08006000; stack pointer 8-aligned inside
  SRAM; every handler a Thumb address inside executable application flash). Test:
  `tests/test_elf_guard.py` (15 new rejection cases, 2 new acceptance cases). Python 3 is not
  installed on this PC, so the file was checked with a hand-written JavaScript mirror of the
  guard; the real test runs in CI only.
