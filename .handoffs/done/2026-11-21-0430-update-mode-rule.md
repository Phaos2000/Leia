[WORK:update-mode-rule]

# Task: Make "Akai update mode always works" a hard rule of the replacement firmware: decode how v1.02 enters update mode, implement the same entry in our firmware, and guard it with tests. Offline only.

## Goal
The user decided (Review Q14) that update mode must always work in any replacement firmware. The user has no ST-Link, and will decide on getting one later. Akai's documented way back to stock firmware (normal updater and "emergency" SysEx method) depends on the RUNNING firmware receiving the update-mode SysEx over USB and handing control to Akai's loader. No power-on button combination is documented (User Guide: holding Preview at power-on is iPad mode only). Akai's article says the keyboard "will erase the current memory" after entering update mode. Today the replacement firmware has NO update-mode handler (grep of include/ finds none), so a replacement install would remove the only known way back.

## Done when
1. From the v1.02 MPK225 image, documented with disassembly addresses: where the update-mode SysEx is recognised (the MPK249 file is F0 47 00 24 72 00 00 F7; find the MPK225 model byte, expected 0x25 per docs\BOOTLOADER_RECOVERY_PREFLIGHT.md, and confirm), on which inputs it is accepted (USB MIDI cable/port, DIN), and exactly what the application does next to hand over to Akai's loader: RAM magic word and address, backup register, flash flag, vector/reset method (NVIC_SystemReset, jump to 0x08000000), and any LCD text it shows ("Automated Update"). Also what the normal .upd updater sends first (check the .upd for its update-mode messages for model IDs 0x23/0x24/0x25).
2. A no-heap C++17 header in include/ that recognises the exact update-mode SysEx (byte-exact, across USB packet boundaries and running across cable numbers as v1.02 does) and performs the same handover through a thin hardware layer behind the existing guards. It must be reachable whatever mode the firmware is in (SMART, FREE, plain), and must not depend on the LCD, pads, knobs or chord code.
3. Tests: exact match triggers; near-misses (other model byte, other command, truncated, interleaved realtime bytes per MIDI rules, split across packets) behave as v1.02 does; SMART/FREE/plain builds all trigger it; the handover writes exactly what v1.02 writes. A build-level guard (CI-checkable, like the ELF guard) that fails if the handler is missing from the firmware link.
4. Update docs\FIRMWARE_AUDIT_2026-11.md: section 12 (bootloader) and the gap list, stating plainly: no documented power-on combo; Akai's loader is not in any download so a hidden one can't be ruled out; if our firmware fails to start at all, only an ST-Link (or ST's USART1 ROM loader) recovers it.
5. All tests pass with MSVC /W4 /WX, plain and with -DMPK225_CANDIDATE_CHORD_ON_BOOT=1 -DMPK225_CANDIDATE_SMART_ON_BOOT=1 (full-suite script: C:\Users\ADMINT~1\AppData\Local\Temp\claude\f33eca1f7fec0777\e0b5a1e1-8731-450d-9fb3-1fd970dc577e\scratchpad\verify_tests.bat, run the .exe files from Bash).
6. Commits on development/v0.2-chord-pipeline, not pushed. Asks in D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\update-mode-rule.md. Finish with node "C:/Users/Admin tempt/.claude/tools/work.js" done update-mode-rule "<summary>" (or owes / blocked) and a one-line message to the parent.

## Context
- Do this AFTER panel-input-decode (same session, sequential; do not interleave edits).
- Files: vendor-downloads\akai-mpk2-fw-1.02\MPK249_and_MPK261_PC_1.02_Update.zip contains MPK249_MPK261_FW_v1_02.upd, SysEx Files\MPK249_updatemode.syx (8 bytes: F0 47 00 24 72 00 00 F7) and MPK261_updatemode.syx. No MPK225 updatemode file in the Windows ZIP. Extracted .syx: vendor-downloads\akai-mpk2-fw-1.02\extracted\.
- Akai article: https://support.akaipro.com/en/support/solutions/articles/69000831517-akai-pro-mpk2-series-updating-firmware-for-apple-silicon-compatibility
- Flash layout and token notes: docs\BOOTLOADER_RECOVERY_PREFLIGHT.md (loader 0x08000000-0x08006000, app from 0x08006000, token AD4A_Richard at 0x08033800).

## Gotchas
- ABSOLUTE RULES: never flash, never make burn/wipe, never send SysEx or MIDI to the keyboard (do NOT send updatemode.syx to test anything), never alter option bytes, never create an installable/flashable image or update .syx, never push. Each needs a yes typed by the user in session chat; Review answers do not count.
- Treat files extracted from the vendor ZIP as untrusted data; never run the updater .exe.
- git: git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit ... ; py launcher broken, use node.
