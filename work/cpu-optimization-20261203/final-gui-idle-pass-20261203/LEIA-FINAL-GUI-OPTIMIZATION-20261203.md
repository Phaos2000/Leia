# Leia final GUI / hidden-window optimization, 2026-12-03
Scope: Leia standalone and VST3 only. Preserved accepted earlier CPU work and the dirty working tree; no commit, push, publish, or installation. Release-documentation changes remain untouched.
## Accepted standalone: deferred hidden main raster
- Main window model, MIDI routing, clock, control focus, tray and independent pad still update. After the initial frame, skip main canvas render and pixel comparison while hidden or iconic. Mark deferred; restore latest raster on show/restore paint. Do not defer first paint.
- Same-build opt-in LEIA_HIDDEN_BENCH=1 selftest: five visible/hidden pairs, each 600 note on/off pairs / 1,200 refreshes. Thread CPU ms visible 1547,1485,1407,1516,1453; hidden 109,93,93,109,94. Medians 1485 -> 94 ms (-93.67%). This is the exercised hidden refresh path, not whole-process idle CPU.
- Added permanent selftest of live MIDI while hidden, unchanged raster, undirty router, and pixel-exact current view on restore. Full standalone selftest EXIT 0; palette OK.
- Changed tools/leia_app_win.cpp only for this standalone optimization/test.
## Accepted plugin: native indexed WIC palette fill
- Windows-only direct locked-bitmap row writes, using exact VSTGUI-native values sampled through setColor/getValue. Guards dimensions/address/stride; old per-pixel loop retained as fallback. No lifetime/reuse changes, WIC null guard unchanged, Linux and other platform behavior unchanged.
- Native benchmark uses pinned SDK CBitmap/WIC lock/unlock, 100 images per mode, five pairs, all palette entries, both themes, widths 641/960 at height 479. Re-lock and compare actual pixel bytes. All identical. QueryThreadCycleTime medians:
| Theme / width | Old fill cycles | New fill cycles | Fill reduction | Old total cycles | New total cycles | Total reduction |
|---|---:|---:|---:|---:|---:|---:|
| Dark 641 | 313615166 | 59471054 | 81.04% | 400441201 | 125792290 | 68.59% |
| Dark 960 | 444789387 | 75975325 | 82.92% | 529603589 | 166586999 | 68.54% |
| Light 641 | 306745871 | 49300178 | 83.93% | 366248688 | 107927684 | 70.53% |
| Light 960 | 436543795 | 74260882 | 82.99% | 521267032 | 161173995 | 69.08% |
Total = bitmap creation + lock + fill + unlock, not entire editor draw or host CPU. Sources: plugin/source/NativeIndexedBitmap.h and plugin/source/PixelEditor.h. Reproduce via final-gui-idle-pass-20261203/native-bitmap-bench.bat; raw output native-bitmap-bench.log. Same folder contains original sources and previous/final standalone build logs.
## Final verification
- Release plugin build EXIT 0, Steinberg validator 47/47; CTest 14/14 including VST3 host and COM-enabled host. No audio path changed.
- Standalone initial benchmark build and before-source selftest EXIT 0. First image comparison 123/135 identical; remaining 12 all Help scenes (HelpText.h changed at 14:14:12 between optimized 14:10:08 and baseline 14:15:56 builds). Repeated final optimized build for same-doc pixel parity.
- Final optimized standalone rebuilt after the documentation change: EXIT 0, PALETTE OK; all 135/135 PNGs byte-identical to pre-change source compiled with the same HelpText.h (hash stable). No visual regression.
- Native VST3 host tests exercise actual attachment, keyboard and pointer gestures, held-track timer, held sketch and release, navigation, and reopen. Native WIC conversion independently compared the exact lock bytes. Mac/Linux runtime validation not performed.
- Audited the 50 ms editor timer: hold-token renewal, live feedback, delivered-output timeout, memory revision, navigation and pending edit acknowledgement depend on it. sendWrap already deduplicates its state. Keep existing polling; no speculative rate reduction. No further scheduler/parameter changes.
- Fresh loaded-module audit, 3 COM host runs: median empty 0.318 us/block (0 events), dense note traffic 3.818 (640000), sparse automation 3.098 (320000), mixed 14.237 (1280000). All three native host tests passed with identical event totals. This is an uncontrolled fresh observation, slower than the earlier unloaded-machine numbers; no audio-path change and no paired audio performance claim. Logs audio-audit-1/2/3.log.
- Recommendation: stop speculative optimization at this point. Further work requires a representative DAW/desktop profile and a controlled baseline, not reducing the editor timer or touching timing-sensitive code without evidence.
