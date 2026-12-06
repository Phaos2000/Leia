# Leia â€” V4 native sequencer development checkpoint

**Date:** 2026-12-03 (Toronto)
**Isolation:** `feature/leia-sequencer-v4` in `D:\000 software projects\MPK225 OpenKlave\work\sequencer-v4-native`, based on the accepted optimization checkpoint d809f2a. Current release, main checkout, installation and installer were not modified. The sources are staged in this worktree; no commit identity was fabricated.

## Implemented in actual native sources

- Shared versioned immutable authoring document, stable sequence and occurrence identities, exact captured pitch/name/per-note velocity, migration of old sketch as SEQ 1, 9,999 authored steps including timed rests, one undo history and eight-cell MAIN projection.
- Native SEQ and ARRANGE renderer, three raster metrics and both palettes, explicit capture-target selector and ADD TO SEQ, finite 16-step pages, draggable authored cells, detached copy-drop at edge/rest/future slot with explicit Shift replace, paged linked arrangement and independent clones, repeats; padded labels and ellipses.
- Length and loop ranges (musical ticks), rail handles/endpoint edit, bar meter/presets and default span, per-step span/gate/velocity, mute, clear to rest vs remove and future rest authoring.
- One transport shared across pages/window, explicit play scopes, independent capture target, detached/dock/close does not duplicate transport, processor-owned VST3 playback. Internal/host timing for VST3 and internal/MIDI clock in standalone. External invalid/stop/loss releases notes and stops advancement; no historic note chase. Gate cancels pending strum, release precedes retrigger, overlapping note ownership independent of live performance.
- Four-slot immutable publication from control thread; active callback no locks, allocation, freeing, refcounts or large-list scanning. Boundary adoption of structural edits, next-onset parameter updates and visible structural-pending indicator. State version 8 in VST3; legacy states 1â€“7 migrate. Standalone memseq with compatible legacy untimed projection; validated atomically.

## Final automated evidence

- Windows optimized Release CMake build: VST3 SDK validator 47/47, SDK internal validator selftest 51/51.
- CTest: 15/15 native suites passed (including existing harmony caches, note router, performance, editor, memory and smart defaults). Four dedicated sequencer suites included. CTest log: `build-seq/Testing/Temporary/LastTest.log`.
- Loaded actual VST3 host integration (including real HWND mouse/keyboard, capture target, cross-window exact chord drop into rest, arrange edit, detach/dock/close, state and routing): 245 balanced notes, exit 0. `sequencer-evidence/final-cross-host.log`.
- Native standalone optimized MSVC /O2 /Ob2 /MT: `--selftest-sequence --no-ini` and `--selftest-output --no-ini` both exit 0. Native HWND navigation/capture/rest/drag/arrangement, MIDI Start/Stop/Continue/loss, overlapping note ownership, gate cancellation and one-step strum, state roundtrip and fake WinMM delivery. Logs: `review-standalone-sequence.log`, `review-standalone-output.log`.
- 24 production native indexed PNGs (empty, partial/fixed, 9999 last page, arrangement; 1X/1.2X/1.5X and both themes) in `sequencer-evidence/production-render`. SEQ and ARRANGE actual native raster pixels inspected at all 6 metric/theme combinations. The earlier V4 preview is design evidence only.
- 10,000 publication stress, 44.1/48/96 kHz block-partition equivalence, next-onset parameter revision, structural boundary, seek and external clock wait/loss.
- 9,999 full authored active cells: 0.076 microseconds per 512-frame block for native router-backed transport profile (50,000 blocks, 34,036 events), 559,944 bytes for authored Step array. This is not full process memory or DAW CPU measurement.

### Whole VST3 process benchmark, microseconds per block

| Workload | Prior optimization baseline | Final reviewed sequencer |
|---|---:|---:|
| Empty | 0.757 | 0.406 |
| Dense note traffic | 8.688 | 4.793 |
| Sparse automation | 6.578 | 3.766 |
| Mixed dense notes + automation | 27.342 | 14.234 |

Historical baseline and final dedicated host benchmark used corresponding workloads but concurrent machine load was not controlled: no obvious regression; not a controlled speedup claim. Logs: bench-before.log, final-reviewed-bench.log. Earlier standalone 3000 chords/6000 refreshes: 4797 ms CPU unchanged baseline vs 4563 ms feature before final refinements; not a controlled speedup claim.

## Outstanding release acceptance (do not promote the branch yet)

- Full legacy standalone --selftest is not entirely green: unchanged baseline and earlier feature both failed assertion 33 (Enter should keep last chord), independently compiled and verified. Latest feature full legacy run stopped at assertion 14, M90 MENU scroll-bar harness. That assertion runs in the existing independent native popup test path, not in the new SEQ page. Cause is not established; a fresh unchanged baseline rerun could not finish within bounded command time while the interactive job pool was occupied by other projects. See final-standalone-legacy.log and standalone-baseline-test.log. Do not claim this final failing assertion has been reproduced on the baseline unless a subsequent rerun confirms it.
- Physical MPK225/MIDI devices and the user's actual DAW are not covered by synthetic host/WinMM tests. Verify interactive musical feel, drag affordance and hardware clock jitter/long-running sessions before any release decision. Full process memory peak across a very large multi-sequence library not measured.
- No installed production binaries or installer were replaced; keep working in this branch.

## Artifacts

- VST3: `build-vst3/VST3/Release/Leia.vst3`
- Standalone: `sequencer-evidence/Leia-standalone-review-v4.exe`
- Staged source patch: `sequencer-evidence/native-source.patch`
- Production renders: `sequencer-evidence/production-render/native-*.png`
- Rebuild: `sequencer-evidence/final-rebuild.ps1` (isolated only).
- Run `cmake --build build-vst3 --config Release --target Leia leia_vst3_host_test --parallel 2`; `ctest --test-dir build-seq -C Release --output-on-failure`; `build-vst3/Release/leia_vst3_host_test.exe build-vst3/VST3/Release/Leia.vst3 --com`; dedicated standalone arguments above. Benchmark host with LEIA_PROCESS_BENCH=1.
