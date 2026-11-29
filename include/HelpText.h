// HelpText.h - the text of MENU > HELP, the one source for the help window (PopupMenuGui.h helpPopup).
// docs\PC_CHORDS_GUIDE.md says the same things at more length; change both together.
//
// Each section is written in sentence case and drawn in capitals, except words written like chord names
// (Am7, Dm7), which keep their case (capsKeepChords). Text inside braces is drawn exactly as written,
// without the braces: Roman numerals such as {ii} and {vi} need their small letters.
// Lines are separated by '\n'. A line starting "# " is a sub-heading (dim, with a rule), a line starting
// "- " is a bullet (wrapped lines hang under its text), and an empty line is an empty row.
// No program names apart from loopMIDI, the free virtual cable this guide recommends, and the MPK225.
#pragma once

namespace leiahelp {

struct HelpSection {
    const char* title;  // in capitals: the section list and the help window's title row
    const char* text;
};

enum HelpId : int { H_START, H_CONNECT, H_MODES, H_PRESETS, H_KEYS, H_SKETCH, H_PAD, H_PEDALS, H_TRAY, H_MESSAGES, H_COUNT };

inline constexpr HelpSection kHelpSections[H_COUNT] = {
    {"START HERE",
     "Leia turns each key of your MIDI keyboard into a chord and sends the chords on to your music program. "
     "It only reads the keyboard and never sends anything back to it.\n"
     "# Three steps\n"
     "- Make a virtual MIDI cable, so Leia has somewhere to send to. CONNECT TO A MUSIC PROGRAM says how.\n"
     "- Pick your keyboard in KEYBOARD IN and the cable in SEND TO. The status line shows a tick when both work.\n"
     "- In your music program, choose the cable as the MIDI input and untick the keyboard itself.\n"
     "# Then play\n"
     "- Pick a MODE: SMART plays chords that fit the key and scale, FREE plays one chord shape on every key, "
     "OFF passes every key through unchanged.\n"
     "- Set KEY and SCALE, then play. The display shows the chord and the notes sent.\n"
     "- No MIDI keyboard at hand? MENU > TOOLS > PLAY PAD plays from the PC keyboard.\n"
     "# Finding your way\n"
     "- Tab and Shift+Tab move through the controls, the arrow keys move to the nearest one, and Enter or "
     "Space presses it.\n"
     "- The line at the bottom says what the control under the mouse, or the one with the focus, does.\n"
     "- A grey control cannot be used yet. The bottom line says why, for example PLAY A CHORD FIRST, or "
     "SMART MODE ONLY for a control of the other mode.\n"
     "- A click on the status line opens this help at the part that matters."},

    {"CONNECT TO A MUSIC PROGRAM",
     "Leia sends its chords to a virtual MIDI cable: a MIDI port inside the PC that one program writes to and "
     "another reads from. Your music program reads the cable instead of the keyboard.\n"
     "# Make the cable with loopMIDI (free)\n"
     "- Download loopMIDI from its maker, Tobias Erichsen: {tobias-erichsen.de/software/loopmidi.html}\n"
     "- Run the installer and follow its steps. It installs a small driver.\n"
     "- Open loopMIDI. Type a name in the box under the port list, or keep the name it offers, loopMIDI Port.\n"
     "- Press the + button. The port appears in the list.\n"
     "- Leave loopMIDI running: the port is there only while it runs. In loopMIDI's tray menu you can set it "
     "to start with Windows.\n"
     "# Connect Leia\n"
     "- SEND TO: pick the cable. Until you pick one, Leia uses the Leia port when it is installed, otherwise "
     "loopMIDI Port. A port you pick yourself always wins and is remembered.\n"
     "- KEYBOARD IN: pick your keyboard. Until you pick one, Leia takes the first keyboard it finds and "
     "shows (AUTO) after its name. NONE (PLAY PAD ONLY) is for a PC with no MIDI keyboard.\n"
     "- NEVER SEND TO THE INPUT KEYBOARD, ticked at first, refuses any output named like the keyboard, so "
     "chords never go back into it.\n"
     "# Connect the music program\n"
     "- In the music program's MIDI settings, choose the cable (for example loopMIDI Port) as a MIDI input.\n"
     "- Untick the keyboard itself as an input there, and as a clock source. Windows lets only one program "
     "at a time open a MIDI keyboard, and Leia has it.\n"
     "- Your music program may warn that the keyboard cannot be opened. That is expected, because Leia has "
     "it. If Leia does not connect within a few seconds, restart the music program.\n"
     "- When all is well the status line says RUNNING, then your keyboard, CHORDS and the cable.\n"
     "# When the keyboard is busy\n"
     "- KEYBOARD IN IN USE means another program opened the keyboard first. Untick it as a MIDI input in "
     "that program. Leia tries again every two seconds and connects by itself.\n"
     "- Clock, start and stop, the pitch and mod wheels, the sustain pedal and other knobs pass through "
     "unchanged, so the music program still gets them."},

    {"MODES AND MUSIC",
     "# Mode\n"
     "- OFF: every key and control passes through unchanged.\n"
     "- SMART: each key plays a chord that belongs to the key and scale.\n"
     "- FREE: every key plays the same chord shape, built on its own note.\n"
     "# Key and scale\n"
     "- KEY is the home note; SCALE is the scale the SMART chords come from.\n"
     "- The 12 note tiles show what every note plays now. Grey tiles are notes outside the scale.\n"
     "- The Roman numeral names a chord by the step of the scale it starts on: {I} is the home chord, {V} "
     "the chord on the fifth step. Capitals are major chords, small letters minor ({ii}, {vi}), and a small "
     "circle means diminished.\n"
     "# The chord list\n"
     "- Click a tile, or play a key, and the list shows every chord that note can play: MAIN (built on the "
     "note), BASS (other chords with that note at the bottom), SPICE (borrowed, leading and passing chords) "
     "and OTHER (outside the key, only with RANGE set to ANYTHING).\n"
     "- Click a row to make it that note's chord. RESET NOTE and RESET ALL go back to the defaults.\n"
     "# Sound\n"
     "- VOICING (VOICE in its box) spreads the notes: close, open, wide, smooth (moves as little as "
     "possible), drop-2, or rootless (leaves the root to a bass player or to BASS).\n"
     "- KEYS: ALL KEYS lets every key play its own note; WHITE = SCALE makes the white keys play the scale.\n"
     "- BASS adds the lowest note again an octave lower. LATCH keeps a chord sounding until the next one. "
     "STRUM plays the notes one after another, low to high.\n"
     "# SMART only\n"
     "- COLOUR: triads, 7ths, 9ths or lush. RANGE: in key, in key with spice, or anything.\n"
     "- LEAD TO aims the lists at one chord of the key: every note that can lead into it gets chords that "
     "move into it.\n"
     "# FREE only\n"
     "- FAMILY picks the kind of chord shape. SNAP TO KEY moves notes outside the key onto the nearest key "
     "note first."},

    {"PRESETS",
     "Each key plays a chord: choose it, or pin it to freeze the notes. The sketch collects chords in order. "
     "A preset keeps the key, scale and sound under a name, one per song.\n"
     "# The preset panel\n"
     "- PRESET in the title bar, followed by the preset's name, opens the panel.\n"
     "- At the top: NAME, SAVE PRESET, UNDO PRESET LOAD and DELETE PRESET.\n"
     "- At the left, GROUPS: USER for your own presets, then the built-in groups. At the right, the chosen "
     "group's presets.\n"
     "- The chosen group is filled and joined to its list, like a tab. Each kind of preset (MAJOR, DORIAN, "
     "LEAD-INS ...) has a filled heading, its presets indented under it; the keys step over the headings. A "
     "lamp marks the loaded preset and its group.\n"
     "- A click on a preset loads it and the panel stays open, so you can try one after another. Enter loads "
     "it and closes the panel. Esc, or a click outside, closes it.\n"
     "# Save, name, undo, delete\n"
     "- Click NAME, type a name, then press SAVE PRESET or Enter. Choose WITH KEY (it always plays in the key "
     "it was saved in) or WITHOUT KEY (it plays in whatever KEY is set when you load it).\n"
     "- When the name is already saved, the button reads REPLACE PRESET, then CONFIRM REPLACE.\n"
     "- UNDO PRESET LOAD, right after a load, puts back the chords from before it, until you change a "
     "setting.\n"
     "- DELETE PRESET deletes the lit preset of your own once you press CONFIRM DELETE. Anything else, or "
     "Esc, keeps it.\n"
     "# What a preset brings back\n"
     "- The key (unless it was saved without), scale, SMART or FREE, colour, range, voicing, LEAD TO, "
     "family and shape, KEYS, BASS, LATCH, STRUM, and the chord chosen for every note.\n"
     "# What it leaves alone\n"
     "- The pins, the sketch, the learned pedals and knobs, the MIDI ports and channels, OFF, the theme and "
     "the size. Loading a preset ends every sounding note first.\n"
     "# Pins\n"
     "- A pin keeps one chord on one exact key, whatever you change later. Pins are kept in the settings "
     "file, not in presets.\n"
     "- Press PIN LAST, or click a chord in LAST PLAYED, to pin it to the key it was played on.\n"
     "- A pin mark on a tile means the key you last played on that note is pinned. That exact key, not "
     "every octave of the note: the bottom line names the pinned keys.\n"
     "- UNDO PIN undoes the last pin change. UNPIN ALL, then CONFIRM UNPIN, unpins every key."},

    {"PC KEYBOARD KEYS",
     "# In the window\n"
     "- Tab and Shift+Tab: the next and the previous control. The arrow keys: the nearest control that way.\n"
     "- Enter or Space presses the control with the focus. Up and Down move inside the chord list.\n"
     "- Esc cancels a CONFIRM, a LEARN, or the typing of a preset name.\n"
     "# Sketch keys\n"
     "- 1 to 8, on the number row or the number pad: hold to play the eight sketch chords in view.\n"
     "- Insert or Ctrl+Enter: ADD TO SKETCH, wherever the focus is. Insert is also a screen reader key, so "
     "Ctrl+Enter does the same.\n"
     "- Ctrl+Z and Ctrl+Y: UNDO SKETCH and REDO SKETCH. They work everywhere except while you type a preset "
     "NAME.\n"
     "- Delete removes the sketch chord with the focus. Ctrl+Left and Ctrl+Right move it one place.\n"
     "- Shift+F10 or the menu key opens the menu of the sketch chord with the focus.\n"
     "# In menus and lists\n"
     "- The arrow keys move, Page Up, Page Down, Home and End jump, a typed letter goes to the next row "
     "starting with it, Enter or Space picks, and Esc closes.\n"
     "- In this help: Up and Down pick a part, Page Up, Page Down, Home, End and the mouse wheel scroll the "
     "text, Esc closes.\n"
     "# From any window\n"
     "- F9 flips the play pad's KEYS switch. MENU > TOOLS > SWITCH KEY picks another key, or none."},

    {"SKETCH",
     "The sketch collects chords: what you add, in order. You play the timing. It holds up to 9999 chords "
     "and is kept in the settings file; presets never change it.\n"
     "# Fill it\n"
     "- Play a chord, then press ADD TO SKETCH, Insert or Ctrl+Enter. It adds exactly the notes you played, "
     "under the name the window showed.\n"
     "- The SKETCH button says where the sketch stands, for example SKETCH 3/11. Click it to show or hide "
     "the cells; keys 1 to 8 still play while they are hidden.\n"
     "# Play it\n"
     "- Hold a cell, or one of the keys 1 to 8, to sound its chord. It stops when you let go.\n"
     "- PLAY NEXT and PLAY PREVIOUS play the chord after or before the current one while you hold them. "
     "At the ends they go round from the last chord to the first, unless you untick MENU > SKETCH > WRAP "
     "AT THE ENDS.\n"
     "- PAGE < and PAGE > turn the page of eight.\n"
     "# Change it\n"
     "- Right-click a cell for INSERT LAST PLAYED HERE, REPLACE WITH LAST PLAYED, MOVE LEFT, MOVE RIGHT and "
     "REMOVE FROM SKETCH.\n"
     "- UNDO SKETCH and REDO SKETCH step back and forward through every change, so nothing asks first. "
     "MENU > SKETCH > CLEAR SKETCH empties it; UNDO SKETCH brings it back.\n"
     "# FITS NEXT\n"
     "- Five chords of the key and scale that fit after the last chord you played or chose. Each shows its "
     "name first, then its Roman numeral, for example Dm7 {ii}.\n"
     "- Hold one to hear it. It goes into the sketch only when you play it and press ADD TO SKETCH.\n"
     "- Before you play anything the row says PLAY A CHORD TO SEE FITS NEXT.\n"
     "# LAST PLAYED\n"
     "- The row under the buttons shows your last five chords, newest on the left. Click one to pin it to its "
     "key; nothing plays.\n"
     "# Export\n"
     "- MENU > SKETCH > EXPORT SKETCH .MID writes a MIDI file to drag into your music program; EXPORT "
     "SKETCH SHEET writes a text chord sheet. Set TEMPO, STEP and MIDI CHANNEL, then press SAVE AS."},

    {"PLAY PAD",
     "The play pad plays notes from the PC keyboard into Leia, as MIDI keys would, with the same mode, chords "
     "and pins. Open it with MENU > TOOLS > PLAY PAD or with F9.\n"
     "# The taken keys\n"
     "- Lower row, Z X C V B N M , . / : white keys from C. The row above it, S D G H J L ; : the black "
     "keys.\n"
     "- Upper row, Q W E R T Y U I O P [ ] : white keys an octave higher. The number row, 2 3 5 6 7 9 0 = : "
     "its black keys.\n"
     "- The keys go by position, so any keyboard language works. The pad shows the letters of your own "
     "layout and where each row starts.\n"
     "- Number pad - and + move both rows an octave; / and * change the velocity. Shift plays a key at the "
     "accent velocity. Pause or Escape ends all notes.\n"
     "# The KEYS switch\n"
     "- PAD IN FRONT, how the pad starts: the keys play only while the pad is the window in front, so typing "
     "in other programs is never affected.\n"
     "- ALL WINDOWS: the two note rows and number pad - and + play in every window, so your music program "
     "can stay in front. They do not type there while it is on; every other key, and every Ctrl, Alt or "
     "Windows shortcut, works as usual.\n"
     "- F9 flips the switch from any window. A click on the switch, or the tray menu, flips it too.\n"
     "- Switching it off ends every note. So do closing the pad, locking the PC and sleep, so nothing is left "
     "hanging.\n"
     "- A program run as administrator does not pass its keys to Leia: in that window the note rows type as "
     "usual.\n"
     "- Your music program must keep recording MIDI while another window is in front."},

    {"PEDALS AND KNOBS",
     "Your music program gets every knob, pedal and button until you teach one to Leia here. The one "
     "exception: on an MPK225, CHORD SELECT takes the K5 knob the first time you turn it.\n"
     "# Teach a control\n"
     "- MENU > PEDALS AND KNOBS > CONTROL: pick the job.\n"
     "- Press LEARN (it reads CANCEL while it waits), then move the knob or press the pedal. SET TO shows "
     "the control that does the job now.\n"
     "- CLEAR forgets it, and the control reaches your music program again.\n"
     "# The jobs\n"
     "- CHORD SELECT steps the chord of the note played last through its list. Any knob, slider, wheel or "
     "pedal can do it.\n"
     "- PIN LAST, UNDO PIN, ADD TO SKETCH, PLAY NEXT, PLAY PREVIOUS, PAGE < and PAGE >: a press does what the "
     "button of the same name does. A pedal, a button, a key or a pad can do it.\n"
     "- A learned control no longer reaches your music program, except in OFF, where everything passes.\n"
     "- Learned controls are kept in the settings file, never in presets."},

    {"TRAY ICON",
     "The tray icon shows the mode by its shape: a chord with a sparkle for SMART, the plain chord for FREE, "
     "one note for OFF. A coloured corner means the play pad's keys play in all windows.\n"
     "- A left click shows or hides the window.\n"
     "- A right click opens the tray menu: MODE, KEY, SCALE, MIDDLE C NAME, PLAY PAD, KEYS: ALL WINDOWS, ALL "
     "NOTES OFF, SHOW WINDOW, HELP and QUIT.\n"
     "- MIDDLE C NAME (C3, C4 or C5) changes only the note names shown, never the notes sent.\n"
     "- Minimise keeps the chords running in the tray. X quits, unless MENU > APP > X HIDES TO TRAY is "
     "ticked."},

    {"MESSAGES",
     "The status line under KEYBOARD IN and SEND TO says what Leia is doing, after a tick when all is well or a "
     "red cross when it needs you. A click on it opens this help. When there is more than one problem, the others follow "
     "after ALSO.\n"
     "# All is well\n"
     "- RUNNING: your keyboard, CHORDS, then the output. Use that output as the MIDI input in your music "
     "program.\n"
     "# KEYBOARD IN\n"
     "- MISSING: the keyboard is not plugged in or not found. Plug it in, and Leia connects by itself; or "
     "pick another, or NONE (PLAY PAD ONLY).\n"
     "- IN USE: another program has the keyboard open. Untick it there as a MIDI input.\n"
     "- REFUSED: Windows would not open the keyboard. Unplug it and plug it in again.\n"
     "# SEND TO\n"
     "- NO OUTPUT: the cable is not there. Make one (CONNECT TO A MUSIC PROGRAM), start loopMIDI if it is "
     "closed, or pick another output in SEND TO.\n"
     "- IN USE: another program has the output open. Close it there, or pick another.\n"
     "- REFUSED, IS THE INPUT KEYBOARD: the output is your keyboard itself. Pick the cable instead.\n"
     "- REFUSED, COULD NOT BE OPENED: pick another output.\n"
     "- LOST: the output stopped working. Leia reconnects by itself.\n"
     "# Other\n"
     "- TOO BIG FOR THIS SCREEN: pick a smaller size in MENU > VIEW.\n"
     "- Notes stuck: press ALL NOTES OFF. It ends every note and the sustain pedal on all 16 channels."},
};

}  // namespace leiahelp
