[WORK:leia-midi-port-research]
# Task: Research how Leia can have its own virtual MIDI port, so it no longer depends on loopMIDI (research only)

## Goal
User's words (Review, 2026-11-28): "we should not rely on loopmidi but design our own leia driver that does the exact same thing. that way we have no external dependencies".
Today Leia sends its chords to a loopMIDI port, which the host (DAW or tracker) opens as MIDI input. The aim is for Leia to show up as a MIDI input device itself ("Leia" in the host's MIDI input list), with no third-party install. It must work for any user and any host, not just Renoise.

## Done when
`D:\000 software projects\MPK225 OpenKlave\docs\LEIA_MIDI_PORT_RESEARCH.md` exists, in plain words, covering:
1. **How loopMIDI does it**, as far as public sources say (teVirtualMIDI, a kernel driver plus a user-mode API), and its licence terms for redistribution. Could Leia legally bundle the teVirtualMIDI runtime, and would that still count as an "external dependency"?
2. **Every way to make a virtual MIDI port on Windows**, each with how it works, which Windows versions it supports, what the user must install, the signing and certificate requirements and their costs, the crash and stability risk (kernel code can blue-screen the PC), how hosts see it (WinMM / MME, WinRT MIDI, Windows MIDI Services), and the effort. At least:
   - (a) **Windows MIDI Services** (Microsoft's new MIDI stack, 2025-2026): its built-in loopback and app-to-app "virtual device" endpoints, and whether a program can create its own port with no driver. Check carefully which Windows versions it runs on. **The user's PC runs Windows 10 Pro 22H2 (build 19045).** Do old WinMM hosts see these ports?
   - (b) **Our own kernel-mode driver** (WDM / AVStream KS MIDI miniport, or a PortCls MIDI miniport) presenting a loopback pair. Cover the WDK samples that can serve as a base, the x64 kernel driver signing rules on Windows 10 and 11 (attestation signing through the Microsoft Hardware Dev Center, the EV code-signing certificate and its yearly cost, test-signing mode and why it is not acceptable for end users, Secure Boot), and installer needs (INF, devcon or pnputil).
   - (c) **A user-mode driver (UMDF)**, if a MIDI one is possible at all.
   - (d) **Anything else**, e.g. the OS's own loopback in newer Windows, or a network-MIDI (RTP-MIDI) approach. Say plainly whether each actually meets the goal.
3. **Recommendation**, with trade-offs and a staged plan. Be honest if "no external dependency on Windows 10" turns out impossible or costly. For example, if a signed kernel driver needs an EV certificate plus a Microsoft account, say so with rough costs, and give the best fallback (such as Windows MIDI Services on Windows 11 with loopMIDI kept as a fallback on Windows 10).
4. **What Leia's code would change**: today's output goes through WinMM `midiOut*` in `tools\leia_app_win.cpp`. Read the code, but change nothing.
5. **Open questions for the user**, as short A/B/C choices.
- An independent review: spawn a reviewer subagent with the Agent tool to check the draft hard, especially the signing rules, version support and licences. Add a "Review notes" section showing what changed.
- Sourced findings go into TECH-WIKI (`D:\000 software projects\TECH-WIKI`, via the technical-wiki skill; read INDEX.md first).

## Rules
- Research only. Reading web pages is fine. **No downloads, no installs, no SDKs, no drivers, no test-signing changes, no bcdedit, no registry edits.** Don't run vendor .exe files. Make no code changes, and don't touch `include\`, `tools\` or `tests\`: another session (play-keys-build) is editing them now. Don't git commit or stage anything; the parent commits the doc.
- Never send MIDI or SysEx to the hardware keyboard.
- The Bash tool is broken here. Use PowerShell sparingly, plus Read, Grep, Glob, WebFetch and WebSearch.
- Finish: write the asks to `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-midi-port-research.md`, run `node "C:/Users/Admin tempt/.claude/tools/work.js" done leia-midi-port-research "<summary>"`, then message parent mpk225-main in one line. No artifacts of your own and no Review asks.
