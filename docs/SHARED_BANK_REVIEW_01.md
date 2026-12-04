# Shared Bank / SKETCH - adversarial review 01 (2026-12-04)

Scope: Prototype B, based on 3220c05 (UI checkpoint 5c4c708). Eight independent reviewer perspectives. Prototype A and installed Leia remain untouched. This is not a release decision.

| Perspective | Finding | Disposition |
|---|---|---|
| MIDI routing | UI mouse-up, browser changes and context dismissal could terminate a learned external held audition. Repeated plugin voicings could retain older capture velocities. | Guard UI-only release, preserve actual hold owner, update repeated capture; regression tests. Deliberate panic and release still work. |
| Workflow | Left-click history still toggles persistent assignment, ambiguous last capture vs last played, a stale quick assignment may overwrite a different chord. | Reject conflicting quick assignment; make last capture and selected sources explicit. Legacy history click remains under review. |
| Graph/model | Positional drag and modal actions could act on a newer graph occurrence; replace/insert could read a moving last capture. Undo navigation and restore epoch remain uncertain. | Guard graph revision and freeze menu capture; test stale edits. Restore epoch and navigation policy deferred. |
| Harmony | Six-note quick assignment could silently truncate; unsorted legal record projection could fail; source semantics inconsistent. | Reject six-note quick assignment, sort only pin projection, retain original notes/velocities, align ASSIGN LAST with actual trail. Restore exploration source remains open. |
| Visual/UI | Compact coherent memory color and spacing, but exact key ownership and ADD source unclear. | Preserve layout/colors; show assigned keys in hints and distinguish ADD LAST/ADD SELECTED; preserve chord case in replacement dialog. Evaluate direct unassign and count/page label clarity. |
| Performance | Full plugin graph/projection transport on navigation can exceed 1 MB per response at theoretical maximum. | Remove unnecessary projection text round-trip. Navigation-only messages, no-op edit and idle serialization improvements remain open. No performance claim from this fix. |
| Skeptic | Implicit retention can accumulate distinct voicings/velocities and reach capacity; failure unclear. | Do not auto-delete musical records. Review explicit retention/cleanup/capacity feedback and compare with A. |
| Composition | A drag can audition before drag threshold; outside drop deletes; short-key routing can play hidden Sketch. | Add routing hint, preserve exact drag velocities; audition/cancel semantics and silent selection remain open. |

## Implemented hardening
- Freeze insert/replace menu sources; reject stale standalone positional actions and drag operations by graph revision.
- Separate UI release from externally learned held audition, preserving actual MIDI release and deliberate panic behavior.
- Preserve note-specific velocities on capture, history reconstruction and dragging; refresh repeated plugin actual trail capture.
- Reject six-note quick assignment instead of truncation and reject quick overwrite of a different occupied key. Explicit confirmed assignment remains available.
- Normalize only the pin projection, not the immutable chord record.
- Distinguish ADD LAST from ADD SELECTED and expose exact key information in the Bank hint. Existing memory color family and window geometry unchanged.

## Verification status
- Strict native standalone build succeeded; application self-test and fake WinMM delivery self-test both passed on 2026-12-04, including stale positional edit and held learned audition scenarios.
- VST3/plugin and portable CTest regression rebuild is pending; prior checkpoint had 19/19 CTest and validator 47/47, which does not verify the new code.
- Verification runs are serialized behind already active unrelated Windows development queues, with BelowNormal compilation and at most two build jobs. CTest runs one test at a time. No controlled benchmark result is claimed.
- Logs will be in build-bank-vst3/review-01-build.log and review-01-ctest.log. A pending/done/failure marker is build-bank-vst3/review-01-status.txt. Do not mark the checkpoint fully verified without fresh results.

## Next-round priorities, not provisional commitments
1. Separate navigation-only sync from graph-edit transport; handle reconnect/restore epoch explicitly.
2. Decide retention policy and visible capacity failure without automatically discarding work.
3. Direct exact-key management, including unassign, and whether selection should be silent.
4. Undo navigation/cursor policy, especially clear/undo and append/undo.
5. Audition-before-drag, outside-drop cancellation, and legacy left-click persistent assignment.
6. Compare A and B workflow complexity and common cases before adopting either.

B is promising but has not earned a release decision. No user test is required immediately.
