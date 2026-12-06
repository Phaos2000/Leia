[WORK:panel-input-decode]

# Task: Decode the MPK225 data encoder, Q-Link knobs and panel buttons from the v1.02 image, and write no-heap C++17 drivers with tests, so SMART/FREE can be chosen on the keyboard. Offline only.

## Goal
The user chose this as the next firmware step (Review Q10). Today SMART/FREE run in the firmware controller but cannot be selected on the keyboard, because the repo has no MPK225 driver for the encoder, Q-Link knobs (K1-K4) or panel buttons (see D:\000 software projects\MPK225 OpenKlave\docs\FIRMWARE_AUDIT_2026-11.md).

## Done when
1. From the v1.02 MPK225 image, documented with disassembly addresses: how the encoder is read (GPIO pins/timer/quadrature, or via a scan chain), how K1-K4 are read (ADC channels, mux pins, scan rate, filtering/hysteresis, 0-127 scaling), and how panel buttons are scanned (matrix rows/columns or shift register, pins, debounce, the button-to-function map). Cross-check against the service schematic (manualslib pages 30-31) where possible.
2. Headers in include/ (no heap, no exceptions, Cortex-M3 compile-clean): encoder decoder, knob reader (raw ADC to 0-127 with hysteresis), button scanner with debounce, each a pure model fed by raw samples plus a thin register-access layer behind the existing guards.
3. A control mapping in EmbeddedSmartChordController (or a small adapter) that uses them per docs/SMART_CHORDS_UX_DESIGN.md: mode switch SMART/FREE/off, encoder changes the chord of the last-touched key, knob/scale selection as the spec says. Where the spec needs the LCD (no driver yet), state the stand-in (for example pad-light feedback) or the blocker.
4. Tests: every test builds and passes with MSVC /W4 /WX, plain and with -DMPK225_CANDIDATE_CHORD_ON_BOOT=1 -DMPK225_CANDIDATE_SMART_ON_BOOT=1 (and PANEL_BUTTONS where relevant). Note: the repo already has tests/test_panel_buttons.cpp and a MPK225_CANDIDATE_PANEL_BUTTONS guard; read and extend them rather than duplicating.
5. Update FIRMWARE_AUDIT_2026-11.md rows for encoder, Q-Links and buttons (status, evidence, risk, hardware test).
6. Commits on development/v0.2-chord-pipeline, not pushed. Asks in D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\panel-input-decode.md. Finish with node "C:/Users/Admin tempt/.claude/tools/work.js" done panel-input-decode "<summary>" (or owes / blocked), then message the parent (local session e0b5a1e1, "mpk225-main") in one line.

## Context
- Branch development/v0.2-chord-pipeline, HEAD 123b35b (parent's fix to tests/test_embedded_smart.cpp backpressure case: key 127 plays a full chord, fallbackCount stays 0). e50abc0 = audit + pad light model (include/Mpk225PadLeds.h) + FREE in firmware. Nothing pushed.
- Stock-firmware facts confirmed on the user's keyboard: K1-K4 send absolute CC 7, 8, 14, 15 on channel 1; the data knob sends no MIDI; pads notes 36-43 ch10 plus channel pressure.
- v1.02 firmware: D:\000 software projects\MPK225 OpenKlave\vendor-downloads\akai-mpk2-fw-1.02 (.syx = one F0 47 00 24 70 envelope with ASCII Intel HEX; MPK225 variant inside). Prior RE notes: docs\AKAI_MP2_V102_FIRMWARE_AUDIT.md, docs\MPK225_MODEL_IDENTIFICATION_V102.md, and the pad LED section of FIRMWARE_AUDIT_2026-11.md (method that found SPI2 is reusable).
- MCU STM32F103VC (U12).
- User style: concise, full absolute paths, plain words, minimise PowerShell calls.

## Gotchas
- ABSOLUTE RULES: never flash, never make burn/wipe, never send SysEx or MIDI to the keyboard, never alter option bytes, never create an installable/flashable image or update .syx, never push. Each needs a yes typed by the user in session chat; Review answers do not count. If needed, record it as an ask and stop.
- MSVC: a .bat that calls "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" then cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /MT /I include. Run built .exe files from Bash, not inside the .bat for-loop. A working full-suite script: C:\Users\ADMINT~1\AppData\Local\Temp\claude\f33eca1f7fec0777\e0b5a1e1-8731-450d-9fb3-1fd970dc577e\scratchpad\verify_tests.bat (50 builds into tbuild\).
- py launcher broken; use node. No arm-none-eabi here; clang --target=armv7m-none-eabi compile-only works.
- git: git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit ... ; do not change git config.
- Consult/record in D:\000 software projects\TECH-WIKI (technical-wiki skill).
