# Leia MIDI backend release gates (2026-12-02)

## Windows 10 / Windows 11 legacy MIDI

The native PortCls/KS prototype must pass the disposable guest tests before production integration. Do not install on the physical host or change its security policy. Test-signing is for the marked disposable guest only, with explicit approval.

Microsoft kernel-mode signing policy requires a Microsoft-signed production driver on supported Windows 10/11 versions. A developer test certificate is not a substitute. Obtain the EV code-signing credential and register the Hardware Developer Program account, then evaluate Microsoft attestation signing for client-only distribution and HLK/WHCP certification for broader certified distribution / Windows Update. Do not purchase or create an account without user approval. Preserve exact signed package hashes, verify signatures, test clean installation/removal and reboot on Secure Boot-enabled guests before any release.

Official sources:
- https://learn.microsoft.com/en-us/windows-hardware/drivers/install/kernel-mode-code-signing-policy--windows-vista-and-later-
- https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/driver-signing-offerings
- https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/code-signing-attestation
- https://learn.microsoft.com/en-us/windows-hardware/drivers/develop/signing-a-driver-for-public-release

## Windows 11 MIDI Services

First evaluate the Basic Loopback transport, which is a single MIDI 1.0-style loopback endpoint usable from existing WinMM applications. Probe transport availability at runtime, not just OS version. Prototype a separate native SDK harness using Windows.Devices.Midi2.Transports.BasicLoopback.MidiBasicLoopbackManager, creation configuration and an exact unique owned endpoint identity. Create transient loopback, verify both 32/64-bit WinMM enumeration and data transfer, then remove only the owned endpoint. Transient loopbacks disappear when the MIDI service restarts, so permanent installation requires a separate supported persistence mechanism or explicit lifecycle ownership; do not claim reboot persistence based on the transient API.

Run the same notes, SysEx, timing, coexistence, and Renoise tests on a separate Windows 11 test VM. Do not substitute a third-party loopback driver or modify the existing Leia standalone/VST3 release before these gates pass.

Official current SDK references:
- https://microsoft.github.io/MIDI/sdk-reference/Transports/BasicLoopback/
- https://microsoft.github.io/MIDI/sdk-reference/Transports/BasicLoopback/MidiBasicLoopbackManager/
- https://microsoft.github.io/MIDI/tools/midiloopbacksetup/
- https://microsoft.github.io/MIDI/kb/common-midi-tasks/

Status: researched architecture and signing requirements; no Windows 11 implementation or production signing completed.
