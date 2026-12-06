# Leia MIDI registration audit — 2026-12-01 ET

Scope: read-only Windows 10 build 19045 investigation; no registry writes, installation, service changes, reboot, or standalone/VST3 edits.

## Evidence
- 2026-11-28 installation record: midi9 replaced wdmaud.drv in both Drivers32 views at 22:42:10. Kernel-General boot event at 22:48:41. Both 22:55:01 pre-uninstall registry exports show midi9=wdmaud.drv, BEFORE uninstall ran.
- Second installation record: 2026-11-29 13:32:51. Subsequent boots at 23:32:44, 23:55:36 and 2026-11-30 15:18:08. Current Drivers32 entries are midi and midi1..midi9, all wdmaud.drv in both views.
- Current MEDIA class key instance 0030 (UM-3EX), Drivers\\midi\\wdmaud.drv, Alias=midi9. The slot is owned; duplicate DLL references are not evidence of free aliases.
- Current system files leiamidi64.drv and leiamidi32.drv SHA256 match the second installation manifest: EF6DA8CD9632CEF2A4D65A4591E056EC76951FBE2A5D2B487E32F59FD8883478 and AB16504626F168592014568692067236A11F6EAED19D2721B291FA83B56D52A2.
- AudioEndpointBuilder and Audiosrv running/automatic. Security log access denied; historical process attribution not directly captured. One protected class subkey was inaccessible, but the relevant owner was readable.
- Conclusion: overwriting a device-owned generated alias, not failure of the DLL build or disappearance of the binaries. Audio Endpoint Builder reconstruction is strongly supported, not locally traced.

## Independent precedent
- Microsoft MIDI team: https://devblogs.microsoft.com/windows-music-dev/windows-midi-services-and-the-10-midi-driver-limit/
- Microsoft Q&A, 19041 trace and Windows Audio Drivers engineer response identifying unsupported Drivers32 modification: https://learn.microsoft.com/en-us/answers/questions/3290557/19041-audio-endpoint-builder-removes-custom-midi-d
- CoolSoft developer describes device-backed user-mode registration surviving reboots without INF/certificate changes: https://coolsoft.altervista.org/en/forum/post/4823
- Microsoft device-specific multimedia registry model: https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/installing-windows-multimedia-system-support-for-an-audio-adapter
- Documented SetupAPI building blocks: https://learn.microsoft.com/en-us/windows/win32/api/setupapi/nf-setupapi-setupdiregisterdeviceinfo and https://learn.microsoft.com/en-us/windows-hardware/drivers/install/opening-a-device-s-software-key

## Engineering direction
1. Retire the duplicate-slot assumption. Do not install, replace, or repair global slots automatically. Preserve original prototype and manifests.
2. Investigate original device-backed user-mode registration with SetupAPI and device-owned software key. Treat CoolSoft's partial-device technique as precedent, not a Microsoft-supported guarantee. Assess null-driver/INF signing, capacity on fully occupied systems, rollback and clean uninstallation in disposable VM before hardware testing. Use identical driver basename across architecture-specific directories if required by enumerator. No third-party code copied.
3. Audit IPC: session-local shared objects currently grant Everyone read/write/execute access with low-integrity label; production design needs explicit same-user access, malformed shared-state tests, precreation/spoofing resistance, reader-overrun observability and note recovery. Existing offline harness is not proof of installed WinMM interoperability. Remove test-only export from production build; audit extended capability requests, callback reentrancy, concurrent SysEx and high-load note delivery. Avoid running test_install_scripts.ps1 without approval because it writes HKCU.
4. Windows 11: prefer native BasicLoopback endpoint if the supported service/transport is available. Native API creates temporary endpoints; configuration manager can persist a saved endpoint. Evaluate persistent association ID, exact WinMM name, safe cleanup, runtime/transport version and licensing; preserve WinMM send path. Virtual Device transport is alternative for app-lifetime endpoint.
   https://microsoft.github.io/MIDI/sdk-reference/Transports/BasicLoopback/
   https://microsoft.github.io/MIDI/sdk-reference/Transports/BasicLoopback/MidiBasicLoopbackManager/
5. Kernel MIDI driver only if device-backed registration cannot meet Windows 10 requirements; production signing and verification gate. No security bypasses.

## Gates
- Read-only audit completed, source reviewed in part (full code review and test rerun pending).
- No registration changes until explicit approval. Isolated VM first; verify boot persistence, device connect/disconnect/re-enumeration, x86/x64 hosts, Renoise, SysEx, stress, latency, uninstall, preservation of existing hardware ports.
- Existing November 29 install manifest and binary files remain on system; no cleanup attempted.
