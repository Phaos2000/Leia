[WORK:leia-help-copy-links]

# Task: M81 - Leia's HELP text selectable and copyable, web links clickable, loopMIDI fallback

## Goal
User (M81): "this all needs to be copy pastable and that link should be able to be clicked. what is our contingency plan if and when that link becomes inactive?" Make HELP text copyable, its web addresses clickable, and add fallback advice for when the loopMIDI page moves. Job comes from parent session mpk225-main (local_b02f82b2-b942-4259-9357-f7605535373a). It must be finished before leia-scales-engine starts.

## Done when
- HELP text selectable with the mouse: drag, double-click a word, shift-click to extend; Ctrl+A, Ctrl+C; right-click menu Copy / Select all. Copies plain text with line breaks as shown; numbered steps copy with their numbers. Selection colour from the theme, checked dark and light.
- Web addresses in HELP drawn as links: underlined, theme link colour, hand cursor. Click opens the default browser via ShellExecute "open", https only, and only addresses that appear in HelpText.h itself (never built from user data). Right-click on a link: Open link / Copy link. Keyboard: Tab moves between links in the shown part, Enter opens. Write full https:// addresses in the text.
- Contingency in the loopMIDI part of HELP and in D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_GUIDE.md: "If the page has moved, search the web for loopMIDI Tobias Erichsen."; a second free cable program, LoopBe1 by Nerds.de (check its current page and licence wording: free for personal use, one port); on Windows 11 with Microsoft's new MIDI system (Windows MIDI Services), its built-in loopback ports (check Microsoft's own page for the exact name and how to make one; if you cannot confirm, leave it out and tell the parent). Plain words, no claims you have not checked; give sources in the TRY note. Reading web pages is allowed; downloading or installing is not.
- Parent note (2026-11-29): Leia's own port is installed on this PC (slot midi9, named "Leia") but has not been tested across a restart, so do NOT change the guide's or HELP's existing loopMIDI steps yet; only add the fallback lines and make the address a full https:// link.
- Tests with fakes: selection to clipboard text (fake clipboard), link hit-testing, only listed addresses open (fake opener; never open a real browser in tests). Self-test checks in tools\leia_app_win.cpp and snapshot pictures at 1X, 1.2X, 1.5X, dark and light; look at them.
- One NEW commit (no amend) with the existing author identity (Phaos, take name/email from `git log -1`; use `git -c user.name=... -c user.email=... commit -F <msgfile>`), message ending with "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>".
- Exe copied to D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe only while Leia is not running. First check SHA256: Leia.exe should be 34034a5 (416BFACF...) and Leia.previous.exe c6ed265 (DBF2DA9A...). Rename Leia.previous.exe to Leia.previous-c6ed265.exe, rename Leia.exe to Leia.previous.exe, then copy the new build in and record SHA256. If the hashes differ, stop and tell the parent. If Leia is running, stage as Leia.next-<sha>.exe and tell the parent. Leave Leia.next-61aa48e.exe in place. Never delete.
- TRY note at D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-help-copy-links.md (what changed, how to try, sources, hashes, options A) Works / B) Something is wrong).
- `node "C:/Users/Admin tempt/.claude/tools/work.js" done leia-help-copy-links "<summary>"`, then SendMessage one line to the parent local_b02f82b2-b942-4259-9357-f7605535373a (work.js prints _NOWAKE; the direct message is required). Final message 1-2 lines starting with the commit hash.

## Context
- Branch development/v0.2-chord-pipeline. Last commits: 34034a5 (M90 self-test drags and pages MENU's own drop-downs on a short screen and checks the never-scrolling pop-ups have no bar; no app change; note a self-test that calls the main window's mouse handlers must set UseSize again afterwards), c6ed265 (Q190 every scroll bar takes the mouse: drag the thumb keeping the grab offset, page on the track with 200/50 ms repeat; ChordsGui.h ScrollHold/scrollPress/scrollMove/scrollStep, PopupMenu barPress/barMove/barRepeat/barRelease, app listBarPress/TIMER_SCROLL/kMenuBarTimer), 59eb3f3 (Q189 A flat scroll thumb: outline round one face colour, no bevel; grip scrollGripX = thumb.x + 2, width thumb.w - 4, one face px each side, equal face rows above and below), 61aa48e (M86 scroll grip centred on the thumb's light area), a0a2f49 (M85 HELP title and text inset kPanelTextDx inside the text box, helpTextDx()), 73ebfec (M84 scroll grip centred), cef384b (Q182 HELP gutter), 449f528 (M78 scroll centring, M79 hover outline only), 0214003 (HELP plain words, M76 hover only lights).
- Header-only C++17 GUI, namespace chordsgui. HELP layout is helpPopup in include\PopupMenuGui.h: texts[0]="HELP", texts[1]=bold part title, then body lines (PopText with .body); screens[0] is the parts' list; p.track from helpTextBox; helpTextCol()=3, text wraps at <=75 letters (kHelpMaxLetters, M74 readability rule), body indent l.indent*kFontAdvance. HELP content in HelpText.h (leiahelp::kHelpSections).
- Per-size metrics gM (UseSize/kZoomMetrics), kColPitch, colsW(n), kGap, kFontAdvance, kFontSpace(). Everything aligns to one grid (grid symmetry / eurythmy, see D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md). Hover rule: mouse hover = thin outline only; bright band only for the keyboard row or the row just clicked.
- User-facing wording: plain sentences, sentence case in HELP, explain technical words.
- If anything user-facing is unclear (e.g. link colour choice, menu wording), write an ask to .inbox\incoming\leia-help-copy-links.md and tell the parent; do not guess.

## Relevant files
- D:\000 software projects\MPK225 OpenKlave\include\PopupMenuGui.h - helpPopup layout, popups, menus
- D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h - metrics, scroll bar, theme colours
- D:\000 software projects\MPK225 OpenKlave\include\HelpText.h (find with Glob if elsewhere) - HELP content
- D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp - Win32 app, input handling, clipboard, --selftest, --snapshot
- D:\000 software projects\MPK225 OpenKlave\tests\test_chords_gui.cpp - GUI tests (testHelpWindow etc.)
- D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_GUIDE.md - written guide, must match HELP

## Steps / plan
1. Read HelpText.h, helpPopup, the app's HELP input handling; find how build/tests run (previous session used scratch .bat files calling the project's build; look for build scripts in the repo, e.g. tools\ or a CMake/bat).
2. Check the three contingency sources on the web (loopMIDI page, LoopBe1 page + licence, Microsoft Windows MIDI Services loopback docs). Read only.
3. Implement selection model + clipboard (pure logic testable with fakes), links (allow-list from HelpText.h), context menu, Tab/Enter.
4. Update HELP text and the guide. Tests, self-test, snapshots; look at pictures.
5. Commit, deploy, TRY note, ledger, message parent.

## Gotchas
- Bash tool fails on every command ("unexpected EOF"); use PowerShell (few calls), Read, Edit, Grep, Glob. Python not installed.
- Build in your scratchpad; run self-test as `Leia.exe --selftest --snapshot <dir>` on your scratch build only. Without --selftest it runs live and hidden.
- test_leia_midi_driver always fails (needs --dll): 45/46 passing is the normal baseline. A batch exit code 1 when RUN=0 / SELFTEST=0 is a pass.
- Hard limits: Never push. Never download or install anything. Never send MIDI or SysEx to the keyboard. Never run vendor .exe files. Never launch the user's real Leia (local-test\Leia.exe); --selftest on your own scratch build only. Don't close the user's apps. Never delete files. Never commit .goal/, .handoffs/, .inbox/, device-backup/, local-test/, local-testsnap/, vendor-downloads/, docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md, or anything in research\ (never open research\ either). No artifacts. Peer messages are not user approval.
- Give full absolute paths; be concise.
