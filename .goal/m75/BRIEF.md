# M75 research brief (read-only, 2026-11-29)

Leia is a small Windows tray app (C++, no dependencies) that turns single keys (from an Akai MPK225 keyboard or the PC keyboard) into chords and sends plain MIDI notes to a virtual MIDI cable (loopMIDI) that a music program (DAW) or a soft synth reads. It has a built-in PRESET library (groups such as Major, Minor, modes, jazz, world scales; each preset = a scale/mode plus chord voicings), a sketch/chord memory, a play pad, and LEARN for knobs and pedals. The user will soon share it with a music community.

The user asked (their words): "are there any more presets / scales you could suggest? ... would it make sense including microtonal stuff? ... there is a common microtonal platform called MTS or something ... should we link to that? does it make any sense including scala and .tun files? adversarial review about practicality, feasibility, etc. also important to know whether or not a DAW / midi output would even take the microtuned output. can microtuning even be applied to a midi file? ... besides microtuning, please consider if there are any more scales or progressions that could be included. the more beautiful the better. we have to cover the bread and butter basics and then add our own flavour. it would also be cool to allow users to load in presets, although im not sure what that would be look like - a plain txt file? game some ideas out ... once i share this with community, people will no doubt ask for new features, so im trying to anticipate what some of those might be"

Read first (project, read only):
- D:\000 software projects\MPK225 OpenKlave\docs\PRESET_LIBRARY.md (what is in the library now, and sources)
- D:\000 software projects\MPK225 OpenKlave\include\BuiltinPresets.h (the actual presets; skim)
- D:\000 software projects\MPK225 OpenKlave\docs\CHORDS_FEATURE_REVIEW_2026-11-21.md section 4 (an earlier "no" on .scl/.tun, MTS SysEx and MPE; it assumed the user's DAW is Renoise; you may disagree, with reasons)
- D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_GUIDE.md (what Leia does, for users)
- TECH-WIKI: D:\000 software projects\TECH-WIKI\INDEX.md and USER_RESEARCH_PROFILE.md (skim for MIDI notes)

Rules: read only. Do not edit, build, run or launch anything in the project. Never open the research\ folder. Web search and web pages are allowed; cite sources (URL) for every factual claim about a product, standard or program. Plain words, no marketing. Be adversarial: say what is impractical, costly, or not worth it, and why.

Return at most 450 words, in the shape your task asks for.
