# smart-chords-impl — commit 65d6147 on development/v0.2-chord-pipeline (not pushed)

[APPROVAL] Push 65d6147 to origin? Needs the user to type yes in session chat.

[TODO-USER] Confirm pad notes and knob CCs on the real MPK225 (read-only, sends nothing):
  MPK225-Live-Chords.exe --monitor --input 7   (hit pads 1-8, turn K1-K4)
  or MPK225-Live-Chords.exe --learn --input 7  (saves them to mpk225-chords.ini)
  Defaults assumed: pads notes 36-43 on channel 10; knobs off until learned. A monitor run
  during this task received no messages (nothing was played).

[NOTE] Verified locally with MSVC /W4 /WX only; g++ (Linux CI) not run locally.
[NOTE] Pre-existing, not touched: MSVC /W4 warnings C4312 (Mpk225UsbHardware.h), C4018
  (KeybedReferenceDecoder.h:35, Mpk225DinMidiTx.h); 15 USB/DIN/keybed tests do not build
  under MSVC; SMART-define assertion failures in test_bulk_midi:10 and test_usb_four_cables:16
  also fail on HEAD before this commit.
[NOTE] git had no identity configured; the commit used the repo's existing author
  (Phaos, noreply address) via -c for that commit only. git config unchanged.

## 2026-11-21 direction from the user (said in smart-chords-impl chat)
- Wants to KEEP Akai's stock firmware and add to it (patch v1.02), not replace it with OpenKlave. Few features. Uses preset 25 "Generic" permanently; wants its settings and the general/global settings kept.
- Data knob: sends no MIDI on stock firmware (monitored input 7, 0 messages). In patched firmware it would be read directly; the PC bridge needs a stand-in (K1 with a travel threshold) for now.
- Confirmed on hardware: pads = notes 36-43 ch10 (plus channel pressure); K1-K4 = CC 7, 8, 14, 15 ch1, absolute.
- Open: whether the user edited preset 25/globals (if yes, they must export them with Akai's own MPK2 editor; we never send SysEx). Offline: decode factory Generic from the v1.02 image (Bank B index 24) once the official ZIP is located.
- 2026-11-21: user confirmed they DID change preset 25 and/or globals. Their own export (Akai MPK2 Series Editor, run by the user) or a hand-written list from the LCD menus is needed before any firmware work. Ask them to save the export under D:\000 software projects\MPK225 OpenKlave\device-backup\.
- 2026-11-21 (later): user is FINE with new (replacement) firmware, on one condition: it must reproduce their current general settings exactly. First example given: pad lights off at rest, plain white when hit (single colour). The repo has no pad-LED code yet (grep found none), so the replacement firmware must add RGB pad LED driving. A full list of the user's settings (export or hand-written) should be the spec.
- 2026-11-21 downloads (user authorised "any downloads"), all untracked, under D:\000 software projects\MPK225 OpenKlave\vendor-downloads\:
  - akai-mpk2-fw-1.02\MPK249_and_MPK261_PC_1.02_Update.zip (Akai CDN, sha256 d2e3123a...85f0). Only the .syx was extracted; its sha256 matches the repo's pinned 1b3af40f...510b. Updater .exe NOT run.
  - akai-mpk2-fw-1.02\extracted\bankB_preset25.bin = factory "Generic" (preset 25, MPK225 bank B, 0x08031BC0, 1546 bytes, sha256 78cd98c6...4c19). Layout not decoded yet. Lead: the first knob block reads CC 3, 9, 14, 15 while the hardware sends 7, 8, 14, 15, consistent with the user's edits (field meaning unconfirmed).
  - akai-mpk225-docs\MPK225-User-Guide-v1.0.pdf, MPK225-Media.zip (product photos only).
- The MPK2 Series editor is not on the public downloads page; it seems to need the user's Akai account (registration). The user has to sign in and download it themselves.
