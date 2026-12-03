# Leia

[![Support Leia on Ko-fi](https://img.shields.io/badge/Support%20Leia-Ko--fi-FF5E5B)](https://ko-fi.com/phaos)

**Play chords with a single key. Discover new harmonies. Build and perform chord progressions.**

Leia is a free standalone MIDI chord generator for Windows by Phaos. It sits between your MIDI keyboard and your software or hardware instruments, helping you explore harmony, compose music and perform complex chords in real time.

**Enjoying Leia? [Support its development on Ko-fi](https://ko-fi.com/phaos).**

![Sketch and chord history in the light theme](images/leia-sketch.png)

## Features

- **SMART:** Generate chords that fit your selected key and scale, explore alternative harmonies and discover chords that lead naturally into one another.
- **FREE:** Play your chosen chord shape from any MIDI note.
- **SKETCH:** Collect, rearrange and perform chord progressions using your keyboard.
- **OFF:** Play your keyboard normally without chord generation.
- **PIN:** Assign up to six stored pitches to an individual key in SMART or FREE.
- 45 scales, 73 chord definitions and seven voicing styles.
- Strumming, humanization, latch and independent bass controls.
- Chord suggestions, harmonic recognition and a history of played chords.
- Built-in presets, custom presets and text-based preset sharing.
- Scala tuning-table import and export for compatible instruments; Leia itself sends standard MIDI notes.
- Retro pixel-art interface with light and dark themes.
- Built-in help and manually learned MIDI controls. No particular keyboard model is required.

Leia generates MIDI rather than audio, so you can use it with your favorite instruments.

![SMART mode in the dark theme](images/leia-smart.png)

Interface examples use simulated MIDI device labels; no virtual MIDI driver is included.

## Getting started

1. Download the Windows x64 public release candidate from [GitHub Releases](https://github.com/Phaos2000/Leia/releases/tag/v1.0.0-rc.1).
2. Extract the archive and launch Leia.exe.
3. Select your MIDI keyboard, or NONE (PLAY PAD ONLY) to use the PC keyboard.
4. Select a MIDI output connected to your instrument or DAW.
5. Choose SMART mode and start playing.

For same-PC DAW routing, a compatible virtual MIDI connection may be required, for example loopMIDI on supported Windows versions. No virtual MIDI driver is bundled.

## Downloads

| Build | Status |
| --- | --- |
| [Windows standalone x64](https://github.com/Phaos2000/Leia/releases/tag/v1.0.0-rc.1) | Public release candidate |
| [Experimental native builds](https://github.com/Phaos2000/Leia/releases/tag/v1.0.0-native-preview.1) | Windows / Linux / macOS VST3, macOS AUv2 |

The standalone release candidate has passed automated self-tests and regression tests. It is unsigned; clean-machine and physical MIDI compatibility have not been established across all systems.

## Experimental Native Builds

The optional plugin downloads are for discretionary testing. They generate MIDI inside your DAW and require a downstream instrument. Windows VST3 and Linux X11 REAPER have been tested; macOS VST3 and AUv2 passed native validation on Apple Silicon and Intel, but actual macOS DAW/Logic Pro acceptance remains open.

[Installation, compatibility and known limitations](EXPERIMENTAL-NATIVE-BUILDS.md) | [Native plugin notices](NATIVE-THIRD-PARTY-NOTICES.txt)

## Support development

Leia is free to download and use. If you find it useful in your music, please consider supporting its continued development.

[**Support Leia on Ko-fi**](https://ko-fi.com/phaos)

Donations are entirely optional.

## License

Leia is free, donation-supported, closed-source software. The source code is not distributed. See [LICENSE.txt](LICENSE.txt) and [third-party notices](THIRD-PARTY-NOTICES.txt).

The Windows executable is unsigned; Windows may display a SmartScreen warning. Verify the download against the SHA-256 checksum in the official release notes.
