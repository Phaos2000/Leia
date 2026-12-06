# firmware-audit (2026-11-21)

Done (commit e50abc0 on development/v0.2-chord-pipeline, not pushed):
- Audit: D:\000 software projects\MPK225 OpenKlave\docs\FIRMWARE_AUDIT_2026-11.md (13 subsystems, ranked gaps, gate 6 SWD backup plan).
- Pad lights: D:\000 software projects\MPK225 OpenKlave\include\Mpk225PadLeds.h reproduces the v1.02 light path; default dark at rest, white on hit; tested for 8 pads x 4 banks. Not yet wired to SPI2/DMA or into the build.
- FREE mode is now in the firmware controller (tested); it cannot be selected on the keyboard because encoder/knob/button/LCD drivers for MPK225 are missing.
- All 44 MSVC /W4 /WX builds pass, 76 clang -pedantic checks clean, Cortex-M3 compile-only checks clean. No arm-none-eabi toolchain or working Python here, so full link and ELF guard run only in CI.
- Fixed a test that had failed in the SMART build since 65d6147.
- Firmware is NOT ready to install. Nothing was sent to the keyboard.

ASK (user, physical, when ready): gate 6 backup with an ST-Link, read-only, steps in the audit's last section. Stop if RDP is not 0xA5. Needs your own decision; nothing is run for you.
ASK (user): next firmware step? A) pad-light SPI2/DMA output + add to build (no hardware test possible until gate 6)  B) decode MPK225 encoder/knobs/buttons from v1.02 so SMART/FREE can be chosen on the keyboard  C) decode the factory velocity curve.
