# Leia: playing chords from the PC keyboard (design; Step 1 built)

Status: design, 2026-11-27. **Step 1, the play pad, is built (2026-11-28)**: MENU > PLAY PAD in Leia opens it; it works with any music program that records MIDI from the virtual port, not only Renoise (Renoise below is the worked example). Decisions taken: the music program records in the background (Q1 = A), piano rows only (`keyslayout=piano`), fixed velocity 100 with Shift for an accent of 127, no Space or F-key transport (Q7 = B). Step 2, hook mode, is not built; if it is, its target is a window the user picks, with no default program. Section 7 lists what was changed after an independent review. User-facing description: `docs\PC_CHORDS_RENOISE.md`, "Playing from the PC keyboard"; drawing and grid: `design\chords-gui\DESIGN.md`, "Play pad".

## 1. What the user wants

Play Leia's chords (SMART, FREE, pins and so on) from the computer keyboard as well as from the MIDI keyboard, and record them in Renoise. Ideally Renoise stays the window in front while doing it.

Today the path is: MIDI keyboard -> Leia -> loopMIDI Port -> Renoise (In Device A). The new part is a second source of notes inside Leia: the PC keyboard.

## 2. Where the conflict is

Windows sends every key press to exactly one window: the one with keyboard focus (the window in front). Two facts collide:

1. **Renoise reads the keyboard itself when it is in front.** Its letter rows play and enter notes (bottom row Z X C V ... from the current octave, top row Q W E R ... one octave up; numpad `/` and `*` or Left Ctrl + `[` `]` change octave; `A` or Caps Lock enters a note-off). The manual says this virtual keyboard is "always enabled" ([Renoise manual: Playing Notes with the Computer Keyboard](https://tutorials.renoise.com/wiki/Playing_Notes_with_the_Computer_Keyboard)). A Renoise developer confirmed in December 2024 that there is no option to turn computer-keyboard note playing off ([Renoise forum thread](https://forum.renoise.com/t/how-to-deactivate-computer-keyboard-for-playing-notes/74734)). Almost every other key is a shortcut (Edit > Preferences > Keys lets you remap shortcuts, but not the note keys) ([Renoise manual: Preferences](https://tutorials.renoise.com/wiki/Preferences)).
2. **Leia only gets keys when Leia is in front.** If Renoise is in front, Leia sees nothing unless it uses a system-wide mechanism (raw input, a keyboard hook, hotkeys).

So, with Renoise in front, there are only three possible outcomes for a key such as `Z`:

| Who gets `Z` | Result |
|---|---|
| Renoise only | Renoise plays a single note; Leia plays nothing. (Today.) |
| Both | Leia plays a chord through loopMIDI **and** Renoise plays/enters its own single note. Double notes, and with Edit mode on, Renoise writes its note into the pattern too. |
| Leia only | Leia must take the key away from Renoise before Renoise sees it. Only a low-level keyboard hook can do this. |

MIDI is not affected by focus: Leia opens loopMIDI with WinMM, and WinMM delivers MIDI to whichever program opened the port, focused or not. Whether **Renoise** plays and records MIDI while another window is in front is not stated in its manual or preferences page (checked 2026-11-27). It is the normal way people use a DAW alongside a second program, and Renoise has no "pause when in background" option in its Preferences page, but it must be confirmed with a two-minute test before building (see open question Q1).

## 3. Candidate approaches

### (a) Focus only: keys count only while Leia's window is in front

How: Leia's existing window handles `WM_KEYDOWN` / `WM_KEYUP` (it already handles `WM_KEYDOWN` for navigation in `tools\leia_app_win.cpp`, `onKey`). A "PLAY KEYS" switch turns the letter rows into notes. Renoise sits behind, records loopMIDI.

- Safety: no system-wide code at all. Nothing can get stuck in other programs; Windows already does the right thing if Leia hangs (keys simply stop working in Leia).
- Trade-offs: you must click (or Alt-Tab) between Leia and Renoise. Renoise's shortcuts (play, stop, edit mode, cursor) are not available while Leia is in front. Leia's current keyboard navigation (Tab, arrows, Enter, Space) must give way to note keys while PLAY KEYS is on.
- Depends on: Renoise recording MIDI while not in front (Q1).

### (b) Raw input with RIDEV_INPUTSINK (listen in the background, cannot block)

How: Leia registers for raw keyboard input with the `RIDEV_INPUTSINK` flag, which delivers `WM_INPUT` to Leia even when it is in the background ([Microsoft: About Raw Input](https://learn.microsoft.com/en-us/windows/win32/inputdev/about-raw-input), [RAWINPUTDEVICE](https://learn.microsoft.com/windows/win32/api/winuser/ns-winuser-rawinputdevice)). Raw input only reports keys; it cannot stop them. `RIDEV_NOLEGACY` only stops the legacy messages for Leia's own window, not for other programs.

- Safety: the best of the system-wide options. Microsoft recommends raw input over hooks for monitoring because it does not slow other programs and is not switched off when the listening program stops responding ([LowLevelKeyboardProc](https://learn.microsoft.com/en-us/windows/win32/winmsg/lowlevelkeyboardproc)).
- Fatal trade-off for Renoise: Renoise still gets every key. Its note keys cannot be switched off (section 2), so every chord comes with a Renoise single note, and with Edit mode on, stray notes in the pattern. Shortcuts on mapped keys also fire.
- Where it could still help: keys Renoise does not use at all. That set is small and changes when the user remaps shortcuts, so it is not a plan for playing notes. Not recommended.

### (c) Low-level keyboard hook (WH_KEYBOARD_LL) that swallows mapped keys

How: `SetWindowsHookEx(WH_KEYBOARD_LL, ...)` installs a callback that Windows calls for every key press on the desktop before the focused window gets it. Returning a nonzero value stops the key from reaching the rest of the chain and the target window ([LowLevelKeyboardProc](https://learn.microsoft.com/en-us/windows/win32/winmsg/lowlevelkeyboardproc)). Leia would swallow only the mapped keys, only while the mode is armed and only while Renoise (or a chosen program) is in front, and turn them into chord notes.

It is the only approach that gives "Renoise in front, keys play Leia's chords, no double notes". It is also the riskiest. The risks, one by one:

- **Eaten keys if Leia hangs.** Windows calls the hook by sending a message to the thread that installed it, so that thread must keep running a message loop ([LowLevelKeyboardProc](https://learn.microsoft.com/en-us/windows/win32/winmsg/lowlevelkeyboardproc)). If that thread is busy, every key press on the whole PC waits for it. Mitigation: a dedicated hook thread that does nothing else, decides in microseconds, and never waits on the window thread.
- **Silent unhooking (LowLevelHooksTimeout).** The callback must return within `LowLevelHooksTimeout` (registry, `HKCU\Control Panel\Desktop`, milliseconds; default 300 ms per Microsoft's support blog, capped at 1000 ms on Windows 10 1709 and later). If it is late, Windows passes the key on. From Windows 7 on, after repeated timeouts (about ten) Windows removes the hook **without telling the program** ([LowLevelKeyboardProc](https://learn.microsoft.com/en-us/windows/win32/winmsg/lowlevelkeyboardproc); [Microsoft blog: Global hooks getting lost on Windows 7](https://learn.microsoft.com/it-it/archive/blogs/alejacma/global-hooks-getting-lost-on-windows-7)). Failure mode: Renoise suddenly gets the keys again (single notes, no chords) while Leia still says "armed". Mitigation: a second, independent listener (raw keyboard input, section 4.4) that notices "a key was pressed but the hook was not called", reinstalls once, and disarms with a visible message if that fails.
- **Elevated programs (UIPI).** Windows' integrity levels stop a normal program from seeing input meant for a program running as administrator. A non-elevated Leia will not see keys while an elevated window is in front. If Renoise were run as administrator, the hook would do nothing. Leia must not ask for administrator rights to "fix" this. Mitigation: detect and say so ("Renoise runs as administrator: keyboard play is off").
- **Antivirus and anti-cheat.** A program that installs a global keyboard hook looks, from the outside, like a keylogger. Heuristic scanners may flag an unsigned `Leia.exe`; some games' anti-cheat refuses to run or flags the PC while one is active. Mitigation: install the hook only while armed (not at start), remove it on disarm; never store, log or forward keys that are not mapped; say in the docs exactly what it does.
- **Key repeat.** Holding a key makes Windows repeat key-downs. Only the first key-down of a held key plays; repeats are swallowed (so Renoise does not see them either) and ignored.
- **Modifiers.** Never swallow a key while Ctrl, Alt or Win is held, so Renoise shortcuts (Ctrl+S, Alt+F4 ...) keep working. Shift is a decision (Q4): passing Shift+letter through means Renoise shortcuts on Shift+letter still work, but a stray Shift while playing sends single notes to Renoise.
- **Alt-Tab and Win key.** Never swallow Alt, Tab, Win, Esc, F-keys, arrows, Enter, Space, Delete or any key not in the map. Ctrl+Alt+Del and the UAC prompt run on a secure desktop where hooks are never called, so they always work.
- **Keys held while focus changes.** Example: hold `Z` in Renoise (Leia swallows it, chord sounds), Alt-Tab away: the key-up now belongs to another program. Rules: (1) when the front window stops being the target, or on disarm, Leia sends note-offs for every key it is holding; (2) a key-up is swallowed if and only if Leia swallowed that same key's key-down, and this rule outranks every other condition (armed or not, target in front or not, modifiers, a slow window thread). The reverse case matters too: a key pressed before arming went to Renoise, so its key-up must also go to Renoise, or Renoise's own note would hang. (3) A key released while Alt is held arrives as `WM_SYSKEYUP`, not `WM_KEYUP`; the hook tests the `LLKHF_UP` flag rather than the message number, and the pad window handles both messages.
- **Lock screen, Ctrl+Alt+Del, user switching, remote-desktop disconnect, sleep.** A key held while the secure desktop takes over is released where the hook cannot see it, and the foreground event is not reliable across desktop switches. Mitigation: `WTSRegisterSessionNotification` (lock, unlock, connect, disconnect) and `WM_POWERBROADCAST` / `PBT_APMSUSPEND`; on each, release every note and disarm.
- **Keyboard layouts and input methods.** Virtual-key codes follow the layout (on AZERTY the key at QWERTY's `Z` is `W`); scan codes follow the physical position. Leia maps by scan code **plus the extended-key flag** so the piano shape is the same on every layout. The flag matters: `/` and numpad `/` share scan code 0x35, and numpad `/` is Renoise's octave-down key, so it must not be swallowed by accident. Pause and Num Lock have unusual scan codes, so Pause is recognised by its virtual-key code. The pad window reads the same fields from `lParam` (bits 16-23 and bit 24). AltGr sends a fake left Ctrl, so AltGr letters always pass through; that is acceptable. Input method editors (Chinese, Japanese, Korean) sit after the low-level hook, so mapped keys never reach them while armed; unmapped keys are untouched.
- **Injected keys.** Keys typed by other software (`SendInput`, macro tools) are flagged as injected in `KBDLLHOOKSTRUCT`. (Remote-desktop input on the remote PC generally does not carry this flag; not relied on.) Leia ignores injected keys and passes them on, so automation tools are never captured.
- **Text fields inside Renoise.** When the user types a sample or song name in Renoise with the mode armed, mapped letters become chords instead of text. Disarm is required; this is why arming must be quick and visible.

### (d) RegisterHotKey for every key

How: `RegisterHotKey` asks Windows to send `WM_HOTKEY` when a key combination is pressed anywhere ([Microsoft: RegisterHotKey](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerhotkey)).

Unsuitable for notes: it reports only the press, never the release, so there is no way to know when to stop the chord (no note-off, no held chords, no latch release). Registration fails if another program already owns the combination, F12 is reserved for debuggers, and 20-30 registered single letters would also stop those letters working in every other program until Leia removes them. **Good for one thing:** a single arm/disarm combination, which is exactly what it is designed for.

### (e) A small "play pad" window from Leia that takes focus

How: a compact always-on-top Leia window (or Leia's main window shrunk to a strip) that shows the key map and the current chord. While it is in front, the keyboard plays Leia; Renoise behind it records loopMIDI. One key or a click on Renoise hands focus back.

This is (a) with better ergonomics: always visible, small, sits over the Renoise pattern so you can watch notes arrive. Same safety as (a): nothing system-wide. Same main trade-off: Renoise shortcuts are not available while the pad has focus, so you start Renoise's recording first (or use the MIDI keyboard's transport buttons, which pass through Leia already).

**Softening that trade-off:** Renoise can map MIDI messages to transport and edit mode. If Renoise accepts MIDI while in the background (Q1), the pad can send a fixed control message on Space (play/stop) and on a few F-keys (edit mode, record), which the user maps once in Renoise. That covers most of what is lost and may make Step 2 unnecessary (Q7).

### Other ideas considered

- **A Renoise script (Lua tool) that turns key presses into MIDI or chords inside Renoise.** Renoise tools can react to some keys inside their own dialogs. Out of scope here (Leia's chord engine is C++ and the user wants one app), but worth knowing as a different path.
- **A keyboard remapping driver (Interception and similar).** Needs a kernel driver install; far more risk than a hook. Rejected.
- **AutoHotkey script.** Suggested on the Renoise forum for disabling note keys; same hook mechanism as (c) with less control and a second program to run. Rejected.

## 4. Recommendation

**Build in two steps. Step 1 is the play pad (e), focus only. Step 2, only if Step 1 feels too clumsy in real use, is an opt-in hook mode (c) limited to one music program window the user picks (no default), with every guard below.** Raw input (b) and per-key hotkeys (d) are not used for notes.

Why this order:

- Step 1 has no way to break anything outside Leia, needs no special permissions, cannot be flagged as a keylogger, and is fully testable with fakes.
- Everything Step 1 builds (key map, held-key bookkeeping, repeat filter, note-off on focus loss, router input) is reused unchanged by Step 2. Step 2 only adds "where the keys come from".
- Step 2 is the only way to keep Renoise in front without double notes, but its failure modes (silent unhook, eaten keys, antivirus flags) are real. Shipping it later, off by default, lets the user decide with Step 1 experience in hand.

### 4.1 Arm/disarm and the indicator

- Step 1: the play pad is armed while it is in front, with a visible "PLAY KEYS" switch on the pad itself to turn the letters back into ordinary keys. Focus loss disarms automatically. If the pad is Leia's main window rather than a separate one, mapped keys must not also reach the preset-name field: suppress `WM_CHAR` for mapped keys while PLAY KEYS is on, and handle `WM_SYSKEYDOWN` so Alt+letter neither beeps nor opens a menu.
- Step 2: one global arm/disarm combination via `RegisterHotKey` (Q3). Avoid Ctrl+Alt combinations: on European layouts Ctrl+Alt equals AltGr and can type a character. Arming installs the hook; disarming removes it. Indicators: the tray icon gets a distinct shape (no letters, like the existing mode icons) and a small always-on-top corner badge shows "KEYS" with the target's state; two indicators, not three. The badge is created with `WS_EX_NOACTIVATE | WS_EX_TRANSPARENT` so it can never take focus or clicks from Renoise. When armed but Renoise is not in front, the badge dims: the hook passes everything.

### 4.2 Panic / escape

- One key that both stops sound and disarms: **Pause/Break** (suggestion; unused by Renoise's default note keys and rarely bound). It sends all-notes-off through the router's existing `panic()` and disarms. Many laptops have no Pause key, so a second panic key is settable (`keyspanic2=`), and the arm combination pressed while armed always disarms and releases.
- Disarm also always releases every chord the PC keyboard started.
- The tray menu's existing "Panic (all notes off)" keeps working and also disarms.
- In Step 2 the hook never swallows Esc, so Renoise's Esc (edit mode) is untouched.

### 4.3 Key map

Tracker-style, two piano rows by physical position (scan codes), matching the shape Renoise users already know:

```
Upper octave:  2 3   5 6 7   9 0   =        (black keys)
              Q W E R T Y U I O P [ ]       (white keys)  C D E F G A B C D E F G
Lower octave:  S D   G H J   L ;            (black keys)
              Z X C V B N M , . /           (white keys)  C D E F G A B C D E
```

- Each mapped key is a "physical key" for Leia, exactly like a key on the MIDI keyboard: in SMART it plays that note's chord, in FREE the chosen shape, pinned keys play their pin, KEEP LAST / UNDO PIN / Trail all work.
- Octave: numpad `-` / `+` in Step 1 (pad focused, no conflict). In Step 2, the octave keys must not collide with Renoise's own numpad `/` `*`; suggestion F11 / F12 is ruled out (F12 reserved), so Q5 asks.
- Chord choice keys (Step 1, pad focused): Up / Down step CHORD SELECT for the last key (same as turning the learned knob), Left / Right step the key's list group. Enter = KEEP LAST, Backspace = UNDO PIN.
- Alternative layout "degrees" (Q2): number keys 1-7 play scale-degree chords I-VII of the current key directly, one octave per row. Simpler for chord-only playing, fewer keys to learn.

### 4.4 Step 2 hook design (safety core)

- **Dedicated thread** with its own message loop installs the hook, at raised thread priority; Leia also opts out of Windows' background power throttling, since it usually sits in the tray. The callback reads only atomics and a small fixed table owned by the hook thread, never takes a lock, never allocates, never logs key codes.
- **The hook thread owns its own state** (armed, swallowed key-downs, target-window cache) and queues events. A slow window thread (device rescan, painting, saving) therefore only delays notes; it never changes which keys are swallowed, so keys do not flip between swallowed and passed (which would give double notes in Renoise).
- **Decision in the callback (pure function, unit-tested), in this order:**
  1. Key-up (`LLKHF_UP`) whose key-down was swallowed: always swallow and post. Nothing outranks this.
  2. Key-up whose key-down was not swallowed: always pass.
  3. Key-down: swallow only if all of: armed; the front window is the target; key (scan code + extended flag) is in the map; not injected; no Ctrl/Alt/Win held (read with `GetAsyncKeyState`, which also sees keys pressed before the hook ran).
- **Target = Renoise's main window only**, not the whole renoise.exe process. Renoise's own dialogs (open/save, Preferences, render, script dialogs) and plugin editors also run inside renoise.exe; there, typed letters must stay letters, file names included. The front window is read with `GetForegroundWindow()` on every key (cheap), with a small per-window cache of "is this the target". `EVENT_SYSTEM_FOREGROUND` is only a hint: its events arrive through the hook thread's queue, so a key pressed right after Alt-Tab could otherwise be judged against the old window.
- **Hand-off:** the callback posts `WM_APP_KEYS (scan, ext, down)` to Leia's window with `PostMessage` and returns. The router stays single-threaded on the window thread, as today with `MM_MIM_DATA`.
- **Fail open:** if the hook thread itself cannot keep up, Windows passes keys on by itself (timeout); Leia then treats the hook as lost (next point). There is no heartbeat from the window thread any more: the hook thread decides alone.
- **Detecting silent unhooking:** while armed and the target is in front, Leia also listens with raw keyboard input (`RIDEV_INPUTSINK`, listen-only). A mapped key that raw input saw but the hook did not means the hook is gone; this is caught on the first such key. Leia then releases every note the hook was holding (their key-ups will never be seen), reinstalls once, and if that also fails, disarms and says "Keyboard play stopped: Windows switched it off (the PC was too busy)". This replaces an earlier idea based on `GetLastInputInfo`, which also counts mouse movement and fires falsely whenever the hook is legitimately not called (elevated window, lock screen).
- **Session and power events:** see the lock-screen point in section 3 (c): release everything and disarm on lock, disconnect and suspend.
- **Elevated target:** if the target process runs at a higher integrity level than Leia, keyboard play stays off and Leia's window says why.
- **Install only while armed;** remove on disarm, on exit, on `WM_ENDSESSION`, and in the crash handler path where possible (Windows also removes hooks when the process ends).
- **Developer warning:** never pause Leia in a debugger while the hook is installed. Every key on the PC then waits for the timeout.

### 4.5 Velocity

Fixed velocity, default 100, set in the window (VELOCITY 1-127). Option (Q4): hold Shift for an accent velocity (default 127) in Step 1; in Step 2 Shift handling depends on the modifier decision.

### 4.6 Note-off on focus loss

Two separate sets, with different lifetimes:

- **Notes sounding** (for each held physical key, the exact note it played): cleared on focus loss, on the target leaving the front, and on disarm, each time with a note-off for every entry. Storing the played note means an octave, layout or input-channel change made while a key is down still ends the right note.
- **Key-downs swallowed** (Step 2): kept until that physical key's key-up arrives, whatever else happens. If it were cleared on focus loss, an autorepeat key-down after focus returns would retrigger the chord, and the hook would pass a key-up it should have swallowed.

- Step 1: `WM_KILLFOCUS` / `WM_ACTIVATE(WA_INACTIVE)` on the pad releases the sounding set. Latched chords (LATCH on) stay latched, as with the MIDI keyboard; Panic clears them.
- Step 2: the target leaving the front does the same, and disarm, lock, disconnect, suspend and a lost hook do it always.

### 4.7 How it fits the router

- A new pure header `include\QwertyKeys.h` (name to taste) with: the key map (scan code + extended flag -> note offset), octave, velocity, the two sets from 4.6, repeat filter, and `releaseAll()`. Its output is ordinary note-on/note-off messages.
- Those messages enter the router on the window thread like MIDI from the keyboard, on `inputChannel`, so every chord feature works. The router does need changes (the first draft said one small change; the review showed more):
  - **A source argument on the note entry point** (MIDI keyboard or PC keyboard). Today `consume(raw, now, send)` has none.
  - **Two bits per input key** (MIDI held, PC held) instead of a holder count. A duplicate note-on or a lost note-off would leave a count above zero for good, which is a stuck chord; bits cannot overflow. The chord releases only when both bits are clear. Panic, `stop()` and changing OFF/bypass clear all bits.
  - **A second press from the other source does nothing** while the first still holds the key. Today `keyOn` would replay the chord, count another key press, add a trail entry and release LATCH chords.
  - **`rawHeld` per source**, because in OFF the PC notes go through the raw pass-through path and never reach `keyOn`.
  - **A "release one source" call.** `closeInput()` currently calls `router.stop()` (all notes off, latch cleared) and `releaseRawHeld()` (every raw note). Unplugging the MIDI keyboard must release only the MIDI source's notes, and turning keyboard play off only the PC source's. `closeOutput()` still stops everything, since nothing can sound without an output.
- OFF mode: PC-keyboard notes pass through as plain single notes, consistent with MIDI in OFF.

### 4.8 Settings (leia.ini)

| Line | Values | Default |
|---|---|---|
| `keys=` | `off`, `pad`, `hook` | `off` |
| `keystarget=` | Step 2 only, not built: the window the user picks for hook mode | (none) |
| `keyslayout=` | `piano` (the only layout built) | `piano` |
| `keysoctave=` | 0-8 (lower row's octave, Leia's own numbering shown with the Middle C name setting) | 3 |
| `keysvelocity=` | 1-127 | 100 |
| `keysaccent=` | 1-127 or `off` (Shift) | 127 |
| `keysarm=` | Step 2 only, not built: hotkey text, e.g. `scrolllock` | `scrolllock` (Q3) |
| `keyspanic=` | key name | `pause` |
| `keyspanic2=` | key name, for keyboards without Pause | (none) |

Not stored in presets (they belong to the PC, like the MIDI ports). A missing or unreadable line means the default; `keys=hook` read from the file starts **disarmed** every time.

### 4.9 Tests (fakes only, run by `--selftest`)

- Key map: every scan code in both rows gives the right note; octave up/down limits; unknown scan codes ignored; AZERTY/QWERTZ give the same notes (scan-code based).
- Repeat filter: down, down, down, up gives one note-on and one note-off.
- Focus loss: three held keys, focus lost, three note-offs, sounding set empty; a later key-up for one of them sends nothing; an autorepeat key-down after focus returns does not retrigger.
- Held note: key down, octave changed, key up: the note-off is for the note that was played.
- Key-up with Alt held (`WM_SYSKEYUP` / `LLKHF_UP`): the chord ends.
- Scan codes: `/` and numpad `/` are told apart by the extended flag; numpad `/` is never mapped.
- Router: PC key and MIDI key on the same note; releasing one keeps the chord, releasing both ends it; the second press does not replay the chord or touch the trail or latch; a duplicate MIDI note-on then one note-off leaves nothing stuck; panic and bypass clear both bits; "release one source" ends only that source's chords and raw notes; SMART, FREE, pinned key, OFF pass-through (per-source raw notes), latch.
- Hook decision function (pure, no Windows hook): armed/disarmed, target window in front or not, a Renoise dialog in front (must pass), Ctrl/Alt/Win held, injected, unmapped key, key-up whose key-down passed (must pass), key-down swallowed then disarm or target lost then key-up (must still swallow and post), elevated target.
- Lost-hook detection with fake raw-input and hook events: first unmatched mapped key releases all held notes, reinstalls once, then disarms with the message.
- Session events (fake lock, disconnect, suspend): every note released, disarmed.
- Settings: every `keys*` line round-trips; bad values read as defaults; `keys=hook` loads disarmed.
- The self-test never installs a real hook and never sends to a real port (existing capture sender).

### 4.10 Plan in stages

1. **Check Renoise** (user, two minutes, Q1): with Renoise recording from loopMIDI Port, click on another window and play the MIDI keyboard through Leia. Does Renoise keep playing and recording? If not, Steps 1 and 2 both need a rethink (only hook mode would work, with Renoise in front).
2. **Pure core**: `QwertyKeys.h` and the router's source-aware changes (source argument, two bits per key, per-source raw notes, release one source), with tests. No UI.
3. **Play pad (Step 1)**: PLAY KEYS switch, compact always-on-top pad view showing the key map and current chord, focus-loss note-offs, settings. Follows the existing grid and theme rules in `design\chords-gui\DESIGN.md`. **Built 2026-11-28** as the MENU item **PLAY PAD** (`include\QwertyKeys.h`, `include\PlayPadGui.h`, the pad window in `tools\leia_app_win.cpp`; tests in `tests\test_qwerty_keys.cpp`, `tests\test_pc_chord_router.cpp`, `tests\test_chords_gui.cpp` and self-test step 33).
4. **Use it for a while.** Decide whether Step 2 is wanted (Q6).
5. **Hook mode (Step 2)**, off by default: hook thread, decision function, raw-input lost-hook check, session/power events, arm hotkey, badge, elevated-target check, docs. Test on the user's PC with Renoise (their version), including: a swallowed key truly never reaches Renoise; Renoise's note keys still cannot be turned off in that version; Alt-Tab while holding keys; lock screen while holding a key; a Renoise dialog in front; a busy PC.

## 5. Open questions (short choices)

- **Q1 Renoise in the background:** A) I tested: Renoise keeps playing and recording loopMIDI while another window is in front. B) It stops. C) Not tested yet.
- **Q2 Key layout:** A) Piano rows like Renoise (Z and Q rows). B) Scale degrees on the number keys (1-7 = I-VII). C) Both, switchable.
- **Q3 Arm/disarm combination for hook mode:** A) Scroll Lock alone. B) Win+Shift+K. C) Something else (say which). (Ctrl+Alt combinations dropped: they equal AltGr on European layouts.)
- **Q4 Velocity:** A) Fixed only. B) Fixed plus Shift for an accent. C) Number keys set velocity steps.
- **Q5 Octave keys in hook mode:** A) Numpad `-` / `+`. B) Page Up / Page Down. C) Leave octave to the Leia window only.
- **Q6 Hook mode at all:** A) Build only the play pad for now. B) Plan hook mode right after the pad. C) Skip the pad and go straight to hook mode.
- **Q7 Transport from the pad:** A) Yes: Space and a few F-keys on the pad send fixed MIDI messages you map once in Renoise (play/stop, edit mode, record). B) No, I'll start recording in Renoise first. C) Decide after trying the pad.

## 6. Sources

- Renoise manual, Playing Notes with the Computer Keyboard: https://tutorials.renoise.com/wiki/Playing_Notes_with_the_Computer_Keyboard
- Renoise manual, Preferences: https://tutorials.renoise.com/wiki/Preferences
- Renoise forum, "How to deactivate computer keyboard for playing notes?" (Dec 2024): https://forum.renoise.com/t/how-to-deactivate-computer-keyboard-for-playing-notes/74734
- Microsoft, LowLevelKeyboardProc: https://learn.microsoft.com/en-us/windows/win32/winmsg/lowlevelkeyboardproc
- Microsoft, SetWindowsHookExA: https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowshookexa
- Microsoft support blog, Global hooks getting lost on Windows 7: https://learn.microsoft.com/it-it/archive/blogs/alejacma/global-hooks-getting-lost-on-windows-7
- Microsoft, About Raw Input: https://learn.microsoft.com/en-us/windows/win32/inputdev/about-raw-input
- Microsoft, RAWINPUTDEVICE: https://learn.microsoft.com/windows/win32/api/winuser/ns-winuser-rawinputdevice
- Microsoft, RegisterHotKey: https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerhotkey

## 7. Review notes

An independent reviewer (a separate agent that read this draft and checked it against `include\PcChordRouter.h`, `include\ChordEngine.h` and `tools\leia_app_win.cpp`) raised 18 points on 2026-11-27. Every one was accepted except where noted.

| # | Severity | Point | What changed |
|---|---|---|---|
| 1 | High | "Only one router change" and "closeInput keeps PC chords" were false: `closeInput()` calls `router.stop()` and `releaseRawHeld()`, and `consume()` has no source argument. | 4.7 now lists a source argument, per-source `rawHeld`, and a "release one source" call used by `closeInput`. |
| 2 | High | A holder count can stick above zero after a duplicate note-on; a second-source press replays the chord, trail and latch release. | Two bits per key instead of a count; panic, `stop()` and bypass clear them; a second press does nothing (4.7). |
| 3 | High | Key-ups with Alt held arrive as `WM_SYSKEYUP`; the "swallowed down means swallowed up" rule must outrank every other condition. | Rule (2) and (3) in 3 (c); ordered decision list in 4.4; tests added. |
| 4 | High | `GetLastInputInfo` watchdog fires on mouse movement and whenever the hook is legitimately not called. | Replaced by a raw-input witness while the target is in front; releases held notes when the hook is lost (4.4). |
| 5 | High | Lock screen, Ctrl+Alt+Del, user switching, remote-desktop disconnect and sleep could leave stuck chords. | Session notifications and suspend handling: release all and disarm (3 c, 4.4, 4.6, tests). |
| 6 | Medium | Foreground event can lag behind Alt-Tab. | `GetForegroundWindow()` per key with a per-window cache; the event is only a hint (4.4). |
| 7 | Medium | Targeting all of renoise.exe would turn letters typed in Renoise's dialogs and plugin editors into chords. | Target is Renoise's main window only (4.4, tests). |
| 8 | Medium | `/` and numpad `/` share a scan code; numpad `/` is Renoise's octave key. | Map by scan code plus extended flag; Pause by virtual-key code (3 c, tests). |
| 9 | Medium | Need the played note per held key, and two sets with different lifetimes. | 4.6 rewritten with "notes sounding" and "key-downs swallowed"; tests added. |
| 10 | Medium | 250 ms heartbeat would flip keys between swallowed and passed while the window thread is legitimately busy; hook thread priority unstated. | Heartbeat removed; hook thread owns its state at raised priority; Leia opts out of background throttling (4.4). |
| 11 | Medium | Missed: the pad could send MIDI-mapped transport/edit-mode messages to Renoise. | Added under (e) and as Q7. |
| 12 | Medium | In Leia's main window, letters also reach the preset-name field via `WM_CHAR`; Alt+letter beeps. | 4.1 Step 1: suppress `WM_CHAR` for mapped keys, handle `WM_SYSKEYDOWN`. |
| 13 | Low | Remote-desktop input is generally not flagged as injected. | Claim removed (3 c). |
| 14 | Low | Say how modifiers are read; AltGr sends a fake left Ctrl. | `GetAsyncKeyState` named (4.4); AltGr note added (3 c). |
| 15 | Low | Ctrl+Alt equals AltGr on European layouts; many laptops lack Pause. | Q3 options changed (Scroll Lock default); `keyspanic2=` added (4.2, 4.8). |
| 16 | Low | Badge could steal focus. | `WS_EX_NOACTIVATE` plus `WS_EX_TRANSPARENT` (4.1). |
| 17 | Low | The "cannot turn off" claim rests on one 2024 forum post; also warn against debugger breaks with the hook installed. | Stage 5 test list re-checks both on the user's Renoise version; developer warning in 4.4. Section 2 kept as is, since the source is the Renoise developer. |
| 18 | Low | Three indicators for one state; heartbeat plus watchdog over-engineered. | Status line dropped (tray icon plus badge); heartbeat and `GetLastInputInfo` watchdog removed (4.1, 4.4). |
