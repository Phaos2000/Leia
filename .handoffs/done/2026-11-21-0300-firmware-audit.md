[WORK:firmware-audit]

# Task: Firmware phase. Audit the replacement firmware, close the offline gaps (pad LEDs first) and write an evidence-based "will it work" report. No flashing.

## Goal
The user wants to move on to the actual firmware. Their words: "it needs to be tested and audited and we must make sure it will work".
The user has accepted replacement firmware instead of stock v1.02. The only preset requirement for the default (first) preset: pads dark at rest (off colour = Off) and white when hit (on colour = Grey, 0x10). All other preset settings can stay factory; the user will set the rest.
This phase turns the offline build into firmware whose every hardware behaviour is either proven offline (with tests and with evidence from the v1.02 image or the service schematic) or listed as an explicit hardware gate, with the exact test the user must run.

## Done when
1. Audit report D:\000 software projects\MPK225 OpenKlave\docs\FIRMWARE_AUDIT_2026-11.md. It covers every subsystem the stock MPK225 has: keybed, pads (notes, velocity, pressure, RGB LEDs), Q-Link knobs, data encoder, panel buttons and LEDs, LCD, USB MIDI and HID, DIN IN/OUT, presets and global storage, bootloader and boot token, and recovery.
   For each subsystem: status (implemented / implemented + tested / missing), the evidence and its source (v1.02 disassembly address, schematic page, test name), the risk if wrong, and the hardware test that would prove it.
2. Pad RGB LED driving is implemented as no-heap C++17 in include/, derived from how v1.02 drives the pad LEDs (find the driver in the image: SPI/shift register/LED driver IC, pins, colour table). Offline tests cover: all dark at rest, Grey/white on hit, release back to dark, all 8 pads x 4 banks.
3. The SMART/FREE chord modes (include/SmartChordMap.h, ChordFamilies.h, EmbeddedSmartChordController.h) are wired into the firmware build behind its existing guards, or the audit states exactly what blocks that (for example, no LCD/encoder driver yet).
4. Every test builds and passes. Fix the MSVC /W4 /WX warnings now blocking 15 USB/DIN/keybed tests: C4312 in Mpk225UsbHardware.h, C4018 in KeybedReferenceDecoder.h:35 and Mpk225DinMidiTx.h. Fix the SMART-define assertion failures in test_bulk_midi:10 and test_usb_four_cables:16. The ARM ELF link guards still pass locally if an arm-none-eabi toolchain is present; if not, say so.
5. A ranked list of remaining gaps, and a recovery plan for gate 6 (nondestructive backup and verified restore, for example via SWD/ST-Link), written as steps the user would run. Do not run them.
6. Commits on development/v0.2-chord-pipeline, not pushed. Asks go in D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\firmware-audit.md. Finish with: node "C:/Users/Admin tempt/.claude/tools/work.js" done firmware-audit "<summary>".
   If the work is too big for one session, finish the audit report first, record the rest with work.js owes firmware-audit "<item>", and message the parent.

## Context
- Branch development/v0.2-chord-pipeline. Recent commits:
  - b867b07 / b54b5dc: listen-only SysEx capture + offline preset decoder tools\mpk2_preset_decode.js. The field layout is from github.com/dobemad/MPK249; a SysEx dump offset = firmware record offset + 8.
  - 65d6147: SMART/FREE chord modes in the Windows bridge.
  Nothing is pushed.
- Existing gate table: D:\000 software projects\MPK225 OpenKlave\docs\COMPLETION_CHECKLIST.md (steps 1-8; 5-8 blocked on hardware).
- Firmware analysis so far:
  - D:\000 software projects\MPK225 OpenKlave\docs\AKAI_MP2_V102_FIRMWARE_AUDIT.md
  - D:\000 software projects\MPK225 OpenKlave\docs\MPK225_MODEL_IDENTIFICATION_V102.md
  - D:\000 software projects\MPK225 OpenKlave\docs\MPK225_FACTORY_KEYBED.md
  - D:\000 software projects\MPK225 OpenKlave\docs\BOOTLOADER_RECOVERY_PREFLIGHT.md
- Official v1.02 firmware ZIP and docs: D:\000 software projects\MPK225 OpenKlave\vendor-downloads\akai-mpk2-fw-1.02 and \akai-mpk225-docs. The .syx is one F0 47 00 24 70 envelope containing ASCII Intel HEX; the executable has an MPK225 variant.
- Schematic: STM32F103VC (U12); MIDI TX PA9 / RX PA10. https://www.manualslib.com/manual/2857215/Akai-Mpk225.html?page=30 and page=31.
- The repo has NO code for pad LEDs, LCD, panel buttons/LEDs, pad sensors, Q-Link knobs or the data encoder (grep found none). The audit must say so honestly.
- Confirmed on the user's hardware with stock firmware: pads send notes 36-43 on channel 10 plus channel pressure. K1-K4 send absolute CC 7, 8, 14, 15 on channel 1. The data knob sends no MIDI. SysEx dumps arrive on WinMM input "MIDIIN4 (MPK225)". Factory presets 1 "LiveLite" and 3 "Hybrid 3" captured from the keyboard are byte-identical to the v1.02 records (D:\000 software projects\MPK225 OpenKlave\device-backup\in10\).
- User style: concise; full absolute paths; plain words, no jargon or codenames; minimise PowerShell calls (each opens a visible console).

## Steps / plan
1. Read COMPLETION_CHECKLIST.md, the audit/identification docs, the include/ headers and integration/patch_openklave.py, so you know what exists.
2. Fix the MSVC warnings and the two failing tests; get the full test suite green.
3. Find the pad LED and pad sensor drivers in the v1.02 image: peripheral register accesses, GPIO/SPI setup, colour table matching the preset colour values. Write the header and tests.
4. Wire the chord modes into the guarded firmware build, or document the blocker.
5. Write FIRMWARE_AUDIT_2026-11.md, the gap list and the recovery plan.
6. Commit (no push), write the asks file, run work.js done (or owes).

## Gotchas
- ABSOLUTE RULES:
  - Never flash.
  - Never run `make burn` or wipe.
  - Never send any SysEx or MIDI to the keyboard.
  - Never alter option bytes.
  - Never create an installable/flashable image or update .syx.
  - Never push.
  Each of these needs a yes typed by the user in session chat, and passing a Review answer does not count. If the work needs one, stop and record it as an ask.
- MSVC: one .bat that calls "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat", then cl /std:c++17 /EHsc /W4 /WX /I include. The bridge needs /link winmm.lib user32.lib. Run the built .exe files from Bash, not inside the .bat's for-loop (that failed to find them).
- The py launcher is broken (it points to R:\python.exe). Use node for scripts, or find a real python.exe.
- git has no identity configured. Use git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit ... (the repo's existing author). Do not change git config.
- Consult D:\000 software projects\TECH-WIKI (technical-wiki skill) for STM32/RE notes, and record new sourced findings there.
