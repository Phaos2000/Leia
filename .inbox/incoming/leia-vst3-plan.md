# leia-vst3-plan (done under [WORK:leia-queue-2]), 2026-11-29

Report written: D:\000 software projects\MPK225 OpenKlave\.goal\vst3-plan.md. No code (M111/M112: version 1 first).

## Main points
- VST3 SDK is MIT since 3.8: no fee, nothing to sign, keep the copyright notice; VST logo optional.
- All of include\ (router, engine, presets, pins, STRUM, GUI drawing) moves as it is; only the Windows shell
  (tools\leia_app_win.cpp: tray, MIDI ports, startup key, keyboard hook, leia.ini) is replaced.
- STRUM uses the host's tempo and song position directly, so the release 2 clock follower is not needed there.
- Weak point: hosts route a plug-in's note output very differently; CC pass-through (sustain) is unreliable
  in VST3. Table of 7 hosts in section 5; several entries rest on forum posts only.
- Section 11 lists what version 1 still needs (queued work, Q242, HELP rewrite, M98, the failing driver test,
  Q184, version number / licence / release checklist, nothing pushed).

## Ask (for later, when version 1 has shipped)
Q: Approve the staged plan in section 10?
A) Yes, VST3 first, CLAP later (recommended)
B) Yes, VST3 only
C) Not now
