# update-mode-rule: asks for the user (2026-11-21)

Update mode (Akai's firmware-update request) is now in every MPK225 build of the
replacement firmware, tested offline, with a CI check that fails if it is missing. Nothing
was sent to the keyboard and nothing was flashed. Details:
D:\000 software projects\MPK225 OpenKlave\docs\UPDATE_MODE_V102.md

1. [later, hardware, needs your typed yes] Confirm on a keyboard that does not matter
   (after the gate 6 backup) that the official Akai updater can put stock v1.02 back over
   the replacement firmware. This one test also answers: does the bootloader accept our
   handover, is PD2 the USB pull-up, which USB cable Windows uses, and whether the updater
   needs the identity reply.
2. [later, hardware] Measure the core clock (48 or 72 MHz). It sets the real SysTick tick
   (4800 cycles per tick) and so the encoder, button and knob timing.
3. [info] There is no documented power-on combination for the MPK225 bootloader, and
   Akai's bootloader is in no download, so a hidden one cannot be ruled out. If the
   replacement firmware fails to boot, only an ST-Link (or ST's USART1 ROM loader, BOOT0
   high) can recover the keyboard. You said you have no ST-Link.
4. [follow-up, no hardware] The ELF guard's static-RAM limit (0x20001000) is above the
   inherited DMA buffer at 0x20000C00; tighten it after checking a map file from CI.
5. [follow-up, no hardware] Confirm from a CI map file that RAM 0x2000A000-0x2000A7FF
   (the 2 KiB update buffer) is not used by any inherited code.
