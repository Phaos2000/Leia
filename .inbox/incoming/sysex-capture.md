# sysex-capture (2026-11-21)

Done:
- Listen-only `--capture-sysex --input N [--out DIR]` in D:\000 software projects\MPK225 OpenKlave\tools\mpk225_live_chords_win.cpp. It opens one input and no output, joins WinMM long buffers into F0..F7 messages, and writes timestamped .syx files.
- Selftests 38-41 pass on MSVC.
- Committed b54b5dc on development/v0.2-chord-pipeline, together with tools\mpk2_preset_decode.js and a docs section. Not pushed.
- Exe copied to D:\000 software projects\MPK225 OpenKlave\local-test\MPK225-Live-Chords.exe.
- Not caused by this change: test_usb_reset_register and test_mpk225_full_path (smart) fail to build on MSVC /W4 /WX because of warnings in Mpk225UsbHardware.h and KeybedReferenceDecoder.h.
- The user's first "Send program" happened before any capture was running, so it was lost.

ASK (user): the capture is now listening on inputs 7 and 10, writing to D:\000 software projects\MPK225 OpenKlave\device-backup\in07 and \in10. On the keyboard: Global > SysEx > Send program > 25 > Enter. Never use "Send to Keyboard". Then say "sent".
Then: decode and diff against the factory Generic preset.

## Update 2026-11-21 02:15
- Capture works. On MIDIIN4 (input 10) the keyboard sent two dumps of 1,555 bytes each. Nothing arrived on input 7.
- The dumps were preset 1 "LiveLite" and preset 3 "Hybrid 3", not 25. Both are byte-identical to the v1.02 factory records.
- Byte 7 is not the preset number (LiveLite = 1, Hybrid 3 = 2). Labels now use the name. Committed b867b07, not pushed.
- Files: D:\000 software projects\MPK225 OpenKlave\device-backup\in10\
ASK (user): send preset 25 "Generic" again. In Send program, turn the data knob until the screen shows 25 / Generic, then press Enter once.

## Closed 2026-11-21 (user decision)
- User, verbatim: "my presets aremt improtant. just use the same pad ped thing i mentioned for the basic first preset. i can always do the rest. move onto the actually firmware. it needs to be tested and audited and we must make sure it will work"
- So there is no preset 25 capture. The ASK above is withdrawn.
- Requirement for the firmware's default (first) preset: pads dark (off colour = Off) at rest, white (on colour = Grey 0x10) when hit. All other preset settings can stay factory; the user will set the rest.
- Capture stopped. local-test\MPK225-Live-Chords.exe replaced with the b867b07 build (sha256 77fb7ed3...; selftest PASS).
- NEXT (parent): firmware phase. Test, audit and prove it will work before any flashing. Still: nothing flashed, no push, without the user's typed yes.
