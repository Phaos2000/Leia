#pragma once
#include "HelpText.h"

namespace leia::plugin {
inline constexpr leiahelp::HelpSection pluginHelp[leiahelp::H_COUNT]={
    {"Start here",
     "Leia turns each MIDI note into a chord. Select SMART, FREE, OFF or SKETCH in the main window.\n"
     "Route a MIDI track or your keyboard to Leia, then route Leia's MIDI output to a software instrument. "
     "Play a note and check the pitches under SENT.\n"
     "The host controls MIDI ports and project playback. Leia saves the selected chord setup, pins and sketch with the project."},
    {"Host MIDI routing",
     "Leia sends MIDI notes, not audio. Route your keyboard or MIDI clip into Leia, then send Leia's output to a sound-producing instrument. Use only this route, not a second direct keyboard connection.\n"
     "REAPER: put Leia before the synth in the FX chain. Live: on the synth track select Leia's track and plugin in MIDI From; set Monitor In. Renoise: use the Plugin tab's MIDI Routing to an instrument below Leia. FL Studio: match Leia's wrapper Output port to the synth's Input port.\n"
     "Cubase and Studio One: on the synth track choose Leia's MIDI output as input if available and enable Monitor. Bitwig: put Leia before the synth in one device chain. Logic: use the experimental AU MIDI FX slot above the synth. Pro Tools: no native AAX build. These are documented host routes, not all tested with Leia. See plugin/DAW_MIDI_ROUTING.md for steps and test status.\n"
     "Test one C in FREE major: hear a chord; release it. Switch CHORDS ON/OFF off and play C again: hear one note. Use PANIC if a note sticks."},
    {"Tempo and STRUM",
     "STRUM plays a chord one note at a time. Pick LENGTH, DIRECTION and RATE. "
     "With SYNC TO TEMPO on, RATE is a note value at the host's tempo. With it off, use VELOCITY or a fixed interval.\n"
     "LATCH keeps a chord held until the next chord. PANIC releases Leia's notes. Assign PIN LAST, UNDO PIN, ADD TO SKETCH, UNDO SKETCH, REDO SKETCH and PANIC trigger parameters in your host. Values rising to 1 fire once; return to 0 before triggering again. PAGE LEFT and PAGE RIGHT step without wrapping. PLAY PREVIOUS and PLAY NEXT sound the selected sketch item while held; release by returning to 0."},
    leiahelp::kHelpSections[leiahelp::H_MODES],
    {"Presets",
     "Open PRESET and select a group. Click a name to load and browse, or press Enter to load and close. "
     "Scroll over PRESET to step through the library. Scroll over a closed selector to change it.\n"
     "Preset browsing keeps KEYS, SNAP TO KEY, BASS, LATCH, HUMANIZE, STRUM, LENGTH, DIRECTION, RATE and SYNC TO TEMPO as set.\n"
     "Type a NAME and save with or without the KEY. USER presets live in the DAW project. "
     "Use COPY TEXT and PASTE TEXT to share with another project or with standalone Leia.\n"
     "INIT PRESET resets the chord settings. UNDO PRESET LOAD returns to the setup before browsing or initializing."},
    {"Keyboard navigation",
     "Tab and Shift+Tab move between controls. Arrows move focus or browse a list. Enter or Space activates the focused control.\n"
     "Press 1 through 8 to audition the sketch cells on this page. Insert or Ctrl+Enter stores a chord. "
     "Ctrl+Z and Ctrl+Y undo and redo sketch edits. The host must route these keys to the editor."},
    {"Sketch and TRY NEXT",
     "Play a chord, then choose ADD TO SKETCH. Hold a cell or a TRY NEXT suggestion to hear it. Right-click a suggestion and choose ADD TO SKETCH. "
     "Use PLAY PREVIOUS and PLAY NEXT to step through the sketch.\n"
     "Drag a chord to a sketch slot to insert it. Drag a saved chord to reorder it or drag it out of the sketch to remove it. "
     "Right-click a saved cell for edit commands. UNDO SKETCH can restore a removed item.\n"
     "Enable SKETCH and play the indicated white keys to use the visible page as a chord map."},
    {"Playing notes",
     "A host MIDI item, a MIDI keyboard, or the host's computer-keyboard input can supply notes to Leia. "
     "For the saved sketch, press a cell using the mouse or the editor's 1 through 8 shortcuts."},
    {"MIDI CC",
     "Map any MIDI CC to CHORDS ON/OFF (trigger) using the host's MIDI learn or automation system. Each press toggles chord generation. Map Bypass for absolute on/off control. F10 toggles chords when the Leia editor receives the key. "
     "Sustain, modulation, pitch bend and channel pressure depend on the host's VST3 MIDI routing."},
    {"Editor",
     "MENU changes the theme and zoom. Clicking the Leia logo also changes the theme. "
     "The editor's theme and selected zoom are saved with the project."},
    {"Status and recovery",
     "Check the last played chord and sent notes in the editor. "
     "If any notes remain held, use PANIC or stop the host transport and check MIDI routing."}
};
}
