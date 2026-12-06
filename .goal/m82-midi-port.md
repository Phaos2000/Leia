# M82: Leia's own MIDI port, why it failed and whether it is still feasible (2026-11-29)

User (Review M82): "leia's own midi port would be most ideal. yet this hasnt worked so far - why? is it still feasible?"

Why it failed (docs\LEIA_MIDI_DRIVER.md:163): the stage 1 driver (WinMM user-mode .drv, 266 tests passed) was installed on 2026-11-28 into Drivers32 midi9. After a restart Windows' Audio Endpoint Builder set midi9 back to wdmaud.drv, because every slot midi1..midi9 is claimed by an audio device's "Alias" value. Windows reads only midi and midi1..midi9.

Read-only check today (Class {4d36e96c-...}\NNNN\Drivers\midi\wdmaud.drv Alias, Get-PnpDevice -Class MEDIA):
| Key | Alias | Device | Plugged in now |
|---|---|---|---|
| 0000 | midi1 | AMD High Definition Audio Device | yes |
| 0001 | midi2 | Realtek High Definition Audio | no |
| 0003 | midi3 | AMD Audio Device | yes |
| 0004 | midi4 | Realtek High Definition Audio | no |
| 0010 | midi6 | USB Audio Device | no |
| 0011 | midi7 | USB Audio 2.0 | unknown |
| 0025 | midi8 | UM-ONE | no |
| 0026 | midi5 | UM-ONE | no (second entry of the same model) |
| 0029 | midi9 | UM-3EX | no |
Many slots are held by devices that are not plugged in (old onboard Realtek entries, duplicate UM-ONE entries from different USB sockets). Removing one such leftover entry in Device Manager (View > Show hidden devices) would leave a slot no device claims; the hypothesis is that an entry in an unclaimed slot survives restarts. Unproven; a device change; needs a Review choice and a yes typed in chat; restore point and Drivers32 backup first. install.ps1 should then pick only a slot no device's Alias claims.

Done 2026-11-29 13:32 (Q183 = A, yes typed in session chat): M83 said the UM-3EX is plugged in; the plugged-in units are Class keys 0023 and 0032 (no slot). Removed the unplugged leftover USB\VID_0582&PID_009A\8&66BFC67&0&1 (Class 0029, midi9) with pnputil; restore point "Before M82 Leia MIDI port"; backups in device-backup\m82-20261129-133233 (log.txt, Class-MEDIA.reg, Enum-UM-3EX.reg, Drivers32 x2). Rebuilt drivers to local-test\leia-midi-driver-build (leiamidi64 EF6DA8CD...3478, leiamidi32 AB165046...52A2); install.ps1 -ReplaceDuplicate -Slot midi9 -NoRestorePoint. New process lists "Leia" as out 1 and in 0. Pending: restart test (Q184), check with local-test\m82-check-port.ps1. Undo: tools\leia_midi_driver\uninstall.ps1, then the restore point.

Other routes (docs\LEIA_MIDI_PORT_RESEARCH.md): Windows 11 25H2+ Virtual Device through Windows MIDI Services (no driver, free; this PC is Windows 10); signed kernel driver (works everywhere, EV certificate about $290-700 a year, business identity, weeks to months, a bug can blue-screen the PC); keep loopMIDI.
