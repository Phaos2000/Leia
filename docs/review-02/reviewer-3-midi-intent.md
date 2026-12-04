# Review 02 — reviewer 3: intent and MIDI output (B)

Read-only; nothing built or run. Items 1–3 were already open in review 01.

1. DEFECT — pressing a draggable cell auditions it before the drag threshold (EditorModel.h:627-630, stop at moveDrag:227; standalone leia_app_win.cpp:4747-4750, 4629). An armed track records a short note; the plugin moves the sketch cursor (Plugin.cpp:250-251); standalone auditionOn sets lastPlayed/lastHeard so a later STORE captures the dragged item. Fix: audition after a still-hold delay or on release without drag.
2. RISK — releasing a drag outside the window deletes the item (EditorModel.h:271-272; standalone 4676-4678). Fix: outside release cancels.
3. RISK — left-click on a trail cell toggles a persistent key mapping; a second click silently unassigns (EditorModel.h:856-861; BankMemoryEdits.h:73; PcChordRouter.h:620-638).
4. RISK — a quick click can produce note-on and note-off at the same sample offset (Plugin.cpp:664-668, Audition.h).
5. NIT — mouse-up stops a key hold that is still pressed (EditorModel.h:168-171, ~660).
6. NIT — TRY NEXT can miss a chord played within one GUI refresh before an audition (EditorModel.h:491-495).

None found: data edits sending note-ons; stuck or early-cut notes from repeated notes or overlapping holds; missing note-off on focus/capture loss, close, deactivate or mode change; held audition changing the TRY NEXT source.

Assumptions to falsify: VSTGUI delivers outside mouse-ups; hosts record plugin MIDI output; hosts may reorder same-offset events; no audition survives a non-Sketch mode switch.
