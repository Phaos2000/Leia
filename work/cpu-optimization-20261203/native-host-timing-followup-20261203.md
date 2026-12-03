# Native VST3 processor timing follow-up (2026-12-03)

Environment: Windows Release `leia_vst3_host_test.exe`, loading the built `Leia.vst3` module. Ran the opt-in `LEIA_PROCESS_BENCH=1` harness five times sequentially; each run performs 100,000 empty blocks, 20,000 dense note-traffic blocks (16 note-ons + 16 note-offs each), and 20,000 sparse automation blocks (16 points). Event totals matched each run (0 / 640,000 / 320,000).

| Workload | Run values (us/block) | Median |
|---|---|---:|
| Empty | 0.598, 0.628, 0.574, 0.631, 0.599 | 0.599 |
| Dense note traffic | 3.907, 4.187, 3.960, 4.015, 3.957 | 3.960 |
| Sparse automation | 3.488, 3.365, 3.375, 3.383, 3.443 | 3.383 |

These values characterize the current loaded-module harness only; they do not identify a new hotspot or establish a controlled before/after change. They differ from earlier recorded medians (0.464 / 3.179 / 2.574 us), and the runs are not a paired same-session comparison. Windows Performance Recorder refused to start with `0x80070514` (required privilege/group assignment unavailable), so no system-wide ETW trace was collected. Avoid attributing the difference to code without a controlled same-machine capture.

Verification: `ctest --test-dir work/cpu-optimization-20261203/build -C Release --output-on-failure` passed 14/14, including both native VST3 host-loading tests. No source files or active staged changes were modified by this follow-up.

## Standalone harmony model cache rerun

Ran the existing `LEIA_GUI_CACHE_BENCH=1` Release harness five times. It performs three paired 12,000-refresh uncached/cached measurements per process; all 15 pairs kept checksum 272000 and the focused comparison test passed on every run. Across the 15 samples, the uncached median was 297.59 ms and cached median 113.14 ms, or 2.63x faster for this model-only repeated-refresh workload. This is evidence that the already-integrated cache remains beneficial, not a new optimization result. Timing spread (uncached 293.95-353.38 ms) reinforces that whole-app rendering needs separate sampling for hotspot attribution.
