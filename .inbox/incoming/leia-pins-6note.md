# leia-pins-6note (done under [WORK:leia-queue-2]), 2026-11-29

Commit 92e7345 on development/v0.2-chord-pipeline (not pushed).
Build to try: D:\000 software projects\MPK225 OpenKlave\local-test\Leia.next-92e7345.exe
(SHA-256 6EFE5EE69F8B4D8289A789E063C99C0D5BF2DD904BD6461DEB1ADBB9270B40C9)

## What changed (Q228 A)
- A pin keeps at most five notes, because a played chord holds five. A pin= line with six or more notes
  keeps its lowest five, each once, wherever they are on the line. Before, it kept the first six listed,
  and playing that key wrote one note past the end of the chord.
- The settings file is rewritten with the five kept notes the next time Leia saves.
- Tests: 47 pass, 1 fails (test_leia_midi_driver, the same known failure). Selftest passes.

No ask.
