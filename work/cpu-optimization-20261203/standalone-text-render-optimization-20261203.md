# Standalone refresh allocation optimization (2026-12-03)

## Change

The standalone app now reuses a per-window control vector during painting. `controls(view, storage)` resets every control field while clearing strings without releasing capacity, so labels and values reuse their prior storage. The original value-returning `controls(view)` API remains available to other callers.

The renderer reserves the decoded glyph upper bound and uses fixed 256-glyph stack buffers in `drawText`, `drawCentred`, `drawCentredSqueezed`, button-label painting, and fixed-cell VFD `drawDots()`. Longer strings retain the vector fallback. `drawCentredSqueezed` preserves the special compact spelling, and `drawDots()` retains exact cell count and ellipsis behavior.

## Paired measurement

MSVC x64 Release, six alternating process runs, 1,000 refreshes each. The baseline models the old Windows paint path: one control vector for focus validation and another inside `render()`. The candidate builds into a reusable vector once and passes it to the renderer. Allocation counts include control construction and rendering. The populated view includes 24 chord rows and filled VFD chord tiles.

| Workload | Baseline median | Candidate median | Change | Allocations per refresh |
|---|---:|---:|---:|---:|
| 24 visible rows + live VFD tiles | 392.76 ms / 1,000 | 344.00 ms / 1,000 | 12.4% lower | 1,128 -> 18 (98.4% fewer) |
| Empty list + live VFD tiles | 299.43 ms / 1,000 | 232.33 ms / 1,000 | 22.4% lower | 813 -> 19 (97.7% fewer) |

This is a fixed-view control-build-plus-software-render measurement, not an end-to-end app speedup claim. Raw alternating runs: `render-refresh-realistic-paired.txt`; harness: `render-refresh-bench.cpp`.

## Verification

- `tests/test_chords_gui.cpp` compares rendered buffers after reusing the same control vector across every demo state; rebuilt with MSVC `/O2 /W4 /WX` and passed.
- Old vector text rendering and the current renderer produced byte-identical complete pixel buffers for a fixed populated 24-row view with clipped labels (SHA-256 `9BBEF9FF5D0D5D811C3AF65930BDC304FB3673E9991CB7C6E58E0443513E58B2`).
- Standalone application rebuilt successfully. Its self-test still reaches the existing `FAIL 33: Enter should keep the last chord`; palette checking still flags the same two live-colour screenshots. Full app refresh timing varied across runs, so it is not used to claim app-level improvement.
- Windows Release CTest passed 14/14, including both native VST3 host paths.

No unrelated changes were staged, reset, or committed.
