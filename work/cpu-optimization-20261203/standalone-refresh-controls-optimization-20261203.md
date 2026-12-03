# Standalone refresh control-vector reuse (2026-12-03)

## Change

The Windows app refresh path already creates `controls(v)` to validate and repair keyboard focus, then the pixel renderer rebuilt the same full control vector immediately afterward. `render` now has an overload that accepts a precomputed control vector, and the app passes its validated vector through. The original two-argument API remains and builds controls itself for existing callers. The control values do not depend on `View::focus`; focus highlighting is applied separately during painting.

Added GUI regression coverage that paints each demo with both renderer entry points and compares the complete pixel buffers.

## Measurement

MSVC x64 Release render-only paired benchmark, 10,000 redraws per sample, alternating duplicate-control construction and vector reuse. Four samples per case; final pixel checksum was 20,415 in every sample.

- Duplicate construction: 3,746.151, 2,683.796, 2,563.777, 2,774.170 ms; median 2,728.983 ms.
- Reused controls: 3,505.699, 2,635.220, 2,657.179, 2,509.626 ms; median 2,646.440 ms.
- Median render-only reduction: 3.0%. This is an isolated GUI renderer measurement, not a whole-app speedup claim.

Benchmark source/output: `render-bench.cpp` and console output from this verification session.

## Verification

- Rebuilt `tools/leia_app_win.cpp` with MSVC `/O2 /W4 /WX`; standalone app built successfully.
- `tests/test_chords_gui.cpp` rebuilt and passed, including full-buffer equality for both render paths over all demo states.
- Windows Release CTest passed 14/14, including native VST3 host loading; Steinberg validator passed 47/47.
- Standalone self-test still reports the known baseline failure `FAIL 33: Enter should keep the last chord`; the palette checker still flags the same two live-colour screenshots. Both were present in prior baseline runs. The 6,000-refresh timing in this run was 5,156 ms CPU and is too variable to attribute to this change.
- Compared the 123 current standalone snapshots with the previous deep-optimization snapshot set: 111 were byte-identical; the 12 HELP/HELP-SELECT images differ, consistent with independent help-content changes in the dirty workspace. This was not treated as a renderer regression.

No release was published and no existing index or unrelated staged changes were modified.
