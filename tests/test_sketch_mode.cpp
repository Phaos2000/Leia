#include "PcChordRouter.h"
#include "ChordPresets.h"
#include "ChordsGui.h"
#include <cstdio>
#include <vector>
#include <algorithm>

using namespace chordsgui;
static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
struct Sink {
    std::vector<uint32_t> messages;
    int sounding[16][128]{};
    void operator()(uint32_t m) {
        messages.push_back(m);
        unsigned status = m & 255u, type = status & 240u, ch = status & 15u;
        unsigned n = (m >> 8) & 127u, v = (m >> 16) & 127u;
        if (type == 0x90 && v) { CHECK(sounding[ch][n] == 0); ++sounding[ch][n]; }
        else if (type == 0x80 || (type == 0x90 && !v)) { CHECK(sounding[ch][n] == 1); --sounding[ch][n]; }
        else if (type == 0xB0 && (n == 120 || n == 123))
            for (auto& s : sounding[ch]) s = 0;
    }
    bool allOff() const {
        for (auto& ch : sounding) for (int n : ch) if (n) return false;
        return true;
    }
    unsigned count(uint32_t m) const { return static_cast<unsigned>(std::count(messages.begin(), messages.end(), m)); }
};
static MemoryItem item(std::initializer_list<uint8_t> p, const char* name) {
    uint8_t n[6]{}, v[6]{}, count = 0;
    for (uint8_t pitch : p) { n[count] = pitch; v[count++] = 80; }
    return makeMemoryItem(n, v, count, name);
}
int main() {
    ChordRouter r; applyAppDefaults(r);
    r.mode = ChordPlayMode::Sketch;
    r.bypass = false;
    r.inputChannel = 2; r.sendChannel = 5;
    ChordMemory m;
    Sink sink;
    uint64_t now = 0;
    auto midi = [&](int n, bool on, int ch = 2, int velocity = 100) {
        r.consume(pack(static_cast<uint8_t>((on ? 0x90 : 0x80) | ch), static_cast<uint8_t>(n),
                       static_cast<uint8_t>(on ? velocity : 0)), ++now, sink, KeySource::Midi, &m);
    };
    auto pc = [&](int n, bool on) {
        r.consume(pack(static_cast<uint8_t>((on ? 0x90 : 0x80) | r.keysChannel()), static_cast<uint8_t>(n),
                       static_cast<uint8_t>(on ? 100 : 0)), ++now, sink, KeySource::Pc, &m);
    };
    auto cc = [&](int n, int v, int ch = 2) {
        r.consume(pack(static_cast<uint8_t>(0xB0 | ch), static_cast<uint8_t>(n), static_cast<uint8_t>(v)), ++now, sink, KeySource::Midi, &m);
    };
    unsigned starts = 0;
    for (unsigned start : ChordRouter::sketchStarts()) {
        ++starts;
        r.sketchStart = start; int cells = 0;
        for (unsigned n = 0; n < 128; ++n) {
            int c = r.sketchCell(n);
            if (c >= 0) { CHECK(c == cells); ++cells; }
        }
        CHECK(cells == 8 && r.sketchCell(start) == 0 && r.sketchCell(start + 12) == 7);
    }
    CHECK(starts == 68);
    r.sketchStart = 60;
    midi(60, true); midi(60, false);
    CHECK(sink.messages.empty() && !r.latestSketchHold());
    const auto a = item({67,60,64}, "C"), b = item({64,67,71}, "Em"), end = item({72}, "HIGH");
    CHECK(m.store(a) == 0 && m.store(b) == 1);
    for (int i = 2; i < 7; ++i) CHECK(m.store(item({static_cast<uint8_t>(80+i)}, "MID")) == i);
    CHECK(m.store(end) == 7);
    CHECK(m.store(item({45,49,52}, "A")) == 8);
    CHECK(m.page() == 0);
    r.bassNote = r.latch = r.strum = r.humanize = true;
    midi(59,true); midi(59,false); midi(61,true); midi(61,false); midi(74,true); midi(74,false);
    CHECK(sink.messages.empty());
    const uint8_t pn[] = {1,2,3};
    r.pins.set(60,pn,3,"PIN");
    midi(60,true);
    CHECK(sink.sounding[5][60] && sink.sounding[5][64] && sink.sounding[5][67]);
    CHECK(!sink.sounding[5][1] && !r.needsTick() && m.cursor()==0);
    CHECK(r.latestSketchHold() && r.latestSketchHold()->item==a);
    midi(62,true);
    CHECK(m.cursor()==1 && sink.sounding[5][71] && r.engine.noteReferences(64)==2);
    midi(60,false);
    CHECK(!sink.sounding[5][60] && sink.sounding[5][64] && sink.sounding[5][67]);
    CHECK(r.latestSketchHold() && r.latestSketchHold()->item==b);
    midi(62,false);
    CHECK(sink.allOff() && !r.latestSketchHold());
    midi(60,true); midi(72,true);
    CHECK(sink.sounding[5][60] && sink.sounding[5][72] && m.cursor()==7);
    midi(72,false); CHECK(!sink.sounding[5][72] && sink.sounding[5][60]);
    // Changing page, reordering, deleting and undoing do not change the held voicing.
    CHECK(m.pageRight());
    midi(62,true); midi(62,false);  // empty on second page
    CHECK(m.cursor()==7 && r.latestSketchHold() && r.latestSketchHold()->item==a);
    CHECK(m.remove(0)); CHECK(m.undo()); CHECK(m.move(0,2)); CHECK(m.undo());
    midi(60,false); CHECK(sink.allOff());
    CHECK(m.setPage(1)); midi(60,true);
    CHECK(sink.sounding[5][45] && m.cursor()==8);
    CHECK(m.setPage(0)); midi(60,false); CHECK(sink.allOff());
    // Other channels pass raw; shared output pitches with the audition voice remain owned.
    midi(60,true,5); midi(60,true);
    CHECK(sink.sounding[5][60] && r.engine.isHeld(60));
    midi(60,false); CHECK(sink.sounding[5][60]); midi(60,false,5); CHECK(sink.allOff());
    r.auditionOn(a,sink); midi(60,true); r.auditionOff(sink);
    CHECK(sink.sounding[5][60]); midi(60,false); CHECK(sink.allOff());
    // Shared PC and MIDI trigger, plus ANY across two channels.
    midi(60,true); pc(60,true); midi(60,false);
    CHECK(sink.sounding[5][60]); pc(60,false); CHECK(sink.allOff());
    r.setChannels(16,5,sink);
    midi(60,true,1); midi(60,true,3); midi(60,false,1);
    CHECK(sink.sounding[5][60]); midi(60,false,3); CHECK(sink.allOff());
    cc(64,127,1); cc(64,127,3); CHECK(sink.count(pack(0xB5,64,127))==1);
    cc(64,0,1); CHECK(sink.count(pack(0xB5,64,0))==0);
    cc(64,0,3); CHECK(sink.count(pack(0xB5,64,0))==1);
    midi(60,true,1); cc(64,127,1);
    r.releaseSource(KeySource::Midi,++now,sink);
    CHECK(sink.allOff() && !r.latestSketchHold() && !r.sketchSustain);
    // Keep original key-up ownership after assigning a different range.
    midi(60,true,1); r.setSketchStart(62,sink);
    midi(60,false,1); CHECK(sink.allOff() && r.sketchCell(62)==0 && r.sketchCell(74)==7);
    midi(62,true,1); CHECK(sink.sounding[5][60]);
    r.stop(sink); CHECK(sink.allOff() && !r.latestSketchHold());
    midi(62,false,1); CHECK(sink.allOff());
    // Panic clears all notes and trigger states. Stale releases send nothing.
    midi(62,true,1); r.panic(sink); CHECK(sink.allOff() && !r.latestSketchHold());
    const size_t afterPanic = sink.messages.size();
    midi(62,false,1); CHECK(sink.messages.size()==afterPanic);
    // PIN actions must not erase or override sketch; the original pin works again in SMART.
    r.clearPins(); r.pinNewest(); r.undoNewest(); CHECK(r.pins.pinned(60));
    CHECK(m.setPage(0)); midi(62,true,1);
    View v; KnobLearn learn; fillFromRouter(v,r,0,learn); fillMemory(v,m,r);
    CHECK(v.mode==3 && v.sketchKeyRange=="D4-D5" && v.sketchSound=="C");
    CHECK(v.memOn[0] && !v.memOn[1] && !v.canKeep && !v.canUndo);
    auto cs=controls(v);
    CHECK(cs[C_SKETCH_MODE].on && cs[C_LAYOUT].enabled && cs[C_LAYOUT].label=="SKETCH KEYS");
    // Keep-chords: UNASSIGN ALL stays on in SKETCH while a key is assigned (C4 above).
    CHECK(!cs[C_KEEP].enabled && !cs[C_UNDO].enabled && cs[C_CLEAR_PINS].enabled);
    CHECK(choicesFor(C_LAYOUT,&r).size()==starts && currentChoice(C_LAYOUT,r)>=0);
    // Render actual router/list state in both themes at each native zoom.
    std::filesystem::create_directories("sketch-previews");
    v.input = "MPK225"; v.output = "loopMIDI Port"; v.inOk = v.outOk = v.statusOk = true;
    for (int z = 0; z < 3; ++z) {
        useMetrics(kZoomMetrics[z]);
        const auto modes = controls(v);
        for (int id = C_OFF; id <= C_SKETCH_MODE; ++id)
            CHECK(labelW(modes[id].label) + gM.modeLamp + gM.modeTextDx <= modes[id].r.w);
        for (bool light : {false,true}) {
            v.light=light;
            CHECK(writeViewPng("sketch-previews/active-"+std::to_string(z)+(light?"-light.png":"-dark.png"),v));
        }
    }
    r.stop(sink);
    fillFromRouter(v,r,0,learn); fillMemory(v,m,r);
    CHECK(v.sketchSound=="--" && !v.memOn[0]);
    for (int z=0; z<3; ++z) {
        useMetrics(kZoomMetrics[z]);
        for (bool light : {false,true}) {
            v.light=light;
            CHECK(writeViewPng("sketch-previews/idle-"+std::to_string(z)+(light?"-light.png":"-dark.png"),v));
        }
    }
    r.mode=ChordPlayMode::Smart;
    r.bassNote=r.latch=r.strum=r.humanize=false;
    midi(60,true,1); CHECK(sink.sounding[5][1] && sink.sounding[5][2] && sink.sounding[5][3]);
    midi(60,false,1); CHECK(sink.allOff());
    r.mode=ChordPlayMode::Sketch;
    ChordRouter copy;
    CHECK(loadIni(saveIni(r),copy)==0 && copy.mode==ChordPlayMode::Sketch && copy.sketchStart==62 && copy.pins.pinned(60));
    CHECK(!applySetting(copy,"sketchstart","61") && !applySetting(copy,"sketchstart","116") && copy.sketchStart==62);
    CHECK(presetText(r).find("mode=smart\n")!=std::string::npos && presetText(r).find("sketchstart=")==std::string::npos);
    CHECK(!failures);
    std::printf("SKETCH MODE: %s; %u valid starts, %zu MIDI messages captured (no physical MIDI)\n", failures?"FAIL":"PASS", starts, sink.messages.size());
    return failures ? 1 : 0;
}
