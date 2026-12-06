# leia-midi-port-research: asks (2026-11-28)

Report: D:\000 software projects\MPK225 OpenKlave\docs\LEIA_MIDI_PORT_RESEARCH.md (section 5)

Short answer: on Windows 10, "Leia" in every host with nothing third-party needs our own Microsoft-signed kernel driver, which means an EV certificate at about $290-$700 a year. A cheaper Windows 10 route is a WinMM user-mode driver, which only WinMM hosts see and which needs a prototype first. On Windows 11 25H2 and later, Leia can make its own port with no driver.

[ASK later] Who is Leia for? A: only my PC | B: a few friends | C: public release
[ASK later] Will you pay for an EV code-signing certificate (about $290-$700 a year, issued to a business or sole trader) for a signed kernel driver? A public release also needs Microsoft's WHCP hardware tests. A: yes | B: later, if public | C: no
[ASK later] Which hosts must see "Leia" on Windows 10? A: Renoise only | B: all desktop DAWs (WinMM) | C: also Store/UWP apps
[ASK later] May a prototype WinMM driver be installed on your PC? It writes one Drivers32 registry value and is fully removable. A: yes, when ready | B: only in a virtual machine | C: no
[ASK later] Moving to Windows 11 25H2 or later? A: yes, soon | B: eventually | C: staying on Windows 10
