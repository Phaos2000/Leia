# Leia native plugin preview

These binaries are for discretionary testing. Leia generates MIDI note events, not audio. It must be placed in a DAW route that allows MIDI output from a VST3 instrument/tool or AU MIDI effect and sends it to a downstream instrument. Save a backup of your project before trying a preview.

## Windows VST3 (x64)

Extract the archive; copy the complete Leia.vst3 directory to the host's VST3 folder (commonly C:\Program Files\Common Files\VST3). Keep the internal directory structure intact. Rescan plugins. Windows 10/11 x64 is the intended target. This unsigned plugin requires the Microsoft Visual C++ x64 Redistributable (2015-2026 family); obtain it from Microsoft if missing: https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist

## Linux VST3 (x86_64, X11)

Extract the tar.gz and copy the complete Leia.vst3 directory to ~/.vst3 (or your host's configured VST3 path). Rescan plugins. Built and tested on Ubuntu 24.04 using REAPER 7.86 with X11. Requires GLIBC_2.38, GLIBCXX_3.4.32 and CXXABI_1.3.13 or newer compatible symbol versions. Older distributions may not load this binary.

Direct runtime libraries: libxcb.so.1, libxcb-util.so.1, libxcb-cursor.so.0, libxcb-xkb.so.1, libxkbcommon.so.0, libxkbcommon-x11.so.0, libglib-2.0.so.0, libcairo.so.2, libpangocairo-1.0.so.0, libpangoft2-1.0.so.0, libpango-1.0.so.0, libgobject-2.0.so.0, libfontconfig.so.1, libstdc++.so.6, libm.so.6, libgcc_s.so.1 and libc.so.6. Install them through your distribution. File dialogs require zenity or kdialog. Native Wayland is not validated; use an X11 session. Do not install or copy system libraries from another distribution to force compatibility.

## macOS Universal VST3 and AUv2

Extract using Archive Utility. Copy the complete Leia.vst3 directory to ~/Library/Audio/Plug-Ins/VST3 (or /Library/Audio/Plug-Ins/VST3 for all users). For AUv2, copy the complete Leia.component to ~/Library/Audio/Plug-Ins/Components. Quit and reopen your DAW, and rescan if needed. AUv2 is a MIDI effect, not an audio effect; Logic Pro integration is not yet accepted. Both the wrapper and its embedded VST3 include arm64 and x86_64. Do not split or edit the bundles.

The minimum deployment target is macOS 11.0, not a guarantee of compatibility on every version. Native tests ran on macOS 15. The packages are ad-hoc signed (signature integrity checked), not Developer ID signed or notarized. macOS or your DAW may refuse to load them. Do not disable system security controls; if blocked, report the problem and wait for a signed/notarized build.

## Verification and limitations

- Windows VST3: Steinberg validator 47/47, native editor and REAPER MIDI render on the same underlying build; distribution copy has only SDK diagnostic path strings sanitized and passed the validator again.
- Linux VST3: validator 47/47, CTest 9/9, X11 REAPER editor, MIDI routing, project state/envelope save/reopen, clipboard and Scala load/save verified. Wider distributions, native Wayland and automation playback coverage remain open.
- macOS VST3: native validator 47/47 and CTest 8/8 on Apple Silicon and Intel counterpart builds; Cocoa editor interaction passed. Actual macOS DAW acceptance remains open.
- AUv2: native auval, MIDI callback chord/release, automation and class-info state restore on both architectures (same-source counterpart builds); actual Logic Pro MIDI FX acceptance remains open.

Report host/version, OS, architecture, plugin format, steps and expected vs actual behavior. Do not post private MIDI projects, device names or personal paths. See LICENSE.txt and the licenses directory.
