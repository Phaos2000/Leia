# VST3 sparse automation cursor optimization (2026-12-03)

Changed `plugin/source/Plugin.cpp` so the audio process block no longer zero-initializes the full fixed cursor table or scans every possible parameter ID. It now initializes only host-supplied valid queues, marks their IDs in a three-word fixed bit mask, and enumerates set IDs in ascending canonical order. This keeps the audio path allocation-free, preserves duplicate-ID last-queue behavior, ignores invalid IDs, and retains parameter/CC/action ordering. `plugin/tests/test_vst3_host.cpp` now reverses queue insertion in the sparse automation benchmark and expression-control test while asserting output stays in canonical CC order.

Paired MSVC Release timing used one identical host-test executable, alternating baseline and candidate real VST3 modules over seven rounds. Each run: 100,000 empty blocks, 20,000 blocks with 16 note-ons and 16 note-offs, and 20,000 blocks with 16 sparse automation queues inserted in reverse ID order. Event totals matched in every run (0, 640,000, 320,000).

| Workload | Baseline runs (us/block) | Candidate runs (us/block) | Medians | Change |
|---|---|---|---:|---:|
| Empty | 0.525, 0.521, 0.574, 0.784, 0.526, 0.617, 0.834 | 0.291, 0.292, 0.297, 0.457, 0.305, 0.290, 0.352 | 0.574 -> 0.297 | 48.3% lower |
| Dense MIDI | 3.475, 3.430, 3.377, 3.295, 3.350, 3.538, 4.621 | 3.288, 4.714, 3.370, 3.226, 3.377, 3.279, 4.311 | 3.430 -> 3.370 | 1.7% lower; effectively flat |
| Sparse automation | 2.853, 2.789, 2.978, 2.928, 2.788, 2.766, 3.444 | 2.632, 2.549, 2.673, 2.624, 2.642, 2.630, 3.732 | 2.853 -> 2.632 | 7.7% lower |

Validation on active project source: MSVC Release build succeeded; Steinberg VST3 validator passed 47/47; Windows Release CTest passed 14/14, including native host tests and the reversed-order CC regression. No audio or musical output changes were observed in the exact host tests. Active staged work was not staged, reset, or committed.
