[WORK:chords-select-learn]
# Task: Chords app: chord-select control gets a plain name and MIDI learn; voicing default per Q66

Parked: start only after the grid rework (branch chords-grid-rework, layout D) is approved and merged into development/v0.2-chord-pipeline, because it changes the same window. Register a ledger name first.

## Goal (user, 2026-11-22)
"called the knob selector knob is pointless since people might want to use any type of lever or knob or slider or pedal to change. it should just be appropriately named as the thing that will change the chord selection via midi. and it should have midi learn"
- Rename the chord knob everywhere the user sees it (window label, log lines like "turn the chord knob", tooltips, docs) to a name for its job, e.g. CHORD SELECT. Pick a name that fits one cell in layout D.
- MIDI learn: a Learn button next to it; the next CC (any channel the app listens on) that moves becomes the chord-select control. Stored in the ini (not in presets). Works with absolute CCs (knob, slider, fader, expression pedal) using today's step logic in `include\PcChordRouter.h` handleKnob (kKnobStepSize); decide and document how a switch pedal (0/127 only) steps. Esc or a second click cancels learn. Show the learned CC in the window.
- Consider offering MIDI learn for the other knob actions (colour/family, voicing, etc.) in the same way, if it fits the grid; otherwise list it in the inbox note.
- Voicing default: CLOSE in SMART and FREE (Q66: the user asked for a suggestion and was told Close, so the same key always gives the same notes; Smooth stays selectable). Old ini files that saved a voicing keep it.

## Context
- Smooth voicing (`include\VoicingPlanner.h` plan / planStyled) picks the inversion with least movement from the previous chord, so the same key can sound different each time; the user found this frustrating and read it as Smart being on in FREE.
- Chord memory is being designed separately (research agents, 2026-11-22); do not build it here.

## Checks
Same four checks as the other chords briefs (router test, GUI test, `--selftest --no-ini --snapshot`, palette check), /W4 /WX clean, LF only. Never send MIDI or SysEx to a keyboard; fakes only. Never push or merge. Commit as Phaos with the Co-Authored-By line.
