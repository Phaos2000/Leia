# Experimental AUv2 MIDI FX

This is an experimental preview, not a Logic-accepted release. The existing
VST3 processor/controller and editor remain the shared implementation.

## Evidence

The pinned Steinberg SDK 3.8.1 build 84 AU wrapper forwards note-ons and
note-offs, but its output dispatcher omits LegacyMIDICCOutEvent. Its
packet helper always writes three bytes. Leia needs modulation, pitch bend
and channel pressure; pressure requires two bytes.

MidiOutput.h translates the SDK event ABI into fixed-size MIDI 1.0 packets
with exact message length and sample offset. test_au_midi_output.cpp passed
8,265 independent checks. PrepareWrapper.cmake generates a modified wrapper
and build rules inside the build directory, rejecting missing/ambiguous
SDK anchors. It never edits the SDK. The wrapper reserves its 128-event
capacity before rendering. The generated packaging copies the VST3 into
the AU bundle and ad-hoc signs the outer bundle instead of linking to a
build tree or replacing an installed component.

Early generator, plist and normal CMake checks ran on Windows. Subsequent native macOS 15 counterpart builds on Apple Silicon and Intel passed auval, MIDI callback chord\/release, automation and class-info state restoration. Native Cocoa VST3 editor interaction passed separately. These are prior harness tests, not Logic sessions, live keyboard or recorded generated MIDI. The wrapper's embedded VST3 output-list snapshot does not confirm AU callback delivery. The full acceptance gates below remain necessary.

## Native macOS experiment

Use a clean build directory, a pinned VST3 SDK 3.8.1 build 84 checkout
with submodules, and a compatible Apple AudioUnitSDK checkout. Record the
Apple SDK revision before building. Xcode and its command-line tools are
required.

    cmake -S plugin -B build-au -G Xcode \
      -DVST3_SDK_ROOT=/path/to/vst3sdk \
      -DSMTG_AUDIOUNIT_SDK_PATH=/path/to/AudioUnitSDK \
      -DLEIA_EXPERIMENTAL_AUV2=ON \
      -DCMAKE_OSX_ARCHITECTURES=arm64
    cmake --build build-au --config Release --target LeiaAU --parallel 2

Repeat on x86_64 or build a universal candidate after architecture-specific
tests pass. The generated target is opt-in and never installs the component.
The experimental metadata uses type aumi, provisional subtype Leia and
manufacturer Phao. Confirm stable identifiers before release.

## Mandatory native acceptance

1. Build and inspect the self-contained component and nested VST3. Verify
   architecture, signature, paths and no accidental user installation.
2. Register only in an explicitly authorized disposable macOS test
   environment. Run auval -v aumi Leia Phao and an actual AU MIDI callback
   harness. Verify MIDI input dispatch, exact note/CC/pressure/bend bytes,
   sample offsets, dense and partial delivery, and reset/transport.
3. In Logic, confirm Leia appears in the MIDI FX slot (not merely as an
   instrument), emits downstream MIDI, and supports SMART/FREE/OFF/SKETCH,
   strum, sustain, presets, state, editor, and two instances.
4. Verify zero-audio-bus MIDI FX behavior. The wrapper currently exposes the
   VST3's silent stereo bus; Logic may require a dedicated no-audio adapter.
   Do not hide this by changing the type to an instrument.
5. Verify output validity at the AU callback boundary. Current OUT describes
   acceptance by the embedded VST3 event list, not success of the downstream
   AU callback. Callback absence or failure needs an explicit policy before
   AU release. SysEx and MIDI 2.0 are not established by this prototype.
6. Validate Cocoa resize, keyboard modifiers, clipboard, file dialogs,
   preset persistence, DAW reopen and final architecture/package signing.

If the wrapper cannot meet the native aumi contract, retain the tested
transport conversion and build a dedicated Apple MIDI processor adapter over
the shared NoteRouter/editor instead. Do not release an instrument-only
wrapper under the MIDI FX label.