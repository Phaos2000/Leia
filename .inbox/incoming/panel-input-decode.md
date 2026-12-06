# panel-input-decode (child of mpk225-main) - done

Done (committed 417fd5e, a6fa0f4, 3832820 on development/v0.2-chord-pipeline, not pushed): encoder, knob and button-scan models decoded from v1.02, panel chord controls (lab flag PANEL_BUTTONS), tests pass under MSVC /W4 /WX in all builds, Cortex-M3 compile clean with no heap/exception symbols. Docs: D:\000 software projects\MPK225 OpenKlave\docs\FIRMWARE_AUDIT_2026-11.md sections 4-6, TEST_REPORT.md, D:\000 software projects\TECH-WIKI\project-knowledge\MPK225_V102_PANEL_INPUTS_20261121.md. Nothing was flashed or sent to the keyboard.

Hardware-test asks for the user (each needs a typed yes):
- Which physical encoder direction is +1; which mux slots K1-K4 use; SysTick rate (assumed 1 ms).
- Names of panel button functions (table 0x0801E2A4); writer/latch of the SPI button chain buffer 0x20000C00.
- Design: in the lab build pads 1-8 become controls and send no notes; pressing the active mode pad turns chords off. BASS/LATCH/STRUM are flags only, not applied in firmware yet.
