# brick-risk-audit asks (2026-11-21)

Audit: D:\000 software projects\MPK225 OpenKlave\docs\BRICK_RISK_AUDIT_2026-11.md (commit 7da12cf, not pushed).

- [decision] Push development/v0.2-chord-pipeline (or install arm-none-eabi-gcc + Python 3 here) so the current code is linked and guard-checked? Nothing has linked these 10 commits yet.
- [decision] Add a fault handler that enters update mode on a crash (writes the boot-token page from a fault; v1.02 has no such thing)? Biggest offline safety gain for an owner without an ST-Link.
- [decision] Add a watchdog plus boot counter that drops to update mode after repeated failed starts?
- [decision] Answer the identity request (F0 7E .. 06 01 F7) like v1.02, in case the updater asks first?
- [decision] Buy an ST-Link (gate 6 backup, and the only way to read the bootloader, the biggest unknown)?
- [later, hardware] Rehearse Akai's full updater stock-over-stock before any replacement test (proves the restore path).
- [later, hardware] Measure stack use on hardware (about 2.4 KiB headroom above the event queue, unmeasured).
- [later, hardware] Check that PD2 is the USB pull-up and whether the core clock is 48 or 72 MHz (sets the handover wait length).
- [info] Point of no return for the first test is the first power-on of the replacement firmware; until then the stock updater can undo everything.
- [info] User answer 2026-11-21: has no ST-Link and no soldering experience. Treat every recovery path except Akai's updater as unavailable.
- [info] User 2026-11-21: always uses the computer anyway, so a PC-side chord tool (option 1 in the brick-risk discussion: stock firmware, chords done on the PC as a DAW plugin or a background program with a virtual MIDI port) fits their setup. DAW not yet named.
- [info] User 2026-11-21, DAW is Renoise. Go-ahead typed in chat: "yes not vst, but program. lets do that. that will allow us more versatility anyhow". Build a background PC program with a virtual MIDI port, not a plugin.
