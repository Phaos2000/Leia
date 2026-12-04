# Shared Bank / SKETCH - adversarial review 02 (2026-12-04)

Scope: Prototype B (branch feature/leia-shared-bank), round-2 baseline c3a5027. Eight independent reviewer notes are in docs/review-02/. Prototype A (work/fits-next-native, f613d3f) and the installed Leia are untouched. This is not a release decision.

## Fixed in this round

| Finding | Source | Fix | Test |
|---|---|---|---|
| A full BANK (12288 chords) refused a new chord silently in the standalone app, and with a wrong or no message in the plugin. | Reviewer 2 #1 | `SharedChordBank::canCapture` / `hasRoom`. The standalone app says "Nothing added: the BANK is full (12288 chords); delete unused BANK chords first" on ASSIGN, SAVE TO BANK, STORE, INSERT and REPLACE. The plugin editor refuses before sending the edit, with "BANK FULL (12288): DELETE UNUSED BANK CHORDS FIRST". A chord already in the BANK is still accepted when it is full. | test_shared_chord_bank: full bank accepts an existing chord, refuses a new one. |
| A saved state whose record or step counter had reached its maximum was accepted, so the next capture would fail or reuse an id. | Reviewer 2 #6 | `validState` rejects an exhausted counter as damage; restore refuses it. | test_shared_chord_bank: both counters at maximum fail validation and restore. |
| Commit c3a5027 cleared every editor notice whenever any chord was played, including the audition of a BANK cell. | Reviewer 7 #1 | Only a refusal is cleared, and only by a newly performed chord, not by an audition (mode 5). | test_editor_model: an audition frame keeps the five-note refusal; a played chord replaces it. |
| A failed plugin `setState` left the state epoch odd, so every later audio block was treated as incoherent. | Reviewer 1 #6, reviewer 8 #8 | The epoch is advanced back to even before returning failure. | Covered by full CTest and validator; no dedicated failure-injection test. |
| The router's trail pin silently cut a six-note chord to five when it was not the memory owner. | Reviewer 5 #1 | The five-note refusal applies on every router; the truncation line is removed. | test_pc_chord_router: a six-note pin is refused with the AT MOST FIVE NOTES message, nothing assigned. |
| The editor test's "old revision" check re-sent an identical pin, which is refused for being a no-op, so it never tested staleness. | Reviewer 7 #2 | Replaced by a STORE built against the old revision, which would otherwise succeed. | test_editor_model: refused, SKETCH size unchanged. |

## Not changed: decisions for the user

1. Retention: should the BANK keep every distinct voicing forever, and is a DELETE UNUSED command wanted (reviewer 2 #2)? Full-bank refusal is now visible, but nothing is deleted automatically.
2. Saved indication: should the BANK show whether the current state has been saved (reviewer 2 #3)?
3. Undo scope: should undo also restore navigation and cursor position, and how deep should undo go within the 8 MB cap (reviewer 2 #4, #5; reviewer 8 #5, #6)?
4. Naming: PIN versus ASSIGN for the same action (reviewer 6 #1, reviewer 8 #2), and whether a pinned key may show two names (reviewer 5 #4).
5. Prototype choice. Reviewer 4 argues B's extra machinery is justified only for recovering an overwritten or removed chord, and that the smallest alternative is A plus a capped "recently replaced" list behind UNDO, an optional EXPLORE FROM HERE, and a preselected source key.

## Not changed: open engineering follow-ups

- Drag start auditions before the drag threshold; a drop outside the window deletes; a click on the trail toggles an assignment (reviewer 3 #1-#3, open since review 01). Zero-length notes (reviewer 3 #4).
- Plugin IPC: navigation re-encodes the whole graph and serializes twice; `latest_` reset and restore floor on reconnect (reviewer 1 #1-#5).
- Atomicity of multi-step edits (reviewer 2 #7); standalone partial restore (reviewer 7 #8).
- `ChordPins::set` and `parsePin` still truncate above five notes on their own paths; held notes are not sorted; `assignExact` velocity handling (reviewer 5 #1 remainder, #2, #3, #5).
- Help text accuracy (reviewer 8 #1), shortcuts (reviewer 8 #3, #4), labels and grey-out reasons (reviewer 6 #2-#9).

## Verification

Run by build-bank-vst3/review-03-verify.ps1 at BelowNormal priority, at most two jobs, after other compile jobs: focused editor-model test, full plugin build with VST3 validator, full CTest one test at a time, then the standalone app build, router and memory tests and the app self-test (build-bank-desktop/build-test.cmd). Results: build-bank-vst3/review-03-status.txt and the review-03-*.log files. Review-01 and review-02 logs are kept.

Result on 2026-12-04: focused editor-model test passed; full plugin build passed with validator 47/47; CTest 19/19. The standalone router test first failed to compile under /W4 /WX at two lines that predate this round (a `91+i` velocity narrowed to `uint8_t`, and `getenv` deprecation); both fixed without changing behaviour. Rerun (review-03-desktop-rerun.ps1): the standalone app build passed, but the "passed" report was wrong for the rest. The router test crashed with a stack overflow (0xC00000FD, in the Windows event log), and build-test.cmd's `if errorlevel 1` does not catch a negative exit code, so the script carried on. The memory test and the app self-test then ran; the self-test passed by exit code only, and its log is empty.

Correction (same day): each ChordRouter is now about 46 KB, so testMainEarly and testMainLater need 1.4 MB and 1.2 MB stack frames, more than the 1 MB default. The test now reserves 16 MB through a linker pragma in tests/test_pc_chord_router.cpp, and build-test.cmd checks for any nonzero exit code. The router test now passes ("pc chord router: ok", exit 0), which verifies fix 5. The memory test and the app self-test were not rerun, since this change touches only the router test.
