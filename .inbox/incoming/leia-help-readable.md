## [TRY] HELP in sentence case, easier to read (commit fd7cb35; M74)

Start D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe (SHA256 3633454A5FFF0F0B58E525E79A25B297B44CD2B2CB5411274FD4C39DE2638EFB; the build before it, 13622b6, is kept as Leia.previous.exe). Open MENU > HELP. Try at 1X, 1.2X and 1.5X, dark and light.

What the readability audit found, and what changed:
- All the text was in capitals. Now: the text, the part names on the left and the headings are in ordinary sentence case. Button names the text quotes (MENU, SEND TO ...) stay in capitals so they match the screen. The frame (HELP, CLOSE) and the rest of Leia are unchanged.
- Lines ran to about 76 letters. Now about 66 at every size (the text column is narrower; the part list takes five columns).
- Every line was a full row apart (about 2.1 times the letter height), so a paragraph read as separate rows. Now a paragraph's lines are about 1.4 times the letter height apart, with a full row between paragraphs and two rows above a heading.
- Headings were dim with a line beside them. Now they are bold, full-strength text with space above. The part's title at the top is bold too.
- Body text was already full-strength, with good contrast (about 11 to 1 in dark, 10 to 1 in light). Kept.
- Long words could be cut. Now lines wrap at spaces only; the loopMIDI web address breaks only after a '/'.
- Everything was bullets. Now steps are numbered (loopMIDI, connecting Leia, connecting your music program, saving a preset, the sketch, teaching a control), with wrapped lines hanging under the text.
- Long sentences and unexplained terms. Now short sentences that speak to you, one idea a paragraph, and terms explained (virtual MIDI cable, driver, clock source, root, drop-2, triad, velocity, tray and others). No exclamation marks or jokes.
- The guide, D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_GUIDE.md, uses the same wording for the cable and connect steps.

A) Works
B) Something is wrong (say what)
