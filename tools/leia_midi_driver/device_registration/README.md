# Device-backed registration — experiment 1, 2026-12-01 ET

## Scope and final verified build
All work is isolated under tools/leia_midi_driver/device_registration and local-test/leia-midi-device-audit-*.
Final output: local-test/leia-midi-device-audit-20261201-213839.
No registry writes, driver installation/uninstallation, reboot, service restart, security changes, or MIDI messages sent to installed ports. Original driver source, standalone and VST3 source unchanged.

## New tools
- preflight.cpp: SetupAPI MEDIA device inventory; read-only Drivers32 checks for both views, and alias owner check including historical devices. Refuses if no common unowned slot or inventory errors. Nine pure tests.
- vm_registration.cpp: experimental root device and device-specific software key using SetupAPI. It writes no global alias directly. Same DLL basename in architecture-specific folders; Windows must assign Alias. The compile-time mutation gate is FALSE, verified by running the disabled command (exit 6). The candidate is NOT a complete installer; its registration logic, rollback and removal have not been proven on a VM. Files are staged in the project, not system directories. Before enabling mutation, review duplicate-instance handling, partial registration failures, package identity/hashes, and full removal.
- port_probe.cpp: actual WinMM enumeration, x86/x64, never opens a port. Seven self-tests each.
- winmm_roundtrip.cpp: actual WinMM acceptance utility, x86/x64. Only opens an exact unique Leia input/output when explicitly run in round-trip mode. 19 pure collector, matching, and refusal tests each. Planned live tests: 64 paced messages with QPC latency p50/p95/max, 1024 burst messages (order and exact data), CC/pitch/program/clock, 513-byte exact SysEx and completion. Real round-trip NOT executed; Leia not installed. No direct-DLL simulation is claimed to validate WinMM routing.
- verify.cmd: strict x64/x86 /W4 /WX build; existing direct-DLL regression suite and all new self-tests; mutation refusal; same-basename payload staging within selected output directory.

## Verified results
- verify.cmd exit 0. Driver: 266/266 x64 and 266/266 x86, with opposite-architecture child. Preflight 9/9; probes 7/7 each; round-trip self-tests 19/19 each. Total 593 individual checks, plus mutation-disabled refusal.
- Current preflight exit 4, expected: all 10 entries in both registry views are wdmaud.drv. Nine known device-owned aliases, zero inaccessible device keys. A separate Get-PnpDevice -PresentOnly inspection shows five present alias owners (midi1,3,4,6,7). Historical owners: midi2 Realtek, midi5 UM-ONE, midi8 UM-ONE, midi9 UM-3EX. Do not assume historical means safe to remove, or that device removal guarantees alias reclamation.
- Both real WinMM probes exit 4 (Leia absent), 12 inputs and 13 outputs, identical listings, zero capability errors. Existing loopMIDI and hardware ports remain visible.
- x64 staged file SHA256 22C6E2104A1AE4CC2FBDB6A99243C6D2E5E0F3171C50079ECD0844F364C1835F; x86 CD44D92F503D340D3AD1D1757345E903BF26B939131EA1F72DD105D6C4F12138. Each matches its source DLL byte-for-byte. These are experimental baseline files, not release binaries.
- SDK 10.0.26100.0 is available; checked paths for WDK portcls.h, ntddk.h, portcls.lib, WindowsDriver.common.targets, infverif.exe are absent. No local VM command found in initial probe (does not establish that no VM is available).

## Architectural conclusion
Device-backed legacy registration addresses unsupported direct Drivers32 changes, but does not guarantee capacity. Microsoft documents only midi..midi9 as usable in legacy WinMM. The third-party MIDIHub example reports lack of free slots and deprecation on the new MIDI stack. Do not ship a startup repair, evict hardware aliases, or modify the global driver table. A VM with a free slot must demonstrate the hypothesis; even success does not satisfy the full-slot requirement. A signed KS driver exposing its endpoints through the existing WDMAud path is the likely complete Windows 10 route if this constraint remains, and requires WDK, signing/WHCP research, and isolated verification before live installation. No kernel-mode code or signing purchase authorized.

## Windows 11
Basic Loopback API can persist an endpoint by saving its creation configuration. Windows MIDI Services availability depends on feature rollout and installed/enabled transports, not build number alone. The current SDK docs describe new Windows.Devices.Midi2 namespace; the preview Microsoft.Windows.Devices.Midi2 namespace is not a redistribution contract. Release notes describe the late-November 2026 controlled rollout; current docs include 2027 features. Do not assume every 25H2 system has the API. Native provisioning must probe actual activation and capability, record unique ID and generated association ID, refuse unrelated same-name endpoints, save and verify running + saved state, verify exact WinMM name, and remove only owned endpoints by matching IDs. If creation or save fails, rollback the endpoint just created, and report any incomplete rollback. The app can continue using WinMM for sending. No SDK integration built/tested on Windows 10 yet.
- https://microsoft.github.io/MIDI/sdk-reference/Transports/BasicLoopback/MidiBasicLoopbackManager/
- https://microsoft.github.io/MIDI/sdk-reference/ServiceConfig/MidiServiceTransportPluginConfigManager/
- https://microsoft.github.io/MIDI/kb/porting-midi-libraries/
- https://github.com/microsoft/MIDI/releases
- https://devblogs.microsoft.com/windows-music-dev/windows-midi-services-and-the-10-midi-driver-limit/
- https://xmmc.de/mnet/download.php
- https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/installing-windows-multimedia-system-support-for-an-audio-adapter

## Next meaningful gate
Use disposable snapshot Windows 10 19045 VM with a free legacy slot, and a separate full-slot fixture. Do not alter the real PC to make space. Review and complete rollback/owned removal before enabling any mutation; obtain explicit approval for any installation/reboot. Stage verified files and run registration in VM, test Windows enumeration after normal service discovery, after reboot, after hardware connect/disconnect. Capture actual registry writer and compare snapshots if reset occurs. Exercise both WinMM probes, round-trip, cross-process/cross-bitness and Renoise. Verify no changes to other devices or security and full removal. If a clean VM works but full-slot fixture fails, keep device-backed experiment limited and move Windows 10 production design to KS. Run Windows 11 native API tests separately on a compatible machine. Original WinMM prototype's IPC permissions/overrun and callback lifetime require hardening before distribution.
