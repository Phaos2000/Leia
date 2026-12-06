# leia-focus-ring (M102) - commit 579f7a0, deployed to D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe

[TRY] Restart Leia, then:
1. Click STRUM (or any button). It toggles, but no 2 px focus ring appears around it.
2. Press Tab. The ring now shows and moves to the next control. Arrow keys, Enter and Space also show it.
3. Click anywhere in the window. The ring hides again (the focus still moved to what you clicked).
4. In the chord list, the cursor band (the bright row) follows the same rule. It shows after Up/Down and hides on a click.
5. Pop-ups and menus: a menu opened with the keyboard shows its cursor row at once; one opened with the mouse does not until you press an arrow key.
6. HELP: the link frame hides on a click in the text and shows again on Tab.

The hover outline and the brief just-clicked highlight are unchanged.

[ASK] Does this match what you wanted? A = yes, keep it. B = something still looks wrong (say which window or control).

Notes:
- Tests: 45 passed, 1 failed (test_leia_midi_driver, which already failed before this change). Leia's self-test passed.
- Snapshots: "Keyboard focus in the chord list" (chords-focus) still shows the ring and the band; all other states show neither.
- D:\000 software projects\MPK225 OpenKlave\local-test\Leia.previous.exe and Leia.previous-f5cd0e6.exe are the f5cd0e6 build.
- Ledger: leia-focus-ring.
- The older Leia.previous.exe (built 4:59 PM) was overwritten before I renamed. It can be rebuilt from git.
