# Shared bank review, round 3 (2026-12-04)

Eight independent read-only reviewers (Fable model, highest effort, at the user's instruction) each reviewed one area of Prototype B (`feature/leia-shared-bank`, b444a92) and, where relevant, Prototype A (`feature/leia-fits-next`, f613d3f). They did not build, run or edit anything. Each finding is marked CONFIRMED (traced in code) or SUSPECTED. Full notes with file:line evidence are in `docs/review-03/`.

| # | Area | Note |
|---|---|---|
| 1 | Gestures and MIDI safety | reviewer-1-gesture-midi.md |
| 2 | Saving, loading and undo | reviewer-2-persistence-undo.md |
| 3 | Plugin editor/engine messages | reviewer-3-plugin-ipc.md |
| 4 | Retention and capacity of the BANK | reviewer-4-retention.md |
| 5 | A against B, scenario by scenario | reviewer-5-a-vs-b.md |
| 6 | Harmony fidelity and pinned keys | reviewer-6-harmony-fidelity.md |
| 7 | Checks on round-2 claims and evidence | reviewer-7-meta.md |
| 8 | Smallest design that would do the job | reviewer-8-minimal-design.md |

## 1. Evidence correction

Reviewer 7 found that the round-2 claim "router test passed" was wrong: the test crashed with a stack overflow, and `build-test.cmd` did not catch the negative exit code. Fixed in b7047e7 (16 MB stack reserved in the test; any nonzero exit code now stops the script). The router test now passes, so review-02 fix 5 is verified. Round-2 fixes 2 and 6 confirmed; fix 3 is incomplete (below); fix 6's test exercises the older `MemoryEdits`, not `BankMemoryEdits`.

## 2. Defects common to A and B (shared code)

- **A press makes sound before the gesture is known.** Mouse-down sounds the chord before deciding whether it is a click or a drag (`plugin/source/EditorModel.h:634`, `tools/leia_app_win.cpp:4759`). Reviewer 1.
- **Dropping outside the SKETCH strip deletes the step** (`EditorModel.h:273-275`). Reviewers 1, 5, 7.
- **A second click on the same LAST PLAYED chord unassigns it** (`EditorModel.h:861-866`, `PcChordRouter.h:620-635`). Reviewers 1, 5.
- **Same-sample note-on and note-off in the plugin** for very short presses (`Plugin.cpp:668`, `NoteRouter.h:129-141`). Reviewer 1.
- **Every navigation step re-sends the editor's whole state** (about 1 MB at a full BANK, estimated), and every edit sends it twice (`Plugin.cpp:745-756, 865, 872`). In B the BANK adds about 646 KB of that. Reviewer 3.
- **A replaced plugin processor would never be accepted again** because `Controller::connect` does not reset the inbox (`BankMemoryEdits.h:163, 166`; `Plugin.cpp:956`). No known host does this. Reviewer 3.
- **Six notes are cut to five on a pin without a message** (`ChordPins.h:55-72, 142-150`); tests demand it (decision Q228 A). In B only a hand-edited settings file reaches it. Reviewer 6.
- **Keys replay at the strike velocity, not the stored velocities**; only audition and MIDI export use the stored ones. Reviewers 4, 6.
- **An unreadable plugin state is refused whole with no message** (`Plugin.cpp:158-162, 376, 1126`). Reviewer 2.
- **Eight editor messages, including "COULD NOT LOAD PRESET", are wiped by the next played chord** after a refusal (round-2 fix 3 incomplete). Reviewer 7.
- **No search**; with 1,000+ chords browsing is page-turning only (8 per page). Reviewers 4, 5.

Checked and sound (CONFIRMED): no stuck-note path (releases use what was recorded at note-on); no lock or allocation on the audio thread; a reload refuses stale menus, drags and edits; BANK page scrolling sends nothing; a project loaded with keys held is safe. Reviewers 2, 3, 6.

## 3. Defects only in B

- **One damaged BANK line stops the app saving for good, almost silently** (`tools/leia_app_win.cpp:1055-1058, 8921, 1028`). Defaults at every start; the session's work is lost at exit. Reviewer 2.
- **A project saved with B opens empty in A, and the next save overwrites it.** B writes plugin state version 8 with the BANK as the only copy; A refuses versions above 7; both have the same plugin identity (`plugin/source/Plugin.cpp:357-372`, A `Plugin.cpp:147`). Reviewer 2.
- **A failed migration leaves the app half loaded**, and the first edit wipes keys and SKETCH from the screen (`DesktopBankEdits.h:29-33, 72-77`). Trigger found: a hand-edited `pinname=` with "|" or a tab. Reviewer 2.
- **The BANK and SKETCH tabs reuse the same positions while keys act on the hidden SKETCH.** Reviewers 5, 7.
- **STORE, INSERT and ADD move the play position.** Reviewer 7.
- **Undo is one history for the whole BANK**, so undoing can also reverse later, unrelated edits; up to 64 steps, fewer (7-10) at the extremes, dropped silently while the help says "Every edit can be undone" (`leia_app_win.cpp:4322`). Not kept across restarts. Cursor and page are not restored (A restores them). Reviewers 2, 5.
- **Nothing is ever dropped from the BANK, and the BANK does not record "saved on purpose" versus "only used somewhere".** A bulk DELETE UNUSED on today's data would erase a collector's library. Cleanup is one card at a time and unused cards cannot be listed, yet the BANK-full message says to delete unused chords. Reviewer 4.
- **Look-alike BANK cards**: velocity is part of chord identity but is never shown; replaying a stored chord and saving it adds a near-duplicate. Reviewers 4, 6.
- **An unnamed pinned key saved from the trail's right-click menu gets a second card named by its notes**, with octave numbers frozen from the display-only MIDDLE C setting. Reviewer 6.
- **Migration makes one card per key and per SKETCH step** even for equal chords (a 64-step loop of 4 chords gives 64 cards). Reviewers 2, 4.
- **After a project reload the BANK selection can point at a different chord** (ids restart at 1 per document; `ChordsGui.h:2458-2459`). Reviewer 3.
- **An older Leia without the BANK, run in the same folder, drops the BANK line**; B then rebuilds it from keys and SKETCH only. Release-time risk. Reviewer 4.

## 4. Defects only in A

- TRY NEXT re-ranks when the SKETCH cursor moves; ADD TO SKETCH from TRY NEXT moves its source (`fits-next-native/include/ChordsGui.h:2472`). In B the source changes only on a played chord or EXPLORE FROM HERE (reviewer 6, CONFIRMED).
- A quick click silently replaces a key's chord; an overwrite survives one undo and no restart.
- UNPIN ALL cannot be undone.
- A's ASSIGN menu can make a silent key from a hand-edited unsorted chord.
Reviewers 5, 6, 8.

## 5. A against B in concrete scenarios

| Scenario | A | B |
|---|---|---|
| Jam and keep 4 chords | Same click count | Same click count |
| Assign onto a key that already holds a chord | Replaced silently; one undo, lost at restart | Refused or kept in BANK |
| Reopen next day, find a chord never put on a key | Gone unless saved in a preset (presets today skip pins and SKETCH) | In the BANK |
| Explore with TRY NEXT while moving through the SKETCH | Suggestions change under you | Stable |
| Build and edit a 6-step SKETCH | Drop-outside deletes; press sounds | Same, plus tabs reuse positions and keys act on hidden SKETCH |
| 40 chords an evening for a year (performer) | Nothing to clean | Clutter long before the cap (about 307 evenings) |
| 1,200 chords (composer) | No home for them | 10% of the cap, but saves mixed with drafts and tied to one plugin project |
| Compare A and B on one DAW project | - | Project saved by B opens empty in A |

Learning cost (reviewer 8): A adds 3 concepts and +408/-65 lines in 11 files; B adds 6 more concepts, +1415/-223 lines in 18 files, 15 new controls and changed save formats.

## 6. Presets as the "days later" recall (user hypothesis)

User presets already persist, but today they skip `pin`, `pinname` and `memitem` (`fits-next-native/include/ChordPresets.h:91-92`), so they hold settings, not your chords. In the plugin they live inside each DAW project. Presets (or a memory file) that include keys and SKETCH, plus a short saved "recently replaced" list behind UNDO, would cover reopening a session and recovering a replaced key. What they would not cover is a chord you liked and never saved anywhere. That gap is B's only unique benefit, and it costs the BANK's retention, migration and undo problems above. The user plans to test this by hand; it is not a blocker.

## 7. Recommendation: the smallest robust workflow

Reviewers 5 and 8 independently recommend **A plus four rules**, and nothing in reviewers 1-4, 6 and 7 contradicts it:

1. Saving changes only the place saved to.
2. The TRY NEXT source changes only on a played chord or EXPLORE FROM HERE (B's behaviour).
3. No plain click replaces or removes a kept chord (refuse and say why, as B does, including six-note chords).
4. UNDO ASSIGN for the last assignment, backed by a short saved recently-replaced list.

Plus one right-click menu (ASSIGN TO KEY..., ADD TO SKETCH, EXPLORE FROM HERE), the gesture rules from reviewer 1 (a press sends nothing; a drag past the threshold is silent; a drop elsewhere cancels; a click selects and sounds about 250 ms; a history click only assigns), and presets that include keys and SKETCH. Estimated 150-200 lines on A.

If the user's own test shows that losing never-saved chords matters, choose B, but fix first: the damaged-line save stop, the version-7-compatible plugin state (version 7 layout plus the BANK appended, which A ignores), a "saved" mark per chord before any DELETE UNUSED, and the tab/position reuse.

## 8. Narrow fixes worth doing whichever prototype wins

- Gesture safety (common code): drop outside cancels; no sound on press; a history click only assigns.
- Editor messages survive the next played chord (finish round-2 fix 3).
- Navigation sends a short message; an edit sends one snapshot; `Controller::connect` resets the inbox (reviewer 3 fixes A-C, with the message-count tests it lists).
- Notice on an unreadable plugin state.

## 9. Decisions for the user

- A or B (or A plus presets that include keys and SKETCH). Hands-on test list given in chat on 2026-12-04.
- Keys replay stored velocities or strike velocity.
- Six-note chords on keys: keep cutting to five (Q228 A) or refuse with a message.
- If B: DELETE UNUSED with a "saved" mark, undo scope, PIN vs ASSIGN naming, saved indicator (reviewers advise against the indicator and a saved undo history).
- Separate, raised the same day: a user-saved default (SAVE AS DEFAULT; INIT PRESET goes to it; FACTORY DEFAULT) for the main Leia line, not the prototypes.
