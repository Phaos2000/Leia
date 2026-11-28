# Leia's own MIDI port: research (2026-11-28)

**Goal (the user's words, Review, 2026-11-28):** "we should not rely on loopmidi but design our own leia driver that does the exact same thing. that way we have no external dependencies".

**What that means in practice:** any music program on Windows (Renoise, Reaper, Ableton, FL Studio, Cubase and so on) lists an input called **"Leia"**. The user installs nothing from anyone else.

**The user's PC:** Windows 10 Pro 22H2, build 19045.

**Scope:** research only. No code, drivers, SDKs or system settings were changed. Line numbers refer to the files as they were on 2026-11-28.

---

## 0. Short answer

1. **On Windows 10 there is no built-in way for a program to create a MIDI port that other programs see.**
   - Microsoft never added one to Windows 10, and Windows MIDI Services (the new MIDI system) will never come to Windows 10.
   - So on the user's PC, "Leia" as a port for *every* host needs a **driver**.
   - A kernel driver that loads on a normal Windows 10 or 11 PC with Secure Boot on must be **signed by Microsoft**. To get that signature, Leia's publisher needs:
     - an **EV code-signing certificate**: about **$290-$700 a year** plus a hardware key, and it is only sold to a registered business or sole trader;
     - a Microsoft Partner Center hardware account.
   - Microsoft now labels its cheap "attestation" signature "for testing purposes only". The production route is full hardware certification, the Windows Hardware Compatibility Program (WHCP), which needs runs of Microsoft's Hardware Lab Kit (HLK) test suite.
   - It can be done, but it costs money every year, takes weeks to months of careful driver work plus the certification tests, and a bug can crash the whole PC (a blue screen).

2. **A cheaper Windows 10 route exists, with a limit.** Leia can ship an old-style **WinMM user-mode MIDI driver** (a "Drivers32 .drv" DLL).
   - It needs no Microsoft signature and no kernel code.
   - Only programs that use the classic WinMM/MME MIDI interface see it. Most desktop DAWs on Windows, Renoise included, use that interface.
   - It needs an administrator install that writes one registry value.
   - No current product was found that uses it for a MIDI **input** port, so it must be proven with a prototype first.
   - On Windows 11 with Windows MIDI Services, Microsoft treats such drivers as legacy, and its repair tool removes them.

3. **On Windows 11 25H2 and later, no driver is needed.** Leia can create its own "Leia" MIDI device through Windows MIDI Services (a "Virtual Device"). Every kind of host sees it, though old WinMM hosts may see port numbers change. Until the programming interface is built into Windows (2027), Leia must ship or install Microsoft's MIDI Services runtime. That is a Microsoft component, not a third-party one.

4. **Bundling loopMIDI's engine (teVirtualMIDI) is possible only under a paid or negotiated licence from its author.** Even then it is someone else's kernel driver installed on the user's PC. It hides the dependency; it does not remove it.

**Recommendation (section 3):**
- Make Leia's output pluggable.
- Prototype the WinMM user-mode driver for Windows 10.
- Add the Windows 11 Virtual Device path.
- Commit to a signed kernel driver only if the prototype fails or "every host, including WinRT/UWP apps, on Windows 10" is a hard requirement.

---

## 1. How loopMIDI does it, and its licence

### 1.1 What it is

| Part | What it does |
|---|---|
| **teVirtualMIDI** (kernel driver, by Tobias Erichsen) | A kernel-streaming MIDI driver. Its author says it started from Microsoft's DMusUart and MPU401 sample drivers. It can create MIDI ports on the fly, each with any name. One side of each port is public, so any host sees it as a normal MIDI device. The other side is reached only through the driver's private interface. Several programs can use a port at once. The author says it runs on Windows XP and 7 to 10, 32- and 64-bit, and that it is signed. |
| **loopMIDI** (tray program) | Uses teVirtualMIDI's private interface to create "loopback" ports: what goes in one side comes out the other. Ports belong to the user who made them and exist only while loopMIDI runs. |
| **teVirtualMIDI SDK** | Lets a program create its own named port, for example "Leia", directly. The SDK does **not** contain the driver: loopMIDI or rtpMIDI must already be installed. |

Leia today follows the loopMIDI model: the user runs loopMIDI and makes "loopMIDI Port", Leia writes to it with WinMM, and the host reads the other end.

### 1.2 Licence

On the author's SDK page:
- "This software is NOT freeware or shareware."
- Software linking to the SDK may not be distributed "in any way without prior clearance with me (Tobias Erichsen)."
- "For licencees, a MSI-module is available to integrate the actual driver into the setup."

So Leia **can** ship the driver inside its own installer, but only with a licence agreed with the author. The page gives no price.

**Is it still an external dependency?** Yes. The user would no longer download loopMIDI by hand, but:
- the PC would still run a third-party kernel driver;
- Leia's future would depend on that driver's signing, updates and licence terms.

It removes the manual step, not the dependency.

Sources: <https://www.tobias-erichsen.de/software/virtualmidi.html>, <https://www.tobias-erichsen.de/software/virtualmidi/virtualmidi-sdk.html>, <https://www.tobias-erichsen.de/software/loopmidi.html>

---

## 2. Every way to make a MIDI port on Windows

### 2.0 How hosts reach MIDI (the three interfaces)

- **WinMM / MME** (`midiInOpen` and so on). The classic interface used by almost every desktop DAW and by Leia itself.
  - On Windows 10, a WinMM input can be opened by only one program at a time.
  - It sees kernel MIDI drivers through `wdmaud.drv`, plus any user-mode `.drv` drivers listed in the registry key `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Drivers32` (entries `midi`, `midi1` ... `midi9`; only 10 are read).
- **WinRT MIDI 1.0** (`Windows.Devices.Midi`). Used by Store/UWP apps and some newer programs. On Windows 10 it sees **only kernel drivers**, not `.drv` DLLs.
- **Windows MIDI Services** (`Windows.Devices.Midi2`, service `midisrv`). New, Windows 11 only.
  - Once it is active, WinMM calls are routed through `wdmaud2.drv` into the service.
  - The service finds every kernel MIDI driver itself and makes all ports usable by several programs at once.

### 2.1 Comparison

| Option | Windows versions | User installs | Signing / cost | If it goes wrong | WinMM hosts | WinRT MIDI 1.0 hosts | MIDI Services hosts | Effort | Meets the goal? |
|---|---|---|---|---|---|---|---|---|---|
| **(a) MIDI Services Virtual Device** | Windows 11 25H2+ (API built in from 2027) | Nothing from 2027; before that, Microsoft's MIDI Services runtime, shipped with or installed by Leia | None | The program misbehaves, never the PC | Yes (port numbers may move) | Yes | Yes | Medium | **Yes, on Windows 11 25H2+ only** |
| (a2) MIDI Services loopback | Windows 11 with the service | The user makes it in MIDI Settings (optional download), or Leia makes it through the new API | None | As above | Yes | Yes | Yes | Low | Partly: a built-in loopMIDI, but Windows 11 only |
| **(b) Own kernel MIDI driver** | Windows 10 1607+ and 11 (64-bit; Arm64 needs its own build) | Leia's installer adds it (admin) | Microsoft signature: WHCP certification with HLK tests for public release (attestation is "for testing" only); EV certificate about $290-$700 a year; business identity needed | **Blue screen** (whole PC) | Yes | Yes | Yes (the service finds kernel drivers) | High (weeks to months) | **Yes, everywhere, at a yearly cost** |
| (c) UMDF (user-mode framework) driver | - | - | - | - | - | - | - | - | **No: not possible** for MIDI |
| **(d1) WinMM user-mode `.drv`** | Windows 10 and 11 (32- and 64-bit DLLs) | Leia's installer copies 2 DLLs and writes 1-2 registry values (admin) | None required (normal code signing helps SmartScreen) | Crashes the **host program**, not the PC | Yes | **No** | Not listed; Microsoft's repair tool removes the entry | Medium (prototype first) | **Partly: WinMM hosts only**; input side unproven |
| (d2) Licensed teVirtualMIDI | XP to 11 | Bundled in Leia's setup | Licence fee (unknown) | Blue screen risk (third-party code) | Yes | Yes | Yes | Low | No: still third-party |
| (d3) RTP-MIDI (network MIDI) | Any, with a third-party driver | rtpMIDI (same author as loopMIDI) | - | - | Through that driver | Through that driver | MIDI Services offers Network MIDI 2.0, not RTP-MIDI | - | No |
| (d4) Host's own remote control (Renoise OSC) | Any | Nothing | None | - | Not a port | - | - | Low | No: Renoise only, notes only |
| (d5) Leia as a plugin (VST3/CLAP) | Any | The plugin file | None | Crashes the host | Not a port | - | - | High | No: a different product |

### 2.2 (a) Windows MIDI Services

**What it is.** A new user-mode MIDI service in Windows 11. It became generally available on 2026-02-17 and is rolling out in stages. All messages travel inside it as MIDI 2.0 "Universal MIDI Packets" (UMP) and are translated for older MIDI 1.0 programs.

**Versions** (Microsoft's minimum-requirements and porting pages):
- It runs only on current, supported 64-bit Windows 11.
- The programming interface needs **Windows 11 25H2 (build 26200) or later**, and is "in box ... starting in 2027".
- 24H2 has an older copy of the service, with no interface and no fixes; 24H2 support ends in October 2026.
- **No Windows 10 support, and none planned.** The preview developer package was never licensed for redistribution and will be dropped in 2027.

**Two ways to get a port:**
1. **Virtual Device (best fit).**
   - Leia, written against the new interface, declares itself a MIDI device named "Leia".
   - Other programs see "Leia" as an ordinary device for as long as Leia is connected.
   - No driver, signing or install is involved.
   - Microsoft's page says WinMM programs can use it, with a caveat: "There are challenges around port numbers with dynamically-created endpoints like this, but the ports are optionally available to MIDI 1.0 ports."
2. **Loopback.**
   - A built-in loopMIDI equivalent: a pair of endpoints wired out to in, with feedback protection.
   - The user makes it in the MIDI Settings app (an optional download), or a program makes it through the new interface.
   - WinMM and WinRT programs can send and receive on it but cannot create it.

**Does it work for WinMM hosts?** Yes, as a user of the port. Microsoft's backwards-compatibility table lists send and receive as working from WinMM and WinRT, and creation as needing the new interface. 32-bit programs reach the service only through WinMM.

**Known issue.** Microsoft's known-issues post (updated 2026-04-30) says dynamic ports from loopMIDI, LoopBe, teVirtualMIDI, rtpMIDI and NI are "not always visible". A fix is rolling out, and Microsoft plans a way to switch back to the old MIDI stack.

**Verdict.** This is the correct long-term answer, but it does nothing for the user's Windows 10 PC.

Sources:
- <https://microsoft.github.io/MIDI/kb/minimum-requirements/>
- <https://microsoft.github.io/MIDI/kb/porting-midi-libraries/>
- <https://microsoft.github.io/MIDI/kb/virtual-device-app/>
- <https://microsoft.github.io/MIDI/kb/basic-loopback/>
- <https://microsoft.github.io/MIDI/kb/api-back-compat/>
- <https://blogs.windows.com/windowsexperience/2026/02/17/making-music-with-midi-just-got-a-real-boost-in-windows-11/>
- <https://devblogs.microsoft.com/windows-music-dev/windows-midi-services-rollout-known-issues-and-workarounds>
- TECH-WIKI note `D:\000 software projects\TECH-WIKI\midi\WINDOWS_MIDI_SERVICES_WINDOWS_10_PORTABILITY.md`

### 2.3 (b) Our own kernel driver: the "exact same thing" as loopMIDI

**How it works.** This is the same design as teVirtualMIDI:
- A kernel-streaming (KS) MIDI driver built on Microsoft's PortCls framework, with a MIDI miniport. Microsoft's docs point to the DMusUART sample as the starting point for new MIDI miniports.
- It is installed as a "root-enumerated" device: a device with no hardware behind it, added by the installer.
- It exposes "Leia" to hosts.
- Leia feeds it in one of two ways:
  - as a loopback pair (Leia writes to "Leia (in)" with WinMM, hosts read "Leia"), which needs almost no change to Leia; or
  - through a private control channel (`DeviceIoControl`), which shows hosts only one clean "Leia" input.

**Why it reaches every host.**
- On Windows 10, WinMM (through `wdmaud.drv`) and WinRT MIDI both see KS MIDI drivers.
- On Windows 11 with MIDI Services, the service finds KS drivers itself and adds multi-program use.

**Signing: the real obstacle.**
- **Policy.** From Windows 10 version 1607, a fresh install with Secure Boot on loads **no new kernel driver that is not signed by Microsoft** through the Hardware Dev Center. The old "cross-signed" route survives only on PCs upgraded from earlier Windows, PCs with Secure Boot off, or certificates issued before 29 July 2015. None of these can be assumed for other users.
- **The old route is closing on Windows 11.** From the April 2026 update, Windows 11 24H2, 25H2 and 26H1 and Server 2025 stop trusting kernel drivers from the old cross-signed program.
  - It begins in an evaluation mode, with an allow-list for known drivers, and will be enforced by default in future versions.
  - Microsoft says ecosystem drivers "must be WHCP certified".
  - The announcement does not mention Windows 10.
- **Attestation signing.** This is the cheap way to get Microsoft's signature, without Microsoft's hardware tests.
  - Such drivers still load on Windows 10 and 11 desktop, kernel and user-mode drivers alike.
  - Microsoft's page now heads this section "Attestation signed drivers for testing scenarios" and says "For testing purposes only".
  - It needs an **EV (extended validation) code-signing certificate** on the Partner Center account. Individual submissions may be signed with a registered ordinary certificate, but the attestation page still names EV.
  - Attestation-signed drivers cannot be published through Windows Update. Shipping one inside Leia's installer to the public works technically today, but goes against Microsoft's stated policy and could stop loading in a future Windows.
- **WHCP certification (the production route).** Run Microsoft's Hardware Lab Kit (HLK) tests for the driver on each Windows version, submit the logs through Partner Center (EV certificate still needed), and Microsoft signs it.
  - It is free apart from the certificate.
  - It needs a test PC set-up and days to weeks per release.
  - Azure Trusted Signing (Microsoft's cloud signing service) is not accepted in place of the EV certificate (Microsoft Q&A, April 2026).
- **Cost of an EV certificate** (reseller prices found 2026-11-28; check before buying):

  | Issuer | Price |
  |---|---|
  | Sectigo | about $287-$500 a year |
  | DigiCert | about $640-$730 a year |
  | SSL.com | sells a sole-proprietor EV; its hardware key is about $379 extra |

  - Since 23 February 2026, certificates can be valid for at most about 459-460 days, so expect to pay every year.
  - The buyer's identity is checked (a business, or at SSL.com a sole trader).
- **Memory integrity (HVCI).** It is on by default on new Windows 11 PCs, and the driver must be compatible with it. A new, simple driver can be.

**Why test-signing is not acceptable.**
- Test-signing means turning on `bcdedit /set testsigning on` and signing the driver with a self-made certificate.
- It must be done by hand on each PC, puts a "Test Mode" watermark on the desktop, and lowers that PC's protection against malicious drivers.
- It cannot be turned on while Secure Boot is on, so the user would also have to change firmware settings.
- No user should be asked to do any of this, and anti-cheat and some security software refuse to run in Test Mode.

**Installing it.**
1. The installer, run as administrator, adds the signed driver package to the driver store (`pnputil /add-driver leia.inf /install`).
2. It then creates the root device. Microsoft's `devcon install` sample tool can do this, or the installer can do it in its own code with the SetupAPI (`SetupDiCreateDeviceInfo` + `SetupDiCallClassInstaller`).
3. Uninstall reverses both steps.

**Crash risk.** Any bug runs in the Windows kernel, so the result is a blue screen, not a crashed program. Mitigations:
- keep the driver tiny (byte pass-through, no MIDI parsing);
- use Driver Verifier, a test PC or virtual machine;
- always use the WDK's static checks.

**Effort.** This is the largest option:
- the driver itself, from the sample, kept minimal;
- signing set-up and a business identity;
- an installer that adds and removes the device;
- 32-bit Windows (if wanted) and Arm64 builds;
- testing on Windows 10 and Windows 11, with and without MIDI Services.

**Verdict.** This is the only way to do "the exact same thing as loopMIDI, for every host, on Windows 10, with nothing third-party". It costs an EV certificate every year and serious driver work.

Sources:
- <https://learn.microsoft.com/en-us/windows-hardware/drivers/install/kernel-mode-code-signing-policy--windows-vista-and-later->
- <https://techcommunity.microsoft.com/blog/windowshardwarecertification/driver-signing-changes-in-windows-10-version-1607/364894>
- <https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/driver-signing-offerings>
- <https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/code-signing-reqs>
- <https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/midi-miniport-driver>
- <https://learn.microsoft.com/en-us/answers/questions/5778565/support-request-attestation-signing-for-windows-ke>
- <https://www.ssldragon.com/ssl-certificates/code-signing/extended-validation/>
- <https://sslinsights.com/digicert-vs-sectigo-code-signing/>
- <https://www.ssl.com/certificates/ev>

### 2.4 (c) UMDF driver

UMDF is Microsoft's framework for drivers that run as normal programs rather than in the kernel. It cannot make a MIDI port:
- Windows MIDI devices are kernel-streaming filters, built either on PortCls (kernel only) or on AVStream (also kernel only).
- Every Microsoft page found describes MIDI and audio miniports as kernel-mode drivers.
- No page or project was found that exposes a WinMM or WinRT MIDI port from UMDF.

On Windows 11 the user-mode route is Windows MIDI Services itself (Virtual Device, or a service "transport" plug-in built on COM), not UMDF.

**Verdict:** not possible. The rule was not found stated in one sentence, but nothing contradicts it.

Sources:
- <https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/midi-and-directmusic-filters>
- <https://devblogs.microsoft.com/windows-music-dev/windows-midi-services-and-the-10-midi-driver-limit/> ("Anything which is not a KS driver, must be implemented in another way")

### 2.5 (d) Everything else

**(d1) WinMM user-mode driver (`.drv` DLL in Drivers32)**

*How it works:*
- A DLL exporting `DriverProc`, `modMessage` (MIDI out side) and `midMessage` (MIDI in side), listed as `midiN` in the Drivers32 registry key. The same mechanism is still in Microsoft's driver documentation.
- WinMM loads it **inside every host program** that uses MIDI. The host then sees an extra input called "Leia".
- Leia's own process and each host's copy of the DLL share data through a named shared-memory ring and a named event. A thread in the host's copy wakes on the event and hands messages to the host with the normal WinMM callback (`MIM_DATA`, `MIM_LONGDATA` for SysEx).

*Install:*
- Administrator rights.
- A 64-bit DLL in `System32`, a 32-bit DLL in `SysWOW64`.
- Write `midiN` in `HKLM\...\Drivers32` and in its 32-bit twin (`HKLM\SOFTWARE\WOW6432Node\...\Drivers32`), using a free slot (only 10 are read; `midi0` is invalid).

*Evidence:*
- User-mode WinMM *output* drivers still work on Windows 10 and 11: OmniMIDI and VirtualMIDISynth are maintained software synths built this way.
- Microsoft's 2026 known-issues post says older `.drv` drivers (for example Korg's BLE driver as `midi2`) still load alongside the new `wdmaud2.drv`, though they are not multi-program and not shown in the MIDI Services tools.
- No current product was found that uses a `.drv` for an **input** port. The interface for it (`midMessage`) is documented, but this must be proven with a prototype on the user's PC with Renoise.

*Limits:*
- Seen by WinMM programs only: not by WinRT MIDI 1.0 apps, and not by Windows MIDI Services tools.
- On Windows 11 with MIDI Services, Microsoft says only `wdmaud.drv` and `wdmaud2.drv` should be listed, and its `midifixreg` tool resets the key to just those two, which would remove Leia's entry. So on Windows 11 this is fragile, and Leia should use (a) there instead.
- It runs inside every host program, so a bug crashes the host (and the 32-bit copy must match 32-bit hosts). It cannot crash Windows.

*Signing:* not required for a user-mode DLL. A normal code-signing certificate (cheaper than EV) avoids SmartScreen warnings on the installer.

*Verdict:* meets the goal for WinMM hosts on Windows 10 (Renoise and nearly all desktop DAWs) at low cost, **if the prototype works**.

Sources:
- <https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/mod-message>
- <https://techshelps.github.io/MSDN/WIN95DDK/HTML/S2B10.HTM> (old DDK: writing a MIDI input driver)
- <https://devblogs.microsoft.com/windows-music-dev/windows-midi-services-and-the-10-midi-driver-limit/>
- <https://microsoft.github.io/MIDI/kb/required-registry-entries/> (address from the earlier read; it may have moved)
- <https://github.com/KeppySoftware/OmniMIDI>

**(d2) Licensed teVirtualMIDI.** Covered in 1.2. It works everywhere but is still a third-party kernel driver: **does not meet the goal.**

**(d3) RTP-MIDI / network MIDI.**
- Windows 10 has no built-in RTP-MIDI; the usual Windows client, rtpMIDI, is by the same author and uses the same driver.
- Windows MIDI Services adds *Network MIDI 2.0*, a different protocol, on Windows 11 only.

**Does not meet the goal.**

**(d4) The host's own remote control.**
- Renoise has a built-in OSC server that can trigger notes, so Leia could send to Renoise with no port at all.
- It works on Windows 10 with nothing installed, but only for Renoise. It handles notes, not full MIDI (no SysEx, limited controllers).

**Not the goal.** It is a possible Renoise-only extra.

**(d5) Leia as a plugin inside the host** (a VST3 or CLAP MIDI effect).
- No port at all: the host gives the plugin MIDI and takes its output.
- But Leia must also own the keyboard input, and whether a host lets a plugin's MIDI output drive other tracks differs by host (Renoise must be checked).

**Not the goal.** It is a different product.

**(d6) The operating system's own loopback.**
- Windows 10 has none.
- Windows 11 with MIDI Services has one (a2 above).

---

## 3. Recommendation and staged plan

**The honest position.**
- "No external dependency, every host, on Windows 10" can be done **only** with Leia's own Microsoft-signed kernel driver.
- That means a yearly EV certificate (about $290-$700, issued to a business or sole trader), a Partner Center account, and the largest, riskiest piece of work in the project.
- For a public release, Microsoft's policy points to full WHCP certification, not attestation alone.
- Windows 10 support ended on 14 October 2025. Paid Extended Security Updates for home users now run to 12 October 2027. Windows 10 will never get Windows MIDI Services, so money spent here serves a shrinking platform.

**Staged plan:**

| Stage | What | Gives the user | Cost |
|---|---|---|---|
| 0 (now) | Keep loopMIDI working. Put Leia's output behind one "output backend" choice (section 4). Rename the default port from "loopMIDI Port" to whatever the chosen backend makes. | Nothing visible yet; nothing breaks | Small |
| 1 | **Prototype the WinMM user-mode driver** ("Leia" input) on the user's Windows 10 PC with Renoise: one input port, notes + SysEx, shared-memory ring, 64-bit first. Test in a test folder only. Installing it writes one registry value, which needs the user's yes. | If it works: loopMIDI gone for Renoise and all WinMM DAWs on Windows 10 | Medium; no certificate |
| 2 | **Windows 11 25H2+: Leia creates a "Leia" Virtual Device** through Windows MIDI Services when the PC has it (detect build 26200+, then the service). Fall back to stage 1 or loopMIDI otherwise. | No install at all on new Windows 11 | Medium; adds the C++/WinRT build |
| 3 (only if needed) | **Signed kernel driver**, if stage 1 fails, or if WinRT/UWP hosts on Windows 10 must see "Leia", or if Leia is published for many users. Buy an EV certificate, register in Partner Center, start from the DMusUART-style miniport, keep it a byte pass-through. | "Leia" in every host on Windows 10 and 11 | $290-$700 a year + weeks to months |
| Fallback | If stages 1 and 3 are both rejected: keep loopMIDI (free for personal use) as the Windows 10 path. Optionally ship the Renoise OSC route as a no-install Renoise-only mode. | Today's set-up | None |

**Trade-off in one line.** Stage 1 is cheap and probably enough for the user's own Renoise use. Stage 3 is the only full answer on Windows 10, and is worth it only if Leia is going to other people.

---

## 4. What Leia's code would change

Today all MIDI goes through WinMM, behind one table of function pointers. No code was changed for this report.

**The pluggable seam.** `struct MidiApi` at `D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp:121`:
- `kRealMidi` (line 141) holds the real WinMM functions.
- The self-test swaps in fakes.
- A new output backend should be a second table, or an output-only interface with the same open / short message / long message / close shape, chosen at start-up.

**What each option needs:**

| Option | Code change in Leia |
|---|---|
| (d1) WinMM `.drv` | Leia writes into the shared-memory ring instead of calling `midiOutShortMsg` / `midiOutLongMsg`: a new small output backend. The `.drv` DLL itself is a new, separate project (new folder). The installer must write the registry value. |
| (b) Kernel driver, loopback style | Almost none: Leia keeps using WinMM and opens the driver's "to host" port by its new name. |
| (b) Kernel driver, private channel | A new output backend that sends bytes with `DeviceIoControl` to the driver's control device. |
| (a) MIDI Services Virtual Device | A new output backend in C++/WinRT using `Windows.Devices.Midi2`. MIDI 1.0 bytes must be wrapped in UMP: type 2 for channel messages, type 3 (SysEx7) for SysEx. Needs runtime detection (`RtlGetVersion` build 26200+, then the service is available) and a fallback when absent. Changes the build (C++/WinRT headers). |

**Places that name loopMIDI today** (all must follow the new default; files are owned by the play-keys-build session right now):
- `D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp:5`: header comment.
- `...\tools\leia_app_win.cpp:112-114`: `PortState::Lost` described as "loopMIDI restarted".
- `...\tools\leia_app_win.cpp:425`: status "not found: start loopMIDI". This becomes a message about the chosen backend (for example "Leia port not installed").
- `...\tools\leia_app_win.cpp:427`: "pick the loopMIDI port".
- `...\tools\leia_app_win.cpp:2609`: refused-output fallback to `"loopMIDI Port"`.
- `...\tools\leia_app_win.cpp:2331-2365`: self-test fake port names.
- `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h:243`: `outputPort = "loopMIDI Port"`.
- `...\include\PcChordRouter.h:1061`: the input picker skips loopMIDI ports. It must also skip "Leia", or Leia could read its own output and loop.
- `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h:617`: output tooltip.
- `...\include\ChordsGui.h:1432`: default `v.output = "loopMIDI Port"`.

**What stays the same:**
- The rescan-by-name logic (`rescan()`, the 2-second retry, the 500 ms retry after a failed send).
- The "never send to the hardware keyboard" refusal.

For a Virtual Device or a private-channel driver, "Lost" would mean "the service or driver went away" rather than "loopMIDI restarted".

---

## 5. Open questions for the user

1. **Who is Leia for?**
   - A: only my own PC.
   - B: a few friends.
   - C: public release.
   - (A makes stage 1 enough; C pushes towards stage 3.)
2. **Will you pay for an EV code-signing certificate (about $290-$700 a year, issued to a business or sole trader) to get a Microsoft-signed kernel driver?**
   - A: yes.
   - B: only later, if Leia goes public.
   - C: no.
3. **Which hosts must see "Leia" on Windows 10?**
   - A: Renoise only.
   - B: all normal desktop DAWs (WinMM).
   - C: also Store/UWP apps (WinRT).
4. **May a stage-1 prototype be installed on your PC?** It writes one value in the Drivers32 registry key; it can be fully removed.
   - A: yes, when it is ready.
   - B: only in a virtual machine.
   - C: no.
5. **Do you plan to move to Windows 11 25H2 or later?**
   - A: yes, soon.
   - B: eventually.
   - C: no, staying on Windows 10.
   - (A makes the Virtual Device path the main one.)

---

## Review notes

On 2026-11-28 an independent reviewer checked the draft against Microsoft, CA/Browser Forum, Renoise and Tobias Erichsen sources.

### Changed in the text above

1. **Attestation signing.** Microsoft now labels it "for testing purposes only". WHCP certification with HLK tests was added as the production route for (b). The cost and effort for (b) were raised. Source: <https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/code-signing-attestation>
2. **Cross-signed trust removal.** Added the April 2026 removal of trust for cross-signed drivers on Windows 11 24H2, 25H2 and 26H1 and Server 2025 (evaluation mode first, then enforced). The 1607 exceptions should not be relied on. Source: <https://techcommunity.microsoft.com/blog/windows-itpro-blog/advancing-windows-driver-security-removing-trust-for-the-cross-signed-driver-pro/4504818>
3. **Virtual Device install.** It is not "nothing" before 2027: Leia must ship or install Microsoft's MIDI Services runtime, and the PC must have the staged service rollout.

### Corrections to statements above (apply when reading)

1. **Dates.**
   - Windows 10 support ended on 14 October 2025, and consumer Extended Security Updates run to 12 October 2027. Source: <https://www.microsoft.com/en-us/windows/extended-security-updates>
   - Windows 11 24H2 Home and Pro support already ended on 13 October 2026; section 2.2 says "ends in October 2026".
2. **Switching back to the old MIDI stack.** Microsoft said it would ship this from the end of June 2026, so it may already exist, not just be "planned".
3. **Certificate validity.**
   - The CA/Browser Forum rule (ballot CSC-31) is at most 460 days, from 1 March 2026. Sectigo and DigiCert use 459 days.
   - Prices are reseller figures.
   - A cloud signing service can replace the hardware key.
   - Source: <https://cabforum.org/2025/11/17/ballot-csc-31-maximum-validity-reduction>
4. **`midifixreg` (d1).**
   - One Microsoft post says it resets Drivers32 to the two Microsoft entries. Another says only that it "will ensure these two settings exist". Whether it deletes Leia's entry is **unconfirmed**.
   - On Windows 11, `midi` and `midi1` are taken, so Leia would use `midi2`-`midi9`.
5. **One program per input (2.0).** That limit applies to kernel drivers. A user-mode `.drv` is loaded into each host separately and sets its own limit, so several hosts could read "Leia" at once. This is an advantage of (d1).
6. **32-bit apps.** 32-bit WinRT MIDI 1.0 apps are also supported by the service, not only WinMM. Source: <https://microsoft.github.io/MIDI/kb/api-back-compat/>
7. **Renoise OSC (d4).** `/renoise/trigger/midi` sends raw short MIDI messages (controllers, pitch bend), so only SysEx is missing. Source: <https://tutorials.renoise.com/wiki/Open_Sound_Control>
8. **loopMIDI licence.** The author's software is free for private, non-commercial use. It may not be redistributed without written consent, and commercial use needs contact with him. The loopMIDI page itself claims Windows 7 to 10. Source: <https://www.tobias-erichsen.de/>
9. **Extra option (d7): a hardware loopback.** Cable one MIDI interface's output to its input. No software dependency, but it needs hardware and a cable, and the interface's input becomes exclusive again. Does not meet the goal.
10. **Unsourced claim.** "WinRT MIDI 1.0 on Windows 10 sees only kernel drivers" has no source cited; it is plausible.

### Confirmed by the reviewer

- Test-signing cannot be switched on with Secure Boot on.
- The 1607 kernel signing policy.
- Drivers32 reads only `midi`..`midi9`, and `midi0` is invalid.
- The quote "Anything which is not a KS driver...".
- The teVirtualMIDI SDK terms.
- Virtual Device behaviour: it lasts only while its owner is connected, other apps can use it but not create it, and the WinMM port-number caveat.

### Effect on the recommendation

The plan stands.
- Stage 3 (own kernel driver) is now more expensive: WHCP/HLK certification for a public release.
- Stage 1 (WinMM user-mode driver) looks relatively better, thanks to multi-host reading.
