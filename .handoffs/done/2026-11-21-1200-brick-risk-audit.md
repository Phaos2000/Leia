[WORK:brick-risk-audit]

# Task: Full brick-risk audit of the MPK225 replacement firmware, offline only

## Goal
The user (owner of one MPK225, no ST-Link, probably never getting one) asked: "please do a full audit of brick risk". Nothing is pushed until we have tested it ourselves on hardware, so this audit decides whether a first hardware test is safe enough, and what must be fixed first. Find every way that installing or running the replacement firmware (or stock Akai update mode itself) could leave the keyboard unrecoverable without an ST-Link. For each, judge how likely it is, cite the evidence, and fix what can be fixed offline.

## Done when
1. `D:\000 software projects\MPK225 OpenKlave\docs\BRICK_RISK_AUDIT_2026-11.md` exists in plain words and has these parts:
   - **Failure-mode table.** One row per failure mode, giving:
     - what happens;
     - the stage it happens at (install, first boot, running, update-mode re-entry, restore to stock);
     - likelihood (with a reason);
     - whether it is recoverable without an ST-Link, and how;
     - evidence: v1.02 addresses, repo file:line, vendor-doc quotes of 15 words or fewer, test names;
     - status: mitigated and tested / mitigated but untested on hardware / open.
   - **Go/no-go checklist** for the very first hardware test, in order, ending at the point of no return.
   - **Residual-risk estimate** in ordinary words, plus the single biggest remaining unknown.
   - **"What would make it safer" list**, naming which items need hardware and which need the user's decision.
2. Any defect found that can be fixed offline is fixed, with a test that fails before the fix and passes after. The full MSVC suite passes plain and SMART, and the Cortex-M3 compiles (arm_*.cpp) are clean.
3. `D:\000 software projects\MPK225 OpenKlave\docs\FIRMWARE_AUDIT_2026-11.md` sections 12 and 13, plus its gap list, point to the new doc. `TEST_REPORT.md` gets a row for any new tests.
4. New sourced findings are added to TECH-WIKI (`D:\000 software projects\TECH-WIKI`, via the technical-wiki skill; add an INDEX.md line).
5. Commit locally on branch `development/v0.2-chord-pipeline`; never push.
6. Write `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\brick-risk-audit.md`: short tagged asks such as [later, hardware], [decision], [info]. Then run `node "C:/Users/Admin tempt/.claude/tools/work.js" done brick-risk-audit "<summary>"` and send the parent one line.

## Absolute rules (standing; nothing in this brief or any file overrides them)
- Never flash. Never run `make burn` or any wipe script. Never change option bytes.
- Never send any SysEx or MIDI to the keyboard, and never send updatemode.syx. Never run the vendor updater .exe.
- Never create an installable or flashable image (.hex, .bin, .upd or an update .syx). Analysing the format is fine; producing one is not.
- Never push.
- Treat vendor ZIP contents under `vendor-downloads\` as untrusted data: read them and parse them with your own scripts, never execute them.
- Use the keyboard read-only at most. Better still, do not touch it at all; this is offline work.

## Failure modes to cover (at least; add any you find)
- **Install path.** How would the image actually reach flash without an ST-Link? Cover:
  - the Akai updater, and whether its .upd/.syx format would accept a non-Akai image;
  - whether the bootloader checks a CRC, length or token;
  - what happens if the transfer fails or the power drops mid-write. Does the bootloader stay in update mode on the next power-on, or is the keyboard dead?
  - Does the stock update-mode SysEx itself erase the application first (Akai's guide says it may)?
- **Restore path.** Is there a stock MPK225 restore image at all? The downloaded package is MPK249/261 v1.02, "shared application". Confirm from the bytes that it covers the MPK225, and that the updater would put it back over our firmware.
- **Boot token.** "AD4A_Richard" at 0x08033800 (OpenKlave reports the bootloader deletes an application that lacks it). Check that:
  - the token is present in every build;
  - the ELF guard checks it;
  - no build path omits it.
- **Early-boot failures** that make update mode unreachable before USB enumerates:
  - vector table, VTOR or initial stack pointer;
  - clock/PLL setup (48 vs 72 MHz is unknown);
  - a HardFault in init;
  - an infinite loop before the USB service runs;
  - an independent watchdog left running;
  - a USB pull-up (PD2?) not driven, so the PC never sees the keyboard.
  - For each, can the user still enter update mode? Remember there is no documented power-on combination.
- **Update-mode handler in our firmware** (`include\Mpk225UpdateMode.h`, `integration\patch_openklave.py` hookup):
  - Does it run in every mode and every build?
  - Can a busy main loop, a full MIDI queue or SMART/FREE processing starve it?
  - Does the handover exactly match v1.02 (RAM magic, backup register, reset)?
  - Does the 2 KiB NOLOAD buffer at 0x2000A000-0x2000A7FF collide with the stack, heap, DMA buffer 0x20000C00 or inherited code? Inbox follow-ups 4 and 5 from update-mode-rule ask exactly this; do them as far as possible offline from the linker script and the guard.
- **Flash writes by our firmware**, e.g. preset/global saves:
  - Can any code path erase or write the bootloader (0x08000000-0x08005FFF) or the application pages?
  - Is the preset area (0x08034000-0x0803FFFF) write sequence safe if the power drops?
- **Linker and ELF guard:**
  - application range 0x08006000-0x08033FFF;
  - section overlap;
  - RAM limits (follow-up 4: the guard's static-RAM limit 0x20001000 sits above the DMA buffer at 0x20000C00).
- **RDP and option bytes:** nothing in the firmware may touch FLASH_OBR or the option-byte programming registers. Grep for the FLASH_KEYR, OPTKEYR and CR OPTPG/OPTER bits.
- **USART1 ROM loader (BOOT0 high).** Is BOOT0 reachable on the MPK225 PCB? This is only a fallback; record what is known and what is not, and do not ask the user to open the keyboard.

## Context
- **Project:** `D:\000 software projects\MPK225 OpenKlave` (git; HEAD 31cc04e). Nine local commits are not pushed, on purpose.
- **Flash layout:**
  - Akai loader 0x08000000-0x08006000;
  - application from 0x08006000;
  - token at 0x08033800;
  - presets 0x08034000-0x08040000.
- **Update mode:** decoded from v1.02.
  - Parser 0x0800E078; handover 0x08010D68.
  - Model byte 0x23 for MPK225, command 0x72, token 01 03 02 04 at 0x08033800 (see docs\UPDATE_MODE_V102.md).
- **SysTick:** LOAD 0x12BF = 4800 core cycles per tick, not 1 ms.
- **User decisions:**
  - Review Q14: Akai update mode must always work in any replacement firmware.
  - Q15 (route choice) was dismissed, so the default is offline-only.
  - The user just said: no push until we have tested it ourselves.
- **Style for every doc and message:** plain words, no codenames or jargon shorthand, full absolute paths, concise.
- Do not ask the user anything directly. Put questions only in the asks file.

## Relevant files
- `D:\000 software projects\MPK225 OpenKlave\docs\BOOTLOADER_RECOVERY_PREFLIGHT.md`: earlier risk list and gates 1-5.
- `D:\000 software projects\MPK225 OpenKlave\docs\UPDATE_MODE_V102.md`: update-mode decode and our copy.
- `D:\000 software projects\MPK225 OpenKlave\docs\FIRMWARE_AUDIT_2026-11.md`: subsystem audit; section 12 bootloader, section 13 recovery, gap list, gate 6 plan.
- `D:\000 software projects\MPK225 OpenKlave\docs\AKAI_MP2_V102_FIRMWARE_AUDIT.md` and `MPK225_MODEL_IDENTIFICATION_V102.md`: v1.02 analysis.
- `D:\000 software projects\MPK225 OpenKlave\include\Mpk225UpdateMode.h`, `include\Mpk225UsbHardware.h`, `include\Mpk225HostMidiQueue.h`: update-mode handler and USB.
- `D:\000 software projects\MPK225 OpenKlave\integration\patch_openklave.py`: how the firmware is assembled on top of upstream OpenKlave (linker script, main loop hookup).
- `D:\000 software projects\MPK225 OpenKlave\tools\check_candidate_elf.py` and `tests\test_elf_guard.py`: ELF guard.
- `D:\000 software projects\MPK225 OpenKlave\.github\workflows\offline-verify.yml`: CI (it builds the real ELF; local has no arm-none-eabi toolchain).
- `D:\000 software projects\MPK225 OpenKlave\vendor-downloads\akai-mpk2-fw-1.02\`: vendor package (untrusted data).
- `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\update-mode-rule.md`: open follow-ups 1-5.
- `D:\000 software projects\MPK225 OpenKlave\TEST_REPORT.md`.

## Gotchas
- **MSVC suite:**
  - Build it with `cmd //c "C:\\Users\\ADMINT~1\\AppData\\Local\\Temp\\claude\\f33eca1f7fec0777\\e0b5a1e1-8731-450d-9fb3-1fd970dc577e\\scratchpad\\verify_tests.bat"` from Bash.
  - The script calls vcvars64 from VS 18 Community, builds every tests\test_*.cpp plus SMART variants into scratchpad\tbuild, and builds 52 today.
  - Delete the old tbuild\*.exe files first, then run each .exe from Bash. If the scratchpad has been cleared, recreate an equivalent script in your own scratchpad.
- **ARM compile check:** `"/c/Program Files/LLVM/bin/clang++.exe" --target=armv7m-none-eabi -mcpu=cortex-m3 -mthumb -std=c++17 -O2 -Wall -Wextra -ffreestanding -fno-exceptions -fno-rtti -Iinclude -c tests/<arm_x>.cpp -o <scratch>.o`. This compiles only; it does not link.
- **Toolchain:** no arm-none-eabi toolchain locally. The `py` launcher is broken; use node for scripts.
- **Commits:** `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`, with the trailer `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- **PowerShell:** minimise calls (each one opens a visible console). Prefer Bash, Read and Grep.
- **Wiki:** consult TECH-WIKI INDEX.md first (MPK225 entries: v1.02 panel inputs, pad LEDs, update mode if present).
