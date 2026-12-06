# LEIA V1 acceptance candidate — 2026-12-01

Status: local acceptance candidate, not final release.

Installed local-test\Leia.exe only after verifying no Leia process and checking candidate and previous SHA-256 hashes. The new candidate is 6E7AA8728695F5A30D4BA5BFA4C6A200E4FFB6D3EFD07DBE03214F98036D5271. Previous build 8956CAEEA7D4B8E7897F7259D8FD118833C431E8AA5FE4A123CA9D2EA565DC95 retained as Leia.previous.exe and Leia.previous-step55.exe. The prior rollback copy was archived separately. leia.ini remained byte-identical. No launch, physical MIDI transmission, firmware or system changes, commit or push.

Evidence: work\step55-release (build, regression logs, 123 GUI snapshots); work\step56-legacy-b (historical archive and comparison logs).

Release verification: 15 of 16 targeted suites passed after correcting stale chord-family assertions. Application selftest passed including the combined HUMANIZE/BASS CH timer tests; preset sharing 3914 checks; 200000 engine stress operations; palette/contrast checks passed.

Historical compatibility: original comparison at b5913f4 passes 660000 steps / 792469 note messages. Reconstructed independent 579f7a0 engine vs current expanded engine compiles but diverges starting sequence 6, step 188. No assertion suppression or production regression-test alteration. Do not claim universal historical MIDI equivalence.

TRY: launch the existing local-test Leia shortcut. Check approved SMART/FREE/OFF layout and both themes. Test COPY AS TEXT with and without KEY, paste a new USER preset, duplicate name handling, rejected invalid text, and loading the imported preset. With a safe MIDI output, verify HUMANIZE off/on, BASS CH SAME/separate, held-note release, chord recognition in OFF, panic, and application restart persistence. Manual physical MIDI and clipboard acceptance are outstanding.

No release tag or final Git commit yet; legacy compatibility scope and actual acceptance evidence remain open.
