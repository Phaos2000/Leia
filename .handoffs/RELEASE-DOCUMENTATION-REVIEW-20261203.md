# Leia release documentation and Windows review checkpoint - 2026-12-03

Review candidate: work/release-review-20261203-02. Original work/public-release-20261202-01 retained unchanged. No install, commit, push or publication.

Both previous standalone acceptance failures were stale tests: F10 now toggles CHORDS ON/OFF; the palette checker now permits exact extended source palette only for named live and sketch drag/lift snapshots. Production behavior unchanged. Full final selftest exit 0; palette 135/135.

Final Windows VST3 CTest 14/14; distribution copy with 35 diagnostic/PDB paths sanitized within .rdata only passes validator 47/47. All non-rdata bytes unchanged.

All 11 topics in each edition visually inspected (43 initial pages, 44 final pages generated after source-backed revisions). Final rendered PNGs: C:\Users\Admin tempt\.exza-remote-connection\workspace\leia-help-review-20261203-final. Changed pages re-inspected.

Contains previously accepted performance optimizations in the frozen source snapshot. Subsequent live changes to include/ChordsGui.h, plugin/source/EditorModel.h and plugin/tests/test_editor_model.cpp were not in the latest recorded optimization acceptance checkpoint and are deliberately not included. Optimization session: verify these changes and provide the exact accepted source/report before a future combined build. Existing unrelated changes untouched.

Archives and verified SHA256SUMS.txt: work/release-review-20261203-02/assets. Every archive entry hash checked against staged content. Public docs review tree in public-repo. Older Linux/macOS/AU previews not rebuilt; actual native host proof remains older REAPER evidence.

Review required before any publication or install.
## Final combined review checkpoint (supersedes earlier acceptance/exclusion notes)
The workflow Help revisions and the final accepted CPU/routine optimization changes are included together. Keyboard navigation is last in both editions; detailed STRUM controls live under Tempo and STRUM, with a short cross-reference in Modes. DAW routing is written as individual host procedures, without developer/test/download instructions in Help.
Optimization acceptance: work/cpu-optimization-20261203/LEIA-CODEX-CONTINUATION-RESULTS-20261203.md and .goal/LEIA-OPTIMIZATION-GOAL.md. The six accepted final files were copied byte-for-byte into the frozen source and SOURCE-SHA256.txt was regenerated. Prior snapshots/packages were retained under superseded-before-combined-optimization. No unrelated live changes were overwritten.
Combined standalone build/selftest/palette exits 0; palette 135/135. Combined VST3 build/CTest exits 0; 14/14 CTest targets. Exact distribution module after sanitizing 35 diagnostic/debug strings within .rdata only: validator 47/47; non-rdata unchanged. All 47 combined rendered Help pages (31 standalone, 16 plugin) actually visually inspected, in C:\Users\Admin tempt\.exza-remote-connection\workspace\leia-help-review-20261203-combined.
All three review archives in assets and their SHA256SUMS.txt verified. Original public-release staging preserved. No new macOS/Linux/AU build or live Leia host test claimed. No commit, push, install or publication. Awaiting user review.

## Standalone external MIDI destination follow-up
Start here, Standalone MIDI routing, and Messages revised for direct hardware and software: first chord, recording, hardware cabling, receive channel, OUT indicator limits, audio, doubled notes and MIDI feedback. The standalone guide was updated in the source and all three review copies. Plugin Help shares only the unchanged Modes and music topic; its host routing is unchanged and external routing remains the DAW's responsibility. Standalone rebuilt, self-test exit 0, palette 135/135. All eight changed rendered pages visually inspected: C:\Users\Admin tempt\.exza-remote-connection\workspace\leia-help-review-20261203-destination. Standalone and documentation ZIPs rebuilt and every entry verified; plugin ZIP unchanged; all three final SHA256SUMS verified. Previous archives and exe retained under superseded-before-destination-help. Future sketch overview design handoff: .handoffs/SKETCH-OVERVIEW-DESIGN-HANDOFF.md (planning only, not in release). No commit, push, install or publication.
