// MPK225 Chords: a small Windows app that turns MPK225 keys into chords for Renoise.
//
// It reads the MPK225 MIDI input, plays SMART or FREE chords from the keys, passes
// everything else through unchanged (pads, knobs, wheels, sustain, transport, SysEx),
// and sends the result to a virtual MIDI port (loopMIDI). Renoise opens that port
// instead of the keyboard. No plugin is involved.
//
// Safety: the app never opens an output whose name contains "MPK225" and never sends
// anything to the keyboard. It only reads the keyboard's input.
//
// Build (MSVC):
//   cl /std:c++17 /EHsc /O2 /W4 /MT /Iinclude tools\mpk225_chords_app_win.cpp
//      /Fe:MPK225-Chords.exe /link /SUBSYSTEM:WINDOWS
// Libraries are pulled in with #pragma comment below.
// Options: --tray (start hidden in the tray), --ini PATH, --no-ini, --selftest [--snapshot FILE.png].
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <shlobj.h>
#include <dbt.h>
#include <objidl.h>
#include <gdiplus.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "PcChordRouter.h"
#include "ChordFunctionLabel.h"

#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "gdiplus.lib")

namespace {

using namespace mpk225;

// ---- text helpers ------------------------------------------------------------
std::wstring widen(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}
std::string narrow(const std::wstring& w) {
    if (w.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}

uint64_t nowMs() {
    static const LONGLONG freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart; }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return static_cast<uint64_t>(c.QuadPart * 1000 / freq);
}

// ---- display model (pure; checked by --selftest) -----------------------------
struct Tile {
    std::wstring note, chord, numeral;
    bool inScale = false, custom = false;
    bool operator==(const Tile& o) const {
        return note == o.note && chord == o.chord && numeral == o.numeral && inScale == o.inScale &&
               custom == o.custom;
    }
    bool operator!=(const Tile& o) const { return !(*this == o); }
};

struct Row {
    bool header = false;
    std::wstring name, numeral, purpose, tag;
    int value = -1;  // SMART: list index; FREE: family * 64 + shape; header: -1
    bool current = false;
};

std::string shortNumeral(const std::string& numeral) {
    const size_t comma = numeral.find(',');
    return comma == std::string::npos ? numeral : numeral.substr(0, comma);
}

// Chord that note `pc` plays in the current mode.
Tile computeTile(ChordRouter& r, uint8_t pc) {
    Tile t;
    const SmartChordSettings& s = r.map.settings();
    t.inScale = ((SmartChordMap::scaleMask(s) >> pc) & 1u) != 0;
    std::string note = kTonicNames[pc];
    char name[48] = "";
    if (r.mode == ChordPlayMode::Free) {
        const uint8_t root = static_cast<uint8_t>(r.freeKey(static_cast<uint8_t>(60u + pc)) % 12u);
        const ChordType type = ChordFamilies::shape(r.family, r.shape);
        formatChordName(name, sizeof(name), root, type, root);
        t.numeral = widen(function_detail::chordNumeral(s, root, type));
        if (root != pc) note += std::string(" > ") + kTonicNames[root];
    } else {
        SmartChordMap::Selection sel;
        if (r.map.select(pc, sel)) {
            formatChordName(name, sizeof(name), sel.chord.root, sel.chord.type, sel.chord.bass);
            t.numeral = widen(shortNumeral(describeFunction(s, sel.chord).numeral));
            t.custom = sel.custom;
            if (sel.key != pc) note += std::string(" > ") + kTonicNames[sel.key];
        } else {
            std::snprintf(name, sizeof(name), "-");
        }
    }
    t.note = widen(note);
    t.chord = widen(std::string(name) + (t.custom ? " *" : ""));
    return t;
}

// The list of chords note `pc` can play, grouped, with the one now playing marked.
std::vector<Row> computeRows(ChordRouter& r, uint8_t pc, std::wstring& title) {
    std::vector<Row> rows;
    const SmartChordSettings& s = r.map.settings();
    const std::string note = kTonicNames[pc];
    char name[48];
    if (r.mode == ChordPlayMode::Free) {
        const uint8_t root = static_cast<uint8_t>(r.freeKey(static_cast<uint8_t>(60u + pc)) % 12u);
        title = widen("FREE: every key plays the shape picked here, built on its own note (shown on " +
                      std::string(kTonicNames[root]) + "). Click a shape to use it.");
        for (unsigned f = 0; f < static_cast<unsigned>(ChordFamily::Count); ++f) {
            Row h;
            h.header = true;
            h.name = widen(kChordFamilyNames[f]);
            rows.push_back(h);
            const unsigned n = ChordFamilies::size(static_cast<ChordFamily>(f));
            for (unsigned i = 0; i < n; ++i) {
                const ChordType type = ChordFamilies::shape(static_cast<ChordFamily>(f), i);
                Row row;
                formatChordName(name, sizeof(name), root, type, root);
                row.name = widen(name);
                row.numeral = widen(function_detail::chordNumeral(s, root, type));
                row.value = static_cast<int>(f * 64u + i);
                row.current = static_cast<unsigned>(r.family) == f && r.shape == i;
                if (row.current) row.tag = L"playing";
                rows.push_back(row);
            }
        }
        return rows;
    }
    SmartChordMap::Selection sel;
    if (!r.map.select(pc, sel)) {
        title = widen("No chords for " + note + " in this scale.");
        return rows;
    }
    const size_t n = r.map.listSize();
    const std::vector<ChordCandidate> list(r.map.list(), r.map.list() + n);
    const size_t def = SmartChordMap::defaultIndex(s, sel.key, list.data(), n);
    std::string t = "Chords for " + note;
    if (sel.key != pc)
        t += std::string(" (outside the scale, so it plays ") + kTonicNames[sel.key] + "'s list)";
    t += ": click one to make it " + note + "'s chord.";
    title = widen(t);
    static const CandidateKind kOrder[] = {CandidateKind::Root, CandidateKind::Slash, CandidateKind::Spice,
                                           CandidateKind::Other};
    static const char* const kHeaders[] = {
        "Main: chords built on this note", "Bass: other chords with this note in the bass",
        "Spice: borrowed and leading chords", "Other: outside the key"};
    for (unsigned g = 0; g < 4; ++g) {
        bool any = false;
        for (size_t i = 0; i < n; ++i) {
            if (list[i].kind != kOrder[g]) continue;
            if (!any) {
                Row h;
                h.header = true;
                h.name = widen(kHeaders[g]);
                rows.push_back(h);
                any = true;
            }
            const ChordFunctionText f = describeFunction(s, list[i]);
            Row row;
            formatChordName(name, sizeof(name), list[i].root, list[i].type, list[i].bass);
            row.name = widen(name);
            row.numeral = widen(f.numeral);
            row.purpose = widen(f.purpose);
            row.value = static_cast<int>(i);
            row.current = i == sel.index;
            if (row.current && i == def) row.tag = L"playing (default)";
            else if (row.current) row.tag = L"playing";
            else if (i == def) row.tag = L"default";
            rows.push_back(row);
        }
    }
    return rows;
}

// Apply a list click. Returns false for a header or a stale value.
bool applyRow(ChordRouter& r, uint8_t pc, const Row& row) {
    if (row.header || row.value < 0) return false;
    if (r.mode == ChordPlayMode::Free) {
        const unsigned f = static_cast<unsigned>(row.value) / 64u, i = static_cast<unsigned>(row.value) % 64u;
        if (f >= static_cast<unsigned>(ChordFamily::Count) || i >= ChordFamilies::size(static_cast<ChordFamily>(f)))
            return false;
        r.family = static_cast<ChordFamily>(f);
        r.shape = i;
        r.previous = VoicedChord{};
        r.note(std::string("FREE shape: ") + narrow(row.name));
        return true;
    }
    if (!chooseCandidate(r, pc, static_cast<size_t>(row.value))) return false;
    r.note(std::string(kTonicNames[pc]) + " now plays " + narrow(row.name));
    return true;
}

std::wstring modeText(const ChordRouter& r) {
    if (r.bypass) return L"OFF";
    return r.mode == ChordPlayMode::Free ? L"FREE" : L"SMART";
}

std::wstring trayTip(const ChordRouter& r, bool inputOk, bool outputOk) {
    std::wstring t = L"MPK225 Chords: " + modeText(r) + L", " + widen(kTonicNames[r.map.settings().tonic]) + L" " +
                     widen(kScaleLongNames[static_cast<unsigned>(r.map.settings().scale)]);
    if (!inputOk) t += L" (keyboard not connected)";
    else if (!outputOk) t += L" (output port missing)";
    return t.size() > 120 ? t.substr(0, 120) : t;
}

// ---- app state ---------------------------------------------------------------
constexpr wchar_t kClassName[] = L"MPK225ChordsApp";
constexpr UINT WM_APP_TICK = WM_APP + 1;
constexpr UINT WM_APP_TRAY = WM_APP + 2;
constexpr UINT WM_APP_SHOW = WM_APP + 3;
constexpr UINT_PTR TIMER_REFRESH = 1, TIMER_RESCAN = 2, TIMER_RESCAN_SOON = 3, TIMER_SAVE = 4;
constexpr unsigned kInBufs = 4, kInBufSize = 4096, kOutBufs = 8;

enum Id : int {
    ID_INPUT = 100, ID_OUTPUT, ID_STATUS, ID_OFF, ID_SMART, ID_FREE, ID_KEY, ID_SCALE, ID_LAYOUT,
    ID_COLOUR, ID_RANGE, ID_VOICING, ID_FAMILY, ID_SNAP, ID_STRIP_LABEL, ID_LIST_TITLE, ID_LIST,
    ID_RESET_KEY, ID_RESET_ALL, ID_PANIC, ID_HIDE, ID_SHORTCUT, ID_PADS, ID_KNOB, ID_BASS, ID_LATCH,
    ID_STRUM, ID_LAST, ID_HELP,
    ID_TILE0 = 200,                     // 200..211
    ID_TRAY_OFF = 300, ID_TRAY_SMART, ID_TRAY_FREE, ID_TRAY_SHOW, ID_TRAY_PANIC, ID_TRAY_QUIT,
    ID_TRAY_KEY0 = 320,                 // 320..331
    ID_TRAY_SCALE0 = 340,               // 340..351
};

enum class PortState { Open, Missing, Busy, Failed, Refused };

struct App {
    HINSTANCE inst = nullptr;
    HWND hwnd = nullptr;
    HFONT font = nullptr, bold = nullptr, big = nullptr;
    int dpi = 96;
    ChordRouter router;
    std::string iniPath;
    std::string savedIni;
    bool selftest = false;

    HMIDIIN in = nullptr;
    HMIDIOUT out = nullptr;
    std::string inName, outName;
    PortState inState = PortState::Missing, outState = PortState::Missing;
    MIDIHDR inHdr[kInBufs]{};
    char inBuf[kInBufs][kInBufSize]{};
    bool inPrepared[kInBufs]{};
    bool closingIn = false;
    MIDIHDR outHdr[kOutBufs]{};
    std::vector<char> outBuf[kOutBufs];
    bool outPrepared[kOutBufs]{};
    unsigned sysexDropped = 0;
    SysexAssembler sysex;
    std::vector<uint32_t>* capture = nullptr;  // selftest: collect output instead of sending

    UINT tickTimer = 0;
    std::atomic<bool> tickPosted{false};

    NOTIFYICONDATAW nid{};
    bool trayAdded = false;
    UINT taskbarCreated = 0;
    HICON icon = nullptr;
    int iconMode = -1;

    HWND input = nullptr, output = nullptr, status = nullptr, modeBtn[3]{}, key = nullptr, scale = nullptr,
         layout = nullptr, colour = nullptr, range = nullptr, voicing = nullptr, family = nullptr,
         snap = nullptr, listTitle = nullptr, list = nullptr, pads = nullptr, knob = nullptr,
         bass = nullptr, latch = nullptr, strum = nullptr, last = nullptr, tiles[12]{};
    std::vector<std::string> inNames, outNames;      // as Windows reports them
    std::vector<std::string> outChoices;             // output combo entries (port names)
    std::string inSig, outSig;
    Tile tile[12];
    int selKey = 0, seenLastKey = -1, drawnSel = -1;
    std::vector<Row> rows;
    std::wstring rowsSig;
    bool statusOk = false;
};

App g;

int S(int v) { return MulDiv(v, g.dpi, 96); }

// ---- MIDI out ----------------------------------------------------------------
void sendShortRaw(uint32_t m) {
    if (g.capture) { g.capture->push_back(m); return; }
    if (g.out) midiOutShortMsg(g.out, m);
}
struct ShortSender {
    void operator()(uint32_t m) const { sendShortRaw(m); }
};

void sendLongRaw(const uint8_t* data, size_t size) {
    if (g.capture) {
        for (size_t i = 0; i < size; ++i) g.capture->push_back(0x100u | data[i]);
        return;
    }
    if (!g.out || size == 0 || size > 65536) return;
    for (unsigned i = 0; i < kOutBufs; ++i) {
        MIDIHDR& h = g.outHdr[i];
        if (g.outPrepared[i]) {
            if (!(h.dwFlags & MHDR_DONE)) continue;
            midiOutUnprepareHeader(g.out, &h, sizeof(MIDIHDR));
            g.outPrepared[i] = false;
        }
        g.outBuf[i].assign(data, data + size);
        h = MIDIHDR{};
        h.lpData = g.outBuf[i].data();
        h.dwBufferLength = static_cast<DWORD>(size);
        if (midiOutPrepareHeader(g.out, &h, sizeof(MIDIHDR)) != MMSYSERR_NOERROR) break;
        g.outPrepared[i] = true;
        if (midiOutLongMsg(g.out, &h, sizeof(MIDIHDR)) != MMSYSERR_NOERROR) {
            midiOutUnprepareHeader(g.out, &h, sizeof(MIDIHDR));
            g.outPrepared[i] = false;
            break;
        }
        return;
    }
    ++g.sysexDropped;
}
struct LongSender {
    void operator()(const uint8_t* d, size_t n) const { sendLongRaw(d, n); }
};

// ---- strum timer -------------------------------------------------------------
void CALLBACK tickProc(UINT, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR) {
    if (!g.tickPosted.exchange(true)) PostMessageW(g.hwnd, WM_APP_TICK, 0, 0);
}
void ensureTick() {
    if (g.router.needsTick() && !g.tickTimer && !g.selftest)
        g.tickTimer = timeSetEvent(2, 1, tickProc, 0, TIME_PERIODIC | TIME_CALLBACK_FUNCTION | TIME_KILL_SYNCHRONOUS);
}
void stopTick() {
    if (g.tickTimer) { timeKillEvent(g.tickTimer); g.tickTimer = 0; }
}

// ---- ports -------------------------------------------------------------------
std::vector<std::string> inputNames() {
    std::vector<std::string> v;
    const UINT n = midiInGetNumDevs();
    for (UINT i = 0; i < n; ++i) {
        MIDIINCAPSW c{};
        v.push_back(midiInGetDevCapsW(i, &c, sizeof(c)) == MMSYSERR_NOERROR ? narrow(c.szPname) : std::string());
    }
    return v;
}
std::vector<std::string> outputNames() {
    std::vector<std::string> v;
    const UINT n = midiOutGetNumDevs();
    for (UINT i = 0; i < n; ++i) {
        MIDIOUTCAPSW c{};
        v.push_back(midiOutGetDevCapsW(i, &c, sizeof(c)) == MMSYSERR_NOERROR ? narrow(c.szPname) : std::string());
    }
    return v;
}

void closeInput() {
    if (!g.in) return;
    g.closingIn = true;
    midiInStop(g.in);
    midiInReset(g.in);
    for (unsigned i = 0; i < kInBufs; ++i)
        if (g.inPrepared[i]) { midiInUnprepareHeader(g.in, &g.inHdr[i], sizeof(MIDIHDR)); g.inPrepared[i] = false; }
    midiInClose(g.in);
    g.in = nullptr;
    g.inName.clear();
    g.closingIn = false;
    g.router.stop(ShortSender{});  // release any chord notes still sounding
}

void closeOutput() {
    if (!g.out) return;
    g.router.stop(ShortSender{});
    midiOutReset(g.out);
    for (unsigned i = 0; i < kOutBufs; ++i)
        if (g.outPrepared[i]) { midiOutUnprepareHeader(g.out, &g.outHdr[i], sizeof(MIDIHDR)); g.outPrepared[i] = false; }
    midiOutClose(g.out);
    g.out = nullptr;
    g.outName.clear();
}

PortState openInput(UINT id, const std::string& name) {
    HMIDIIN h = nullptr;
    const MMRESULT r = midiInOpen(&h, id, reinterpret_cast<DWORD_PTR>(g.hwnd), 0, CALLBACK_WINDOW);
    if (r == MMSYSERR_ALLOCATED) return PortState::Busy;
    if (r != MMSYSERR_NOERROR) return PortState::Failed;
    g.in = h;
    for (unsigned i = 0; i < kInBufs; ++i) {
        g.inHdr[i] = MIDIHDR{};
        g.inHdr[i].lpData = g.inBuf[i];
        g.inHdr[i].dwBufferLength = kInBufSize;
        if (midiInPrepareHeader(h, &g.inHdr[i], sizeof(MIDIHDR)) != MMSYSERR_NOERROR) continue;
        g.inPrepared[i] = true;
        midiInAddBuffer(h, &g.inHdr[i], sizeof(MIDIHDR));
    }
    g.sysex = SysexAssembler{};
    if (midiInStart(h) != MMSYSERR_NOERROR) { closeInput(); return PortState::Failed; }
    g.inName = name;
    return PortState::Open;
}

PortState openOutput(UINT id, const std::string& name) {
    if (isMpk225PortName(name)) return PortState::Refused;  // never send anything to the keyboard
    HMIDIOUT h = nullptr;
    const MMRESULT r = midiOutOpen(&h, id, 0, 0, CALLBACK_NULL);
    if (r == MMSYSERR_ALLOCATED) return PortState::Busy;
    if (r != MMSYSERR_NOERROR) return PortState::Failed;
    g.out = h;
    g.outName = name;
    return PortState::Open;
}

void refreshAll();
void updateTray();

void fillPortCombos() {
    std::string sig;
    for (const auto& n : g.inNames) sig += n + "\n";
    sig += "|" + g.router.inputPort;
    if (sig != g.inSig) {
        g.inSig = sig;
        SendMessageW(g.input, CB_RESETCONTENT, 0, 0);
        int cur = findPortByName(g.inNames, g.router.inputPort);
        for (const auto& n : g.inNames) SendMessageW(g.input, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(widen(n).c_str()));
        if (cur < 0) {
            cur = static_cast<int>(g.inNames.size());
            const std::wstring miss = widen(g.router.inputPort) + L" (not connected)";
            SendMessageW(g.input, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(miss.c_str()));
        }
        SendMessageW(g.input, CB_SETCURSEL, static_cast<WPARAM>(cur), 0);
    }
    std::vector<std::string> choices;
    for (const auto& n : g.outNames)
        if (!n.empty() && !isMpk225PortName(n)) choices.push_back(n);
    sig.clear();
    for (const auto& n : choices) sig += n + "\n";
    sig += "|" + g.router.outputPort;
    if (sig != g.outSig) {
        g.outSig = sig;
        g.outChoices = choices;
        SendMessageW(g.output, CB_RESETCONTENT, 0, 0);
        int cur = findPortByName(choices, g.router.outputPort);
        for (const auto& n : choices) SendMessageW(g.output, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(widen(n).c_str()));
        if (cur < 0) {
            cur = static_cast<int>(choices.size());
            g.outChoices.push_back(g.router.outputPort);
            const std::wstring miss = widen(g.router.outputPort) + L" (not running)";
            SendMessageW(g.output, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(miss.c_str()));
        }
        SendMessageW(g.output, CB_SETCURSEL, static_cast<WPARAM>(cur), 0);
    }
}

// Find the wanted ports by name and (re)open whatever is missing. Called at start,
// after device changes (unplug / replug) and every 2 s while something is missing.
void rescan() {
    if (g.selftest) return;
    g.inNames = inputNames();
    g.outNames = outputNames();
    const int wantIn = findPortByName(g.inNames, g.router.inputPort);
    if (g.in && wantIn < 0) {
        closeInput();
        g.router.note("Keyboard disconnected: waiting for " + g.router.inputPort);
    }
    if (!g.in) {
        if (wantIn < 0) g.inState = PortState::Missing;
        else {
            g.inState = openInput(static_cast<UINT>(wantIn), g.inNames[static_cast<size_t>(wantIn)]);
            if (g.inState == PortState::Open) g.router.note("Connected to " + g.inName);
        }
    }
    const int wantOut = findPortByName(g.outNames, g.router.outputPort);
    if (g.out && wantOut < 0) {
        closeOutput();
        g.router.note("Output port gone: waiting for " + g.router.outputPort);
    }
    if (!g.out) {
        if (wantOut < 0) g.outState = PortState::Missing;
        else {
            g.outState = openOutput(static_cast<UINT>(wantOut), g.outNames[static_cast<size_t>(wantOut)]);
            if (g.outState == PortState::Open) g.router.note("Sending to " + g.outName);
        }
    }
    fillPortCombos();
    if (!g.in || !g.out) SetTimer(g.hwnd, TIMER_RESCAN, 2000, nullptr);
    else KillTimer(g.hwnd, TIMER_RESCAN);
    g.router.dirty = true;
}

std::wstring statusText(bool& ok) {
    std::wstring problems;
    auto add = [&](const std::wstring& s) { problems += (problems.empty() ? L"" : L"   |   ") + s; };
    const std::wstring inN = widen(g.router.inputPort), outN = widen(g.router.outputPort);
    switch (g.inState) {
        case PortState::Open: break;
        case PortState::Missing: add(inN + L" not found: plug the keyboard in"); break;
        case PortState::Busy: add(inN + L" is in use by another program: in Renoise, untick it under MIDI input"); break;
        default: add(inN + L" could not be opened"); break;
    }
    switch (g.outState) {
        case PortState::Open: break;
        case PortState::Missing: add(outN + L" not found: start loopMIDI"); break;
        case PortState::Busy: add(outN + L" is busy"); break;
        case PortState::Refused: add(L"That output is the keyboard itself: pick the loopMIDI port"); break;
        default: add(outN + L" could not be opened"); break;
    }
    ok = problems.empty();
    if (ok) return L"Running: " + widen(g.inName) + L"  ->  chords  ->  " + widen(g.outName) +
                   L".  In Renoise, use " + widen(g.outName) + L" as the MIDI input.";
    return problems;
}

// ---- settings ----------------------------------------------------------------
std::string exeDir() {
    wchar_t p[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, p, MAX_PATH);
    std::wstring w(p, n);
    const size_t slash = w.find_last_of(L"\\/");
    return narrow(slash == std::wstring::npos ? std::wstring() : w.substr(0, slash + 1));
}

void saveIfChanged() {
    if (g.iniPath.empty()) return;
    const std::string text = saveIni(g.router);
    if (text == g.savedIni) return;
    if (writeFile(g.iniPath, text)) g.savedIni = text;
}

// ---- tray --------------------------------------------------------------------
HICON makeModeIcon(int mode) {
    const int cx = GetSystemMetrics(SM_CXSMICON), cy = GetSystemMetrics(SM_CYSMICON);
    const COLORREF fill = mode == 1 ? RGB(37, 99, 200) : mode == 2 ? RGB(214, 112, 24) : RGB(110, 110, 110);
    const wchar_t letter = mode == 1 ? L'S' : mode == 2 ? L'F' : L'-';
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP color = CreateCompatibleBitmap(screen, cx, cy);
    HBITMAP mask = CreateBitmap(cx, cy, 1, 1, nullptr);
    HGDIOBJ oldBmp = SelectObject(dc, color);
    RECT rc{0, 0, cx, cy};
    HBRUSH b = CreateSolidBrush(fill);
    FillRect(dc, &rc, b);
    DeleteObject(b);
    HFONT f = CreateFontW(-(cy - 2), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    HGDIOBJ oldFont = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    DrawTextW(dc, &letter, 1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, oldFont);
    DeleteObject(f);
    SelectObject(dc, mask);
    PatBlt(dc, 0, 0, cx, cy, BLACKNESS);  // all opaque
    SelectObject(dc, oldBmp);
    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmMask = mask;
    ii.hbmColor = color;
    HICON icon = CreateIconIndirect(&ii);
    DeleteObject(mask);
    DeleteObject(color);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
    return icon;
}

int currentModeIndex() { return g.router.bypass ? 0 : g.router.mode == ChordPlayMode::Free ? 2 : 1; }

void updateTray() {
    if (g.selftest) return;
    const int m = currentModeIndex();
    if (m != g.iconMode) {
        HICON next = makeModeIcon(m);
        SendMessageW(g.hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(next));
        SendMessageW(g.hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(next));
        if (g.icon) DestroyIcon(g.icon);
        g.icon = next;
        g.iconMode = m;
    }
    g.nid.cbSize = sizeof(g.nid);
    g.nid.hWnd = g.hwnd;
    g.nid.uID = 1;
    g.nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    g.nid.uCallbackMessage = WM_APP_TRAY;
    g.nid.hIcon = g.icon;
    const std::wstring tip = trayTip(g.router, g.in != nullptr, g.out != nullptr);
    wcsncpy_s(g.nid.szTip, tip.c_str(), _TRUNCATE);
    if (!g.trayAdded) g.trayAdded = Shell_NotifyIconW(NIM_ADD, &g.nid) != FALSE;
    else Shell_NotifyIconW(NIM_MODIFY, &g.nid);
}

void showWindow() {
    ShowWindow(g.hwnd, SW_SHOW);
    ShowWindow(g.hwnd, SW_RESTORE);
    SetForegroundWindow(g.hwnd);
}

void trayMenu() {
    HMENU menu = CreatePopupMenu(), keys = CreatePopupMenu(), scales = CreatePopupMenu();
    const int m = currentModeIndex();
    AppendMenuW(menu, MF_STRING | (m == 0 ? MF_CHECKED : 0u), ID_TRAY_OFF, L"OFF (pass everything through)");
    AppendMenuW(menu, MF_STRING | (m == 1 ? MF_CHECKED : 0u), ID_TRAY_SMART, L"SMART chords");
    AppendMenuW(menu, MF_STRING | (m == 2 ? MF_CHECKED : 0u), ID_TRAY_FREE, L"FREE chords");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    for (unsigned i = 0; i < 12; ++i)
        AppendMenuW(keys, MF_STRING | (g.router.map.settings().tonic == i ? MF_CHECKED : 0u), ID_TRAY_KEY0 + i,
                    widen(kTonicNames[i]).c_str());
    for (unsigned i = 0; i < static_cast<unsigned>(ScaleMode::Count); ++i)
        AppendMenuW(scales, MF_STRING | (static_cast<unsigned>(g.router.map.settings().scale) == i ? MF_CHECKED : 0u),
                    ID_TRAY_SCALE0 + i, widen(kScaleLongNames[i]).c_str());
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(keys), L"Key");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(scales), L"Scale");
    AppendMenuW(menu, MF_STRING, ID_TRAY_PANIC, L"Panic (all notes off)");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TRAY_SHOW, L"Show window");
    AppendMenuW(menu, MF_STRING, ID_TRAY_QUIT, L"Quit");
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(g.hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, g.hwnd, nullptr);
    PostMessageW(g.hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);  // also destroys the submenus
}

bool makeDesktopShortcut(std::wstring& where) {
    wchar_t desk[MAX_PATH];
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, desk))) return false;
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    IShellLinkW* link = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                                reinterpret_cast<void**>(&link))))
        return false;
    link->SetPath(exe);
    link->SetWorkingDirectory(widen(exeDir()).c_str());
    link->SetDescription(L"MPK225 chords for Renoise (loopMIDI)");
    IPersistFile* file = nullptr;
    bool ok = false;
    if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file)))) {
        where = std::wstring(desk) + L"\\MPK225 Chords.lnk";
        ok = SUCCEEDED(file->Save(where.c_str(), TRUE));
        file->Release();
    }
    link->Release();
    return ok;
}

// ---- actions -----------------------------------------------------------------
void setMode(int m) {
    ChordRouter& r = g.router;
    if (m == 0) {
        r.setBypass(true, ShortSender{});
    } else {
        const ChordPlayMode want = m == 1 ? ChordPlayMode::Smart : ChordPlayMode::Free;
        const bool changed = r.mode != want;
        r.mode = want;
        r.previous = VoicedChord{};
        if (r.bypass) r.setBypass(false, ShortSender{});
        else if (changed) r.note(std::string("Mode ") + kPlayModeNames[static_cast<unsigned>(want)]);
    }
    r.dirty = true;
}

void setTonic(unsigned t) {
    if (g.router.map.setTonic(static_cast<uint8_t>(t))) {
        g.router.previous = VoicedChord{};
        g.router.note(std::string("Key: ") + kTonicNames[t]);
    }
}

void noteMissing(unsigned missing, const char* what) {
    if (!missing) return;
    char line[160];
    std::snprintf(line, sizeof(line), "%u chosen chords are not offered with this %s; those notes play their default",
                  missing, what);
    g.router.note(line);
}

void setScale(unsigned s) {
    const unsigned missing = g.router.map.setScale(static_cast<ScaleMode>(s));
    g.router.previous = VoicedChord{};
    g.router.note(std::string("Scale: ") + kScaleLongNames[s]);
    noteMissing(missing, "scale");
}

// ---- drawing -----------------------------------------------------------------
void drawTile(const DRAWITEMSTRUCT& d) {
    const int pc = static_cast<int>(d.CtlID) - ID_TILE0;
    if (pc < 0 || pc > 11) return;
    const Tile& t = g.tile[pc];
    const bool sel = pc == g.selKey, off = g.router.bypass;
    const bool tonic = pc == g.router.map.settings().tonic;
    COLORREF fill = t.inScale ? RGB(255, 255, 255) : RGB(222, 222, 226);
    COLORREF text = off ? RGB(150, 150, 150) : RGB(20, 20, 20);
    if (sel && !off) { fill = RGB(37, 99, 200); text = RGB(255, 255, 255); }
    HBRUSH b = CreateSolidBrush(fill);
    HPEN p = CreatePen(PS_SOLID, tonic ? S(2) : 1, tonic ? RGB(214, 112, 24) : RGB(150, 150, 160));
    HGDIOBJ ob = SelectObject(d.hDC, b), op = SelectObject(d.hDC, p);
    RoundRect(d.hDC, d.rcItem.left, d.rcItem.top, d.rcItem.right, d.rcItem.bottom, S(8), S(8));
    SelectObject(d.hDC, ob);
    SelectObject(d.hDC, op);
    DeleteObject(b);
    DeleteObject(p);
    SetBkMode(d.hDC, TRANSPARENT);
    SetTextColor(d.hDC, text);
    const int h = (d.rcItem.bottom - d.rcItem.top) / 3;
    RECT r1{d.rcItem.left + 2, d.rcItem.top + S(3), d.rcItem.right - 2, d.rcItem.top + S(3) + h};
    RECT r2{r1.left, r1.bottom - S(1), r1.right, r1.bottom - S(1) + h};
    RECT r3{r1.left, r2.bottom - S(2), r1.right, d.rcItem.bottom - S(3)};
    HGDIOBJ of = SelectObject(d.hDC, g.bold);
    DrawTextW(d.hDC, t.note.c_str(), -1, &r1, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(d.hDC, g.big);
    DrawTextW(d.hDC, t.chord.c_str(), -1, &r2, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(d.hDC, g.font);
    DrawTextW(d.hDC, t.numeral.c_str(), -1, &r3, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(d.hDC, of);
    if (d.itemState & ODS_FOCUS) {
        RECT f = d.rcItem;
        InflateRect(&f, -S(3), -S(3));
        DrawFocusRect(d.hDC, &f);
    }
}

void drawRow(const DRAWITEMSTRUCT& d) {
    if (d.itemID == static_cast<UINT>(-1) || d.itemID >= g.rows.size()) return;
    const Row& row = g.rows[d.itemID];
    const bool selected = (d.itemState & ODS_SELECTED) != 0 && !row.header;
    COLORREF bg = row.header ? RGB(228, 233, 242) : selected ? GetSysColor(COLOR_HIGHLIGHT) : RGB(255, 255, 255);
    if (!row.header && !selected && row.current) bg = RGB(232, 241, 255);
    HBRUSH b = CreateSolidBrush(bg);
    FillRect(d.hDC, &d.rcItem, b);
    DeleteObject(b);
    SetBkMode(d.hDC, TRANSPARENT);
    SetTextColor(d.hDC, selected ? GetSysColor(COLOR_HIGHLIGHTTEXT) : RGB(20, 20, 20));
    RECT r = d.rcItem;
    const UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX;
    if (row.header) {
        HGDIOBJ of = SelectObject(d.hDC, g.bold);
        r.left += S(6);
        DrawTextW(d.hDC, row.name.c_str(), -1, &r, fmt);
        SelectObject(d.hDC, of);
        return;
    }
    HGDIOBJ of = SelectObject(d.hDC, row.current ? g.bold : g.font);
    const int x = d.rcItem.left;
    RECT c1{x + S(16), r.top, x + S(130), r.bottom};
    RECT c2{x + S(134), r.top, x + S(300), r.bottom};
    RECT c3{x + S(304), r.top, x + S(640), r.bottom};
    RECT c4{x + S(644), r.top, r.right - S(4), r.bottom};
    DrawTextW(d.hDC, row.name.c_str(), -1, &c1, fmt);
    DrawTextW(d.hDC, row.numeral.c_str(), -1, &c2, fmt);
    DrawTextW(d.hDC, row.purpose.c_str(), -1, &c3, fmt);
    DrawTextW(d.hDC, row.tag.c_str(), -1, &c4, fmt);
    SelectObject(d.hDC, of);
}

// ---- refresh -----------------------------------------------------------------
void setCombo(HWND c, int index) {
    if (static_cast<int>(SendMessageW(c, CB_GETCURSEL, 0, 0)) != index) SendMessageW(c, CB_SETCURSEL, static_cast<WPARAM>(index), 0);
}
void setCheck(HWND c, bool on) {
    const WPARAM want = on ? BST_CHECKED : BST_UNCHECKED;
    if (static_cast<WPARAM>(SendMessageW(c, BM_GETCHECK, 0, 0)) != want) SendMessageW(c, BM_SETCHECK, want, 0);
}
void setText(HWND c, const std::wstring& t) {
    const int n = GetWindowTextLengthW(c);
    std::wstring cur(static_cast<size_t>(n) + 1, L'\0');
    GetWindowTextW(c, &cur[0], n + 1);
    cur.resize(static_cast<size_t>(n));
    if (cur != t) SetWindowTextW(c, t.c_str());
}

void refreshAll() {
    ChordRouter& r = g.router;
    r.dirty = false;
    const int m = currentModeIndex();
    for (int i = 0; i < 3; ++i) setCheck(g.modeBtn[i], i == m);
    const SmartChordSettings& s = r.map.settings();
    setCombo(g.key, s.tonic);
    setCombo(g.scale, static_cast<int>(s.scale));
    setCombo(g.layout, static_cast<int>(r.layout));
    setCombo(g.colour, static_cast<int>(s.colour));
    setCombo(g.range, static_cast<int>(s.range));
    setCombo(g.voicing, static_cast<int>(r.style));
    setCombo(g.family, static_cast<int>(r.family));
    setCheck(g.snap, r.snap);
    setCheck(g.pads, r.padsEnabled);
    setCombo(g.knob, chordKnobOption(r));
    setCheck(g.bass, r.bassNote);
    setCheck(g.latch, r.latch);
    setCheck(g.strum, r.strum);
    const bool free = r.mode == ChordPlayMode::Free;
    EnableWindow(g.colour, !free);
    EnableWindow(g.range, !free);
    EnableWindow(g.family, free);
    EnableWindow(g.snap, free);

    if (r.lastKey != g.seenLastKey) {
        g.seenLastKey = r.lastKey;
        if (r.lastKey >= 0) g.selKey = r.targetKey(static_cast<uint8_t>(r.lastKey)) % 12;
    }
    const bool selMoved = g.drawnSel != g.selKey;
    for (uint8_t pc = 0; pc < 12; ++pc) {
        const Tile t = computeTile(r, pc);
        if (t != g.tile[pc] || selMoved || pc == g.selKey) {
            g.tile[pc] = t;
            if (g.tiles[pc]) InvalidateRect(g.tiles[pc], nullptr, FALSE);
        }
    }
    g.drawnSel = g.selKey;

    std::wstring title;
    std::vector<Row> rows = computeRows(r, static_cast<uint8_t>(g.selKey), title);
    std::wstring sig = title;
    int current = -1;
    for (size_t i = 0; i < rows.size(); ++i) {
        sig += rows[i].name + L"|" + rows[i].numeral + L"|" + rows[i].tag + L"\n";
        if (rows[i].current) current = static_cast<int>(i);
    }
    setText(g.listTitle, title);
    if (sig != g.rowsSig) {
        g.rowsSig = sig;
        g.rows = std::move(rows);
        SendMessageW(g.list, WM_SETREDRAW, FALSE, 0);
        const LRESULT top = SendMessageW(g.list, LB_GETTOPINDEX, 0, 0);
        SendMessageW(g.list, LB_RESETCONTENT, 0, 0);
        for (size_t i = 0; i < g.rows.size(); ++i) SendMessageW(g.list, LB_ADDSTRING, 0, static_cast<LPARAM>(i));
        SendMessageW(g.list, LB_SETTOPINDEX, static_cast<WPARAM>(top), 0);
        SendMessageW(g.list, LB_SETCURSEL, static_cast<WPARAM>(current), 0);
        SendMessageW(g.list, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(g.list, nullptr, TRUE);
    }

    bool ok = false;
    const std::wstring st = statusText(ok);
    g.statusOk = ok;
    setText(g.status, g.selftest ? std::wstring(L"Self-test") : st);
    std::wstring lastLine = r.log.empty() ? std::wstring(L"Play a key: its chord shows above.") : widen(r.log.back());
    if (g.sysexDropped) lastLine += L"   (SysEx messages dropped: " + std::to_wstring(g.sysexDropped) + L")";
    setText(g.last, lastLine);
    updateTray();
}

// ---- window ------------------------------------------------------------------
HWND mk(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id, HFONT f = nullptr) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), g.hwnd,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g.inst, nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(f ? f : g.font), TRUE);
    return c;
}
HWND combo(int x, int y, int w, int id, const char* const* names, unsigned n) {
    HWND c = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, x, y, w, 320, id);
    for (unsigned i = 0; i < n; ++i) SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(widen(names[i]).c_str()));
    return c;
}
void label(const wchar_t* text, int x, int y, int w) { mk(L"STATIC", text, SS_LEFT, x, y + 3, w, 18, -1); }

void createControls() {
    label(L"Keyboard in", 12, 12, 80);
    g.input = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 92, 12, 260, 320, ID_INPUT);
    label(L"Send to", 372, 12, 56);
    g.output = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, 430, 12, 260, 320, ID_OUTPUT);
    g.status = mk(L"STATIC", L"", SS_LEFT | SS_ENDELLIPSIS, 12, 44, 836, 20, ID_STATUS, g.bold);

    g.modeBtn[0] = mk(L"BUTTON", L"OFF", BS_AUTORADIOBUTTON | BS_PUSHLIKE | WS_GROUP | WS_TABSTOP, 12, 72, 70, 30, ID_OFF, g.bold);
    g.modeBtn[1] = mk(L"BUTTON", L"SMART", BS_AUTORADIOBUTTON | BS_PUSHLIKE, 86, 72, 80, 30, ID_SMART, g.bold);
    g.modeBtn[2] = mk(L"BUTTON", L"FREE", BS_AUTORADIOBUTTON | BS_PUSHLIKE, 170, 72, 80, 30, ID_FREE, g.bold);
    label(L"Key", 272, 76, 30);
    g.key = combo(302, 76, 64, ID_KEY, kTonicNames, 12);
    label(L"Scale", 380, 76, 40);
    g.scale = combo(420, 76, 170, ID_SCALE, kScaleLongNames, static_cast<unsigned>(ScaleMode::Count));
    label(L"Keys", 606, 76, 36);
    static const char* const kLayouts[] = {"Every key plays its own note", "White keys play the scale"};
    g.layout = combo(642, 76, 206, ID_LAYOUT, kLayouts, 2);

    label(L"Colour", 12, 114, 48);
    g.colour = combo(60, 114, 86, ID_COLOUR, kColourNames, static_cast<unsigned>(ChordColour::Count));
    label(L"Range", 160, 114, 44);
    g.range = combo(204, 114, 130, ID_RANGE, kRangeNames, static_cast<unsigned>(ChordRange::Count));
    label(L"Voicing", 348, 114, 52);
    g.voicing = combo(400, 114, 90, ID_VOICING, kVoicingNames, static_cast<unsigned>(VoicingStyle::Count));
    label(L"FREE family", 506, 114, 76);
    g.family = combo(582, 114, 160, ID_FAMILY, kChordFamilyNames, static_cast<unsigned>(ChordFamily::Count));
    g.snap = mk(L"BUTTON", L"Snap to scale", BS_AUTOCHECKBOX | WS_TABSTOP, 752, 116, 100, 20, ID_SNAP);

    mk(L"STATIC", L"Chord on each note (blue = the note you last played or clicked; grey = outside the scale; "
                  L"orange edge = home note; * = your own choice)",
       SS_LEFT, 12, 150, 836, 18, ID_STRIP_LABEL);
    for (int i = 0; i < 12; ++i)
        g.tiles[i] = mk(L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 12 + i * 70, 170, 66, 64, ID_TILE0 + i);

    g.listTitle = mk(L"STATIC", L"", SS_LEFT | SS_ENDELLIPSIS, 12, 244, 836, 20, ID_LIST_TITLE, g.bold);
    g.list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                             WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP | LBS_NOTIFY | LBS_OWNERDRAWFIXED |
                                 LBS_NOINTEGRALHEIGHT,
                             S(12), S(266), S(836), S(236), g.hwnd,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LIST)), g.inst, nullptr);
    SendMessageW(g.list, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);

    mk(L"BUTTON", L"Reset this note", BS_PUSHBUTTON | WS_TABSTOP, 12, 510, 120, 28, ID_RESET_KEY);
    mk(L"BUTTON", L"Reset all notes", BS_PUSHBUTTON | WS_TABSTOP, 138, 510, 120, 28, ID_RESET_ALL);
    mk(L"BUTTON", L"Panic", BS_PUSHBUTTON | WS_TABSTOP, 264, 510, 80, 28, ID_PANIC);
    mk(L"BUTTON", L"Hide to tray", BS_PUSHBUTTON | WS_TABSTOP, 350, 510, 110, 28, ID_HIDE);
    mk(L"BUTTON", L"Make desktop shortcut", BS_PUSHBUTTON | WS_TABSTOP, 466, 510, 170, 28, ID_SHORTCUT);

    g.pads = mk(L"BUTTON", L"Pads 1-8 control chords", BS_AUTOCHECKBOX | WS_TABSTOP, 12, 548, 180, 22, ID_PADS);
    label(L"Chord knob", 200, 548, 74);
    static const char* const kKnobs[] = {"None (all knobs go to Renoise)", "K1 (CC 7)", "K2 (CC 8)", "K3 (CC 14)",
                                         "K4 (CC 15), suggested"};
    g.knob = combo(274, 548, 210, ID_KNOB, kKnobs, 5);
    g.bass = mk(L"BUTTON", L"Extra bass", BS_AUTOCHECKBOX | WS_TABSTOP, 500, 548, 90, 22, ID_BASS);
    g.latch = mk(L"BUTTON", L"Latch", BS_AUTOCHECKBOX | WS_TABSTOP, 596, 548, 70, 22, ID_LATCH);
    g.strum = mk(L"BUTTON", L"Strum", BS_AUTOCHECKBOX | WS_TABSTOP, 672, 548, 70, 22, ID_STRUM);

    g.last = mk(L"STATIC", L"", SS_LEFT | SS_ENDELLIPSIS, 12, 580, 836, 20, ID_LAST);
    mk(L"STATIC",
       L"Renoise: Preferences > MIDI > MIDI Master Keyboard: set In Device A to the loopMIDI port and remove the MPK225 "
       L"(only one program can open it). Minimise or Hide to tray to keep chords running; the tray icon (S / F / -) "
       L"switches mode, key and scale.",
       SS_LEFT, 12, 604, 836, 36, ID_HELP);
}

constexpr int kClientW = 860, kClientH = 648;

void onCommand(int id, int code, HWND ctl) {
    ChordRouter& r = g.router;
    ShortSender send;
    const bool select = code == CBN_SELCHANGE;
    auto cur = [&] { return static_cast<int>(SendMessageW(ctl, CB_GETCURSEL, 0, 0)); };
    if (id >= ID_TILE0 && id < ID_TILE0 + 12) {
        g.selKey = id - ID_TILE0;
    } else if (id >= ID_TRAY_KEY0 && id < ID_TRAY_KEY0 + 12) {
        setTonic(static_cast<unsigned>(id - ID_TRAY_KEY0));
    } else if (id >= ID_TRAY_SCALE0 && id < ID_TRAY_SCALE0 + static_cast<int>(ScaleMode::Count)) {
        setScale(static_cast<unsigned>(id - ID_TRAY_SCALE0));
    } else switch (id) {
        case ID_OFF: case ID_TRAY_OFF: setMode(0); break;
        case ID_SMART: case ID_TRAY_SMART: setMode(1); break;
        case ID_FREE: case ID_TRAY_FREE: setMode(2); break;
        case ID_TRAY_SHOW: showWindow(); break;
        case ID_TRAY_QUIT: DestroyWindow(g.hwnd); return;
        case ID_PANIC: case ID_TRAY_PANIC: r.panic(send); break;
        case ID_INPUT:
            if (!select) return;
            if (cur() >= 0 && cur() < static_cast<int>(g.inNames.size())) {
                r.inputPort = g.inNames[static_cast<size_t>(cur())];
                closeInput();
                rescan();
            }
            break;
        case ID_OUTPUT:
            if (!select) return;
            if (cur() >= 0 && cur() < static_cast<int>(g.outChoices.size())) {
                r.outputPort = g.outChoices[static_cast<size_t>(cur())];
                closeOutput();
                rescan();
            }
            break;
        case ID_KEY: if (select && cur() >= 0) setTonic(static_cast<unsigned>(cur())); break;
        case ID_SCALE: if (select && cur() >= 0) setScale(static_cast<unsigned>(cur())); break;
        case ID_LAYOUT:
            if (select && cur() >= 0) { r.layout = static_cast<KeyLayout>(cur()); r.previous = VoicedChord{}; }
            break;
        case ID_COLOUR:
            if (select && cur() >= 0) (void)r.map.setColour(static_cast<ChordColour>(cur()));
            break;
        case ID_RANGE:
            if (select && cur() >= 0) noteMissing(r.map.setRange(static_cast<ChordRange>(cur())), "range");
            break;
        case ID_VOICING:
            if (select && cur() >= 0) { r.style = static_cast<VoicingStyle>(cur()); r.previous = VoicedChord{}; }
            break;
        case ID_FAMILY:
            if (select && cur() >= 0) { r.family = static_cast<ChordFamily>(cur()); r.shape = 0; }
            break;
        case ID_KNOB:
            if (select && cur() >= 0) {
                setChordKnob(r, cur());
                r.note(cur() ? "Chord knob set: it steps the last-played note's chord and no longer reaches Renoise"
                             : "No chord knob: all knobs go to Renoise");
            }
            break;
        case ID_SNAP: r.snap = SendMessageW(ctl, BM_GETCHECK, 0, 0) == BST_CHECKED; break;
        case ID_PADS:
            r.padsEnabled = SendMessageW(ctl, BM_GETCHECK, 0, 0) == BST_CHECKED;
            r.note(r.padsEnabled ? "Pads 1-8 now control chords (SMART, FREE, KEY, RESET, BASS, LATCH, STRUM, PANIC)"
                                 : "Pads go to Renoise unchanged");
            break;
        case ID_BASS: r.bassNote = SendMessageW(ctl, BM_GETCHECK, 0, 0) == BST_CHECKED; break;
        case ID_LATCH:
            r.latch = SendMessageW(ctl, BM_GETCHECK, 0, 0) == BST_CHECKED;
            if (!r.latch) r.releaseLatched(nowMs(), send, -1);
            break;
        case ID_STRUM: r.strum = SendMessageW(ctl, BM_GETCHECK, 0, 0) == BST_CHECKED; break;
        case ID_RESET_KEY:
            if (r.mode == ChordPlayMode::Free) { r.shape = 0; r.note("FREE shape back to the first in the family"); }
            else {
                r.map.resetKey(static_cast<uint8_t>(g.selKey));
                r.note(std::string(kTonicNames[g.selKey]) + " plays its default chord again");
            }
            break;
        case ID_RESET_ALL: r.resetAll(); break;
        case ID_HIDE: ShowWindow(g.hwnd, SW_HIDE); break;
        case ID_SHORTCUT: {
            std::wstring where;
            if (makeDesktopShortcut(where)) r.note("Desktop shortcut made: " + narrow(where));
            else r.note("Could not make the desktop shortcut");
            break;
        }
        case ID_LIST:
            if (code == LBN_SELCHANGE) {
                const LRESULT i = SendMessageW(g.list, LB_GETCURSEL, 0, 0);
                if (i >= 0 && static_cast<size_t>(i) < g.rows.size())
                    applyRow(r, static_cast<uint8_t>(g.selKey), g.rows[static_cast<size_t>(i)]);
                g.rowsSig.clear();  // redraw so the selection snaps back to the playing row
            } else return;
            break;
        default: return;
    }
    refreshAll();
}

LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g.taskbarCreated && g.taskbarCreated) {
        g.trayAdded = false;
        updateTray();
        return 0;
    }
    switch (msg) {
        case MM_MIM_DATA:
            if (reinterpret_cast<HMIDIIN>(wp) == g.in && g.in) {
                g.router.consume(static_cast<uint32_t>(lp), nowMs(), ShortSender{});
                ensureTick();
            }
            return 0;
        case MM_MIM_LONGDATA: {
            MIDIHDR* hdr = reinterpret_cast<MIDIHDR*>(lp);
            if (!g.in || g.closingIn || reinterpret_cast<HMIDIIN>(wp) != g.in) return 0;
            if (hdr < &g.inHdr[0] || hdr > &g.inHdr[kInBufs - 1] || !(hdr->dwFlags & MHDR_DONE)) return 0;
            g.sysex.feed(reinterpret_cast<const uint8_t*>(hdr->lpData), hdr->dwBytesRecorded,
                         [](const std::vector<uint8_t>& m) { g.router.consumeSysex(m.data(), m.size(), LongSender{}); });
            midiInAddBuffer(g.in, hdr, sizeof(MIDIHDR));
            return 0;
        }
        case MM_MIM_CLOSE:
            if (reinterpret_cast<HMIDIIN>(wp) == g.in && !g.closingIn) SetTimer(h, TIMER_RESCAN_SOON, 300, nullptr);
            return 0;
        case WM_APP_TICK:
            g.tickPosted = false;
            g.router.tick(nowMs(), ShortSender{});
            if (!g.router.needsTick()) stopTick();
            return 0;
        case WM_APP_TRAY:
            if (LOWORD(lp) == WM_LBUTTONUP || LOWORD(lp) == WM_LBUTTONDBLCLK) {
                if (IsWindowVisible(h) && !IsIconic(h)) ShowWindow(h, SW_HIDE);
                else showWindow();
            } else if (LOWORD(lp) == WM_RBUTTONUP || LOWORD(lp) == WM_CONTEXTMENU) {
                trayMenu();
            }
            return 0;
        case WM_APP_SHOW: showWindow(); return 0;
        case WM_DEVICECHANGE:
            if (wp == DBT_DEVNODES_CHANGED || wp == DBT_DEVICEARRIVAL || wp == DBT_DEVICEREMOVECOMPLETE)
                SetTimer(h, TIMER_RESCAN_SOON, 400, nullptr);
            return TRUE;
        case WM_TIMER:
            if (wp == TIMER_REFRESH) { if (g.router.dirty) refreshAll(); }
            else if (wp == TIMER_RESCAN_SOON) { KillTimer(h, TIMER_RESCAN_SOON); rescan(); }
            else if (wp == TIMER_RESCAN) rescan();
            else if (wp == TIMER_SAVE) saveIfChanged();
            return 0;
        case WM_SIZE:
            if (wp == SIZE_MINIMIZED) ShowWindow(h, SW_HIDE);  // keep running in the tray
            return 0;
        case WM_COMMAND:
            onCommand(LOWORD(wp), HIWORD(wp), reinterpret_cast<HWND>(lp));
            return 0;
        case WM_MEASUREITEM: {
            auto* m = reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
            if (m->CtlType == ODT_LISTBOX) m->itemHeight = static_cast<UINT>(S(21));
            return TRUE;
        }
        case WM_DRAWITEM: {
            const auto* d = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            if (d->CtlType == ODT_LISTBOX) drawRow(*d);
            else drawTile(*d);
            return TRUE;
        }
        case WM_CTLCOLORSTATIC: {
            HDC dc = reinterpret_cast<HDC>(wp);
            SetBkMode(dc, TRANSPARENT);
            if (reinterpret_cast<HWND>(lp) == g.status)
                SetTextColor(dc, g.statusOk ? RGB(20, 120, 40) : RGB(190, 30, 30));
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
        }
        case WM_DESTROY:
            stopTick();
            KillTimer(h, TIMER_REFRESH);
            KillTimer(h, TIMER_RESCAN);
            KillTimer(h, TIMER_SAVE);
            closeInput();
            closeOutput();
            saveIfChanged();
            if (g.trayAdded) Shell_NotifyIconW(NIM_DELETE, &g.nid);
            g.trayAdded = false;
            PostQuitMessage(0);
            return 0;
        default: break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

bool createMainWindow(bool visible) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wndProc;
    wc.hInstance = g.inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    wc.lpszClassName = kClassName;
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wc);
    HDC screen = GetDC(nullptr);
    g.dpi = GetDeviceCaps(screen, LOGPIXELSY);
    ReleaseDC(nullptr, screen);
    g.font = CreateFontW(-MulDiv(9, g.dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g.bold = CreateFontW(-MulDiv(9, g.dpi, 72), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g.big = CreateFontW(-MulDiv(10, g.dpi, 72), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc{0, 0, S(kClientW), S(kClientH)};
    AdjustWindowRect(&rc, style, FALSE);
    g.hwnd = CreateWindowExW(0, kClassName, L"MPK225 Chords", style, CW_USEDEFAULT, CW_USEDEFAULT,
                             rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, g.inst, nullptr);
    if (!g.hwnd) return false;
    createControls();
    g.taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    if (visible) ShowWindow(g.hwnd, SW_SHOW);
    return true;
}

// ---- self-test (no MIDI devices touched) ---------------------------------------
int fail(int code, const char* what) {
    std::printf("FAIL %d: %s\n", code, what);
    return code;
}

// Draw the (off-screen) window into a PNG so the layout can be checked without a display.
bool snapshot(const std::wstring& path) {
    if (path.empty()) return true;
    SetWindowPos(g.hwnd, nullptr, -10000, -10000, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    UpdateWindow(g.hwnd);
    for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) DispatchMessageW(&m);
    RECT rc;
    GetWindowRect(g.hwnd, &rc);
    OffsetRect(&rc, -rc.left, -rc.top);
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(dc, bmp);
    SendMessageW(g.hwnd, WM_PRINT, reinterpret_cast<WPARAM>(dc), PRF_NONCLIENT | PRF_CLIENT | PRF_CHILDREN | PRF_ERASEBKGND);
    const BOOL printed = TRUE;
    SelectObject(dc, old);
    bool ok = false;
    if (printed) {
        Gdiplus::GdiplusStartupInput in;
        ULONG_PTR token = 0;
        if (Gdiplus::GdiplusStartup(&token, &in, nullptr) == Gdiplus::Ok) {
            {
                Gdiplus::Bitmap image(bmp, nullptr);
                const CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
                ok = image.Save(path.c_str(), &png, nullptr) == Gdiplus::Ok;
            }
            Gdiplus::GdiplusShutdown(token);
        }
    }
    DeleteObject(bmp);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
    ShowWindow(g.hwnd, SW_HIDE);
    return ok;
}

std::wstring g_snapshot;

int selftest() {
    g.selftest = true;
    applyAppDefaults(g.router);
    std::vector<uint32_t> sent;
    g.capture = &sent;
    ChordRouter& r = g.router;
    // 1. Pass-through with app defaults: pads, knobs, wheels, real-time.
    const uint32_t through[] = {pack(0x99, 36, 100), pack(0x89, 36, 0), pack(0xD9, 40, 0), pack(0xB0, 7, 64),
                                pack(0xB0, 15, 3), pack(0xE0, 0, 64), pack(0xB0, 1, 9), pack(0xB0, 64, 127),
                                pack(0xF8, 0, 0), pack(0xFA, 0, 0), pack(0xFC, 0, 0)};
    for (uint32_t m : through) {
        sent.clear();
        r.consume(m, 0, ShortSender{});
        if (sent.size() != 1 || sent[0] != m) return fail(1, "pass-through changed a message");
    }
    // 2. SMART chord from one key, and its release.
    sent.clear();
    r.consume(pack(0x90, 60, 100), 0, ShortSender{});
    if (sent.size() < 3) return fail(2, "SMART key did not play a chord");
    const size_t on = sent.size();
    sent.clear();
    r.consume(pack(0x80, 60, 0), 0, ShortSender{});
    if (sent.size() != on) return fail(2, "chord release count differs");
    // 3. SysEx forwarded whole.
    sent.clear();
    const uint8_t sx[] = {0xF0, 0x47, 0x00, 0x23, 0x10, 0xF7};
    g.sysex.feed(sx, sizeof(sx), [](const std::vector<uint8_t>& m) { g.router.consumeSysex(m.data(), m.size(), LongSender{}); });
    if (sent.size() != sizeof(sx) || sent[0] != 0x1F0u || sent.back() != 0x1F7u) return fail(3, "SysEx not forwarded");
    // 4. Window: tiles, list, list click, modes. Hidden; no tray, no MIDI ports.
    if (!createMainWindow(false)) return fail(4, "window not created");
    fillPortCombos();
    refreshAll();
    if (g.tile[0].chord != L"Cmaj7" || g.tile[0].numeral != L"Imaj7") return fail(4, "C tile should read Cmaj7 / Imaj7");
    if (g.tile[9].chord != L"Am7" || g.tile[9].numeral != L"vi7") return fail(4, "A tile should read Am7 / vi7");
    if (g.tile[1].inScale || !g.tile[2].inScale) return fail(4, "in-scale marks wrong");
    if (g.selKey != 0) return fail(4, "last played key C should be selected");
    onCommand(ID_TILE0 + 9, BN_CLICKED, g.tiles[9]);
    if (!snapshot(g_snapshot)) return fail(13, "snapshot not written");
    if (g.selKey != 9 || g.rows.empty() || !g.rows[0].header) return fail(5, "A list missing or not grouped");
    if (g.rows[0].name.find(L"Main") != 0) return fail(5, "first group should be Main");
    size_t pick = 0;
    for (size_t i = 0; i < g.rows.size() && !pick; ++i)
        if (!g.rows[i].header && !g.rows[i].current) pick = i;
    if (!pick) return fail(5, "no other chord to choose");
    const std::wstring want = g.rows[pick].name;
    SendMessageW(g.list, LB_SETCURSEL, pick, 0);
    onCommand(ID_LIST, LBN_SELCHANGE, g.list);
    if (g.tile[9].chord != want + L" *") return fail(6, "choosing from the list did not change A's chord");
    onCommand(ID_RESET_KEY, BN_CLICKED, nullptr);
    if (g.tile[9].chord != L"Am7") return fail(6, "reset did not restore A's default");
    onCommand(ID_FREE, BN_CLICKED, g.modeBtn[2]);
    if (r.mode != ChordPlayMode::Free || g.rows.empty() || g.rows[0].name != L"Major") return fail(7, "FREE view");
    onCommand(ID_OFF, BN_CLICKED, g.modeBtn[0]);
    sent.clear();
    r.consume(pack(0x90, 64, 90), 0, ShortSender{});
    if (!r.bypass || sent.size() != 1 || sent[0] != pack(0x90, 64, 90)) return fail(8, "OFF should pass keys raw");
    onCommand(ID_SMART, BN_CLICKED, g.modeBtn[1]);
    sent.clear();
    r.consume(pack(0x80, 64, 0), 0, ShortSender{});
    if (r.bypass || sent.size() != 1 || sent[0] != pack(0x80, 64, 0)) return fail(8, "key held across OFF not released raw");
    // 5. Chord knob option takes only the chosen knob.
    SendMessageW(g.knob, CB_SETCURSEL, 4, 0);
    onCommand(ID_KNOB, CBN_SELCHANGE, g.knob);
    sent.clear();
    r.consume(pack(0xB0, 15, 70), 0, ShortSender{});
    r.consume(pack(0xB0, 14, 70), 0, ShortSender{});
    if (chordKnobOption(r) != 4 || sent.size() != 1 || sent[0] != pack(0xB0, 14, 70)) return fail(9, "chord knob K4");
    // 6. Tray text and the settings file.
    if (trayTip(r, true, true) != L"MPK225 Chords: SMART, C Major") return fail(10, "tray text");
    if (trayTip(r, false, true).find(L"not connected") == std::wstring::npos) return fail(10, "tray text, unplugged");
    ChordRouter copy;
    applyAppDefaults(copy);
    if (loadIni(saveIni(r), copy) != 0 || saveIni(copy) != saveIni(r)) return fail(11, "settings round trip");
    // 7. Every note in every scale and mode gets a tile and a list.
    for (unsigned sc = 0; sc < static_cast<unsigned>(ScaleMode::Count); ++sc)
        for (int mode = 1; mode <= 2; ++mode) {
            setScale(sc);
            setMode(mode);
            for (int pc = 0; pc < 12; ++pc) {
                g.selKey = pc;
                refreshAll();
                if (g.tile[pc].chord.empty() || g.rows.empty()) return fail(12, "empty tile or list");
            }
        }
    DestroyWindow(g.hwnd);
    g.capture = nullptr;
    std::printf("PASS: MPK225 Chords app self-test (pass-through, SMART, SysEx, window, list choice, OFF, "
                "chord knob, tray text, settings)\n");
    return 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    g.inst = inst;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool tray = false, test = false, useIni = true;
    std::string ini = exeDir() + "mpk225-chords-app.ini";
    for (int i = 1; i < argc; ++i) {
        const std::wstring a = argv[i];
        if (a == L"--tray") tray = true;
        else if (a == L"--selftest") test = true;
        else if (a == L"--no-ini") useIni = false;
        else if (a == L"--snapshot" && i + 1 < argc) g_snapshot = argv[++i];
        else if (a == L"--ini" && i + 1 < argc) ini = narrow(argv[++i]);
    }
    LocalFree(argv);
    if (test) {
        // Output already redirected (pipe or file): keep it. Otherwise write to the parent console.
        HANDLE so = GetStdHandle(STD_OUTPUT_HANDLE);
        const bool redirected = so && so != INVALID_HANDLE_VALUE && GetFileType(so) != FILE_TYPE_UNKNOWN &&
                                GetFileType(so) != FILE_TYPE_CHAR;
        if (!redirected && AttachConsole(ATTACH_PARENT_PROCESS)) {
            FILE* f = nullptr;
            freopen_s(&f, "CONOUT$", "w", stdout);
        }
        const int rc = selftest();
        std::fflush(stdout);
        return rc;
    }

    // One copy only: the keyboard input can be opened by one program at a time.
    HANDLE once = CreateMutexW(nullptr, TRUE, L"Local\\MPK225ChordsApp");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND other = FindWindowW(kClassName, nullptr)) PostMessageW(other, WM_APP_SHOW, 0, 0);
        return 0;
    }
    SetProcessDPIAware();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    applyAppDefaults(g.router);
    if (useIni) {
        g.iniPath = ini;
        std::string text;
        if (readFile(ini, text)) {
            const unsigned bad = loadIni(text, g.router);
            g.router.note("Settings loaded from " + ini + (bad ? " (some lines ignored)" : ""));
            g.savedIni = text;
        }
    }
    if (g.router.mode == ChordPlayMode::Fixed) g.router.mode = ChordPlayMode::Smart;
    if (isMpk225PortName(g.router.outputPort)) g.router.outputPort = "loopMIDI Port";

    if (!createMainWindow(!tray)) return 1;
    rescan();
    refreshAll();
    SetTimer(g.hwnd, TIMER_REFRESH, 50, nullptr);
    SetTimer(g.hwnd, TIMER_SAVE, 2000, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(g.hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (g.icon) DestroyIcon(g.icon);
    CoUninitialize();
    if (once) CloseHandle(once);
    return 0;
}
