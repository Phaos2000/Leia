# Leia VST3 and AU MIDI plug-ins

Leia generates MIDI notes for a DAW. It does not produce audio; place a sound-producing instrument after Leia or route Leia's MIDI output to one. Plugin routing takes place inside the DAW. It does not use the Windows standalone application's KEYBOARD IN, SEND TO or virtual-cable setup.

The built-in HELP includes a short routing overview. The packaged [DAW MIDI routing guide](DAW_MIDI_ROUTING.md) gives host-specific setup steps, recording notes and a verification matrix. Follow the status in that matrix: documented host support is not the same as a native Leia test.

## Features

The plugin includes the pixel-art editor and chord controls for SMART, FREE, OFF and SKETCH; key and scale selection; chord voicings and choices; pins and sketch memory; presets and preset sharing; STRUM, LATCH and HUMANIZE; bass options; Scala tuning-table import/export for compatible instruments (Leia still emits ordinary MIDI notes); sketch export. Some host-facing operations depend on the MIDI events and editor input that a host supports.

USER presets, plugin settings, pins and sketch are stored in the plugin instance state when the DAW saves its project. Shareable preset text can also be used with standalone Leia, but is not a complete project backup. The standalone app keeps its own settings and uses Windows MIDI ports.

## Installation and routing

Install the complete `Leia.vst3` bundle using the host's normal plugin installation or scan workflow. Restart or rescan the host. Route the keyboard or a MIDI clip to Leia, then route Leia's generated notes to the destination instrument. Do not also send the dry source directly to the destination unless you want both the original notes and the generated chords.

For Logic Pro, use the experimental macOS AU MIDI FX component and follow the Logic section of the routing guide. Leia has no native CLAP or AAX build; for Pro Tools, the guide labels any wrapper workflow as unverified.

## Verification and limitations

Earlier native Leia builds were tested in REAPER 7.86 on Windows x64 and Linux x86-64; the Windows evidence does not establish a DAW test of the retained Windows review binary. Native macOS VST3 editor tests and AU callback/state tests passed on Intel and Apple Silicon, but actual macOS DAW and Logic Pro sessions have not been accepted. Other host instructions are based on their manuals and comparable plugin workflows; the guide identifies each as tested or untested.

The plugin is silent and depends on host MIDI routing. Hosts may differ in support for plugin MIDI event output, controller events, channel preservation and recording generated notes. Read the routing guide before choosing a host workflow.

## Files in the download

The VST3 download archive includes an overview, release notes and the DAW MIDI routing guide beside the complete VST3 bundle. The experimental AU MIDI FX is a separate download. The source code is not included.

