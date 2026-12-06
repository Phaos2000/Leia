# Round 3 critic: musician workflow

1. Verdict: NO. The order is right, but four controls or texts still say something the router does not do, and one greying blocks a real setup task.

## SERIOUS
1. **OFF: the STRUM switch still reads ON.** In r3-off-grey-1x-dark and -1x-light (tick x339-351, y211-221) the check is bright 72F2D2 in a live box, exactly as in SMART, while the row under it is greyed. In OFF everything passes through raw (PcChordRouter.h:1174-1179). Fix: grey the band tick with the row (hatched box, A8ACB0 check).
2. **OFF: the list says C plays Cmaj7.** r3-off-grey-1x-dark x489-591 y349: "PLAYING (DEFAULT)" under "CHORDS FOR C", next to a greyed C tile. In OFF the C key plays C. Fix: in OFF the tag reads "(DEFAULT)" without PLAYING.
3. **FREE: "CHORDS FOR C" is false.** r3-free-1x-dark band y308-324. In FREE a click sets FAMILY and shape for all 12 keys (PcChordRouter.h:1054-1057; today's caption, ChordsGuiModel.h:78-79, said so). RESET NOTE resets that shared shape too (934-936). Round 3 deletes the explanation, and HINT is empty. Fix: in FREE the band reads "SHAPE FOR EVERY KEY", the strip (x362-711, y162) reads "EVERY KEY PLAYS THIS SHAPE ON ITS OWN NOTE", and RESET NOTE shows "RESET SHAPE".
4. **SNAP text is false.** r3-free-snap-1x-dark strip: "ON: CHORDS STAY IN THE KEY". snapToScale (ChordFamilies.h:101-113) moves only the root to a key note, and the shape stays fixed, so in C major Fm (with Ab) still leaves the key. Fix: "SNAP ON: ROOTS MOVE TO THE NEAREST KEY NOTE" / "SNAP OFF: EVERY KEY IS A ROOT". Start the strip with "SNAP" rather than a bare "OFF:", which reads as the OFF mode 19 px above.
5. **Greying the STRUM row when STRUM is unticked blocks setup.** A greyed control does nothing when clicked (leia_app_win.cpp:3810). Today the row stays live (ChordsGui.h:1089-1093 sets no enabled flag). With the change, a player cannot set RATE or DIRECTION before switching STRUM on with pad 7 mid-song. Fix: keep the row live and show STRUM's state by the tick only.

## MINOR
1. SYNC on: no tempo and no clock source appear in the window (r3-smart RATE "1/16", x362-474 y224). Fix: the RATE box shows "1/16 AT 120" or "1/16 CLOCK".
2. The OFF message still appears 3 times in 2 wordings: display y128, strip y169, LATEST y586. Fix: the strip says only "PICK SMART OR FREE TO MAKE CHORDS."
3. Pinning order: PIN LAST (y476) sits above the LAST PLAYED row (y495) it acts on, and both sit under "CHORDS FOR A" although they act on whichever key played last (PcChordRouter.h:465-473). Fix: put LAST PLAYED directly under the list and the button row after it.
4. OFF: PIN LAST and UNDO PIN stay live, but their learned hardware buttons pass through to the music program (PcChordRouter.h:1174 returns before 1186). PIN LAST also pins a chord played before OFF, because only lastPlayed is updated in OFF (1138-1141). Fix: grey both in OFF.
5. In r3-free-snap the tiles still read "C# / C#m / bii". With SNAP on, the real model shows "C# > C / Cm" (ChordsGuiModel.h:49-53). Redraw.

## Round-2 findings (musician lens)
- Live controls in OFF: mostly resolved. Still open: the STRUM tick (S1) and the list tag (S2).
- STRUM switch inside its band label: resolved.
- KEY directly above KEYS: resolved (the PLAY halves are swapped).
- RANGE cut off: resolved (IN KEY+).
- OFF text shown once: partly resolved. HINT no longer repeats it, but it still appears 3 times (MINOR 2).
- PLAY as a vague band name: not resolved (minor; acceptable).
