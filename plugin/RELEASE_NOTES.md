# Leia VST3 release notes

This document describes the plugin build and its MIDI-routing support. Check
the artifact name and build record supplied with each download for the exact
platform and build. The project version is currently 0.1.0; this is not a claim
that a public release has been published or that every host has been tested.

## Included

- Leia VST3 instrument/generator for Windows x64, macOS x64, macOS arm64, macOS universal, or
  Linux x64, according to the selected artifact.
- `README.md` with plugin scope and requirements.
- `RELEASE_NOTES.md` with build and host-verification status.
- `DAW_MIDI_ROUTING.md` with host-specific setup, recording notes, and a
  clearly labeled host verification matrix.

Extract the archive and install `Leia.vst3` using the host's normal VST3
installation or scan workflow. Restart or rescan the host if needed. The plugin
generates MIDI and is silent; add a sound-producing instrument after it or
route its MIDI output to another instrument. Plugin MIDI routing uses the
host's internal event path and does not require a virtual MIDI cable.

## Host verification status

- **Earlier native Leia routing verified:** REAPER 7.86 on Windows x64 and Linux
  x86-64. Retained tests include serial routing and a separate MIDI-only send;
  the Windows proof checks channel 3, chord ON/OFF automation, note releases,
  duplicates, and stuck notes. The earlier Windows binary is not the retained Windows review package. The Windows render was independently scanned
  over all 114,660 frames. This does not verify interactive MIDI learn or every
  recording workflow.
- **Documented, not Leia-tested:** Ableton Live, Renoise, Pro Tools through a
  third-party wrapper, FL Studio, Cubase, Bitwig Studio, and Studio One. The
  guide identifies format limits and host-specific caveats.
- **Experimental and unverified:** Logic Pro AU MIDI FX. Leia does not provide
  a native AAX build for Pro Tools. A wrapper route is a candidate workflow,
  not a compatibility guarantee.
- **Not established:** universal MIDI CC/expression forwarding, independent
  bass-channel delivery, or support in hosts that do not expose plugin event
  output.

The guide's versioned host references describe documented routing capability;
they do not imply that Leia has been loaded successfully in those hosts. Native
acceptance beyond the listed REAPER configurations remains open.

## Build and platform acceptance

The project defines a CMake 0.1.0 build and a four-platform CI build/validator
matrix. CI uploads portable VST3 bundles; macOS signing/notarization and real
DAW acceptance are separate release gates. Confirm the actual workflow result
and artifact metadata before describing any platform build as released or
accepted.

## Earlier measured performance work

Earlier source work included measured CPU and memory improvements in the standalone application and native plugin while preserving MIDI output and musical choices in differential comparisons. Build-generated immutable SMART tables avoid rebuilding the full default map at plugin startup; cross-compiles retain the portable runtime builder.

Focused paired benchmarks on the same Windows host measured the loaded VST3 processor per 128-sample block:

| Workload | Before | After |
| --- | ---: | ---: |
| Empty MIDI block | 0.592 µs | 0.464 µs |
| Dense block with 32 MIDI events | 8.731 µs | 3.179 µs |
| Sparse automation with 16 points | 6.280 µs | 2.574 µs |

Other measured examples include 120.8x faster repeated standalone SMART selection, about 3.95x faster standalone GUI-model refresh, and 87.9% less private committed memory across 64 isolated plugin-core bundles. These are focused benchmarks, not guarantees of the same speedup in every DAW or on every computer; the 64-bundle result is not a per-instance memory estimate. Event and differential checks found no MIDI-output changes in these workloads.
