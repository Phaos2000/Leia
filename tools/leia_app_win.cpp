// Leia: a small Windows app that turns the keys of any MIDI keyboard into chords for any music program (DAW).
//
// It reads one MIDI input, plays SMART or FREE chords from the keys, passes
// everything else through unchanged (pads, knobs, wheels, sustain, transport, SysEx),
// and sends the result to a virtual MIDI port: the Leia port when its driver is installed, else loopMIDI.
// Your music program opens that port instead of the keyboard. No plugin is involved.
//
// Safety: with NEVER SEND TO THE INPUT KEYBOARD ticked (the default) the app refuses any output named
// like the chosen input, so it never sends anything back to the keyboard it reads.
//
// The window is one hand-drawn pixel canvas (include/ChordsGui.h): 720 x 583 pixels in 16 colours,
// a dark and a light theme, shown at 1X or copied pixel for pixel at 2X, 3X or 4X. Every control works from
// the keyboard too.
//
// Build (MSVC, from the repository root):
//   rc /nologo /fo leia.res tools\chords_gui\leia.rc
//   cl /std:c++17 /EHsc /O2 /W4 /MT /Iinclude tools\leia_app_win.cpp
//      /Fe:Leia.exe /link /SUBSYSTEM:WINDOWS leia.res
// Libraries are pulled in with #pragma comment below. The .res holds the icons: 1 SMART, 2 OFF, 3 FREE in
// the light colours (1 is the app icon), 4-6 the same in the dark colours for the tray in the dark theme.
// Without it the app still runs with the stock Windows icon.
// Options: --tray (start hidden in the tray), --ini PATH, --no-ini,
//          --selftest [--snapshot DIR]  (DIR gets the mockups plus chords-live-dark.png / -light.png).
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
#include <windowsx.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <dbt.h>
#include <dwmapi.h>
#include <wtsapi32.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "ChordPresets.h"
#include "IndexedPaintCopy.h"
#include "PlayAnywhere.h"
#include "PlayPadGui.h"
#include "PopupMenuGui.h"
#include "PresetMenu.h"
#include "SequenceMemory.h"
#include "../plugin/source/SequencePanel.h"

#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "wtsapi32.lib")

namespace {

using namespace mpk225;  // the shared chord engine keeps its old namespace (see DESIGN.md)
using namespace chordsgui;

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
// A UTF-8 path as a wide (Unicode) file system path, so folders with letters outside English work.
std::filesystem::path u8p(const std::string& s) {
    std::filesystem::path p;
    (void)utf8Path(s, p);
    return p;
}

// Counter ticks to milliseconds without overflow. ticks * 1000 overflows 64 bits after about
// 106 days of uptime with a 1 GHz counter, so split into whole seconds and the remainder.
uint64_t ticksToMs(uint64_t ticks, uint64_t freq) { return ticks / freq * 1000 + ticks % freq * 1000 / freq; }

uint64_t nowMs() {
    static const LONGLONG freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart; }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return ticksToMs(static_cast<uint64_t>(c.QuadPart), static_cast<uint64_t>(freq));
}
// The same clock in microseconds (STRUM's lateness log). Any thread may call QueryPerformanceCounter.
uint64_t nowUs() {
    static const LONGLONG freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart; }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    const uint64_t t = static_cast<uint64_t>(c.QuadPart), f = static_cast<uint64_t>(freq);
    return t / f * 1000000 + t % f * 1000000 / f;
}

// ---- app state ---------------------------------------------------------------
constexpr wchar_t kClassName[] = L"LeiaApp";
constexpr char kNoInputItem[] = "NONE (PLAY PAD ONLY)";  // KEYBOARD IN for a PC with no MIDI keyboard
constexpr UINT WM_APP_TICK = WM_APP + 1;
constexpr UINT WM_APP_TRAY = WM_APP + 2;
constexpr UINT WM_APP_SHOW = WM_APP + 3;
constexpr UINT WM_APP_KEYS = WM_APP + 4;  // KEYS: ALL WINDOWS: a key the hook handed over (wParam vkey, lParam scan | flags)
constexpr UINT WM_APP_SEQUENCE = WM_APP + 6;
constexpr UINT_PTR TIMER_SEQUENCE = 10;
constexpr UINT WM_APP_CLOCK = WM_APP + 5;  // CLOCK IN: clock bytes wait in the ring (or the driver closed the port)
constexpr UINT_PTR TIMER_REFRESH = 1, TIMER_RESCAN = 2, TIMER_RESCAN_SOON = 3, TIMER_SAVE = 4,  // 5 was the SKETCH flash (gone, Q230)
                   TIMER_ANYWHERE = 6,  // ALL WINDOWS: checks that Windows still runs the keyboard hook
                   TIMER_SCROLL = 7,    // CHORDS FOR's scroll bar held on its track: the next page (Q190)
                   TIMER_STRUM = 8,     // no multimedia timer was free: wakes the window when the strum note is due
                   TIMER_CLOCK = 9;     // CLOCK IN is open: the display's clock readout, ten times a second
constexpr UINT_PTR kMenuBarTimer = 2;   // a pop-up's scroll bar held on its track (timer 1 watches the front window)
constexpr int kAnywhereHotkey = 1;      // RegisterHotKey id of the KEYS switch key (F9)
constexpr unsigned kInBufs = 4, kInBufSize = 4096, kOutBufs = 8;
constexpr DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
// The play pad: a small tool window over every other window (no taskbar button), owned by the main one.
constexpr wchar_t kPadClassName[] = L"LeiaPad";
constexpr DWORD kPadStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
constexpr DWORD kPadExStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW;
// MENU, PRESET and the tray menu: a borderless window Leia draws the pop-up in (include\PopupMenuGui.h).
constexpr wchar_t kMenuClassName[] = L"LeiaMenu";

// Icon resource per mode (0 OFF, 1 SMART, 2 FREE) in each theme's colours; see tools/chords_gui/leia.rc.
constexpr int kModeIconLight[4] = {2, 1, 3, 1};
constexpr int kModeIconDark[4] = {5, 4, 6, 4};
// The settings file of the app before it was called Leia, read once when leia.ini is missing.
constexpr const char* kOldIniName = "mpk225-chords-app.ini";

// Lost: the port was open, but sending to it failed (loopMIDI or the Leia driver restarted, or the port re-created under
// the same name, often without a device-change message). It is closed and reopened by name.
enum class PortState { Open, Missing, Busy, Failed, Refused, Lost };

std::vector<std::string> realInputNames();
std::vector<std::string> realOutputNames();

// Every MIDI call the app makes goes through this table: the real winmm functions, or fakes in the
// self-test, which never touches a real device.
struct MidiApi {
    decltype(&::midiInOpen) inOpen;
    decltype(&::midiInPrepareHeader) inPrepare;
    decltype(&::midiInUnprepareHeader) inUnprepare;
    decltype(&::midiInAddBuffer) inAddBuffer;
    decltype(&::midiInStart) inStart;
    decltype(&::midiInStop) inStop;
    decltype(&::midiInReset) inReset;
    decltype(&::midiInClose) inClose;
    decltype(&::midiOutOpen) outOpen;
    decltype(&::midiOutShortMsg) outShort;
    decltype(&::midiOutPrepareHeader) outPrepare;
    decltype(&::midiOutUnprepareHeader) outUnprepare;
    decltype(&::midiOutLongMsg) outLong;
    decltype(&::midiOutReset) outReset;
    decltype(&::midiOutClose) outClose;
    std::vector<std::string> (*inNames)();
    std::vector<std::string> (*outNames)();
};

const MidiApi kRealMidi{&::midiInOpen,  &::midiInPrepareHeader, &::midiInUnprepareHeader, &::midiInAddBuffer,
                        &::midiInStart, &::midiInStop,          &::midiInReset,           &::midiInClose,
                        &::midiOutOpen, &::midiOutShortMsg,     &::midiOutPrepareHeader,  &::midiOutUnprepareHeader,
                        &::midiOutLongMsg, &::midiOutReset,     &::midiOutClose,          &realInputNames,
                        &realOutputNames};

struct App {
    HINSTANCE inst = nullptr;
    HWND hwnd = nullptr;
    ChordRouter router;
    std::string iniPath;
    std::string savedIni;
    std::string presetDir;  // self-test: a temporary presets folder instead of the one next to the settings file
    bool selftest = false;
    const MidiApi* midi = &kRealMidi;

    HMIDIIN in = nullptr;
    HMIDIOUT out = nullptr;
    leia::ShortDeliveryLedger delivered;
    uint64_t outputGeneration = 0;  // window thread; copied into each timer slot
    std::string inName, outName;
    PortState inState = PortState::Missing, outState = PortState::Missing;
    MIDIHDR inHdr[kInBufs]{};
    char inBuf[kInBufs][kInBufSize]{};
    bool inPrepared[kInBufs]{};
    std::vector<HMIDIIN> closedIn;  // our own closes, whose MM_MIM_CLOSE is still on its way
    MIDIHDR outHdr[kOutBufs]{};
    std::vector<char> outBuf[kOutBufs];
    bool outPrepared[kOutBufs]{};
    unsigned sysexDropped = 0;
    SysexAssembler sysex;
    std::vector<uint32_t>* capture = nullptr;  // selftest: collect output instead of sending

    // STRUM's note sender (strum-plan.md 1.7; see "strum note sender" below). The fields from step to
    // inPaint are shared with the timer callback and read or written only under lock.
    struct StrumOut {
        enum State : uint8_t { Idle, Armed, Sent, Cancelled };
        std::mutex lock;
        std::atomic<State> state{Idle};
        ChordRouter::StrumStep step;   // the note's 0-2 messages, and what they change in the router
        uint64_t dueMs = 0;
        HMIDIOUT port = nullptr;       // where the callback sends (none: the output is not running)
        uint64_t portGeneration = 0;
        uint8_t acceptedCount = 0;    // accepted prefix; capture-only is not transport delivery
        bool failed = false;           // a send failed in the callback: outputFailed() runs on the window thread
        int64_t lateUs = 0;            // how late the note went out
        bool inPaint = false;          // it went out while a window was drawing
        // Window thread only.
        UINT timer = 0;
        bool fake = false, fakePosted = false;  // self-test: a timer driven by hand (strumFire), and its WM_APP_TICK
        std::atomic<bool> painting{false};      // a WM_PAINT is running
        // The lateness log: notes sent by the timer, the largest and the total lateness, and how many went
        // out while a window was drawing.
        uint64_t notes = 0, duringPaint = 0, mismatches = 0;
        int64_t maxLateUs = 0, sumLateUs = 0;
    } strumOut;

    // CLOCK IN (strum-plan.md 2.2): a second MIDI input, read only for its clock bytes. The driver's thread
    // (clockInProc) stores each byte with the time it arrived in the ring; WM_APP_CLOCK hands them to the
    // router on the window thread. head is written only by the callback, tail only by the window thread.
    struct ClockIn {
        HMIDIIN h = nullptr;
        std::string name;
        PortState state = PortState::Missing;
        struct Entry { uint8_t b; uint32_t lost; int64_t us; };
        static constexpr unsigned kRing = 256;
        Entry ring[kRing]{};
        std::atomic<unsigned> head{0}, tail{0};
        std::atomic<uint32_t> dropped{0};  // clock ticks that found the ring full (passed on with the next one)
        std::atomic<bool> posted{false};   // a WM_APP_CLOCK is on its way
        std::atomic<bool> closing{false};  // our own close: its MIM_CLOSE means nothing
        std::atomic<bool> closed{false};   // the driver closed the port: reopen it by name
        bool fake = false;                 // self-test: no window to post to; it drains by hand
        bool period = false;               // timeBeginPeriod(1) is held while it is open
    } clockIn;
    TapTempo tap;  // MENU > TAP

    // Where the main window and the pad were last put by the player (C29), saved as window= and padwindow=.
    bool winSet = false, padSet = false;
    int winX = 0, winY = 0, padX = 0, padY = 0;

    struct LoadUndo {  // the chord setup from before the newest preset load (C27)
        bool valid = false;
        std::string before, after, preset, presetName;
        bool beforeSketch = false;
    } loadUndo;

    NOTIFYICONDATAW nid{};
    bool trayAdded = false;
    unsigned trayCalls = 0;  // shell tray updates made (self-test checks this stays small)
    UINT taskbarCreated = 0;

    std::vector<std::string> inNames, outNames;  // as Windows reports them

    // Window.
    View view;
    Canvas canvas;          // the frame on screen
    Canvas scratchCanvas;   // reused render target; swaps with canvas after each refresh
    std::vector<Control> controlScratch;  // reuses control labels/capacity during window refresh
    bool painted = false;   // canvas holds a real frame
    bool mainRasterDeferred = false;  // model is current, but the hidden window has not been rasterized
    bool testDeferMainRaster = false;  // self-test-only visibility override
    bool refreshTimerOn = false;  // the 50 ms refresh timer runs only while something changes
    bool drawnLight = false;
    bool light = false;
    bool controlColours = true;
    int zoom = kZoomDefault;  // index into kZoomNames
    // Dragging an edge or corner (edgeDrag*): the window held (main or pad), which edge (HTLEFT and so on),
    // and the pointer, window and client size when the drag began.
    HWND dragWnd = nullptr;
    int dragEdge = 0;
    POINT dragStart{};
    RECT dragRect{};
    SIZE dragClient{};
    KnobLearn knob;
    int selKey = 0, seenLastKey = -1;
    unsigned seenKeyPresses = 0, seenChordSteps = 0;
    int pressed = -1;       // control held down by the mouse
    struct SketchDrag {
        MemoryItem item;
        leia::seq::Chord sequenceChord{};
        uint64_t sequenceRevision=0;
        int source = -1, from = -1, size = 0, x = 0, y = 0, pageHover = -1;
        int listPc = -1, listRow = -1;
        Row choice;
        bool active = false;
    } sketchDrag;
    int wheelRest = 0;      // wheel movement short of one notch (touchpads send less than 120 at a time)
    int testPick = -1;  // self-test: the row the next popup menu "chooses" (-1: closed without a choice)
    int helpOpened = -1;  // self-test: the help part the last HELP asked for (-1: none)
    bool statusPress = false;  // the mouse went down on the status line: its release there opens the help
    ScrollHold listBar;        // the mouse held on CHORDS FOR's scroll bar (Q190): a drag or paging
    // Q161: a press outside a pop-up shut it; its release is eaten, so it cannot open the pop-up again (a click
    // on the drop-down that opened the list shuts the list). Cleared by the next press.
    bool eatRelease = false;
    std::string deleteArmedName;  // the saved preset CONFIRM DELETE would delete (only while view.deleteArmed)
    int testThen = -1;  // self-test: the row a MENU drop-down's list then chooses
    bool remember = true;      // MENU > Remember settings (remember= in the settings file)
    bool trayOnClose = false;  // MENU > Stay in tray when closed (trayclose= in the settings file)
    std::string keptIni;       // with Remember settings off: the settings file as it was, rewritten only for the options
    bool saveFailed = false;   // the last save failed (reported once in the status line until a save works)
    unsigned hides = 0;  // times the close button hid the window (the self-test checks it; it does not hide its window)

    // Play pad (MENU > PLAY PAD): the PC keyboard plays notes while the pad is the window in front.
    HWND padHwnd = nullptr;
    Canvas padCanvas{kPadW, kPadH};
    Canvas padScratchCanvas{kPadW, kPadH};
    bool padPainted = false;
    bool padDrawnLight = false;
    QwertyKeys keys;
    bool padActive = false;   // the pad is the active window
    bool padCtrl = false;     // self-test only: Ctrl counts as held for the pad's keys
    std::array<char, 128> padLabels{};  // the pad's cap letters in the PC's keyboard layout (padLayoutLabels)
    int padPressed = -1;      // pad control held down by the mouse
    bool padWanted = false;   // keys=pad: open the pad at start

    // The pad's KEYS: ALL WINDOWS (include\PlayAnywhere.h, "anywhere" in the code): the pad's note rows play
    // while another window has the keyboard. Always PAD IN FRONT at start. hook: the WH_KEYBOARD_LL hook,
    // there only while ALL WINDOWS is on (fakeHook in the self-test).
    PlayAnywhere anywhere;
    HookWitness witness;
    HHOOK hook = nullptr;
    bool fakeHook = false;
    uint8_t anywhereToggle = vk::kF9;  // keysarm=
    bool hotkeyOn = false;           // the toggle key is registered with Windows
    bool rawOn = false;              // raw keyboard input is registered (the witness)
    DWORD lampAt = 0;               // when Leia last pressed Scroll Lock to set its lamp (that press is no toggle)

    // Chord memory (docs/CHORD_MEMORY_STAGES_2_4.md): the sketch, and what is sounding from it. A memory
    // cell, a FITS NEXT cell, PREVIOUS or NEXT sounds while the mouse button or key is held (holdId);
    // keys 1-8 likewise (holdKey: the virtual key that started it).
    leia::seq::SequenceMemory memory;
    leia::plugin::SequenceEditorClient sequenceClient;
    leia::plugin::MemoryMeta sequenceMeta{};
    std::unique_ptr<leia::plugin::SequencePanel> sequencePanel;
    leia::seq::PlanMailbox sequencePlans;
    leia::seq::Transport sequence{sequencePlans};
    uint64_t sequencePlanGeneration=0, sequenceLastUs=0, sequenceDeadline=0, sequencePanicEpoch=0;
    double sequenceClockAnchor=0;
    bool sequenceClockAnchored=false,sequenceReleasing=false;
    unsigned sequenceClock=0,sequenceTempo=120000;
    MMRESULT sequenceTimer=0;
    HWND sequenceWindow=nullptr;
    Canvas sequenceCanvas;
    bool sequencePeriod=false;
    int holdId = -1;
    WPARAM holdKey = 0;
    LearnTarget holdButton = LearnTarget::ChordSelect;  // the learned NEXT / PREVIOUS holding it, if one is
    std::string exportDir;  // self-test: a temporary exports folder instead of the one next to the settings file
    ExportPrefs exportPrefs;  // the EXPORT panel's tempo, step and channel (export= in the settings file)

    // MENU > APP > OPEN LEIA ON STARTUP: whether the Run value names this exe (read at start and after a change).
    // The self-test never touches the registry: fakeStartup stands in for it and startupWrites counts changes.
    bool startup = false;
    bool fakeStartup = false;
    int startupWrites = 0;

    std::string statusRest;  // the problems after the first, last sent to the LATEST line (statusText)
    // The size the player picked (MENU > ZOOM, an edge drag), saved as zoom=. zoom is the size shown.
    int zoomChosen = kZoomDefault;
    bool zoomPicked = false;  // false until a zoom= line is read or a size is picked: then the biggest that fits
};

App g;

// ---- MIDI out ----------------------------------------------------------------
bool outRunning() { return g.out && g.outState == PortState::Open; }

// A send failed: the handle is dead. Only flags are set here (this runs inside the send path);
// rescan() closes and reopens the port by name shortly after. Nothing more is sent until then.
void outputFailed() {
    if (g.outState != PortState::Open) return;
    g.outState = PortState::Lost;
    g.router.note(g.outName + " stopped working: reconnecting");
    g.router.dirty = true;
    if (g.hwnd) SetTimer(g.hwnd, TIMER_RESCAN_SOON, 500, nullptr);
}

void sendShortRaw(uint32_t m) {
    if (g.capture) { g.capture->push_back(m); return; }
    if (outRunning()) {
        if (g.midi->outShort(g.out, m) != MMSYSERR_NOERROR) outputFailed();
        else if (g.delivered.accept(m)) g.router.dirty = true;
    }
}
void settleStrum();
// Every router change on the window thread is handed one of these, so making one first settles STRUM's
// note sender (a waiting timer note is cancelled, or recorded if it already went out): the router never
// changes under a note the timer is about to send.
struct ShortSender {
    ShortSender() { settleStrum(); }
    void operator()(uint32_t m) const { sendShortRaw(m); }
};

// The sequence clock and document run on the native window thread. Only
// one-shot timer wakeups cross threads; MIDI ownership stays in ChordRouter.
void refreshAll();
void sequenceDetach(bool detach);
void sequenceSync(){
    auto& c=g.sequenceClient;
    if(c.revision!=g.memory.generation()){
        c.document.restore(g.memory.document().state(),g.memory.document().nextId());
        c.revision=g.memory.generation();++c.update;
    }
    c.status={g.sequence.armed()?(g.sequence.running()?2ull:1ull):0ull,uint64_t(g.sequence.scope()),g.sequence.sequenceId(),g.sequence.occurrenceId(),g.sequence.playingStep(),g.sequence.repeat(),g.sequenceClock,g.sequenceTempo,g.sequence.pendingStructure()};
    g.sequenceMeta.revision=c.revision;
}
bool sequencePublish(){
    if(g.sequencePlanGeneration==g.memory.generation())return true;
    leia::seq::PlaybackPlan plan;
    if(!leia::seq::compilePlaybackPlan(g.memory.document(),plan)||!g.sequencePlans.publish(std::move(plan)))return false;
    g.sequencePlanGeneration=g.memory.generation();return true;
}
void sequenceRelease(int){ShortSender send;g.router.sequenceOff(send);g.router.dirty=true;}
void sequenceTrigger(int,const leia::seq::Attack& a){
    ShortSender send;const double bpm=g.sequenceClock?g.router.clock.bpm():g.sequenceTempo/1000.;
    const double gateMs=bpm>0?double(a.release-a.onset)*60000./(bpm*leia::seq::ppq):0.;
    g.router.sequenceOn(a.notes.data(),a.velocity.data(),a.count,send,nowMs(),bpm,gateMs);g.router.dirty=true;
}
void sequenceCancelWake(){
    if(g.sequenceTimer){timeKillEvent(g.sequenceTimer);g.sequenceTimer=0;}
    if(g.hwnd)KillTimer(g.hwnd,TIMER_SEQUENCE);
    g.sequenceDeadline=0;
}
void sequenceStop(){
    g.sequence.stop(0,sequenceRelease);sequenceCancelWake();
    if(g.sequencePeriod){timeEndPeriod(1);g.sequencePeriod=false;}
    g.sequenceClockAnchored=false;g.router.dirty=true;
}
void CALLBACK sequenceWake(UINT,UINT,DWORD_PTR data,DWORD_PTR,DWORD_PTR){PostMessageW(reinterpret_cast<HWND>(data),WM_APP_SEQUENCE,0,0);}
void sequenceAdvance(uint64_t now){
    if(!g.sequence.armed())return;
    if(g.router.sequencePanicEpoch!=g.sequencePanicEpoch||(!outRunning()&&!g.capture)){sequenceStop();return;}
    if(!sequencePublish()){sequenceStop();return;}
    double bpm=g.sequenceTempo/1000.;
    bool valid=true;
    if(g.sequenceClock){
        valid=g.clockIn.h&&g.router.clock.canPlaceInTicks(int64_t(now));
        if(valid){
            bpm=g.router.clock.bpm();
            double phase=g.router.clock.tickAtUs(int64_t(now));
            if(!g.sequenceClockAnchored){g.sequenceClockAnchor=phase-double(g.sequence.tickPosition())/40.;g.sequenceClockAnchored=true;g.sequenceLastUs=now?now-1:0;}
            else{
                const double target=(phase-g.sequenceClockAnchor)*40.;
                const double predicted=double(g.sequence.tickPosition())+double(now>=g.sequenceLastUs?now-g.sequenceLastUs:0)*bpm*leia::seq::ppq/60000000.;
                const double correction=(target-predicted)*60./(leia::seq::ppq*.10);
                bpm+=std::clamp(correction,-bpm*.05,bpm*.05);
            }
        }else g.sequenceClockAnchored=false;
    }
    auto elapsed=now>=g.sequenceLastUs?now-g.sequenceLastUs:0;
    // Do not emit a backlog of historical chord attacks after suspend.
    if(elapsed>1000000){sequenceStop();return;}
    if(!elapsed&&!valid)elapsed=1;
    if(elapsed){
        g.sequenceLastUs=now;
        const auto priorStep=g.sequence.playingStep();
        const auto priorState=g.sequence.running();
        const auto priorOccurrence=g.sequence.occurrenceId();
        if(g.sequence.beginBlock(int(elapsed),1000000.,bpm,valid,sequenceRelease)){
            g.sequence.dispatchThrough(int(elapsed)-1,[](int){},sequenceRelease,sequenceTrigger);
            g.sequence.finishBlock();
        }
        if(priorStep!=g.sequence.playingStep()||priorState!=g.sequence.running()||priorOccurrence!=g.sequence.occurrenceId())g.router.dirty=true;
    }
    if(!g.sequence.armed()){sequenceStop();return;}
}
void sequenceArm(){
    if(!g.sequence.armed()||!g.hwnd||g.selftest)return;
    // External clock wakes us on its bytes; a bounded wake detects lost clock.
    const uint64_t now=nowUs();
    int frames=g.sequence.nextDelayFrames();
    uint64_t delay=frames==INT_MAX?100000ull:uint64_t(frames)+1;
    if(g.sequenceClock)delay=std::min<uint64_t>(delay,100000);
    const uint64_t due=now+std::min<uint64_t>(delay,60000000);
    if(g.sequenceDeadline&&g.sequenceDeadline<=due+1000)return;
    sequenceCancelWake();g.sequenceDeadline=due;
    const UINT ms=UINT(std::clamp<uint64_t>((delay+999)/1000,1,60000));
    g.sequenceTimer=timeSetEvent(ms,1,sequenceWake,reinterpret_cast<DWORD_PTR>(g.hwnd),TIME_ONESHOT|TIME_CALLBACK_FUNCTION|TIME_KILL_SYNCHRONOUS);
    if(!g.sequenceTimer)SetTimer(g.hwnd,TIMER_SEQUENCE,ms,nullptr);
}
bool sequenceCommand(const leia::plugin::SequenceCommand& cmd){
    using namespace leia::plugin;using leia::seq::Scope;
    if(!cmd.valid())return false;
    const auto action=static_cast<SequenceAction>(cmd.action);
    if(action==SequenceAction::SetTempo){sequenceAdvance(nowUs());g.sequenceTempo=unsigned(cmd.tempoMilli);sequenceCancelWake();sequenceArm();sequenceSync();return true;}
    auto scope=g.sequence.scope();auto id=g.sequence.sequenceId();
    sequenceStop();g.sequenceClock=unsigned(cmd.clock);g.sequenceTempo=unsigned(cmd.tempoMilli);
    if(action!=SequenceAction::Stop){
        if(action==SequenceAction::PlaySequence){scope=Scope::Sequence;id=cmd.sequence;}
        else if(action==SequenceAction::PlayArrangement){scope=Scope::Arrangement;id=0;}
        else if(scope==Scope::None){sequenceSync();return true;}
        if(!sequencePublish()||!g.sequence.start(scope,id,sequenceRelease))return false;
        g.sequencePanicEpoch=g.router.sequencePanicEpoch;
        g.sequenceLastUs=nowUs()-1;g.sequenceClockAnchored=false;
        if(!g.selftest)g.sequencePeriod=timeBeginPeriod(1)==TIMERR_NOERROR;
        sequenceAdvance(nowUs());sequenceArm();
    }
    sequenceSync();g.router.dirty=true;return true;
}
void sequenceClockByte(uint8_t b,uint64_t us){
    if(!g.sequence.armed()||!g.sequenceClock)return;
    if(b==0xFA){
        auto scope=g.sequence.scope();auto id=g.sequence.sequenceId();
        g.sequence.start(scope,id,sequenceRelease);g.sequenceClockAnchored=false;g.sequenceLastUs=us;
    }else if(b==0xFC||b==0xFF||b==0xFB){g.sequenceClockAnchored=false;g.sequenceLastUs=us;
        g.sequence.beginBlock(1,1000000.,120.,false,sequenceRelease);}
    sequenceCancelWake();
}
void initSequencePanel(){
    if(g.sequencePanel)return;
    g.sequenceClient.poll=[](){sequenceSync();};
    g.sequenceClient.edit=[](leia::seq::EditCommand cmd){
        const bool result=g.memory.editCommand(cmd,cmd.revision);sequenceSync();g.router.dirty=true;return result;
    };
    g.sequenceClient.transport=sequenceCommand;
    g.sequencePanel=std::make_unique<leia::plugin::SequencePanel>(g.sequenceClient,g.sequenceMeta,nullptr,sequenceDetach);
    g.sequencePanel->state.midiClock=true;
    g.sequencePanel->localAudition([](const leia::seq::Chord* chord){
        ShortSender send;if(chord)g.router.auditionOn(chord->memory(),send);else g.router.auditionOff(send);g.router.dirty=true;
    });
    sequenceSync();
}

void sendLongRaw(const uint8_t* data, size_t size) {
    if (g.capture) {
        for (size_t i = 0; i < size; ++i) g.capture->push_back(0x100u | data[i]);
        return;
    }
    if (!outRunning() || size == 0) return;
    if (size > 65536) { ++g.sysexDropped; return; }  // counted, so the status line reports it
    for (unsigned i = 0; i < kOutBufs; ++i) {
        MIDIHDR& h = g.outHdr[i];
        if (g.outPrepared[i]) {
            if (!(h.dwFlags & MHDR_DONE)) continue;
            g.midi->outUnprepare(g.out, &h, sizeof(MIDIHDR));
            g.outPrepared[i] = false;
        }
        g.outBuf[i].assign(data, data + size);
        h = MIDIHDR{};
        h.lpData = g.outBuf[i].data();
        h.dwBufferLength = static_cast<DWORD>(size);
        if (g.midi->outPrepare(g.out, &h, sizeof(MIDIHDR)) != MMSYSERR_NOERROR) {
            outputFailed();
            break;
        }
        g.outPrepared[i] = true;
        if (g.midi->outLong(g.out, &h, sizeof(MIDIHDR)) != MMSYSERR_NOERROR) {
            g.midi->outUnprepare(g.out, &h, sizeof(MIDIHDR));
            g.outPrepared[i] = false;
            outputFailed();
            break;
        }
        return;
    }
    ++g.sysexDropped;
}
struct LongSender {
    void operator()(const uint8_t* d, size_t n) const { sendLongRaw(d, n); }
};

// ---- strum note sender (strum-plan.md 1.7) ------------------------------------
// The next waiting strum note goes out from a one-shot multimedia timer armed for its exact time, so it is
// on time while a window draws. Microsoft's TimeProc page names midiOutShortMsg, PostMessage, timeSetEvent
// and timeKillEvent among the few calls a timer callback may make; the callback makes only those (plus
// QueryPerformanceCounter and a mutex) and touches no router state.
//   1. armStrum (window thread, after each message): the first waiting note's step (its messages, from
//      ChordRouter::nextStep) and time go into the slot, then the timer is armed. A note already due plays
//      at once instead.
//   2. strumFire (the callback): under the lock, unless the slot was cancelled, it sends, marks the slot
//      sent and posts WM_APP_TICK.
//   3. settleStrum (WM_APP_TICK, and before any other router change: see ShortSender): under the lock an
//      armed slot is cancelled; timeKillEvent (TIME_KILL_SYNCHRONOUS: once it returns the callback is not
//      running); a note that had gone out is recorded in the router (takeNextStep) and the window is redrawn.
// So sounding[] always matches what the synth heard, and the window redraws only when a note played.
void strumFire() {
    App::StrumOut& s = g.strumOut;
    {
        std::lock_guard<std::mutex> hold(s.lock);
        if (s.state != App::StrumOut::Armed) return;  // cancelled
        const uint64_t t = nowUs();
        for (uint8_t i = 0; i < s.step.count; ++i) {
            if (g.capture) g.capture->push_back(s.step.msgs[i]);
            else if (s.port) {
                if (g.midi->outShort(s.port, s.step.msgs[i]) != MMSYSERR_NOERROR) { s.failed = true; break; }
                ++s.acceptedCount;
            }
        }
        s.lateUs = static_cast<int64_t>(t) - static_cast<int64_t>(s.dueMs * 1000);
        s.inPaint = s.painting.load();
        s.state = App::StrumOut::Sent;
    }
    if (s.fake) s.fakePosted = true;
    else if (g.hwnd) PostMessageW(g.hwnd, WM_APP_TICK, 0, 0);  // no window (the self-test): it polls the slot
}
void CALLBACK strumTimerProc(UINT, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR) { strumFire(); }

void settleStrum() {
    App::StrumOut& s = g.strumOut;
    if (s.state == App::StrumOut::Idle) return;
    bool wentOut;
    {
        std::lock_guard<std::mutex> hold(s.lock);
        wentOut = s.state == App::StrumOut::Sent;
        if (!wentOut) s.state = App::StrumOut::Cancelled;
    }
    // A timer that fired is gone already (its number may be reused), so only an unfired one is killed.
    if (s.timer && !wentOut && !s.fake) timeKillEvent(s.timer);
    s.timer = 0;
    if (wentOut) {
        if (!g.router.takeNextStep(s.step)) {  // cannot happen (every change settles first); counted for the self-test
            ++s.mismatches;
            g.router.takeStep(s.step);
        }
        ++s.notes;
        s.sumLateUs += s.lateUs;
        if (s.lateUs > s.maxLateUs) s.maxLateUs = s.lateUs;
        if (s.inPaint) ++s.duringPaint;
        if (s.portGeneration == g.outputGeneration)
            for (uint8_t i = 0; i < s.acceptedCount; ++i) g.delivered.accept(s.step.msgs[i]);
        if (s.failed && s.portGeneration == g.outputGeneration) outputFailed();
        g.router.dirty = true;
    }
    std::lock_guard<std::mutex> hold(s.lock);
    s.state = App::StrumOut::Idle;
    s.failed = false;
}

void armStrum() {
    App::StrumOut& s = g.strumOut;
    if (s.state != App::StrumOut::Idle) return;
    while (g.router.needsTick()) {
        const uint64_t due = g.router.pending.front().due;
        const int64_t waitUs = static_cast<int64_t>(due * 1000) - static_cast<int64_t>(nowUs());
        if (waitUs <= 500 && !s.fake) {  // due now, or overdue after a long message: it plays here and now
            ShortSender send;
            g.router.playPending(g.router.pending.front(), send);
            g.router.pending.erase(g.router.pending.begin());
            g.router.dirty = true;
            continue;
        }
        {
            std::lock_guard<std::mutex> hold(s.lock);
            s.step = g.router.nextStep();
            s.dueMs = due;
            s.port = outRunning() ? g.out : nullptr;
            s.portGeneration = g.outputGeneration;
            s.acceptedCount = 0;
            s.failed = false;
            s.state = App::StrumOut::Armed;
        }
        if (s.fake) { s.timer = 1; return; }
        // Rounded to the nearest millisecond, the timer's step: the note goes out within half a millisecond
        // of its time either way, plus the timer's own jitter.
        const UINT delay = static_cast<UINT>(std::min<int64_t>((waitUs + 500) / 1000, 60000));
        s.timer = timeSetEvent(delay, 1, strumTimerProc, 0, TIME_ONESHOT | TIME_CALLBACK_FUNCTION | TIME_KILL_SYNCHRONOUS);
        if (s.timer) return;
        // No multimedia timer free: the note waits for the next message and plays then (late, never lost).
        std::lock_guard<std::mutex> hold(s.lock);
        s.state = App::StrumOut::Idle;
        if (g.hwnd) SetTimer(g.hwnd, TIMER_STRUM, delay, nullptr);
        return;
    }
}

// The lateness log, for the LATEST line (when STRUM is switched off) and the self-test.
std::string strumTimingText() {
    const App::StrumOut& s = g.strumOut;
    if (!s.notes) return std::string();
    char t[160];
    std::snprintf(t, sizeof(t), "STRUM timing: %llu notes, at most %.2f ms late, %.2f ms on average, %llu while drawing",
                  static_cast<unsigned long long>(s.notes), static_cast<double>(s.maxLateUs) / 1000.0,
                  static_cast<double>(s.sumLateUs) / 1000.0 / static_cast<double>(s.notes),
                  static_cast<unsigned long long>(s.duringPaint));
    return t;
}
// RAII: a WM_PAINT is running (the lateness log counts notes sent meanwhile).
struct PaintMark {
    PaintMark() { g.strumOut.painting = true; }
    ~PaintMark() { g.strumOut.painting = false; }
};

// ---- ports -------------------------------------------------------------------
std::vector<std::string> realInputNames() {
    std::vector<std::string> v;
    const UINT n = midiInGetNumDevs();
    for (UINT i = 0; i < n; ++i) {
        MIDIINCAPSW c{};
        v.push_back(midiInGetDevCapsW(i, &c, sizeof(c)) == MMSYSERR_NOERROR ? narrow(c.szPname) : std::string());
    }
    return v;
}
std::vector<std::string> realOutputNames() {
    std::vector<std::string> v;
    const UINT n = midiOutGetNumDevs();
    for (UINT i = 0; i < n; ++i) {
        MIDIOUTCAPSW c{};
        v.push_back(midiOutGetDevCapsW(i, &c, sizeof(c)) == MMSYSERR_NOERROR ? narrow(c.szPname) : std::string());
    }
    return v;
}
std::vector<std::string> inputNames() { return g.midi->inNames(); }
std::vector<std::string> outputNames() { return g.midi->outNames(); }

void closeInput() {
    if (!g.in) return;
    g.midi->inStop(g.in);
    g.midi->inReset(g.in);
    for (unsigned i = 0; i < kInBufs; ++i)
        if (g.inPrepared[i]) { g.midi->inUnprepare(g.in, &g.inHdr[i], sizeof(MIDIHDR)); g.inPrepared[i] = false; }
    g.midi->inClose(g.in);
    // The close notice is posted, so it arrives after a new open that may reuse this handle value.
    if (g.closedIn.size() >= 8) g.closedIn.erase(g.closedIn.begin());
    g.closedIn.push_back(g.in);
    g.in = nullptr;
    g.inName.clear();
    // The MIDI keyboard's chords (latched ones too) and its raw notes end; whatever the PC
    // keyboard holds on the play pad keeps sounding.
    g.router.releaseSource(KeySource::Midi, nowMs(), ShortSender{});
}

void closeOutput() {
    sequenceStop();
    if (!g.out) return;
    // Note-offs first for raw notes and chords, so the port does not rely on its reset alone.
    g.router.releaseRawHeld(ShortSender{});
    g.router.stop(ShortSender{});  // nothing is sent when the port is Lost
    g.midi->outReset(g.out);
    for (unsigned i = 0; i < kOutBufs; ++i)
        if (g.outPrepared[i]) { g.midi->outUnprepare(g.out, &g.outHdr[i], sizeof(MIDIHDR)); g.outPrepared[i] = false; }
    g.midi->outClose(g.out);
    g.out = nullptr;
    ++g.outputGeneration;
    g.delivered.clear();
    g.outName.clear();
}

PortState openInput(UINT id, const std::string& name) {
    HMIDIIN h = nullptr;
    const MMRESULT r = g.midi->inOpen(&h, id, reinterpret_cast<DWORD_PTR>(g.hwnd), 0, CALLBACK_WINDOW);
    if (r == MMSYSERR_ALLOCATED) return PortState::Busy;
    if (r != MMSYSERR_NOERROR) return PortState::Failed;
    g.in = h;
    for (unsigned i = 0; i < kInBufs; ++i) {
        g.inHdr[i] = MIDIHDR{};
        g.inHdr[i].lpData = g.inBuf[i];
        g.inHdr[i].dwBufferLength = kInBufSize;
        if (g.midi->inPrepare(h, &g.inHdr[i], sizeof(MIDIHDR)) != MMSYSERR_NOERROR) continue;
        g.inPrepared[i] = true;
        g.midi->inAddBuffer(h, &g.inHdr[i], sizeof(MIDIHDR));
    }
    g.sysex = SysexAssembler{};
    if (g.midi->inStart(h) != MMSYSERR_NOERROR) { closeInput(); return PortState::Failed; }
    g.inName = name;
    return PortState::Open;
}

// NEVER SEND TO THE INPUT KEYBOARD: an output named like the chosen (or open) input is refused.
bool outputRefused(const std::string& name) {
    return outputBlocked(g.router.protectInput, g.router.inputPort, name) ||
           outputBlocked(g.router.protectInput, g.inName, name);
}

PortState openOutput(UINT id, const std::string& name) {
    if (outputRefused(name)) return PortState::Refused;  // never send anything back to the keyboard
    HMIDIOUT h = nullptr;
    const MMRESULT r = g.midi->outOpen(&h, id, 0, 0, CALLBACK_NULL);
    if (r == MMSYSERR_ALLOCATED) return PortState::Busy;
    if (r != MMSYSERR_NOERROR) return PortState::Failed;
    g.out = h;
    ++g.outputGeneration;
    g.delivered.clear();
    g.outName = name;
    return PortState::Open;
}

// ---- CLOCK IN (strum-plan.md 2.2) --------------------------------------------
// Never SEND TO's port (its input side carries what Leia sends), never the Leia port, never KEYBOARD IN's.
bool clockRefused(const std::string& name) {
    return isLeiaPort(name) || samePortName(name, g.router.outputPort) || samePortName(name, g.router.inputPort) ||
           (g.in && samePortName(name, g.inName));
}
// The inputs CLOCK IN may list.
std::vector<std::string> clockChoices() {
    std::vector<std::string> v{"NONE"};
    for (const std::string& n : g.inNames)
        if (!n.empty() && !clockRefused(n)) v.push_back(n);
    return v;
}

// The driver's thread. Microsoft's MidiInProc page allows only a few calls here (PostMessage among them),
// so it stores the byte and its time, and posts once until the window thread has drained the ring.
void clockInPost() {
    App::ClockIn& c = g.clockIn;
    if (!c.posted.exchange(true) && !c.fake && g.hwnd) PostMessageW(g.hwnd, WM_APP_CLOCK, 0, 0);
}
void clockInByte(uint8_t b, int64_t us) {
    if (b != 0xF8 && b != 0xFA && b != 0xFB && b != 0xFC && b != 0xFF) return;
    App::ClockIn& c = g.clockIn;
    const unsigned h = c.head.load(std::memory_order_relaxed);
    if (h - c.tail.load(std::memory_order_acquire) >= App::ClockIn::kRing) {
        if (b == 0xF8) c.dropped.fetch_add(1);  // a full ring: the router hears of the gap with the next tick
    } else {
        c.ring[h % App::ClockIn::kRing] = App::ClockIn::Entry{b, b == 0xF8 ? c.dropped.exchange(0) : 0u, us};
        c.head.store(h + 1, std::memory_order_release);
    }
    clockInPost();
}
void CALLBACK clockInProc(HMIDIIN, UINT msg, DWORD_PTR, DWORD_PTR p1, DWORD_PTR) {
    if (msg == MIM_DATA) clockInByte(static_cast<uint8_t>(p1 & 0xFF), static_cast<int64_t>(nowUs()));
    else if (msg == MIM_CLOSE && !g.clockIn.closing.load()) { g.clockIn.closed = true; clockInPost(); }
}

void closeClock() {
    App::ClockIn& c = g.clockIn;
    if (!c.h) return;
    c.closing = true;  // its MIM_CLOSE comes during midiInClose
    g.midi->inStop(c.h);
    g.midi->inReset(c.h);
    g.midi->inClose(c.h);
    c.h = nullptr;
    c.name.clear();
    c.tail.store(c.head.load());  // no more callbacks: whatever waits is dropped
    c.dropped = 0;
    c.closed = false;
    if (c.period) timeEndPeriod(1);
    c.period = false;
    if (g.hwnd) KillTimer(g.hwnd, TIMER_CLOCK);
    g.router.clockPortLost();
}

PortState openClock(UINT id, const std::string& name) {
    App::ClockIn& c = g.clockIn;
    (void)nowUs();  // its clock frequency is read here, never first on the driver's thread
    c.head = 0, c.tail = 0, c.dropped = 0;
    c.posted = false, c.closing = false, c.closed = false;
    HMIDIIN h = nullptr;
    const MMRESULT r = g.midi->inOpen(&h, id, reinterpret_cast<DWORD_PTR>(&clockInProc), 0, CALLBACK_FUNCTION);
    if (r == MMSYSERR_ALLOCATED) return PortState::Busy;
    if (r != MMSYSERR_NOERROR) return PortState::Failed;
    c.h = h;
    c.name = name;
    if (g.midi->inStart(h) != MMSYSERR_NOERROR) { closeClock(); return PortState::Failed; }
    // strum-plan.md 2.2: a 1 ms system timer while CLOCK IN is open, so the driver's callbacks (and their
    // time stamps) are not held back to the default 15.6 ms tick. Not in the self-test.
    c.period = !c.fake && timeBeginPeriod(1) == TIMERR_NOERROR;
    if (g.hwnd) SetTimer(g.hwnd, TIMER_CLOCK, 100, nullptr);
    g.router.clockPortLost();  // a new port: no tempo until its clock runs
    return PortState::Open;
}

// WM_APP_CLOCK (and the self-test): the waiting bytes go to the router in order. A strum note waiting on the
// timer is settled first, because a tick can move it; wndProc re-arms the timer after every message.
void drainClock() {
    App::ClockIn& c = g.clockIn;
    c.posted = false;  // bytes from here on post again
    unsigned t = c.tail.load(std::memory_order_relaxed);
    const unsigned head = c.head.load(std::memory_order_acquire);
    if (t != head && c.h) {
        settleStrum();
        for (; t != head; ++t) {
            const App::ClockIn::Entry e = c.ring[t % App::ClockIn::kRing];
            g.router.clockByte(e.b, e.us, e.lost);
            sequenceClockByte(e.b,uint64_t(e.us));
        }
    }
    c.tail.store(head, std::memory_order_release);
    if (c.closed.exchange(false) && c.h) {  // fast unplug and replug: the name may still be listed
        const std::string name = c.name;
        closeClock();
        c.state = PortState::Missing;
        g.router.note("CLOCK IN: " + name + " was closed by the driver: reconnecting");
        if (g.hwnd) SetTimer(g.hwnd, TIMER_RESCAN_SOON, 300, nullptr);
    }
}

// The display's readout next to OUT (empty: CLOCK IN is NONE). True: it changed.
bool clockReadoutNow() {
    bool running = false;
    const std::string t = clockReadout(g.router, static_cast<int64_t>(nowUs()), g.clockIn.h != nullptr, running);
    if (t == g.view.clockText && running == g.view.clockRunning) return false;
    if (g.view.clockRunning && !running) g.router.keepClockTempo();  // stopped or lost: TEMPO keeps its tempo (M134)
    g.view.clockText = t;
    g.view.clockRunning = running;
    return true;
}

void refreshAll();
void updateTray();
void refreshPad();
void sizePad();
POINT toCanvas(int x, int y);

// Find the wanted ports by name and (re)open whatever is missing. Called at start,
// after device changes (unplug / replug) and every 2 s while something is missing.
void rescan() {
    if (g.selftest && g.midi == &kRealMidi) return;  // the self-test runs this only against fake ports
    g.inNames = inputNames();
    g.outNames = outputNames();
    // Not picked by the user: the Leia port when its driver is installed, else "loopMIDI Port".
    const std::string wantOutName = chooseOutputPort(g.outNames, g.router.outputPort, g.router.outputChosen);
    if (wantOutName != g.router.outputPort) {
        g.router.outputPort = wantOutName;
        g.router.note("Output: " + wantOutName + (isLeiaPort(wantOutName) ? " (the Leia port is installed)" : ""));
    }
    if (g.out && !samePortName(g.outName, g.router.outputPort)) closeOutput();  // the output changed: reopen below
    if (isLeiaPort(g.router.inputPort)) {  // Leia's own chords come back on that port: never read them as keys
        closeInput();
        g.router.note("The Leia port carries Leia's own chords: it is never the keyboard input");
        g.router.inputPort.clear();
    }
    if (!g.router.inputChosen) {  // not picked by the user: an MPK225 if one is plugged in, else the first keyboard
        const int pick = pickAutoInput(g.inNames, g.router.outputPort);
        if (pick >= 0 && !samePortName(g.inNames[static_cast<size_t>(pick)], g.router.inputPort) &&
            (findPortByName(g.inNames, g.router.inputPort) < 0 || isMpk225Port(g.inNames[static_cast<size_t>(pick)]))) {
            closeInput();
            g.router.inputPort = g.inNames[static_cast<size_t>(pick)];
            g.router.note("Keyboard in: " + g.router.inputPort + " (AUTO: picked until you choose one in KEYBOARD IN)");
        }
    }
    const bool noInput = g.router.inputChosen && g.router.inputPort.empty();  // NONE (PLAY PAD ONLY)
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
    g.knob.k5Port = g.in && isMpk225Port(g.inName);  // K5 is taken by itself only on an MPK225
    const int wantOut = findPortByName(g.outNames, g.router.outputPort);
    if (g.out && wantOut < 0) {
        closeOutput();
        g.router.note("Output port gone: waiting for " + g.router.outputPort);
    } else if (g.out && g.outState == PortState::Lost) {
        closeOutput();  // the name is still listed, but the old handle is dead: reopen it below
    } else if (g.out && outputRefused(g.outName)) {
        closeOutput();  // the input changed to the keyboard behind this output: stop sending to it
        g.router.note("Stopped sending to " + g.router.outputPort + ": it is the input keyboard");
    }
    if (!g.out) {
        if (wantOut < 0) g.outState = PortState::Missing;
        else {
            g.outState = openOutput(static_cast<UINT>(wantOut), g.outNames[static_cast<size_t>(wantOut)]);
            if (g.outState == PortState::Open) g.router.note("Sending to " + g.outName);
        }
    }
    // CLOCK IN: closed when NONE, changed, gone or now refused (KEYBOARD IN or SEND TO moved onto it).
    const std::string& cp = g.router.clockPort;
    const int wantClock = cp.empty() ? -1 : findPortByName(g.inNames, cp);
    if (g.clockIn.h && (cp.empty() || !samePortName(g.clockIn.name, cp) || clockRefused(cp))) closeClock();
    if (g.clockIn.h && wantClock < 0) {
        closeClock();
        g.router.note("CLOCK IN disconnected: waiting for " + cp);
    }
    if (!g.clockIn.h) {
        if (cp.empty() || wantClock < 0) g.clockIn.state = PortState::Missing;
        else if (clockRefused(cp)) g.clockIn.state = PortState::Refused;
        else {
            g.clockIn.state = openClock(static_cast<UINT>(wantClock), g.inNames[static_cast<size_t>(wantClock)]);
            if (g.clockIn.state == PortState::Open) g.router.note("CLOCK IN: following the clock on " + g.clockIn.name);
        }
    }
    const bool clockWaiting = !cp.empty() && !g.clockIn.h && g.clockIn.state != PortState::Refused;
    (void)clockReadoutNow();
    if ((!g.in && !noInput) || !g.out || clockWaiting) SetTimer(g.hwnd, TIMER_RESCAN, 2000, nullptr);  // NONE waits for no input
    else KillTimer(g.hwnd, TIMER_RESCAN);
    g.router.dirty = true;
}

// The status line: at most kStatusMax characters, all capitals, the first problem only; any other problem
// goes to the LATEST line once, when the set of problems changes. Names no other program (audit item 1).
constexpr size_t kStatusMax = 115;
std::string fitStatus(const std::string& longer, const std::string& shorter) {
    const std::string& s = longer.size() <= kStatusMax ? longer : shorter;
    return s.size() <= kStatusMax ? s : s.substr(0, kStatusMax - 3) + "...";
}
std::string statusText(bool& ok) {
    std::vector<std::string> problems;
    auto add = [&](const std::string& longer, const std::string& shorter) { problems.push_back(fitStatus(longer, shorter)); };
    const std::string inN = upper(g.router.inputPort);
    const std::string outN = upper(g.router.outputPort);
    const bool noInput = g.router.inputChosen && inN.empty();  // KEYBOARD IN: NONE (PLAY PAD ONLY)
    switch (g.inState) {
        case PortState::Open: break;
        case PortState::Missing:
            if (noInput) break;
            if (inN.empty()) add("KEYBOARD IN MISSING: PLUG A MIDI KEYBOARD IN, OR PICK NONE (PLAY PAD ONLY) IN KEYBOARD IN", "");
            else add("KEYBOARD IN MISSING: " + inN + " NOT FOUND. PLUG IT IN, OR PICK ANOTHER IN KEYBOARD IN",
                     "KEYBOARD IN MISSING: " + inN + " NOT FOUND");
            break;
        case PortState::Busy:
            add("KEYBOARD IN IN USE: " + inN + " IS OPEN IN ANOTHER PROGRAM. UNTICK IT THERE AS A MIDI INPUT",
                "KEYBOARD IN IN USE: " + inN + " IS OPEN IN ANOTHER PROGRAM");
            break;
        default:
            add("KEYBOARD IN REFUSED: " + inN + " COULD NOT BE OPENED. UNPLUG IT AND PLUG IT IN AGAIN",
                "KEYBOARD IN REFUSED: " + inN + " COULD NOT BE OPENED");
            break;
    }
    switch (g.outState) {
        case PortState::Open: break;
        case PortState::Missing:
            if (isLeiaPort(outN)) add("NO OUTPUT: " + outN + " NOT FOUND. PICK ANOTHER IN SEND TO", "");
            else add("NO OUTPUT: " + outN + " NOT FOUND. INSTALL A VIRTUAL MIDI CABLE (MENU > HELP) OR PICK ANOTHER IN SEND TO",
                     "NO OUTPUT: " + outN + " NOT FOUND. INSTALL A VIRTUAL MIDI CABLE OR PICK ANOTHER IN SEND TO");
            break;
        case PortState::Busy:
            add("SEND TO IN USE: " + outN + " IS OPEN IN ANOTHER PROGRAM. CLOSE IT THERE, OR PICK ANOTHER IN SEND TO",
                "SEND TO IN USE: " + outN + " IS OPEN IN ANOTHER PROGRAM");
            break;
        case PortState::Refused:
            add("SEND TO REFUSED: " + outN + " IS THE INPUT KEYBOARD (NEVER SEND TO THE INPUT KEYBOARD). PICK ANOTHER",
                "SEND TO REFUSED: " + outN + " IS THE INPUT KEYBOARD (NEVER SEND)");
            break;
        case PortState::Lost: add("SEND TO LOST: " + outN + " STOPPED WORKING. RECONNECTING", ""); break;
        default:
            add("SEND TO REFUSED: " + outN + " COULD NOT BE OPENED. PICK ANOTHER IN SEND TO",
                "SEND TO REFUSED: " + outN + " COULD NOT BE OPENED");
            break;
    }
    // CLOCK IN: a problem only while a port is chosen and not open (strums then use TEMPO, which keeps the
    // clock's last tempo).
    const std::string clkN = upper(g.router.clockPort);
    if (!clkN.empty() && !g.clockIn.h) switch (g.clockIn.state) {
        case PortState::Busy:
            add("CLOCK IN IN USE: " + clkN + " IS OPEN IN ANOTHER PROGRAM. STRUMS USE TEMPO",
                "CLOCK IN IN USE: " + clkN);
            break;
        case PortState::Refused:
            add("CLOCK IN REFUSED: " + clkN + " IS SEND TO, KEYBOARD IN OR THE LEIA PORT. PICK ANOTHER IN MENU > CLOCK IN",
                "CLOCK IN REFUSED: " + clkN);
            break;
        case PortState::Failed:
            add("CLOCK IN REFUSED: " + clkN + " COULD NOT BE OPENED. PICK ANOTHER IN MENU > CLOCK IN",
                "CLOCK IN REFUSED: " + clkN);
            break;
        default:
            add("CLOCK IN MISSING: " + clkN + " NOT FOUND. STRUMS USE TEMPO UNTIL IT IS BACK",
                "CLOCK IN MISSING: " + clkN + " NOT FOUND");
            break;
    }
    ok = problems.empty();
    std::string rest;
    for (size_t i = 1; i < problems.size(); ++i) rest += (rest.empty() ? "ALSO: " : "  |  ") + problems[i];
    if (rest != g.statusRest) {
        g.statusRest = rest;
        if (!rest.empty()) g.router.note(rest);
    }
    if (ok) {
        const std::string in = noInput ? std::string("PLAY PAD") : upper(g.inName), out = upper(g.outName);
        return fitStatus("RUNNING: " + in + "  ->  CHORDS  ->  " + out + ".  IN YOUR MUSIC PROGRAM, USE " + out + " AS THE MIDI INPUT.",
                         "RUNNING: " + in + "  ->  CHORDS  ->  " + out);
    }
    return problems.front();
}

// ---- settings ----------------------------------------------------------------
// Full path of this exe. The buffer grows while the call reports it was cut off, so install
// folders deeper than MAX_PATH still work. start is the first buffer size (small in the self-test).
std::wstring exePath(DWORD start = MAX_PATH) {
    std::wstring p(start ? start : 1, wchar_t(0));
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, p.data(), static_cast<DWORD>(p.size()));
        if (n == 0) return std::wstring();
        if (n < p.size()) { p.resize(n); return p; }  // n == size means cut off
        if (p.size() >= 32768) return std::wstring();  // longer than any Windows path
        p.resize(p.size() * 2);
    }
}

std::string exeDir() {
    const std::wstring w = exePath();
    const size_t slash = w.find_last_of(L"\\/");
    return narrow(slash == std::wstring::npos ? std::wstring() : w.substr(0, slash + 1));
}

KeysPrefs currentKeysPrefs() {
    KeysPrefs k;
    k.pad = g.padWanted;  // open or closed by the user (closing the app with the pad open keeps keys=pad)
    k.octave = g.keys.octave;
    k.velocity = g.keys.velocity;
    k.accent = g.keys.accent;
    k.panic = g.keys.panicKey;
    k.panic2 = g.keys.panicKey2;
    k.arm = g.anywhereToggle;
    return k;
}

std::string settingsText() {
    return saveIni(g.router) + guiIni(g.light, g.zoomPicked ? g.zoomChosen : -1, g.knob, g.view.preset,g.controlColours) +
           placesIni(g.winSet, g.winX, g.winY, g.padSet, g.padX, g.padY) + keysIni(currentKeysPrefs()) +
           exportIni(g.exportPrefs) + optionsIni(g.remember, g.trayOnClose) + g.memory.saveLines();
}

// With Remember settings off only the option lines and the sketch are written: the sketch is the
// player's work, not a setting, so it is kept whatever Remember settings says.
void saveIfChanged() {
    if (g.iniPath.empty()) return;
    const std::string text = g.remember ? settingsText()
                                        : withoutMemLines(replaceOptionsIni(g.keptIni, g.remember, g.trayOnClose)) +
                                              g.memory.saveLines();
    if (text == g.savedIni) return;
    if (writeFile(g.iniPath, text)) {
        g.savedIni = text;
        if (g.saveFailed) g.router.note("Settings saved to " + g.iniPath);
        g.saveFailed = false;
    } else if (!g.saveFailed) {
        g.saveFailed = true;
        g.router.note("SETTINGS NOT SAVED: " + g.iniPath + " could not be written (disk full or read-only?)");
        g.router.dirty = true;
    }
}

// Reads the settings file. When it is missing and oldIni (the settings of the app before it was called
// Leia) exists, that one is read once and saved straight away under the new name; the old file is kept.
// The presets folder is presets\ next to the settings file under both names, so presets need no move.
bool loadSettings(const std::string& ini, const std::string& oldIni) {
    g.iniPath = ini;
    std::string text;
    bool fromOld = false;
    if (!readSettingsWithFallback(ini, oldIni, text, fromOld)) return false;
    GuiPrefs p;
    KnobLearn knob = g.knob;
    const std::string rest = splitGuiIni(withoutMemLines(text), p, knob);  // the memory lines are read below
    g.remember = p.remember;
    g.trayOnClose = p.trayOnClose;
    if (!p.remember) {  // start from the defaults; the file is kept as it is apart from the option lines
        g.keptIni = g.savedIni = text;
        g.memory.loadText(text);  // the sketch is loaded either way
        g.router.note("Settings not loaded: Remember settings is off (MENU); the sketch is loaded");
        return true;
    }
    g.knob = knob;
    g.keys.octave = p.keys.octave;
    g.keys.velocity = p.keys.velocity;
    g.keys.accent = p.keys.accent;
    g.keys.panicKey = p.keys.panic;
    g.keys.panicKey2 = p.keys.panic2;
    g.anywhereToggle = p.keys.arm;
    if (p.keys.droppedScrollLock)  // bug 10: Scroll Lock is never a panic key
        g.router.note("Scroll Lock is no longer a panic key: the settings line was dropped (Pause and Escape still are)");
    g.padWanted = p.keys.pad;
    const unsigned bad = loadIni(rest, g.router) + g.memory.loadText(text);
    finishKnobLoad(g.router, g.knob, p);
    if (p.themeSet) g.light = p.light;
    g.controlColours=p.controlColours;
    g.zoom = p.zoom;
    g.zoomChosen = p.zoom;  // the size picked; the size shown follows it (shownZoom)
    g.zoomPicked = p.zoomSet;
    g.exportPrefs = p.exportPrefs;
    g.winSet = p.winSet;
    g.winX = p.winX;
    g.winY = p.winY;
    g.padSet = p.padSet;
    g.padX = p.padX;
    g.padY = p.padY;
    if (presetNameOk(p.preset)) g.view.preset = g.view.presetName = currentPresetName(p.preset);
    if (fromOld) {
        const std::string now = settingsText();
        if (writeFile(ini, now)) g.savedIni = now;
        g.router.note("Settings brought over from the earlier version and saved to " + ini + (bad ? " (some lines ignored)" : ""));
    } else {
        g.router.note("Settings loaded from " + ini + (bad ? " (some lines ignored)" : ""));
        g.savedIni = text;
    }
    return true;
}

// Windows' own app theme (Settings > Personalisation > Colours), used until the user picks one here.
bool systemPrefersLight() {
    DWORD value = 1, size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS)
        return value != 0;
    return true;
}

// ---- icons and tray ----------------------------------------------------------
HICON resourceIcon(int id, bool tiny) {
    const int cx = GetSystemMetrics(tiny ? SM_CXSMICON : SM_CXICON), cy = GetSystemMetrics(tiny ? SM_CYSMICON : SM_CYICON);
    return static_cast<HICON>(LoadImageW(g.inst, MAKEINTRESOURCEW(id), IMAGE_ICON, cx, cy, LR_SHARED));
}
HICON appIcon(int id, bool tiny) {
    HICON i = resourceIcon(id, tiny);
    return i ? i : LoadIconW(nullptr, IDI_APPLICATION);
}

// The tray icon for the current mode, in the colours of the app's theme.
int trayIconId() { return (g.light ? kModeIconLight : kModeIconDark)[modeIndex(g.router)]; }

// KEYS: ALL WINDOWS on: the mode icon with an accent square in its top-right corner, made once per icon and kept.
HICON anywhereIcon(int id) {
    static HICON made[8]{};
    if (id < 0 || id >= 8) return appIcon(id, true);
    if (made[id]) return made[id];
    HICON base = appIcon(id, true);
    const int cx = GetSystemMetrics(SM_CXSMICON), cy = GetSystemMetrics(SM_CYSMICON);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = cx;
    bi.bmiHeader.biHeight = -cy;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HDC screen = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, screen);
    HBITMAP mask = CreateBitmap(cx, cy, 1, 1, nullptr);
    if (!color || !bits || !mask) {
        if (color) DeleteObject(color);
        if (mask) DeleteObject(mask);
        return base;
    }
    HDC dc = CreateCompatibleDC(nullptr);
    HGDIOBJ old = SelectObject(dc, color);
    std::memset(bits, 0, static_cast<size_t>(cx) * cy * 4);
    DrawIconEx(dc, 0, 0, base, cx, cy, 0, nullptr, DI_NORMAL);
    GdiFlush();
    const uint32_t a = palette(g.light)[R_ACCENT];  // 0x00RRGGBB, as a DIB pixel wants it
    uint32_t* px = static_cast<uint32_t*>(bits);
    const int s = std::max(4, cx * 7 / 16);  // the square: 7 of 16 pixels, with a 1-pixel dark rim
    for (int y = 0; y < s; ++y)
        for (int x = cx - s; x < cx; ++x) {
            const bool rim = y == s - 1 || x == cx - s;
            px[y * cx + x] = 0xFF000000u | (rim ? 0x000000u : (a & 0xFFFFFFu));
        }
    SelectObject(dc, old);
    DeleteDC(dc);
    // The mask must be all zeros so the alpha channel decides (a 1-bit bitmap from CreateBitmap starts unset).
    HDC mdc = CreateCompatibleDC(nullptr);
    HGDIOBJ mold = SelectObject(mdc, mask);
    PatBlt(mdc, 0, 0, cx, cy, BLACKNESS);
    SelectObject(mdc, mold);
    DeleteDC(mdc);
    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmColor = color;
    ii.hbmMask = mask;
    HICON icon = CreateIconIndirect(&ii);
    DeleteObject(color);
    DeleteObject(mask);
    return made[id] = icon ? icon : base;
}

void updateTray() {
    if (!g.hwnd) return;
    g.nid.cbSize = sizeof(g.nid);
    g.nid.hWnd = g.hwnd;
    g.nid.uID = 1;
    g.nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    g.nid.uCallbackMessage = WM_APP_TRAY;
    // Only talk to the shell when the icon or tip really changes: calling NIM_MODIFY on every
    // 50 ms refresh while playing made the whole window lag after many chords.
    static int lastIcon = -1;
    static std::wstring lastTip;
    const bool armed = g.anywhere.armed;
    const int iconId = trayIconId() + (armed ? 100 : 0);
    const std::wstring tip = widen((armed ? std::string("KEYS: ALL WINDOWS - ") : std::string()) +
                                   trayTip(g.router, g.in != nullptr, outRunning()));
    if ((g.trayAdded || g.selftest) && iconId == lastIcon && tip == lastTip) return;
    lastIcon = iconId;
    lastTip = tip;
    ++g.trayCalls;
    if (g.selftest) return;  // count only: the self-test never touches the real tray
    g.nid.hIcon = armed ? anywhereIcon(iconId - 100) : appIcon(iconId, true);  // shared or kept: never destroyed
    wcsncpy_s(g.nid.szTip, tip.c_str(), _TRUNCATE);
    if (!g.trayAdded) g.trayAdded = Shell_NotifyIconW(NIM_ADD, &g.nid) != FALSE;
    else Shell_NotifyIconW(NIM_MODIFY, &g.nid);
}

// Hide into the tray only when the tray icon is really there; otherwise (Explorer not running
// yet at sign-in, or adding the icon failed) minimise to the taskbar so the window stays reachable.
int hideCommand() { return g.trayAdded ? SW_HIDE : SW_MINIMIZE; }

// The close button. With Stay in tray when closed on and a tray icon to come back from, it hides the window
// and returns true; otherwise (setting off, or no tray icon) it returns false and the window closes: Leia
// saves and quits.
bool closeToTray() {
    if (!g.trayOnClose || !g.trayAdded) return false;
    ++g.hides;
    if (!g.selftest && g.hwnd) ShowWindow(g.hwnd, hideCommand());
    return true;
}

// Ask find() up to tries times, waitMs apart. The second copy uses it to find the first copy's
// window, which may not exist yet when both start at the same moment.
template <class Find> HWND waitForWindow(Find find, int tries, DWORD waitMs) {
    for (int i = 0;; ++i) {
        if (HWND w = find()) return w;
        if (i + 1 >= tries) return nullptr;
        Sleep(waitMs);
    }
}

void showWindow() {
    ShowWindow(g.hwnd, SW_SHOW);
    ShowWindow(g.hwnd, SW_RESTORE);
    SetForegroundWindow(g.hwnd);
}

// ---- router actions ----------------------------------------------------------
void setMode(int m) {
    ChordRouter& r = g.router;
    if (m < 0 || m > 3) return;
    if (m == 0) {
        r.setBypass(true, ShortSender{});
    } else {
        const ChordPlayMode want = m == 1 ? ChordPlayMode::Smart : m == 2 ? ChordPlayMode::Free : ChordPlayMode::Sketch;
        const bool changed = r.mode != want;
        if (changed && (want == ChordPlayMode::Sketch || r.mode == ChordPlayMode::Sketch))
            r.stop(ShortSender{});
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

// What MIDI note 60 is called in every note name shown (3, 4 or 5). Display only.
void setMiddleC(unsigned octave) {
    if (!middleCOk(octave) || g.router.middleC == octave) return;
    g.router.middleC = octave;
    g.router.note("Middle C (MIDI note 60) is now shown as C" + std::to_string(octave));
}

void noteMissing(unsigned missing, const char* what) {
    if (!missing) return;
    char line[160];
    std::snprintf(line, sizeof(line), "%u chosen chords are not offered with this %s; those notes play their default",
                  missing, what);
    g.router.note(line);
}

void setScale(unsigned s) {
    if (s >= static_cast<unsigned>(ScaleMode::Count)) return;
    const bool clearTuning = g.router.tuning.any() && g.router.map.settings().scale != static_cast<ScaleMode>(s);
    const unsigned missing = g.router.map.setScale(static_cast<ScaleMode>(s));
    g.router.previous = VoicedChord{};
    if (clearTuning) g.router.tuning.clear();
    g.router.note(std::string("Scale: ") + kScaleLongNames[s] + (clearTuning ? "; previous tuning cleared: load a matching .scl if needed" : ""));
    noteMissing(missing, "scale");
}

// A picker's choice i (same order as choicesFor).
void setChoice(int ctl, int i) {
    ChordRouter& r = g.router;
    const int n = static_cast<int>(choicesFor(ctl, &r).size());
    if (i < 0 || i >= n) return;
    switch (ctl) {
        case C_KEY: setTonic(static_cast<unsigned>(i)); break;
        case C_SCALE: setScale(static_cast<unsigned>(i)); break;
        case C_LAYOUT:
            if (!r.bypass && r.mode == ChordPlayMode::Sketch) {
                const auto keys = ChordRouter::sketchStarts();
                r.setSketchStart(keys[static_cast<size_t>(i)], ShortSender{});
                r.note("SKETCH KEYS: " + choicesFor(ctl, &r)[static_cast<size_t>(i)]);
            } else {
                r.layout = static_cast<KeyLayout>(i); r.previous = VoicedChord{};
            }
            break;
        case C_COLOUR: (void)r.map.setColour(static_cast<ChordColour>(i)); break;
        case C_RANGE: noteMissing(r.map.setRange(static_cast<ChordRange>(i)), "range"); break;
        case C_VOICING: r.style = static_cast<VoicingStyle>(i); r.previous = VoicedChord{}; break;
        case C_FAMILY: r.family = static_cast<ChordFamily>(i); r.shape = 0; break;
        case C_TARGET:
            (void)r.map.setTarget(leadTargetAt(r.map.settings(), i));
            r.note(i == 0 ? std::string("Lead-to chords off") : "Lead-to chords aim at " + choicesFor(ctl, &r)[static_cast<size_t>(i)]);
            break;
        case C_STRUM_RATE:  // the next gap uses it; notes already waiting keep their times
            if (r.noteValuesShown()) {  // a note value (SYNC TO TEMPO on); the ms value is kept for SYNC off
                r.strumRate = static_cast<unsigned>(i);
                r.note(std::string("Strum rate: ") + kNoteValues[i].list + " between notes");
                break;
            }
            r.strumMs = strumRateAt(i);
            r.note(r.strumMs == kStrumVelocity ? std::string("Strum rate: velocity (harder playing strums faster)")
                                               : "Strum rate: " + std::to_string(r.strumMs) + " ms between notes");
            break;
        case C_STRUM_DIR:
            r.strumDir = static_cast<StrumDirection>(i);
            r.resetAlternate();  // ALTERNATE starts again from UP
            r.note(std::string("Strum direction: ") + kStrumDirectionNames[i]);
            break;
        case C_STRUM_LENGTH:
            r.strumLength = static_cast<StrumLength>(i);
            r.note(std::string("Strum note length: ") + kStrumLengthNames[i]);
            break;
        case C_LEARN_FOR:
            if (g.knob.learning) r.note("Learn cancelled");
            g.knob.learning = false;
            g.knob.target = static_cast<LearnTarget>(i);
            r.note(std::string("LEARN and CLEAR now set up ") + learnTargetName(g.knob.target));
            break;
        default: return;
    }
    r.dirty = true;
}

// ---- presets ----------------------------------------------------------------------------------
// presets\<name>.ini next to the settings file. None without a settings file (--no-ini).
std::string presetsFolder() {
    if (!g.presetDir.empty()) return g.presetDir;
    if (g.iniPath.empty()) return std::string();
    const size_t slash = g.iniPath.find_last_of("\\/");
    return (slash == std::string::npos ? std::string(".") : g.iniPath.substr(0, slash)) + "\\presets";
}

// After the typed name changes (or a preset is saved or deleted): is it usable, is it saved already?
// Kept in the view, not looked up on every refresh.
void presetNameChanged() {
    View& v = g.view;
    const std::string name = sanitizePresetName(v.presetName);
    const std::string folder = presetsFolder();
    v.presetNameOk = !name.empty() && !folder.empty();
    v.presetExists = v.presetNameOk && presetExists(folder, name);
    v.deleteArmed = false;
}

void onChar(unsigned ch) {
    if (g.view.focus != C_PRESET_NAME || !presetNameKey(g.view.presetName, ch)) return;
    presetNameChanged();
    refreshAll();
}

// SAVE PRESET / REPLACE PRESET. A preset is only replaced when the row already read REPLACE PRESET: a file of that
// name that appeared since (saved by another copy, copied in by hand) turns the row to REPLACE PRESET first.
// withKey false leaves the KEY out, so the preset plays in whatever KEY is set when it is loaded.
void savePressed(bool withKey) {
    View& v = g.view;
    ChordRouter& r = g.router;
    const std::string name = sanitizePresetName(v.presetName);
    const std::string folder = presetsFolder();
    if (name.empty() || folder.empty()) {
        r.note(folder.empty() ? "No settings file, so no presets" : "Type a preset name first");
        return;
    }
    const bool exists = presetExists(folder, name);
    if (!exists && findBuiltin(name)) {
        r.note("A built-in preset is named " + name + ": type another name");
        return;
    }
    if (exists && !v.presetExists) {
        v.presetName = name;
        v.presetExists = true;
        r.note("A preset named " + name + " is already saved: pick REPLACE PRESET to replace it");
        return;
    }
    if (!savePreset(folder, name, versionedPresetText(r, withKey))) {
        r.note("Could not save preset " + name);
        return;
    }
    v.preset = v.presetName = name;
    presetNameChanged();
    // Says what a preset does not keep (Q155, audit item 10).
    r.note(std::string(exists ? "Preset replaced: " : "Preset saved: ") + name + (withKey ? "" : " (no KEY)") +
           ". Pins and the sketch are not kept");
    saveIfChanged();
}

// How SAVE saves unless told otherwise (Q72): a preset that is already saved keeps its form (with or
// without the KEY); a new one keeps the KEY.
bool saveWithKeyDefault() {
    std::string text;
    const std::string name = sanitizePresetName(g.view.presetName);
    if (!name.empty() && loadPresetFile(presetsFolder(), name, text)) return presetTextHasKey(text);
    return true;
}

// The two ways to save, shown under SAVE.
std::vector<std::string> saveChoices() {
    return presetSaveChoices(g.router.map.settings().tonic);
}

// A preset load can be undone (C27): the chord setup from before it is kept, and the PRESET drop-down offers
// UNDO PRESET LOAD until anything else changes (refreshAll compares the settings text with the one right
// after the load). UNDO PIN only ever undoes pins (audit bug 8). Loads in a row with nothing changed between
// them (the wheel over PRESET, clicks down PRESET's list) keep the first snapshot, so UNDO PRESET LOAD goes
// back to the setup from before the browsing, not to the preset before the last one.
void keepBeforeLoad(bool force = false) {
    if (!force && g.loadUndo.valid && saveIni(g.router) == g.loadUndo.after) return;
    g.loadUndo.before = presetText(g.router, true);
    g.loadUndo.beforeSketch = g.router.mode == ChordPlayMode::Sketch;
    g.loadUndo.preset = g.view.preset;
    g.loadUndo.presetName = g.view.presetName;
}
void loadDone() {
    g.loadUndo.after = saveIni(g.router);
    g.loadUndo.valid = true;
}

void undoPresetLoad() {
    ChordRouter& r = g.router;
    if (!g.loadUndo.valid) return;
    g.loadUndo.valid = false;
    g.view.undoLoad = false;
    ShortSender send;
    r.stop(send);
    applyPresetText(g.loadUndo.before, r);
    if (g.loadUndo.beforeSketch) r.mode = ChordPlayMode::Sketch;
    g.view.preset = g.loadUndo.preset;
    g.view.presetName = g.loadUndo.presetName;
    presetNameChanged();
    r.note(g.loadUndo.preset.empty() ? std::string("Preset load undone: the chords from before it are back")
                                     : "Preset load undone: back to " + g.loadUndo.preset);
    saveIfChanged();
}

// Loads a preset. Sounding notes (held and latched) are released first, here on the window thread
// that sends all MIDI; keys still held then send nothing when let go.
bool loadPresetNamed(const std::string& name) {
    ChordRouter& r = g.router;
    std::string text, error;
    if (!loadPresetFile(presetsFolder(), name, text, &error)) {
        r.note("Could not read preset " + name + (error.empty() ? std::string() : ": " + error));
        return false;
    }
    ShortSender send;
    r.stop(send);
    keepBeforeLoad();
    PresetReadReport report;
    const unsigned bad = applyBrowsingPresetText(text, r, &report);
    loadDone();
    g.view.preset = g.view.presetName = name;
    presetNameChanged();
    r.note("Preset loaded: " + name +
           (presetTextHasKey(text) ? std::string() : std::string(" (no KEY: plays in ") + kTonicNames[r.map.settings().tonic] + ")") +
           (bad ? " (" + std::to_string(bad) + " lines not understood, skipped; " + report.firstError + ")" : "") +
           (report.newer ? "; made by a newer Leia" : "") +
           (r.tuning.any() ? "; SAVE .SCL writes its tuning for your instrument" : ""));
    saveIfChanged();
    return true;
}

// Loads a built-in preset (include\BuiltinPresets.h). It has no KEY line, so the KEY stays as it is;
// nothing is written to the presets folder. NAME is emptied rather than set to the built-in's name, so SAVE
// never writes a saved copy that would hide the built-in.
void loadBuiltin(const BuiltinPreset& b) {
    ChordRouter& r = g.router;
    ShortSender send;
    r.stop(send);
    keepBeforeLoad();
    const unsigned bad = applyBrowsingPresetText(b.text, r);
    loadDone();
    g.view.preset = b.name;
    g.view.presetName.clear();
    presetNameChanged();
    r.note("Built-in preset loaded: " + builtinLabel(b) +
           (bad ? " (" + std::to_string(bad) + " lines not understood, skipped)" : "") +
           (r.tuning.any() ? "; SAVE .SCL writes its tuning for your instrument" : ""));
    saveIfChanged();
}

// DELETE PRESET on the saved preset `name` (in PRESET's panel: the lit row, never the typed name). The first
// press arms it (CONFIRM DELETE, for that preset only); the second deletes it.
void deletePressed(const std::string& name) {
    View& v = g.view;
    ChordRouter& r = g.router;
    if (!presetExists(presetsFolder(), name) && findBuiltin(name)) {
        v.deleteArmed = false;
        r.note("Built-in presets cannot be deleted");
        return;
    }
    if (!v.deleteArmed || g.deleteArmedName != name) {
        v.deleteArmed = true;
        g.deleteArmedName = name;
        r.note("Pick CONFIRM DELETE to delete preset " + name + " (anything else keeps it)");
        return;
    }
    const bool ok = deletePreset(presetsFolder(), name);
    if (ok && v.preset == name) v.preset.clear();
    presetNameChanged();  // disarms CONFIRM DELETE
    g.deleteArmedName.clear();
    r.note(ok ? "Preset deleted: " + name : "Could not delete preset " + name);
    saveIfChanged();
}

void runLearnedButtons();

// One short MIDI message from the keyboard. A control the learn step wants becomes the job picked under
// MENU > MIDI > MIDI CC: a CC for any job, a key or pad (note on) for a button. The learned message itself never
// reaches the output; for a CC the app sends that CC at 0 once instead, so a pedal that was down when it was
// learned does not leave the receiving program's sustain on. Everything else goes to the router as before,
// then the learned sketch buttons it saw are run.
void onShortIn(uint32_t m) {
    ChordRouter& r = g.router;
    const uint8_t status = static_cast<uint8_t>(m & 0xFFu);
    const uint8_t ch = static_cast<uint8_t>(status & 0x0Fu);
    const uint8_t d1 = static_cast<uint8_t>((m >> 8) & 0x7Fu);
    const uint8_t d2 = static_cast<uint8_t>((m >> 16) & 0x7Fu);
    const LearnTarget target = g.knob.learning ? g.knob.target : LearnTarget::ChordSelect;
    const bool isCc = (status & 0xF0u) == 0xB0u;
    const bool learned = isCc ? knobLearnCc(r, g.knob, ch, d1)
                              : (status & 0xF0u) == 0x90u && d2 > 0 && knobLearnNote(r, g.knob, ch, d1);
    if (learned) {
        if (isCc) ShortSender{}(pack(static_cast<uint8_t>(0xB0u | ch), d1, 0));
        if (target == LearnTarget::ChordSelect) {
            r.note("CHORD SELECT learned: " + knobText(r, g.knob) +
                   ". It steps the last-played note's chord and no longer reaches the output");
        } else {
            r.note(std::string(learnTargetName(target)) + " learned: " + r.actions.of(target).text() +
                   ". It no longer reaches the output");
        }
        r.dirty = true;
        return;
    }
    // While LEARN waits, say what arrived instead, so a control that reaches Leia as something unlearnable (or on
    // another channel than expected) shows up; one that never shows here does not reach Leia's input at all.
    if (g.knob.learning && status < 0xF0u && (status & 0xF0u) != 0x80u && !((status & 0xF0u) == 0x90u && d2 == 0)) {
        std::string what;
        switch (status & 0xF0u) {
            case 0x90u: what = "note " + std::to_string(d1); break;
            case 0xA0u: what = "key pressure"; break;
            case 0xB0u: what = "CC " + std::to_string(d1); break;
            case 0xC0u: what = "program change " + std::to_string(d1); break;
            case 0xD0u: what = "channel pressure"; break;
            default: what = "pitch bend"; break;
        }
        what += " ch " + std::to_string(ch + 1);
        const bool cc = (status & 0xF0u) == 0xB0u;
        r.note("Learn heard " + what + (cc ? ": a channel mode message, not learnable"
                                           : (status & 0xF0u) == 0x90u ? ": CHORD SELECT learns knobs, sliders and pedals only"
                                                                       : ": only a CC, key or pad can be learned"));
        r.dirty = true;
    }
    r.consume(m, nowMs(), ShortSender{}, KeySource::Midi, &g.memory);
    if ((status & 0xE0u) == 0x80u) r.dirty = true;  // note on / off: held keys light up
    runLearnedButtons();
}

// ---- window: zoom, theme, painting ---------------------------------------------
// Screen pixels per canvas pixel at the current ZOOM size (whole sizes only: nothing is ever stretched).
int zoomMult() { return kZoomMult[zoomIndex(g.zoom)]; }
// The drawing numbers that go with the current ZOOM size: 1.2X and 1.5X have their own, the rest draw at 1X.
// Called before anything is laid out or drawn, so a change of g.zoom can never leave the two apart.
void syncSize() { useMetrics(kZoomMetrics[zoomIndex(g.zoom)]); }

// The window's outer size at a ZOOM size (one height at each size: the sketch is always shown).
RECT frameFor(int zoom) {
    RECT rc{0, 0, zoomW(zoom), zoomH(zoom)};
    AdjustWindowRect(&rc, kStyle, FALSE);
    return rc;
}

RECT monitorWork(HMONITOR mon) {
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(mon, &mi)) return RECT{0, 0, 1 << 15, 1 << 15};
    return mi.rcWork;
}

RECT workArea() {
    return monitorWork(g.hwnd ? MonitorFromWindow(g.hwnd, MONITOR_DEFAULTTONEAREST)
                              : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY));
}

// A window moved: remember its top left while it is really on show (not minimised or hidden in the tray).
void noteWindowPlace(HWND h, bool& set, int& x, int& y) {
    if (g.selftest || !IsWindowVisible(h) || IsIconic(h)) return;
    RECT r;
    if (!GetWindowRect(h, &r)) return;
    set = true;
    x = r.left;
    y = r.top;
}

// Where a new pad window goes (C23), all in screen pixels: under the main window when there is room,
// else beside it (right, then left), else where it fits best; always inside the work area.
POINT padPlace(const RECT& main, const RECT& work, int fw, int fh) {
    auto clampX = [&](int x) { return std::max(static_cast<int>(work.left), std::min(x, static_cast<int>(work.right) - fw)); };
    auto clampY = [&](int y) { return std::max(static_cast<int>(work.top), std::min(y, static_cast<int>(work.bottom) - fh)); };
    if (main.bottom + fh <= work.bottom) return POINT{clampX(main.left), static_cast<LONG>(main.bottom)};
    if (main.right + fw <= work.right) return POINT{static_cast<LONG>(main.right), clampY(main.top)};
    if (main.left - fw >= work.left) return POINT{main.left - fw, clampY(main.top)};
    return POINT{clampX(main.left), clampY(main.bottom)};
}

// Whether a size fits this screen; 1X always counts as fitting.
bool zoomFits(int zoom) {
    if (zoom == 0) return true;
    const RECT f = frameFor(zoom), w = workArea();
    return f.right - f.left <= w.right - w.left && f.bottom - f.top <= w.bottom - w.top;
}

// The chosen size is shown even when larger than the work area; the title bar stays on screen.
int shownZoom() {
    if (!g.zoomPicked) {  // never picked (no zoom= line): the biggest size that fits
        for (int z = kZoomCount - 1; z > 0; --z)
            if (zoomFits(z)) return z;
        return 0;
    }
    return zoomIndex(g.zoomChosen);
}

// Sizes the main window for the current ZOOM with its top left at (x, y), kept on the screen, then the pad.
void sizeWindowAt(int x, int y) {
    syncSize();
    if (!g.hwnd) return;
    const RECT f = frameFor(g.zoom), w = workArea();
    const int fw = f.right - f.left, fh = f.bottom - f.top;
    x = std::max(static_cast<int>(w.left), std::min(x, static_cast<int>(w.right) - fw));
    y = std::max(static_cast<int>(w.top), std::min(y, static_cast<int>(w.bottom) - fh));
    SetWindowPos(g.hwnd, nullptr, x, y, fw, fh, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(g.hwnd, nullptr, FALSE);
    sizePad();  // the pad follows ZOOM
    if (g.painted) refreshAll();  // drawn again at the new size before the next paint
}

void sizeWindow() {
    if (!g.hwnd) return;
    RECT now;
    GetWindowRect(g.hwnd, &now);
    sizeWindowAt(now.left, now.top);
}

// The size shown follows the size picked (shownZoom); the window is sized again if it changed.
void applyZoom() {
    const int z = shownZoom();
    if (z == zoomIndex(g.zoom)) return;
    g.zoom = z;
    sizeWindow();
}

// MENU > ZOOM > a size: any size can be picked (audit size fixes). It always says what it did, so a pick
// never looks dead.
void setZoom(int z) {
    z = zoomIndex(z);
    g.zoomChosen = z;
    g.zoomPicked = true;
    g.zoom = shownZoom();
    sizeWindow();
    g.router.note(std::string("ZOOM ") + kZoomNames[g.zoom]);
}

void pickZoom(int z) {
    z = zoomIndex(z);
    if (g.zoomPicked && z == zoomIndex(g.zoomChosen)) g.router.note(std::string("ZOOM STAYS AT ") + kZoomNames[z]);
    else setZoom(z);
}

void applyTitleBar() {
    const BOOL dark = g.light ? FALSE : TRUE;
    for (HWND h : {g.hwnd, g.padHwnd}) {
        if (!h) continue;
        if (FAILED(DwmSetWindowAttribute(h, 20, &dark, sizeof(dark))))  // DWMWA_USE_IMMERSIVE_DARK_MODE
            DwmSetWindowAttribute(h, 19, &dark, sizeof(dark));            // the same on Windows 10 before 20H1
    }
}

void setTheme(bool light) {
    g.light = light;
    applyTitleBar();
    updateTray();  // the tray icon follows the theme at once
}

// Copies the canvas to the window, but only the window pixels under `clip`, so a played chord
// repaints its tiles, not the whole window (audit P5). The enlarging is done here, not by GDI:
// canvas pixel c covers window pixels c * k to c * k + k - 1 (k = zoomMult()), an exact square block,
// so a part paints exactly what a full copy paints. The play pad and the pop-up menus use the same copy with
// their own canvas (a menu passes its own k).
void paint(HDC dc, const RECT& clip, const Canvas& cv, bool light, int k = 0) {
    if (k <= 0) k = zoomMult();
    const int cw = cv.w, ch = cv.h, W = cw * k, H = ch * k;
    const int dx0 = std::max(0, static_cast<int>(clip.left)), dy0 = std::max(0, static_cast<int>(clip.top));
    const int dx1 = std::min(W, static_cast<int>(clip.right)), dy1 = std::min(H, static_cast<int>(clip.bottom));
    if (dx0 >= dx1 || dy0 >= dy1) return;
    const int w = dx1 - dx0, h = dy1 - dy0;
    static std::vector<uint8_t> px;
    static std::vector<int> col;
    copyIndexedPaintRect(cv, k, dx0, dy0, w, h, px, col);
    struct {
        BITMAPINFOHEADER h;
        RGBQUAD c[kPaletteCount];
    } bi{};
    bi.h.biSize = sizeof(BITMAPINFOHEADER);
    bi.h.biWidth = w;
    bi.h.biHeight = -h;  // top-down
    bi.h.biPlanes = 1;
    bi.h.biBitCount = 8;
    bi.h.biCompression = BI_RGB;
    bi.h.biClrUsed = kPaletteCount;
    const uint32_t* pal = palette(light);
    for (unsigned i = 0; i < kPaletteCount; ++i)
        bi.c[i] = RGBQUAD{static_cast<BYTE>(pal[i] & 0xFFu), static_cast<BYTE>((pal[i] >> 8) & 0xFFu),
                          static_cast<BYTE>((pal[i] >> 16) & 0xFFu), 0};
    SetDIBitsToDevice(dc, dx0, dy0, static_cast<DWORD>(w), static_cast<DWORD>(h), 0, 0, 0, static_cast<UINT>(h),
                      px.data(), reinterpret_cast<const BITMAPINFO*>(&bi), DIB_RGB_COLORS);
}

// Rebuild the view from the router and the ports, render it, and repaint only what changed.
void refreshSequenceDetached(){
    if(!g.sequenceWindow||!IsWindowVisible(g.sequenceWindow)||IsIconic(g.sequenceWindow))return;
    sequenceSync();g.sequencePanel->render(g.sequenceCanvas);
    RECT client{};GetClientRect(g.sequenceWindow,&client);
    const int w=g.sequenceCanvas.w*zoomMult(),h=g.sequenceCanvas.h*zoomMult();
    if(client.right!=w||client.bottom!=h){RECT r{0,0,w,h};AdjustWindowRect(&r,kStyle,FALSE);SetWindowPos(g.sequenceWindow,nullptr,0,0,r.right-r.left,r.bottom-r.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);}
    InvalidateRect(g.sequenceWindow,nullptr,FALSE);
}
PopKey sequenceKey(WPARAM key){
    switch(key){case VK_ESCAPE:return PK_ESC;case VK_RETURN:return PK_ENTER;case VK_UP:return PK_UP;case VK_DOWN:return PK_DOWN;case VK_LEFT:return PK_LEFT;case VK_RIGHT:return PK_RIGHT;case VK_PRIOR:return PK_PGUP;case VK_NEXT:return PK_PGDN;case VK_HOME:return PK_HOME;case VK_END:return PK_END;default:return static_cast<PopKey>(-1);}
}
bool sequenceKeyboard(WPARAM key,LPARAM lp){
    const bool ctrl=GetKeyState(VK_CONTROL)<0;
    int ch=key==VK_BACK?8:key==VK_TAB?9:ctrl?int(key):0;
    auto k=sequenceKey(key);
    if(int(k)<0&&!ch)return false;
    return g.sequencePanel->key(k,ch,ctrl,(lp&(1L<<30))!=0);
}
LRESULT CALLBACK sequenceWndProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(!g.sequencePanel)return DefWindowProcW(w,msg,wp,lp);
    syncSize();initSequencePanel();auto& panel=*g.sequencePanel;
    const int x=GET_X_LPARAM(lp)/zoomMult(),y=GET_Y_LPARAM(lp)/zoomMult();
    switch(msg){
        case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);paint(dc,ps.rcPaint,g.sequenceCanvas,g.light);EndPaint(w,&ps);return 0;}
        case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:SetCapture(w);panel.press(x,y);break;
        case WM_MOUSEMOVE:if(GetCapture()==w)panel.move(x,y);else return 0;break;
        case WM_LBUTTONUP:panel.release(x,y);if(GetCapture()==w){g.sequenceReleasing=true;ReleaseCapture();g.sequenceReleasing=false;}break;
        case WM_CAPTURECHANGED:if(!g.sequenceWindow)return 0;if(!g.sequenceReleasing)panel.cancel();else return 0;break;
        case WM_CANCELMODE:case WM_KILLFOCUS:panel.cancel();break;
        case WM_MOUSEWHEEL:panel.wheel(GET_WHEEL_DELTA_WPARAM(wp));break;
        case WM_KEYDOWN:sequenceKeyboard(wp,lp);break;
        case WM_CHAR:if(wp>=32&&wp<127)panel.key(static_cast<PopKey>(-1),int(wp),false,false);break;
        case WM_CLOSE:sequenceDetach(false);panel.state.page=leia::seq::Page::Main;refreshAll();return 0;
        default:return DefWindowProcW(w,msg,wp,lp);
    }
    if(g.sequence.armed()){sequenceAdvance(nowUs());sequenceArm();}armStrum();refreshAll();return 0;
}
void sequenceDetach(bool detach){
    if(detach){
        if(g.sequenceWindow){SetForegroundWindow(g.sequenceWindow);return;}
        WNDCLASSW wc{};wc.hInstance=g.inst;wc.lpfnWndProc=sequenceWndProc;wc.lpszClassName=L"LeiaStandaloneSequencerV4";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
        if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
        RECT r=frameFor(g.zoom);
        HWND w=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,L"Leia / Sequencer",kStyle,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,g.hwnd,nullptr,g.inst,nullptr);
        if(!w)return;g.sequenceWindow=w;g.sequencePanel->state.detached=true;ShowWindow(w,SW_SHOWNORMAL);refreshSequenceDetached();
    }else if(g.sequenceWindow){
        g.sequencePanel->cancel();g.sequencePanel->state.detached=false;
        HWND w=g.sequenceWindow;g.sequenceWindow=nullptr;DestroyWindow(w);
    }
}
void refreshAll() {
    syncSize();initSequencePanel();sequenceSync();
    ChordRouter& r = g.router;
    r.dirty = false;
    // A key press (even the same key again) or a chord-knob step shows that key's list, so the
    // list always shows the chord the knob is changing.
    if (r.lastKey != g.seenLastKey || r.keyPresses != g.seenKeyPresses || r.chordSteps != g.seenChordSteps) {
        g.seenLastKey = r.lastKey;
        g.seenKeyPresses = r.keyPresses;
        g.seenChordSteps = r.chordSteps;
        if (r.lastKey >= 0) g.selKey = r.targetKey(static_cast<uint8_t>(r.lastKey)) % 12;
    }
    View& v = g.view;
    const int oldSel = v.selKey;
    const std::string oldTitle = v.listTitle;
    const bool first = !g.painted;
    const int oldCurrent = currentRow(v.rows);
    (void)clockReadoutNow();  // first: the fill reads clockRunning (TEMPO shows the clock's BPM)
    fillFromRouter(v, r, g.selKey, g.knob);
    fillMemory(v, g.memory, r);
    v.sketchLiftCell=-1;
    const auto& drag=g.sketchDrag;
    if (drag.active && drag.from>=0 && g.memory.size()==drag.size &&
        drag.from/kMemCells==g.memory.page()) {
        const auto* source=g.memory.at(drag.from);
        if(source && *source==drag.item) v.sketchLiftCell=drag.from%kMemCells;
    }
    if (g.loadUndo.valid && saveIni(r) != g.loadUndo.after) g.loadUndo.valid = false;  // something changed since
    v.undoLoad = g.loadUndo.valid;
    const int n = static_cast<int>(v.rows.size());
    const int current = currentRow(v.rows);
    if (first || v.selKey != oldSel || v.listTitle != oldTitle) {  // a new list: start at the playing chord
        int c = current;
        if (c < 0) c = listMove(v.rows, -1, 1);
        v.listCursor = c;
        v.listTop = listTopFor(0, c, n);
    } else if (current >= 0 && current != oldCurrent) {  // the chord changed (knob, click): follow it
        v.listCursor = current;
        v.listTop = listTopFor(v.listTop, current, n);
    }
    const bool noInput = r.inputChosen && r.inputPort.empty();
    v.input = noInput ? std::string(kNoInputItem)
              : r.inputPort.empty() ? std::string("(NONE FOUND)")
                                    : upper(r.inputPort) + (g.in ? "" : " (MISSING)") + (r.inputChosen ? "" : " (AUTO)");
    v.output = upper(r.outputPort) + (outRunning() ? "" : " (NOT RUNNING)");
    v.inOk = g.in != nullptr || noInput;
    v.outOk = outRunning();
    setOutputPitches(v,g.delivered.pitches(),v.outOk,r);
    bool ok = false;
    const std::string st = statusText(ok);
    v.statusOk = ok;
    v.status = st;
    if (g.sysexDropped) v.lastLine += "   (SYSEX MESSAGES DROPPED: " + std::to_string(g.sysexDropped) + ")";
    v.light = g.light;
    v.controlColours=g.controlColours;
    v.zoom = g.zoomPicked ? g.zoomChosen : g.zoom;  // MENU lights the size picked
    v.remember = g.remember;
    v.trayOnClose = g.trayOnClose;
    v.playPad = g.padHwnd != nullptr;
    v.anywhere = g.anywhere.armed;
    v.anywhereKey = anywhereToggleIndex(g.anywhereToggle);
    v.startup = g.startup;
    v.keysChannel = r.inputChannel;
    v.sendChannel = r.sendChannel;
    v.bassChannel = r.bassChannel;
    v.pressed = g.pressed;
    controls(v, g.controlScratch);
    const std::vector<Control>& cs = g.controlScratch;
    if (v.focus < 0 || v.focus >= C_COUNT || !canFocus(cs[static_cast<size_t>(v.focus)]))
        v.focus = tabNext(cs, v.focus < 0 || v.focus >= C_COUNT ? 0 : v.focus, false);

    // Keep the model/clock/list, pad and tray current even when the main window is hidden.
    // A first frame is still made so initial focus and list state behave as before.
    const bool hidden = g.selftest ? g.testDeferMainRaster :
        g.hwnd && (!IsWindowVisible(g.hwnd) || IsIconic(g.hwnd));
    refreshSequenceDetached();
    if (g.painted && hidden) {
        g.mainRasterDeferred = true;
        refreshPad();
        updateTray();
        return;
    }
    const int canvasHeight = layout(v).h;
    if (g.scratchCanvas.w != kW || g.scratchCanvas.h != canvasHeight)
        g.scratchCanvas = Canvas(kW, canvasHeight);
    Canvas& next = g.scratchCanvas;
    if(g.sequencePanel&&g.sequencePanel->active()&&!g.sequenceWindow)g.sequencePanel->render(next);
    else {render(v, next, cs);g.sequencePanel->drawMain(next,v);}
    const bool all = !g.painted || g.mainRasterDeferred || g.drawnLight != v.light || next.w != g.canvas.w || next.h != g.canvas.h;
    int x0 = next.w, y0 = next.h, x1 = -1, y1 = -1;
    if (!all) {  // changed area: whole rows compared with memcmp, columns only within changed rows
        const size_t w = static_cast<size_t>(next.w);
        for (int y = 0; y < next.h; ++y) {
            const uint8_t* a = next.px.data() + static_cast<size_t>(y) * w;
            const uint8_t* b = g.canvas.px.data() + static_cast<size_t>(y) * w;
            if (std::memcmp(a, b, w) == 0) continue;
            y0 = std::min(y0, y);
            y1 = y;
            int l = 0, rgt = next.w - 1;
            while (a[l] == b[l]) ++l;
            while (a[rgt] == b[rgt]) --rgt;
            x0 = std::min(x0, l);
            x1 = std::max(x1, rgt);
        }
    }
    std::swap(g.canvas, g.scratchCanvas);
    g.drawnLight = v.light;
    g.painted = true;
    g.mainRasterDeferred = false;
    if (g.hwnd) {
        if (all) InvalidateRect(g.hwnd, nullptr, FALSE);
        else if (x1 >= 0) {
            const int k = zoomMult();
            RECT rc{x0 * k - 1, y0 * k - 1, (x1 + 1) * k + 1, (y1 + 1) * k + 1};
            InvalidateRect(g.hwnd, &rc, FALSE);
        }
    }
    refreshPad();
    updateTray();
}

// ---- play pad ----------------------------------------------------------------------
// The PC keyboard as a MIDI keyboard while the pad is the active window (docs\QWERTY_MODE_DESIGN.md,
// Step 1). No hook: keys reach the pad only while it is in front, and it lets every sounding note go
// when it loses focus, so a note can never hang on a key-up another window got. Notes go into the
// router as its own source (KeySource::Pc), so chords, latch, pins, strum and OFF work as for the
// keyboard, and a hardware key and a PC key for the same note never end each other.
// The letter each pad key types in the PC's keyboard layout (AZERTY shows A where QWERTY has Q), upper
// case, accents folded (the pixel font has none); '?' for anything else. The self-test keeps the US letters.
void padLayoutLabels() {
    g.padLabels.fill(0);
    if (g.selftest) return;
    const HKL hkl = GetKeyboardLayout(0);
    BYTE state[256] = {};
    for (const PadCap& k : padCaps()) {
        const UINT vkc = MapVirtualKeyExW(k.scan, MAPVK_VSC_TO_VK_EX, hkl);
        wchar_t buf[4] = {};
        // Flag 4: leave the keyboard's dead-key state alone (a dead key typed next must still work).
        const int n = vkc ? ToUnicodeEx(vkc, k.scan, state, buf, 4, 0x4, hkl) : 0;
        if (n == 0) continue;
        wchar_t ch = buf[0];
        if (ch >= L'a' && ch <= L'z') ch = static_cast<wchar_t>(ch - L'a' + L'A');
        switch (ch) {
            case 0xE9: case 0xE8: case 0xEA: case 0xEB: case 0xC9: case 0xC8: ch = L'E'; break;
            case 0xE0: case 0xE2: case 0xE4: case 0xC0: case 0xC4: case 0xE5: case 0xC5: ch = L'A'; break;
            case 0xE7: case 0xC7: ch = L'C'; break;
            case 0xFC: case 0xF9: case 0xFB: case 0xDC: ch = L'U'; break;
            case 0xF6: case 0xF4: case 0xD6: case 0xF8: case 0xD8: ch = L'O'; break;
            case 0xDF: ch = L'S'; break;
            case 0xF1: case 0xD1: ch = L'N'; break;
            default: break;
        }
        g.padLabels[k.scan & 0x7Fu] = ch > 0x20 && ch < 0x7F ? static_cast<char>(ch) : '?';
    }
}

PadView padView() {
    const ChordRouter& r = g.router;
    PadView v;
    v.light = g.light;
    v.active = g.padActive;
    v.pressed = g.padPressed;
    v.mode = modeIndex(r);
    v.latch = r.latch;
    if (v.mode == 3) {
        if (const auto* h = r.latestSketchHold()) v.chord = itemLabel(h->item, r.middleC);
        else if (r.auditionCount && r.lastHeard) v.chord = itemLabel(r.lastPlayed, r.middleC);
        else v.chord = "--";
    } else if (!r.trail.empty()) {
        const TrailEntry& e = r.trail.newest(0);
        v.chord = r.keyName(e.key) + " " + e.name;  // exactly as the main window: Am7, never AM7
    }
    v.sent = noteNamesText(r.sentNotes, r.sentCount, r.middleC, r.sentSpeller);
    const int b = g.keys.base();
    v.lowerC = noteNameOctave(static_cast<uint8_t>(b), r.middleC);
    v.upperC = b + 12 <= 127 ? noteNameOctave(static_cast<uint8_t>(b + 12), r.middleC) : std::string("--");
    v.velocity = g.keys.velocity;
    v.accent = g.keys.accent;
    v.panicName = panicKeyName(g.keys.panicKey);
    if (g.keys.panicKey2 && g.keys.panicKey2 != g.keys.panicKey) v.panicName2 = panicKeyName(g.keys.panicKey2);
    v.modeName = modeReadout(r);
    v.label = g.padLabels;
    v.octaveDownOk = g.keys.octave > QwertyKeys::kOctaveMin;
    v.octaveUpOk = g.keys.octave < QwertyKeys::kOctaveMax;
    for (const PadCap& k : padCaps()) v.down[k.scan & 0x7Fu] = g.keys.sounding(k.scan, false);
    v.anywhere = g.anywhere.armed;
    return v;
}

void refreshPad() {
    if (!g.padHwnd) return;
    syncSize();
    const PadView v = padView();
    Canvas& next = g.padScratchCanvas;
    renderPad(v, next);
    const bool changed = !g.padPainted || g.padDrawnLight != v.light || next.px != g.padCanvas.px;
    std::swap(g.padCanvas, g.padScratchCanvas);
    g.padDrawnLight = v.light;
    g.padPainted = true;
    if (changed) InvalidateRect(g.padHwnd, nullptr, FALSE);
}

// One note from the PC keyboard, into the router as the PC source.
void padNote(uint8_t note, uint8_t velocity, bool on) {
    ChordRouter& r = g.router;
    const uint32_t m = ((on ? 0x90u : 0x80u) | r.keysChannel()) | (static_cast<uint32_t>(note) << 8) |
                       (static_cast<uint32_t>(velocity) << 16);
    r.consume(m, nowMs(), ShortSender{}, KeySource::Pc, &g.memory);
    r.dirty = true;
}

// Every PC key lets go: real note-offs for what the keys hold, then the router's own release of the
// PC source (latched or strummed notes the keys started).
void padReleaseAll(bool router) {
    g.keys.releaseAll([](uint8_t n, uint8_t v, bool on) { padNote(n, v, on); });
    if (router) g.router.releaseSource(KeySource::Pc, nowMs(), ShortSender{});
    g.router.dirty = true;
}

// A key message for the pad. Returns true when the pad used it (then DefWindowProc must not see it).
// Key-downs play only with PLAY KEYS on and the pad in front; key-ups always end what they started.
void act(int id);
void memoryHoldEnd();
WPARAM memoryHoldKeyOf(WPARAM key, LPARAM lp, bool digits);
bool memoryKey(WPARAM key, LPARAM lp, bool repeat, bool digits);
// Ctrl+Z and Ctrl+Y undo and redo the sketch only while the focus is in the sketch group (bug 9, P253);
// anywhere else the status line says so and nothing changes.
void sketchUndoKey(bool redo) {
    if (g.view.focus >= C_STORE && g.view.focus <= C_MEM_REDO) {
        act(redo ? C_MEM_REDO : C_MEM_UNDO);
        return;
    }
    g.router.note(std::string(redo ? "Ctrl+Y" : "Ctrl+Z") + " acts on the sketch: Tab to the SKETCH row first, or use " +
                  (redo ? "REDO SKETCH" : "UNDO SKETCH"));
    g.router.dirty = true;
    refreshAll();
}
bool padKey(UINT msg, WPARAM wp, LPARAM lp) {
    QwertyKeyEvent e;
    e.scan = static_cast<uint8_t>((lp >> 16) & 0xFF);
    e.extended = ((lp >> 24) & 1) != 0;
    e.vkey = static_cast<uint8_t>(wp & 0xFF);
    e.down = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
    e.repeat = e.down && ((lp >> 30) & 1) != 0;
    e.shift = GetKeyState(VK_SHIFT) < 0;
    e.alt = ((lp >> 29) & 1) != 0;  // the context bit, not the message: F10 alone comes as WM_SYSKEYDOWN
    e.ctrl = g.selftest ? g.padCtrl : GetKeyState(VK_CONTROL) < 0;  // the self-test sets its own Ctrl
    ChordRouter& r = g.router;
    // Escape cancels a CONFIRM, a learn or name typing first (item 7); only with nothing to cancel is it a panic key.
    if (e.down && !e.repeat && e.vkey == VK_ESCAPE &&
        (g.view.deleteArmed || g.view.clearPinsArmed || g.knob.learning || g.view.focus == C_PRESET_NAME))
        return false;
    if (!e.down) {  // a number pad key 1-8 held for a saved chord stops it
        if (g.holdId >= 0 && g.holdKey && g.holdKey == memoryHoldKeyOf(wp, lp, false)) {
            memoryHoldEnd();
            refreshAll();
            return true;
        }
    } else if (!e.alt && !e.ctrl && memoryHoldKeyOf(wp, lp, false)) {  // number pad 1-8: the sketch, in front or not
        return memoryKey(wp, lp, e.repeat, false);
    }
    if (e.down && !g.padActive) {
        // Panic always works; other keys play nothing (mapped ones type nothing).
        if (e.vkey && (e.vkey == g.keys.panicKey || e.vkey == g.keys.panicKey2) && !e.repeat) {
            padReleaseAll(true);
            memoryHoldEnd();
            ShortSender s;
            r.panic(s);
            r.note("All notes off (" + upper(panicKeyName(e.vkey)) + " on the play pad)");
            r.dirty = true;
            return true;
        }
        return QwertyKeys::offsetOf(e.scan, e.extended) >= 0;
    }
    const QwertyAction a = g.keys.onKey(e, [](uint8_t n, uint8_t v, bool on) { padNote(n, v, on); });
    switch (a) {
        case QwertyAction::None: return false;
        case QwertyAction::Handled: case QwertyAction::Note: return true;
        case QwertyAction::Octave: r.dirty = true; saveIfChanged(); return true;
        case QwertyAction::Velocity:
            r.note("Play pad velocity " + std::to_string(g.keys.velocity));
            r.dirty = true;
            saveIfChanged();
            return true;
        case QwertyAction::ToggleChords: { ShortSender s; r.setBypass(!r.bypass, s); r.dirty = true; saveIfChanged(); return true; }
        case QwertyAction::Store: act(C_STORE); return true;
        case QwertyAction::UndoList: sketchUndoKey(false); return true;
        case QwertyAction::RedoList: sketchUndoKey(true); return true;
        case QwertyAction::SelectUp: case QwertyAction::SelectDown: {
            ShortSender s;
            r.selectStep(a == QwertyAction::SelectUp ? -1 : 1, nowMs(), s);
            r.dirty = true;
            return true;
        }
        case QwertyAction::GroupLeft: case QwertyAction::GroupRight:
            r.groupStep(a == QwertyAction::GroupLeft ? -1 : 1);
            r.dirty = true;
            return true;
        case QwertyAction::KeepLast: r.pinNewest(); r.dirty = true; return true;
        case QwertyAction::UndoPin: r.undoNewest(); r.dirty = true; return true;
        case QwertyAction::Panic: {
            g.keys.releaseAll([](uint8_t, uint8_t, bool) {});  // the router's panic below ends every note
            memoryHoldEnd();
            ShortSender s;
            r.panic(s);
            r.note("All notes off (" + upper(panicKeyName(e.vkey)) + " on the play pad)");
            r.dirty = true;
            return true;
        }
    }
    return true;
}

RECT padFrame() {
    RECT rc{0, 0, zoomPadW(g.zoom), zoomPadH(g.zoom)};
    AdjustWindowRectEx(&rc, kPadStyle, FALSE, kPadExStyle);
    return rc;
}

void sizePad() {
    if (!g.padHwnd) return;
    const RECT f = padFrame();
    SetWindowPos(g.padHwnd, nullptr, 0, 0, f.right - f.left, f.bottom - f.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(g.padHwnd, nullptr, FALSE);
}

// activate false: shown without taking the keys from the window in front (KEYS: ALL WINDOWS).
bool openPad(bool activate = true) {
    if (g.padHwnd) return true;
    const RECT f = padFrame();
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT;
    const int fw = static_cast<int>(f.right - f.left), fh = static_cast<int>(f.bottom - f.top);
    RECT m;
    if (g.padSet) {  // where the player last put it, kept on the screen nearest to that place
        const RECT w = monitorWork(MonitorFromPoint(POINT{g.padX, g.padY}, MONITOR_DEFAULTTONEAREST));
        x = std::max(static_cast<int>(w.left), std::min(g.padX, static_cast<int>(w.right) - fw));
        y = std::max(static_cast<int>(w.top), std::min(g.padY, static_cast<int>(w.bottom) - fh));
    } else if (g.hwnd && GetWindowRect(g.hwnd, &m)) {  // under the main window, or beside it when there is no room
        const POINT p = padPlace(m, workArea(), fw, fh);
        x = p.x;
        y = p.y;
    }
    g.padActive = false;
    g.padPressed = -1;
    g.padPainted = false;
    padLayoutLabels();
    // Its own window, not owned by the main one (C24): minimising or hiding the main window leaves it up.
    g.padHwnd = CreateWindowExW(kPadExStyle, kPadClassName, L"Leia play pad", kPadStyle, x, y, f.right - f.left,
                                f.bottom - f.top, nullptr, nullptr, g.inst, nullptr);
    if (!g.padHwnd) return false;
    applyTitleBar();
    refreshPad();
    if (!g.selftest) ShowWindow(g.padHwnd, activate ? SW_SHOW : SW_SHOWNOACTIVATE);  // in front: it has the keys at once
    g.router.dirty = true;
    return true;
}

void anywhereOff(const std::string& why);

// Closing the pad turns its KEYS switch back to PAD IN FRONT: no window, no keys from other windows.
void closePad() {
    if (!g.padHwnd) return;
    anywhereOff("KEYS: PAD IN FRONT: the pad was closed");
    padReleaseAll(true);
    g.padActive = false;
    HWND h = g.padHwnd;
    g.padHwnd = nullptr;  // first, so messages during DestroyWindow see it closed
    DestroyWindow(h);
    g.padPainted = false;
    g.router.dirty = true;
}

void togglePad() {
    if (g.padHwnd) closePad();
    else if (!openPad()) g.router.note("The play pad could not be opened");
    g.padWanted = g.padHwnd != nullptr;
    saveIfChanged();
}

// ---- The pad's KEYS switch: ALL WINDOWS (include\PlayAnywhere.h) ---------------------
// While it is on, a low-level keyboard hook keeps the pad's two note rows and numpad - / + from the
// window in front and hands them to Leia's window (WM_APP_KEYS), which plays them as the pad does.
// The toggle key (keysarm=, F9 unless changed in MENU) is a hotkey: it works from any window.
// Turning it off, closing the pad, Windows dropping the hook, locking the PC, sleep and quitting all
// end every note.
const char* anywhereToggleLabel() { return kAnywhereToggles[anywhereToggleIndex(g.anywhereToggle)].label; }

bool foregroundIsLeia() {
    HWND f = GetForegroundWindow();
    DWORD pid = 0;
    if (f) GetWindowThreadProcessId(f, &pid);
    return pid == GetCurrentProcessId();
}

// lParam of WM_APP_KEYS: the scan code, then the extended, key-up and Shift bits.
LPARAM anywhereKeyParam(const AnywhereKey& k, bool shift) {
    return static_cast<LPARAM>(k.scan | (k.extended ? 0x100 : 0) | (k.up ? 0x200 : 0) | (shift ? 0x400 : 0));
}

// The hook itself. Windows drops a low-level hook that answers slowly, so it only decides and posts:
// no MIDI goes out here; the window plays the key when it reads the message.
LRESULT CALLBACK anywhereHookProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION) {
        const KBDLLHOOKSTRUCT* h = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lp);
        AnywhereKey k;
        k.vkey = static_cast<uint8_t>(h->vkCode & 0xFF);
        k.scan = static_cast<uint8_t>(h->scanCode & 0xFF);
        k.extended = (h->flags & LLKHF_EXTENDED) != 0;
        k.up = (h->flags & LLKHF_UP) != 0;
        k.injected = (h->flags & LLKHF_INJECTED) != 0;
        if (!k.up) {
            k.mods = (h->flags & LLKHF_ALTDOWN) != 0 || GetAsyncKeyState(VK_CONTROL) < 0 || GetAsyncKeyState(VK_MENU) < 0 ||
                     GetAsyncKeyState(VK_LWIN) < 0 || GetAsyncKeyState(VK_RWIN) < 0;
            k.own = foregroundIsLeia();
            if (!k.injected && anywhereCandidate(k.vkey, k.scan, k.extended))
                g.witness.onHook(anywhereIndex(k.scan, k.extended), h->time);
        }
        const AnywhereVerdict v = g.anywhere.decide(k);
        if (v.post) PostMessageW(g.hwnd, WM_APP_KEYS, k.vkey, anywhereKeyParam(k, GetAsyncKeyState(VK_SHIFT) < 0));
        if (v.swallow) return 1;
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

// A key the hook handed over, played as the pad plays it. Note, octave, chord-toggle and panic keys arrive.
void anywhereKey(WPARAM wp, LPARAM lp) {
    if (!g.anywhere.armed) return;  // posted just before it went off: its notes are already ended
    QwertyKeyEvent e;
    e.vkey = static_cast<uint8_t>(wp & 0xFF);
    e.scan = static_cast<uint8_t>(lp & 0xFF);
    e.extended = (lp & 0x100) != 0;
    e.down = (lp & 0x200) == 0;
    e.shift = (lp & 0x400) != 0;
    ChordRouter& r = g.router;
    if (e.down && e.vkey && (e.vkey == g.keys.panicKey || e.vkey == g.keys.panicKey2)) {
        padReleaseAll(true);
        memoryHoldEnd();
        ShortSender s;
        r.panic(s);
        r.note("All notes off (" + upper(panicKeyName(e.vkey)) + ", KEYS: ALL WINDOWS)");
        r.dirty = true;
        return;
    }
    const QwertyAction a = g.keys.onKey(e, [](uint8_t n, uint8_t v, bool on) { padNote(n, v, on); });
    if (a == QwertyAction::ToggleChords) { ShortSender s; r.setBypass(!r.bypass, s); r.dirty = true; saveIfChanged(); }
    if (a == QwertyAction::Octave) saveIfChanged();
    r.dirty = true;
}

// The Scroll Lock lamp shows ALL WINDOWS' state when Scroll Lock is its key: one software press
// fixes a lamp that disagrees (the hotkey ignores that press). Never at start, never in the self-test.
void anywhereLamp() {
    if (g.selftest || g.anywhereToggle != vk::kScroll) return;
    const bool lit = (GetKeyState(VK_SCROLL) & 1) != 0;
    if (lit == g.anywhere.armed) return;
    INPUT in[2]{};
    for (INPUT& i : in) {
        i.type = INPUT_KEYBOARD;
        i.ki.wVk = VK_SCROLL;
        i.ki.wScan = 0x46;
    }
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    g.lampAt = GetTickCount();
    SendInput(2, in, sizeof(INPUT));
}

// Scroll Lock stops being the key while it is on: its lamp goes out first (one press, as above).
void anywhereLampOff() {
    if (g.selftest || g.anywhereToggle != vk::kScroll || !(GetKeyState(VK_SCROLL) & 1)) return;
    INPUT in[2]{};
    for (INPUT& i : in) {
        i.type = INPUT_KEYBOARD;
        i.ki.wVk = VK_SCROLL;
        i.ki.wScan = 0x46;
    }
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    g.lampAt = GetTickCount();
    SendInput(2, in, sizeof(INPUT));
}

// The toggle key as a Windows hotkey (none in the self-test). Another program holding it is reported.
void anywhereHotkey() {
    if (g.selftest || !g.hwnd) return;
    if (g.hotkeyOn) UnregisterHotKey(g.hwnd, kAnywhereHotkey);
    g.hotkeyOn = false;
    if (!g.anywhereToggle) return;
    g.hotkeyOn = RegisterHotKey(g.hwnd, kAnywhereHotkey, MOD_NOREPEAT, g.anywhereToggle) != FALSE;
    if (!g.hotkeyOn) {
        g.router.note(std::string(anywhereToggleLabel()) +
                      " is taken by another program: use the pad's KEYS switch or the tray, or pick another key in MENU");
        g.router.dirty = true;
    }
}

// Raw keyboard input for the witness, only while ALL WINDOWS is on.
void anywhereRaw(bool on) {
    if (g.selftest || !g.hwnd || on == g.rawOn) return;
    RAWINPUTDEVICE d{};
    d.usUsagePage = 1;
    d.usUsage = 6;  // keyboard
    d.dwFlags = on ? RIDEV_INPUTSINK : RIDEV_REMOVE;
    d.hwndTarget = on ? g.hwnd : nullptr;
    if (RegisterRawInputDevices(&d, 1, sizeof(d))) g.rawOn = on;
}

// WM_INPUT: a real key-down of a note-row key counts for the witness.
void anywhereRawKey(LPARAM lp) {
    RAWINPUT ri;
    UINT size = sizeof(ri);
    if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &ri, &size, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1))
        return;
    if (ri.header.dwType != RIM_TYPEKEYBOARD || !ri.header.hDevice) return;  // no device: typed by software
    const RAWKEYBOARD& k = ri.data.keyboard;
    if (k.Flags & RI_KEY_BREAK) return;
    const uint8_t scan = static_cast<uint8_t>(k.MakeCode & 0xFF);
    const bool ext = (k.Flags & RI_KEY_E0) != 0;
    if (anywhereCandidate(static_cast<uint8_t>(k.VKey & 0xFF), scan, ext))
        g.witness.onRaw(anywhereIndex(scan, ext), static_cast<uint32_t>(GetMessageTime()));
}

// ALL WINDOWS is a switch on the pad, so turning it on (F9 or the tray) with the pad closed opens the
// pad without taking the keys from the window in front. Turning it off leaves the pad as it is.
bool anywhereOn() {
    if (g.anywhere.armed) return true;
    if (!g.fakeHook) {
        g.hook = SetWindowsHookExW(WH_KEYBOARD_LL, anywhereHookProc, g.inst, 0);
        if (!g.hook) {
            g.router.note("KEYS: ALL WINDOWS could not start: Windows refused the keyboard hook");
            g.router.dirty = true;
            return false;
        }
    }
    g.anywhere.toggleKey = g.anywhereToggle;
    g.anywhere.panicKey = g.keys.panicKey;
    g.anywhere.panicKey2 = g.keys.panicKey2;
    g.witness.reset();
    g.anywhere.arm();
    anywhereRaw(true);
    if (!g.selftest) SetTimer(g.hwnd, TIMER_ANYWHERE, 250, nullptr);
    if (!g.padHwnd && openPad(false)) {
        g.padWanted = true;
        saveIfChanged();
    }
    refreshPad();
    anywhereLamp();
    const std::string key = g.anywhereToggle ? std::string(" (") + anywhereToggleLabel() + " turns it off)" : std::string();
    g.router.note("KEYS: ALL WINDOWS: the pad's two note rows play in every window" + key);
    g.router.dirty = true;
    updateTray();
    return true;
}

// Off: the hook goes first, then every note it started ends. why: the status line (empty: the usual one).
void anywhereOff(const std::string& why) {
    if (!g.anywhere.armed) return;
    if (g.hook) UnhookWindowsHookEx(g.hook);
    g.hook = nullptr;
    g.anywhere.disarm();
    g.witness.reset();
    anywhereRaw(false);
    if (g.hwnd) KillTimer(g.hwnd, TIMER_ANYWHERE);
    padReleaseAll(true);
    memoryHoldEnd();
    refreshPad();
    anywhereLamp();
    g.router.note(why.empty() ? std::string("KEYS: PAD IN FRONT: the pad plays only while it is in front") : why);
    g.router.dirty = true;
    updateTray();
}

void anywhereToggle() {
    if (g.anywhere.armed) anywhereOff("");
    else (void)anywhereOn();
}

// ---- window: dragging an edge or corner ----------------------------------------------
// The frame stays fixed (no thick sizing border, which would make every size taller), so the app resizes
// itself: the left, right and bottom edges and the two bottom corners (the frame plus kEdgeGrab pixels of
// the empty client margin) show the sizing cursor, and a drag snaps to the ZOOM size nearest the pointer
// that fits the screen. The shape never changes. The pad does the same, and the main window follows it.
constexpr int kEdgeGrab = 4;     // window pixels inside the client area; the margin is kMargin canvas pixels
constexpr int kCornerGrab = 16;  // how far along an edge the corner reaches

int edgeHit(HWND h, POINT s) {
    RECT w, c;
    if (!GetWindowRect(h, &w) || !GetClientRect(h, &c)) return HTNOWHERE;
    POINT o{0, 0};
    ClientToScreen(h, &o);
    if (!PtInRect(&w, s) || s.y < o.y) return HTNOWHERE;  // the title bar keeps its own meaning
    const LONG l = o.x, r = o.x + c.right, b = o.y + c.bottom;
    const bool left = s.x < l + kEdgeGrab, right = s.x >= r - kEdgeGrab, bottom = s.y >= b - kEdgeGrab;
    const bool nearBottom = s.y >= b - kCornerGrab, nearLeft = s.x < l + kCornerGrab, nearRight = s.x >= r - kCornerGrab;
    if ((bottom && nearLeft) || (left && nearBottom)) return HTBOTTOMLEFT;
    if ((bottom && nearRight) || (right && nearBottom)) return HTBOTTOMRIGHT;
    if (left) return HTLEFT;
    if (right) return HTRIGHT;
    if (bottom) return HTBOTTOM;
    return HTNOWHERE;
}
bool isEdge(int hit) {
    return hit == HTLEFT || hit == HTRIGHT || hit == HTBOTTOM || hit == HTBOTTOMLEFT || hit == HTBOTTOMRIGHT;
}
// WM_NCHITTEST: the edges above, else what Windows says.
LRESULT edgeHitTest(HWND h, WPARAM wp, LPARAM lp) {
    const LRESULT r = DefWindowProcW(h, WM_NCHITTEST, wp, lp);
    if (r != HTCLIENT && r != HTBORDER) return r;
    const int e = edgeHit(h, POINT{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});
    return isEdge(e) ? e : r;
}
// WM_SETCURSOR over an edge: the sizing arrows.
bool edgeCursor(int hit) {
    if (!isEdge(hit)) return false;
    LPCWSTR id = hit == HTBOTTOM ? IDC_SIZENS : hit == HTBOTTOMLEFT ? IDC_SIZENESW : hit == HTBOTTOMRIGHT ? IDC_SIZENWSE : IDC_SIZEWE;
    SetCursor(LoadCursorW(nullptr, id));
    return true;
}
// WM_NCLBUTTONDOWN on an edge starts the drag.
bool edgeDragStart(HWND h, int hit) {
    if (!isEdge(hit)) return false;
    RECT c;
    GetCursorPos(&g.dragStart);
    GetWindowRect(h, &g.dragRect);
    GetClientRect(h, &c);
    g.dragClient = SIZE{c.right, c.bottom};
    g.dragEdge = hit;
    g.dragWnd = h;
    SetCapture(h);
    return true;
}
// The ZOOM size for a drag that would make the 1X picture (the pad's or the main window's) `scale` times as
// big, measured along its width (wide) or its height: the nearest size that fits (1X always does); a tie goes
// to the smaller.
int zoomNearest(double scale, bool pad, bool wide) {
    auto of = [&](int z) {
        return pad ? (wide ? static_cast<double>(zoomPadW(z)) / zoomPadW(0) : static_cast<double>(zoomPadH(z)) / zoomPadH(0))
                   : (wide ? static_cast<double>(zoomW(z)) / zoomW(0)
                           : static_cast<double>(zoomH(z)) / zoomH(0));
    };
    int best = 0;
    for (int z = 1; z < kZoomCount; ++z)
        if (zoomFits(z) && std::abs(of(z) - scale) < std::abs(of(best) - scale)) best = z;
    return best;
}
// WM_MOUSEMOVE while dragging: snap to a size, keeping the opposite edge (and the top) where it was.
void edgeDragMove() {
    if (!g.dragWnd) return;
    POINT p;
    GetCursorPos(&p);
    const int e = g.dragEdge;
    const bool fromLeft = e == HTLEFT || e == HTBOTTOMLEFT, sideways = e != HTBOTTOM, down = e == HTBOTTOM || e == HTBOTTOMLEFT || e == HTBOTTOMRIGHT;
    const LONG dx = fromLeft ? g.dragStart.x - p.x : p.x - g.dragStart.x, dy = p.y - g.dragStart.y;
    const bool pad = g.dragWnd == g.padHwnd;
    const double baseW = pad ? zoomPadW(0) : zoomW(0), baseH = pad ? zoomPadH(0) : zoomH(0);
    const double sw = (g.dragClient.cx + dx) / baseW, sh = (g.dragClient.cy + dy) / baseH;
    const double s = sideways && down ? std::max(sw, sh) : sideways ? sw : sh;
    const int z = zoomNearest(s, pad, sideways);
    if (z == zoomIndex(g.zoom)) return;
    g.zoom = z;
    g.zoomChosen = z;  // a size dragged to is a size picked (saved as zoom=)
    g.zoomPicked = true;
    const RECT f = pad ? padFrame() : frameFor(z);
    const int x = fromLeft ? static_cast<int>(g.dragRect.right - (f.right - f.left)) : static_cast<int>(g.dragRect.left);
    if (pad) {
        sizeWindow();  // the main window grows in place; then the pad goes where the drag put it
        SetWindowPos(g.padHwnd, nullptr, x, g.dragRect.top, f.right - f.left, f.bottom - f.top, SWP_NOZORDER | SWP_NOACTIVATE);
    } else {
        sizeWindowAt(x, g.dragRect.top);
    }
    g.router.note(std::string("ZOOM ") + kZoomNames[z]);
    g.router.dirty = true;
}
// WM_LBUTTONUP (or lost capture) ends it.
bool edgeDragEnd() {
    if (!g.dragWnd) return false;
    const HWND h = g.dragWnd;
    g.dragWnd = nullptr;
    if (GetCapture() == h) ReleaseCapture();
    saveIfChanged();
    return true;
}

void armRefresh();
LRESULT padHandle(HWND h, UINT msg, WPARAM wp, LPARAM lp);
LRESULT CALLBACK padWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    const LRESULT res = padHandle(h, msg, wp, lp);
    if (g.hwnd && msg != WM_DESTROY && msg != WM_NCDESTROY) armStrum();  // a pad key may have started a strum
    return res;
}
LRESULT padHandle(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT res = 0;
    bool done = true;
    switch (msg) {
        case WM_ACTIVATE:
            // Another window gets the keys: nothing may keep sounding, latched chords included (their key
            // is no longer there to end them), nor a saved chord held by a number pad key.
            if (LOWORD(wp) == WA_INACTIVE) {
                if (g.padActive || g.keys.soundingCount()) padReleaseAll(true);
                memoryHoldEnd();
                g.padActive = false;
            } else {
                g.padActive = true;
            }
            g.router.dirty = true;
            done = false;
            break;
        case WM_KILLFOCUS:
            padReleaseAll(true);
            memoryHoldEnd();
            g.padActive = false;
            g.router.dirty = true;
            break;
        case WM_SETFOCUS:
            g.padActive = true;
            g.router.dirty = true;
            break;
        case WM_INPUTLANGCHANGE:  // a new keyboard layout: the caps show its letters
            padLayoutLabels();
            g.router.dirty = true;
            done = false;
            break;
        case WM_KEYDOWN: case WM_KEYUP: case WM_SYSKEYDOWN: case WM_SYSKEYUP:
            done = padKey(msg, wp, lp);
            // A lone Alt or F10 would put Windows into menu mode, where the next key plays nothing. Swallow
            // them; Alt+F4, Alt+Space and Alt+Tab are other keys and stay Windows' own.
            if (!done && (msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP) && (wp == VK_MENU || wp == VK_F10)) done = true;
            break;
        case WM_CHAR:  // a mapped key types nothing
            done = true;
            break;
        case WM_SYSCHAR:  // Alt+letter would beep or open the menu; Alt+Space still opens the window menu
            done = wp != L' ';
            break;
        case WM_ERASEBKGND: res = 1; break;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            const PaintMark mark;
            HDC dc = BeginPaint(h, &ps);
            if (g.padPainted) paint(dc, ps.rcPaint, g.padCanvas, g.padDrawnLight);
            EndPaint(h, &ps);
            break;
        }
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
            const POINT p = toCanvas(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            const PadView v = padView();
            const int id = padHit(v, p.x, p.y);
            const std::vector<Control> cs = padControls(v);
            if (id >= 0 && cs[static_cast<size_t>(id)].enabled) {
                g.padPressed = id;
                SetCapture(h);
            }
            g.router.dirty = true;
            break;
        }
        case WM_NCHITTEST: res = edgeHitTest(h, wp, lp); break;
        case WM_SETCURSOR: done = edgeCursor(LOWORD(lp)); res = TRUE; break;
        case WM_NCLBUTTONDOWN: done = edgeDragStart(h, static_cast<int>(wp)); break;
        case WM_MOUSEMOVE: edgeDragMove(); break;
        case WM_LBUTTONUP: {
            if (edgeDragEnd()) break;
            const POINT p = toCanvas(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            const int was = g.padPressed;
            g.padPressed = -1;
            if (GetCapture() == h) ReleaseCapture();
            if (was >= 0 && padHit(padView(), p.x, p.y) == was) {
                if (was == P_KEYS) anywhereToggle();  // KEYS: PAD IN FRONT / ALL WINDOWS
                else if (g.keys.setOctave(g.keys.octave + (was == P_OCT_UP ? 1 : -1))) saveIfChanged();
            }
            g.router.dirty = true;
            break;
        }
        case WM_CAPTURECHANGED:
            edgeDragEnd();
            if (g.padPressed >= 0) { g.padPressed = -1; g.router.dirty = true; }
            break;
        case WM_MOVE:
            noteWindowPlace(h, g.padSet, g.padX, g.padY);
            done = false;
            break;
        case WM_EXITSIZEMOVE:
            saveIfChanged();  // the new place
            done = false;
            break;
        case WM_CLOSE:
            closePad();
            g.padWanted = false;
            saveIfChanged();
            break;
        case WM_DESTROY:  // the pad's close button, or the main window closing it (closePad) while the output is open
            if (h == g.padHwnd) {
                padReleaseAll(true);
                g.padHwnd = nullptr;
                g.padActive = false;
                g.padPainted = false;
            }
            break;
        default: done = false; break;
    }
    if (!done) res = DefWindowProcW(h, msg, wp, lp);
    if (msg != WM_NCDESTROY) armRefresh();
    return res;
}

// ---- window: the drawn pop-up menus --------------------------------------------------
// MENU, PRESET, the tray menu and every drop-down list (popupUnder, M65) are drawn by Leia
// (include\PopupMenuGui.h) into a borderless top-most window cut to the pop-up's frames, enlarged by the same
// whole-pixel blocks as the main window. The menu window takes the mouse (capture) and runMenu's own message
// loop takes the keys, so the main window stays active. A click outside the frames, or another window coming
// to the front, closes it. A drop-down in MENU opens its list over MENU (nested); MENU stays open behind it.
struct MenuRun {
    PopupMenu menu;
    int size = 0;            // the drawing numbers (kZoomMetrics) the pop-up is laid out with
    int k = 1;               // screen pixels per canvas pixel
    POINT origin{};          // the screen point of canvas (0, 0)
    bool activate = false;   // the tray menu: the menu window itself comes to the front
    HWND hwnd = nullptr;
    HWND front = nullptr;    // the window in front when the menu opened; another one closes it
    Rect shown;              // the canvas rectangle the window covers (the pop-up's bounds)
    int result = kPopClose;
    bool done = false;
    std::vector<MSG> script;  // the self-test's keys and mouse, posted once the window is open
    // A setting cell (DARK, a size, a MODE...): keeps(cmd) says it is one, apply(cmd) applies it at once and
    // again(m) builds the pop-up afresh (menu, size, k, origin) with the new state lit; the menu stays open.
    std::function<bool(int)> keeps;
    std::function<void(int)> apply;
    std::function<void(MenuRun&)> again;
    int kept = kPopNone;      // a setting picked, applied by runMenu's loop outside any UseSize
    // PRESET's NAME while it takes typing (menu.pv.editing): letters, digits, Space and Backspace go to
    // typed(ch), Enter applies PA_SAVE_ENTER, Esc stops the typing, Up and Down stop it and move. Without
    // `again`, apply renews the pop-up itself and keeps its own lit cell. changed(m) runs after every key and
    // mouse message (PRESET's HINT line).
    std::function<void(MenuRun&, unsigned)> typed;
    std::function<void(MenuRun&)> changed;
    bool nested = false;      // a drop-down list is open over this menu: losing the mouse does not close it
    // HELP's text (M81): the presses counted into double clicks (the menu class has no CS_DBLCLKS), and the
    // right-click menu asked for by a release (opened by runMenu's loop at canvas point ctxAt, on link ctxUrl
    // or on the text when that is empty). ctxScript: the self-test's keys and mouse for that menu.
    DWORD clickTime = 0;
    POINT clickPt{};
    int clicks = 0;
    bool ctx = false, ctxKeys = false;
    POINT ctxAt{};
    std::string ctxUrl;
    std::vector<MSG> ctxScript;
};
MenuRun* g_menu = nullptr;

int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
int ceilDiv(int a, int b) { return -floorDiv(-a, b); }
int wheelNotches(int delta);

// The window over the pop-up's bounds, its shape the union of the frames.
void placeMenu(MenuRun& m) {
    m.shown = m.menu.p.bounds();
    const int k = m.k;
    SetWindowPos(m.hwnd, HWND_TOPMOST, m.origin.x + m.shown.x * k, m.origin.y + m.shown.y * k, m.shown.w * k,
                 m.shown.h * k, SWP_NOACTIVATE);
    HRGN rgn = CreateRectRgn(0, 0, 0, 0);
    for (const Rect& r : m.menu.p.panels) {
        HRGN one = CreateRectRgn((r.x - m.shown.x) * k, (r.y - m.shown.y) * k, (r.x + r.w - m.shown.x) * k,
                                 (r.y + r.h - m.shown.y) * k);
        CombineRgn(rgn, rgn, one, RGN_OR);
        DeleteObject(one);
    }
    SetWindowRgn(m.hwnd, rgn, TRUE);  // the window owns the region from here
    InvalidateRect(m.hwnd, nullptr, FALSE);
}

// After a mouse move, click or key: a pick or a close ends the menu; a new lit cell (or any change in
// PRESET's panel) repaints it.
void menuDid(MenuRun& m, int r, int cursorWas) {
    if (m.done) return;
    if (r >= 0 && m.keeps && m.apply && m.keeps(r)) {
        m.kept = r;
    } else if (r != kPopNone) {
        m.result = r;
        m.done = true;
    } else if (m.menu.p.cursor != cursorWas || m.menu.panel || m.menu.help) {  // PRESET and HELP redraw in place
        InvalidateRect(m.hwnd, nullptr, FALSE);
    }
}
void menuClose(MenuRun& m) {
    if (!m.done) m.result = kPopClose, m.done = true;
}

RECT menuCellOnScreen(const MenuRun& m, const Rect& r) {
    return RECT{m.origin.x + r.x * m.k, m.origin.y + r.y * m.k, m.origin.x + (r.x + r.w) * m.k, m.origin.y + (r.y + r.h) * m.k};
}

// A setting was picked: apply it, build the pop-up again (a size change re-places it at the new scale, still
// flush under its button), light the same cell, and move the mouse pointer with that cell if it was on it.
void keepOpen(MenuRun& m) {
    const int pick = m.kept;
    m.kept = kPopNone;
    const int cursor = m.menu.p.cursor;
    const auto has = [&](int i) { return i >= 0 && i < static_cast<int>(m.menu.p.cells.size()); };
    if (!m.again) {  // PRESET's panel: apply renewed it, its lit cell kept by what it is, not by its index
        m.apply(pick);
        placeMenu(m);
        return;
    }
    const bool hadCell = has(cursor);
    const RECT before = hadCell ? menuCellOnScreen(m, m.menu.p.cells[static_cast<size_t>(cursor)].r) : RECT{};
    m.apply(pick);
    if (m.again) m.again(m);
    m.menu.p.cursor = has(cursor) ? cursor : -1;
    placeMenu(m);
    POINT pt;
    if (!hadCell || !has(cursor) || g.selftest || !GetCursorPos(&pt) || !PtInRect(&before, pt)) return;
    const RECT after = menuCellOnScreen(m, m.menu.p.cells[static_cast<size_t>(cursor)].r);
    if (EqualRect(&before, &after)) return;
    SetCursorPos(after.left + MulDiv(pt.x - before.left, after.right - after.left, before.right - before.left),
                 after.top + MulDiv(pt.y - before.top, after.bottom - after.top, before.bottom - before.top));
}

// ---- HELP's text: copy and links (M81) ---------------------------------------------------------------
// Copy puts plain text on the clipboard (as UTF-16, CF_UNICODETEXT); a link opens in the default browser.
// Installed for the app only (installHelpIo, wWinMain): the self-test puts in fakes, so it never touches the
// clipboard or opens a browser.
void copyToClipboard(const std::string& s) {
    const std::wstring w = widen(s);
    if (!OpenClipboard(g.hwnd)) return;
    EmptyClipboard();
    const size_t bytes = (w.size() + 1) * sizeof(wchar_t);
    if (HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
        if (void* d = GlobalLock(mem)) {
            memcpy(d, w.c_str(), bytes);
            GlobalUnlock(mem);
            if (!SetClipboardData(CF_UNICODETEXT, mem)) GlobalFree(mem);  // else the clipboard owns it
        } else {
            GlobalFree(mem);
        }
    }
    CloseClipboard();
}
bool putPresetClipboard(const std::string& text) {
    if (g.selftest || !g.hwnd) return false;
    const std::wstring w = widen(text);
    const size_t bytes = (w.size() + 1) * sizeof(wchar_t);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes); if (!mem) return false;
    void* d = GlobalLock(mem); if (!d) { GlobalFree(mem); return false; }
    memcpy(d, w.c_str(), bytes); GlobalUnlock(mem);
    if (!OpenClipboard(g.hwnd)) { GlobalFree(mem); return false; }
    const bool ok = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, mem);
    CloseClipboard(); if (!ok) GlobalFree(mem); return ok;
}
bool getPresetClipboard(std::string& text) {
    if (g.selftest || !g.hwnd || !OpenClipboard(g.hwnd)) return false;
    bool ok = false; HANDLE mem = GetClipboardData(CF_UNICODETEXT);
    if (mem) {
        const size_t capacity = GlobalSize(mem) / sizeof(wchar_t);
        const auto* p = static_cast<const wchar_t*>(GlobalLock(mem));
        if (p) {
            size_t n = 0; const size_t limit = std::min(capacity, kPresetMaxBytes + 1);
            while (n < limit && p[n]) ++n;
            if (n < limit && n > 0) {
                const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, p, static_cast<int>(n), nullptr, 0, nullptr, nullptr);
                if (bytes > 0 && static_cast<size_t>(bytes) <= kPresetMaxBytes) {
                    std::string data(static_cast<size_t>(bytes), char(0));
                    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, p, static_cast<int>(n), &data[0], bytes, nullptr, nullptr) == bytes) { text = std::move(data); ok = true; }
                }
            }
            GlobalUnlock(mem);
        }
    }
    CloseClipboard(); return ok;
}
bool importSharedPreset(const std::string& folder, const std::string& text, std::string& name, std::string& error, PresetReadReport& report) {
    name.clear(); error.clear();
    if (!validateSharedPreset(text, report)) { error = !report.fatal.empty() ? report.fatal : report.firstError; return false; }
    if (folder.empty()) { error = "No presets folder"; return false; }
    std::error_code ec; std::filesystem::create_directories(u8p(folder), ec);
    if (!std::filesystem::is_directory(u8p(folder), ec)) { error = "Could not create presets folder"; return false; }
    const std::string requested = sharedPresetName(text);
    const auto chosen = importedPresetName(requested, listPresets(folder));
    if (chosen.empty()) { error = "No unused preset name"; return false; }
    const auto path = presetPath(folder, chosen);
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) { error = "Could not create a new preset; nothing replaced"; return false; }
    DWORD written = 0;
    bool ok = WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) && written == text.size();
    ok = FlushFileBuffers(file) && ok; ok = CloseHandle(file) && ok;
    if (!ok) { DeleteFileW(path.c_str()); error = "Could not save imported preset"; return false; }
    name = chosen; return true;
}
void installHelpIo() {
    helpIo().copy = copyToClipboard;
    // openHelpLink has already checked the address is https and written in HELP's own text.
    helpIo().open = [](const std::string& url) {
        if (!g.selftest) ShellExecuteW(g.hwnd, L"open", widen(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    };
}

// A press in HELP's text: 1, or 2 and more for a double (triple...) click, by the system's double-click
// time and distance.
int countClick(MenuRun& m, LPARAM lp) {
    const DWORD t = GetMessageTime();
    const POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    const bool again = m.clicks > 0 && t - m.clickTime <= GetDoubleClickTime() &&
                       std::abs(pt.x - m.clickPt.x) <= GetSystemMetrics(SM_CXDOUBLECLK) / 2 &&
                       std::abs(pt.y - m.clickPt.y) <= GetSystemMetrics(SM_CYDOUBLECLK) / 2;
    m.clicks = again ? m.clicks + 1 : 1;
    m.clickTime = t;
    m.clickPt = pt;
    return m.clicks;
}

// The pointer's shape over HELP: the arrow, the text beam over the text, the hand over a link.
void helpSetCursor(const MenuRun& m, int x, int y) {
    static const HCURSOR shapes[3] = {LoadCursorW(nullptr, IDC_ARROW), LoadCursorW(nullptr, IDC_IBEAM),
                                      LoadCursorW(nullptr, IDC_HAND)};
    if (m.menu.help && !g.selftest) SetCursor(shapes[std::clamp(m.menu.helpCursorAt(x, y), 0, 2)]);
}

// The right-click menu (PopupMenu::helpContextPopup) with its top-left corner at canvas point `at`, kept on
// the screen: it opens left of or above the point where there is no room right of or below it. From the
// keys, its first usable cell is lit; from the mouse, none is.
Rect screenArea();

PopupMenu helpContextAt(const PopupMenu& help, POINT at, const std::string& url, bool keys, const Rect& area) {
    PopupMenu c = PopupMenu::flat(PopupMenu::helpContextPopup(!url.empty(), help.hasSel()));
    const Rect b = c.p.bounds();
    int x = static_cast<int>(at.x), y = static_cast<int>(at.y);
    if (x + b.w > area.x + area.w) x = std::max<int>(area.x, x - b.w);
    if (y + b.h > area.y + area.h) y = std::max<int>(area.y, y - b.h);
    movePopup(c.p, x - b.x, y - b.y);
    c.p.cursor = -1;
    if (keys)
        for (size_t i = 0; i < c.p.cells.size(); ++i)
            if (c.p.cells[i].enabled) {
                c.p.cursor = static_cast<int>(i);
                break;
            }
    return c;
}

// Ctrl+A selects all of the part, Ctrl+C (or Ctrl+Insert) copies the selection, Tab and Shift+Tab step through
// the part's row, its links and CLOSE, the menu key (or Shift+F10) opens the right-click menu at the link the
// keys are on, or at the text's corner. True when the key was one of these.
bool helpShortcut(MenuRun& m, WPARAM vk, bool ctrl, bool shift) {
    const UseSize use(m.size);
    PopupMenu& h = m.menu;
    if (ctrl && vk == 'A') h.helpSelectAll();
    else if (ctrl && (vk == 'C' || vk == VK_INSERT)) (void)h.helpCopy();
    else if (vk == VK_TAB && !ctrl) h.helpTab(shift);
    else if (vk == VK_APPS || (shift && vk == VK_F10)) {
        m.ctx = true;
        m.ctxKeys = true;
        h.useKeys(true);  // M102: the link frame shows, and the right-click menu opens with its cursor lit
        m.ctxUrl = h.helpLinkUrl(h.helpLink);
        Rect r = h.p.textArea;
        for (const PopLink& l : h.p.links)
            if (l.index == h.helpLink) r = l.r;
        m.ctxAt = POINT{r.x + kGap, r.y + r.h};
    } else {
        return false;
    }
    return true;
}

LRESULT menuHandle(HWND h, UINT msg, WPARAM wp, LPARAM lp);
LRESULT CALLBACK menuWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    const LRESULT res = menuHandle(h, msg, wp, lp);
    if (g.hwnd && msg != WM_DESTROY && msg != WM_NCDESTROY) armStrum();  // a list may have played a chord
    return res;
}
LRESULT menuHandle(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    MenuRun* m = reinterpret_cast<MenuRun*>(GetWindowLongPtrW(h, GWLP_USERDATA));  // MENU still paints under a list
    if (!m || m->hwnd != h) return DefWindowProcW(h, msg, wp, lp);
    const POINT p{floorDiv(GET_X_LPARAM(lp), m->k) + m->shown.x, floorDiv(GET_Y_LPARAM(lp), m->k) + m->shown.y};
    switch (msg) {
        case WM_MOUSEACTIVATE: return m->activate ? MA_ACTIVATE : MA_NOACTIVATE;
        case WM_MOUSEMOVE: {
            const UseSize use(m->size);
            const int revWas = m->menu.rev;
            // M76: the cell under the pointer lights while it is there; off the cells, or outside the window (it
            // has the mouse captured), nothing does. The keys' cursor and the lit choice stay where they are.
            // With the scroll bar held (Q190) the thumb follows instead, and nothing lights.
            // M81: with a press held in HELP's text, the selection follows the pointer instead.
            const bool selecting = m->menu.textHeld;
            if (m->menu.bar.held()) m->menu.barMove(p.x, p.y);
            else if (selecting) m->menu.helpDrag(p.x, p.y);
            else m->menu.hover(p.x, p.y);
            if (!m->done && (m->menu.rev != revWas || selecting)) InvalidateRect(m->hwnd, nullptr, FALSE);
            helpSetCursor(*m, p.x, p.y);
            TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, h, 0};
            TrackMouseEvent(&t);
            return 0;
        }
        case WM_MOUSELEAVE: {
            const int revWas = m->menu.rev;
            m->menu.leave();
            if (!m->done && m->menu.rev != revWas) InvalidateRect(m->hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
            g.eatRelease = false;
            if (!m->menu.p.inside(p.x, p.y)) {
                menuClose(*m), g.eatRelease = true;
            } else if (msg == WM_LBUTTONDOWN) {  // the scroll bar takes the press (Q190): a drag or a page
                const UseSize use(m->size);
                if (m->menu.barPress(p.x, p.y)) {
                    if (m->menu.bar.paging() && !g.selftest) SetTimer(h, kMenuBarTimer, kScrollFirstDelayMs, nullptr);
                    InvalidateRect(h, nullptr, FALSE);
                } else if (m->menu.help && m->menu.helpPress(p.x, p.y, (wp & MK_SHIFT) != 0, countClick(*m, lp))) {
                    InvalidateRect(h, nullptr, FALSE);  // M81: the text takes the press (a selection, a link)
                    helpSetCursor(*m, p.x, p.y);
                }
            }
            return 0;
        case WM_LBUTTONUP:
        case WM_RBUTTONUP: {
            if (g.eatRelease) {
                g.eatRelease = false;
                return 0;
            }
            if (msg == WM_LBUTTONUP && m->menu.bar.held()) {  // the end of a drag or of paging: no click
                const UseSize use(m->size);
                KillTimer(h, kMenuBarTimer);
                m->menu.barRelease(p.x, p.y);
                InvalidateRect(h, nullptr, FALSE);
                return 0;
            }
            if (msg == WM_LBUTTONUP && m->menu.textHeld) {  // M81: the end of a selection, or a click on a link
                const UseSize use(m->size);
                (void)m->menu.helpRelease(p.x, p.y);
                InvalidateRect(h, nullptr, FALSE);
                helpSetCursor(*m, p.x, p.y);
                return 0;
            }
            if (msg == WM_RBUTTONUP && m->menu.help && m->menu.p.textArea.contains(p.x, p.y)) {
                const UseSize use(m->size);  // M81: runMenu's loop opens the right-click menu here
                m->ctx = true;
                m->ctxKeys = false;
                m->menu.useKeys(false);  // M102: a click hides the link frame
                m->ctxAt = p;
                m->ctxUrl = m->menu.helpLinkUrl(m->menu.helpLinkAt(p.x, p.y));
                return 0;
            }
            if (!m->menu.p.inside(p.x, p.y)) return 0;
            const UseSize use(m->size);
            const int cursorWas = m->menu.p.cursor;
            menuDid(*m, m->menu.click(p.x, p.y), cursorWas);
            return 0;
        }
        // Closed by another program (it took the mouse, or came to the front): no release of ours follows, so
        // nothing is left to eat (R8 bug 10: the next right-click on a sketch cell was swallowed).
        case WM_CAPTURECHANGED:
            if (reinterpret_cast<HWND>(lp) != h && !m->nested && !m->done) menuClose(*m), g.eatRelease = false;
            return 0;
        case WM_CANCELMODE:
            if (!m->nested && !m->done) menuClose(*m), g.eatRelease = false;
            return 0;
        case WM_TIMER:
            if (wp == kMenuBarTimer) {  // the scroll bar held on its track: another page, at the repeat rate
                const UseSize use(m->size);
                if (!m->menu.bar.paging()) {
                    KillTimer(h, kMenuBarTimer);
                    return 0;
                }
                const int firstWas = m->menu.p.listFirst;
                m->menu.barRepeat();
                if (!g.selftest) SetTimer(h, kMenuBarTimer, kScrollRepeatMs, nullptr);
                if (m->menu.p.listFirst != firstWas) InvalidateRect(h, nullptr, FALSE);
                return 0;
            }
            // another window came to the front (a click on another program, Alt+Tab)
            if (GetForegroundWindow() != m->front && !m->nested && !m->done) menuClose(*m), g.eatRelease = false;
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            const PaintMark mark;
            HDC dc = BeginPaint(h, &ps);
            {
                const UseSize use(m->size);
                Canvas c(m->shown.w, m->shown.h, R_BG);
                drawPopup(c, m->menu.p, -m->shown.x, -m->shown.y);
                paint(dc, ps.rcPaint, c, g.light, m->k);
            }
            EndPaint(h, &ps);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        default: break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void runHelpContext(MenuRun& m);

// Shows the menu and waits for a pick (its command) or a close (kPopClose). Opened while another menu runs (a
// MENU drop-down), it takes the mouse and keys until it closes, then hands them back.
int runMenu(MenuRun& m) {
    MenuRun* const outer = g_menu;
    if (outer && outer->nested) return kPopClose;
    g.eatRelease = false;
    m.hwnd =CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | (m.activate ? 0u : static_cast<DWORD>(WS_EX_NOACTIVATE)),
                             kMenuClassName, L"", WS_POPUP, 0, 0, 1, 1, m.activate ? nullptr : g.hwnd, nullptr, g.inst,
                             nullptr);
    if (!m.hwnd) return kPopClose;
    if (outer) {
        outer->nested = true;
        outer->menu.leave();  // the pointer is the list's now: nothing on MENU stays lit by it (M76)
        InvalidateRect(outer->hwnd, nullptr, FALSE);
    }
    SetWindowLongPtrW(m.hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&m));
    g_menu = &m;
    if (outer ? outer->menu.byKeys : g.view.focusCues) {  // M102: opened from the keys, its cursor shows at once
        const UseSize use(m.size);
        m.menu.useKeys(true);
    }
    placeMenu(m);
    if (m.activate) {
        ShowWindow(m.hwnd, SW_SHOW);
        SetForegroundWindow(m.hwnd);
    } else {
        ShowWindow(m.hwnd, SW_SHOWNOACTIVATE);
    }
    m.front = GetForegroundWindow();
    SetCapture(m.hwnd);
    SetTimer(m.hwnd, 1, 100, nullptr);
    for (const MSG& x : m.script) PostMessageW(m.hwnd, x.message, x.wParam, x.lParam);
    MSG msg;
    while (!m.done) {
        const BOOL got = GetMessageW(&msg, nullptr, 0, 0);
        if (got <= 0) {
            if (got == 0) PostQuitMessage(static_cast<int>(msg.wParam));  // for the main loop
            break;
        }
        // NAME takes typing only while it is in typing mode (a click on it, or Enter), wherever the pointer is.
        const bool typing = m.typed && m.menu.panel && m.menu.pv.editing;
        if (typing && msg.message == WM_KEYDOWN) {
            const WPARAM vkey = msg.wParam;
            if (vkey == VK_RETURN) {
                m.kept = PA_SAVE_ENTER;
                keepOpen(m);
            } else if (vkey == VK_ESCAPE || vkey == VK_UP || vkey == VK_DOWN) {
                {
                    const UseSize use(m.size);
                    m.menu.setEditing(false);  // the text stays; Up and Down then move as usual
                }
                if (vkey != VK_ESCAPE) {
                    PostMessageW(m.hwnd, WM_KEYDOWN, vkey, msg.lParam);
                } else {
                    InvalidateRect(m.hwnd, nullptr, FALSE);
                }
            } else if (vkey != VK_LEFT && vkey != VK_RIGHT) {
                TranslateMessage(&msg);  // letters, digits, Space and Backspace come back as WM_CHAR
            }
            if (m.changed) m.changed(m);
            continue;
        }
        if (typing && msg.message == WM_CHAR) {
            m.typed(m, static_cast<unsigned>(msg.wParam));
            InvalidateRect(m.hwnd, nullptr, FALSE);
            if (m.changed) m.changed(m);
            continue;
        }
        if (m.menu.help && (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN) &&
            helpShortcut(m, msg.wParam, GetKeyState(VK_CONTROL) < 0, GetKeyState(VK_SHIFT) < 0)) {
            InvalidateRect(m.hwnd, nullptr, FALSE);
            if (m.ctx) runHelpContext(m);
            continue;
        }
        if (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN) {
            int k = -1;
            switch (msg.wParam) {
                case VK_UP: k = PK_UP; break;
                case VK_DOWN: k = PK_DOWN; break;
                case VK_LEFT: k = PK_LEFT; break;
                case VK_RIGHT: k = PK_RIGHT; break;
                case VK_RETURN:
                case VK_SPACE: k = PK_ENTER; break;
                case VK_ESCAPE: k = PK_ESC; break;
                case VK_PRIOR: k = PK_PGUP; break;
                case VK_NEXT: k = PK_PGDN; break;
                case VK_HOME: k = PK_HOME; break;
                case VK_END: k = PK_END; break;
                default: break;
            }
            if (k < 0) {
                if (msg.message == WM_SYSKEYDOWN) menuClose(m);  // Alt closes it, as a menu does
                else if (m.menu.listing || m.menu.panel) TranslateMessage(&msg);  // a letter jumps (WM_CHAR below)
                continue;
            }
            {
                const UseSize use(m.size);
                const int cursorWas = m.menu.p.cursor;
                const int revWas = m.menu.rev;
                menuDid(m, m.menu.key(static_cast<PopKey>(k)), cursorWas);
                if (!m.done && m.menu.rev != revWas) InvalidateRect(m.hwnd, nullptr, FALSE);
            }
            if (m.kept != kPopNone) keepOpen(m);
            if (m.changed && !m.done) m.changed(m);
            continue;
        }
        if ((m.menu.listing || m.menu.panel || m.menu.help) && (msg.message == WM_CHAR || msg.message == WM_MOUSEWHEEL)) {
            const UseSize use(m.size);
            if (msg.message == WM_CHAR) {
                if (!m.menu.help) m.menu.letter(static_cast<int>(msg.wParam));
            } else {
                // Whole notches (a touchpad sends small steps, audit bug 9), three rows each; the pointer's
                // canvas x says which of PRESET's panes scrolls.
                const int notches = wheelNotches(GET_WHEEL_DELTA_WPARAM(msg.wParam));
                if (notches) m.menu.wheel(-3 * notches, floorDiv(GET_X_LPARAM(msg.lParam) - m.origin.x, m.k));
            }
            InvalidateRect(m.hwnd, nullptr, FALSE);
            if (m.changed) m.changed(m);
            continue;
        }
        if (msg.message == WM_CHAR || msg.message == WM_SYSCHAR || msg.message == WM_MOUSEWHEEL) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        if (m.ctx && !m.done) runHelpContext(m);
        if (m.kept != kPopNone && !m.done) keepOpen(m);
        if (m.changed && !m.done && msg.hwnd == m.hwnd) m.changed(m);
        if (GetForegroundWindow() != m.front && !m.done) menuClose(m), g.eatRelease = false;
    }
    // A press outside closed it and its release will land on another program (or on nothing of Leia's): no
    // release of ours follows to eat (R8 bug 10). Over the main window, or over the menu this one opened
    // over, the release is eaten there.
    if (g.eatRelease && !outer) {
        POINT pt{};
        const HWND under = GetCursorPos(&pt) ? WindowFromPoint(pt) : nullptr;
        if (!under || GetAncestor(under, GA_ROOT) != g.hwnd) g.eatRelease = false;
    }
    g_menu = outer;
    KillTimer(m.hwnd, 1);
    KillTimer(m.hwnd, kMenuBarTimer);
    if (GetCapture() == m.hwnd) ReleaseCapture();
    DestroyWindow(m.hwnd);
    m.hwnd = nullptr;
    settleStrum();  // a note armed while the list was open is settled before its caller changes the router
    if (outer) {
        if (!outer->done && outer->hwnd) SetCapture(outer->hwnd);
        outer->nested = false;
        if (!outer->done && outer->menu.byKeys != m.menu.byKeys) {  // M102: shut by a key or a click, as there
            const UseSize use(outer->size);
            outer->menu.useKeys(m.menu.byKeys);
            if (outer->hwnd) InvalidateRect(outer->hwnd, nullptr, FALSE);
        }
    } else if (g.view.focusCues != m.menu.byKeys) {
        g.view.focusCues = m.menu.byKeys;
        g.router.dirty = true;  // the refresh timer redraws the window
    }
    return m.result;
}

// HELP's right-click menu (M81), over the help window m as a MENU drop-down opens over MENU: COPY and SELECT
// ALL on the text, OPEN LINK and COPY LINK on a link. The pick is done on m's text; m stays open.
void runHelpContext(MenuRun& m) {
    m.ctx = false;
    MenuRun c;
    c.size = m.size;
    c.k = m.k;
    c.origin = m.origin;
    const std::string url = m.ctxUrl;
    {
        const UseSize use(c.size);
        c.menu = helpContextAt(m.menu, m.ctxAt, url, m.ctxKeys, screenArea());
    }
    c.script = std::move(m.ctxScript);
    m.ctxScript.clear();
    // The self-test posts all of HELP's keys and mouse at once: those still queued wait until this menu
    // closes, so its own script comes first. A person's input is never queued ahead like that.
    std::vector<MSG> held;
    if (!c.script.empty() && m.hwnd) {
        MSG x;
        while (PeekMessageW(&x, m.hwnd, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE) || PeekMessageW(&x, m.hwnd, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE))
            held.push_back(x);
    }
    const int pick = runMenu(c);
    for (const MSG& x : held) PostMessageW(m.hwnd, x.message, x.wParam, x.lParam);
    if (pick >= 0) {
        const UseSize use(m.size);
        m.menu.helpDo(pick, url);
    }
    if (m.hwnd) InvalidateRect(m.hwnd, nullptr, FALSE);
}

// A menu drawn at the main window's size, canvas (0, 0) at its client corner, the control c shown held in.
int windowMenu(MenuRun& m, int held) {
    m.size = kZoomMetrics[zoomIndex(g.zoom)];
    m.k = zoomMult();
    ClientToScreen(g.hwnd, &m.origin);
    g.pressed = held;
    refreshAll();
    const int pick = runMenu(m);
    g.pressed = -1;
    refreshAll();
    return pick;
}

// The screen's work area in whole canvas pixels of the main window (canvas (0, 0) at its client corner).
Rect screenArea() {
    POINT o{0, 0};
    if (g.hwnd) ClientToScreen(g.hwnd, &o);
    const int k = zoomMult();
    const RECT wa = workArea();
    Rect area{ceilDiv(wa.left - o.x, k), ceilDiv(wa.top - o.y, k), 0, 0};
    area.w = floorDiv(wa.right - o.x, k) - area.x;
    area.h = floorDiv(wa.bottom - o.y, k) - area.y;
    return area;
}

// A drop-down list (M65; PopupMenu::dropDown): flush under `anchor` (canvas pixels), at least its width, the
// current choice lit, scrolled and kept on this screen. `held` is the control shown held in meanwhile; `outer`
// is the menu it opens over (a MENU drop-down), or none. Returns the index picked or -1. The self-test picks
// with g.testPick.
int listUnder(const Rect& anchor, const std::vector<std::string>& items, int current, const std::vector<bool>& ticks,
              int held, MenuRun* outer) {
    if (g.selftest) {
        const int pick = g.testPick;
        g.testPick = -1;
        return pick >= 0 && pick < static_cast<int>(items.size()) && !items[static_cast<size_t>(pick)].empty() ? pick : -1;
    }
    if (!g.hwnd) return -1;
    MenuRun m;
    m.size = outer ? outer->size : kZoomMetrics[zoomIndex(g.zoom)];
    if (outer) m.k = outer->k, m.origin = outer->origin;
    {
        const UseSize use(m.size);
        m.menu = PopupMenu::dropDown(items, current, anchor, screenArea(), ticks);
    }
    const int pick = outer ? runMenu(m) : windowMenu(m, held);
    return pick >= 0 && pick < static_cast<int>(items.size()) ? pick : -1;
}

// The drop-down list under control c (KEY, SCALE, KEYBOARD IN, SAVE...); returns the chosen index or -1.
// `current` is lit and lamped, and so is every item whose entry in `ticks` is true; an empty item is a
// separator. The items are shown in capitals (choiceCaps, Q159), chord names in their own case.
int popupUnder(const Control& c, const std::vector<std::string>& items, int current,
               const std::vector<bool>& ticks = std::vector<bool>()) {
    std::vector<std::string> shown;
    shown.reserve(items.size());
    for (const std::string& s : items) shown.push_back(choiceCaps(c.id, s));
    return listUnder(c.r, shown, current, ticks, c.id, nullptr);
}

// ---- chord memory -------------------------------------------------------------------
// MENU > MEMORY > EXPORT: the exports folder next to the settings file (beside presets\).
std::string exportsFolder() {
    if (!g.exportDir.empty()) return g.exportDir;
    if (g.iniPath.empty()) return std::string();
    const size_t slash = g.iniPath.find_last_of("\\/");
    return (slash == std::string::npos ? std::string(".") : g.iniPath.substr(0, slash)) + "\\exports";
}

// The export options as the writer takes them: the EXPORT panel's tempo, step and channel at 480 ticks a beat.
MidiExportOptions exportOptions() {
    MidiExportOptions opt;
    opt.middleC = g.router.middleC;
    opt.bpm = g.exportPrefs.bpm;
    opt.stepTicks = g.exportPrefs.beats * opt.ppq;
    opt.channel = g.exportPrefs.channel;
    return opt;
}

// A new name in the exports folder (made when missing), by the time so nothing is replaced; empty when there is
// no settings file and so no exports folder.
std::string exportDefaultPath(bool sheet) {
    const std::string folder = exportsFolder();
    if (folder.empty()) return std::string();
    std::error_code ec;
    std::filesystem::create_directories(u8p(folder), ec);
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char stamp[32];
    std::snprintf(stamp, sizeof(stamp), "%04u%02u%02u-%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
                  t.wSecond);
    std::string path = folder + "\\sketch-" + stamp + (sheet ? ".txt" : ".mid");
    for (int n = 2; std::filesystem::exists(u8p(path), ec) && n < 100; ++n)  // two exports in one second
        path = folder + "\\sketch-" + stamp + "-" + std::to_string(n) + (sheet ? ".txt" : ".mid");
    return path;
}

// Writes the whole sketch to path as a standard MIDI file (sheet false) or a chord sheet text file, with
// the EXPORT panel's options. Returns whether it was written; the status line says where.
bool writeExport(bool sheet, const std::string& path) {
    ChordRouter& r = g.router;
    const MidiExportOptions opt = exportOptions();
    const bool ok = sheet ? writeFile(path, chordSheet(g.memory.items(), opt))
                          : writeFile(path, midiFileBytes(g.memory.items(), opt));
    if (!ok) {
        r.note("Could not write " + path);
        return false;
    }
    r.note(std::string(sheet ? "Chord sheet" : "MIDI file") + " of " + std::to_string(g.memory.size()) +
           " saved chords written to " + path);
    return true;
}

// Windows' save dialog over the main window, in the exports folder with the new name filled in; returns the
// chosen path or empty (CANCEL).
std::string askExportPath(bool sheet, const std::string& suggested) {
    const size_t slash = suggested.find_last_of('\\');
    const std::wstring folder = widen(suggested.substr(0, slash));
    std::wstring name = widen(suggested.substr(slash + 1));
    std::vector<wchar_t> buf(32768, L'\0');
    std::copy(name.begin(), name.end(), buf.begin());
    static const wchar_t kMid[] = L"MIDI file (*.mid)\0*.mid\0All files\0*.*\0";
    static const wchar_t kTxt[] = L"Chord sheet (*.txt)\0*.txt\0All files\0*.*\0";
    OPENFILENAMEW of{};
    of.lStructSize = sizeof(of);
    of.hwndOwner = g.hwnd;
    of.lpstrFilter = sheet ? kTxt : kMid;
    of.lpstrFile = buf.data();
    of.nMaxFile = static_cast<DWORD>(buf.size());
    of.lpstrInitialDir = folder.c_str();
    of.lpstrDefExt = sheet ? L"txt" : L"mid";
    of.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (!GetSaveFileNameW(&of)) return std::string();
    return narrow(buf.data());
}

// MENU > SKETCH > EXPORT .MID or EXPORT SHEET: the EXPORT panel (exportPopup) in MENU's place; its options
// stay open and are saved at once, SAVE AS... asks where (Windows' save dialog) and writes. The self-test writes
// straight to the new name in the exports folder. Returns the path written, or empty.
std::string exportMemory(bool sheet) {
    ChordRouter& r = g.router;
    if (g.memory.empty()) {
        r.note("The sketch is empty: nothing to export");
        return std::string();
    }
    std::string path = exportDefaultPath(sheet);
    if (path.empty()) {
        r.note("No settings file, so nowhere to export to");
        return std::string();
    }
    if (!g.selftest && g.hwnd) {
        if (g_menu) return std::string();
        static bool s_sheet = false;
        s_sheet = sheet;
        MenuRun m;
        m.again = [](MenuRun& mr) {
            mr.size = kZoomMetrics[zoomIndex(g.zoom)];
            mr.k = zoomMult();
            mr.origin = POINT{0, 0};
            ClientToScreen(g.hwnd, &mr.origin);
            const UseSize use(mr.size);
            mr.menu = PopupMenu::flat(exportPopup(g.exportPrefs, s_sheet));
        };
        m.keeps = exportKeeps;
        m.apply = [](int pick) {
            if (applyExportCmd(g.exportPrefs, pick)) saveIfChanged();
        };
        m.again(m);
        g.pressed = C_MENU;
        refreshAll();
        const int pick = runMenu(m);
        g.pressed = -1;
        refreshAll();
        if (pick != EX_SAVE) return std::string();
        path = askExportPath(sheet, path);
        if (path.empty()) return std::string();
    }
    return writeExport(sheet, path) ? path : std::string();
}

// Sounds a saved item (or a suggestion) until memoryHoldEnd: the press of a memory cell, a FITS NEXT
// cell, PREVIOUS or NEXT, or a key 1-8. Returns whether id is one of those.
bool memoryHoldStart(int id, WPARAM key = 0) {
    ChordRouter& r = g.router;
    ShortSender send;
    const MemoryItem* m = nullptr;
    if (id >= C_MEM0 && id < C_MEM0 + kMemCells) {
        const int i = g.memory.cellIndex(id - C_MEM0);
        if (i >= 0 && g.memory.select(i)) m = g.memory.current();
    } else if (id >= C_FIT0 && id < C_FIT0 + kFitCells) {
        if (g.view.fitSet[id - C_FIT0]) m = &g.view.fitItem[id - C_FIT0];
    } else if (id == C_MEM_PREV) {
        m = g.memory.previous();
    } else if (id == C_MEM_NEXT) {
        m = g.memory.next();
    } else {
        return false;
    }
    if (m) {
        const MemoryItem item = *m;  // a suggestion's item lives in the view, which the refresh rebuilds
        r.auditionOn(item, send);
        g.holdId = id;
        g.holdKey = key;
    }
    r.dirty = true;
    refreshAll();
    return true;
}
void memoryHoldEnd() {
    if (g.holdId < 0) return;
    ShortSender send;
    g.router.auditionOff(send);
    g.holdId = -1;
    g.holdKey = 0;
    g.holdButton = LearnTarget::ChordSelect;
    g.router.dirty = true;
}

// Which sketch key a key message is: '1'-'8' for the digit row (when digits counts), 0x100 + scan code
// for number pad 1-8 (by scan code, so Num Lock on or off is the same key), else 0. The key-up must name
// the same key as its key-down, so this is what g.holdKey keeps.
WPARAM memoryHoldKeyOf(WPARAM key, LPARAM lp, bool digits = true) {
    if (digits && key >= '1' && key <= '8') return key;
    const uint8_t scan = static_cast<uint8_t>((lp >> 16) & 0xFF);
    return numpadMemoryKey(scan, ((lp >> 24) & 1) != 0) ? 0x100 + scan : 0;
}

// Keys 1-8 and number pad 1-8 (both windows; on the play pad only the number pad, as its digits are note
// keys): the saved chord in that cell of the page in view, while the key is held.
bool memoryKey(WPARAM key, LPARAM lp, bool repeat, bool digits = true) {
    const WPARAM hk = memoryHoldKeyOf(key, lp, digits);
    if (!hk || g.view.focus == C_PRESET_NAME) return false;
    if (repeat) return true;
    memoryHoldEnd();
    const int cell = hk < 0x100 ? static_cast<int>(hk - '0') : numpadMemoryKey(static_cast<uint8_t>(hk - 0x100), false);
    const MemoryItem* m = g.memory.playKey(cell);
    if (!m) {
        g.router.note("Key " + std::to_string(cell) + ": nothing saved there");
    } else {
        const MemoryItem item = *m;
        ShortSender send;
        g.router.auditionOn(item, send);
        g.holdId = C_MEM0 + cell - 1;
        g.holdKey = hk;
    }
    g.router.dirty = true;
    refreshAll();
    return true;
}

// ---- MENU > APP > OPEN LEIA ON STARTUP --------------------------------------------------------------
// HKCU\Software\Microsoft\Windows\CurrentVersion\Run, value "Leia" = "<this exe>" --tray. Written only
// when the user ticks it; unticking removes it. The self-test uses g.fakeStartup and never the registry.
constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValue[] = L"Leia";

std::wstring startupCommand() {
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    return L"\"" + std::wstring(exe) + L"\" --tray";
}

bool readStartup() {
    if (g.selftest) return g.fakeStartup;
    HKEY k = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) return false;
    wchar_t buf[MAX_PATH + 32] = {};
    DWORD type = 0, size = sizeof(buf) - sizeof(wchar_t);
    const LONG e = RegQueryValueExW(k, kRunValue, nullptr, &type, reinterpret_cast<BYTE*>(buf), &size);
    RegCloseKey(k);
    return e == ERROR_SUCCESS && type == REG_SZ && _wcsicmp(buf, startupCommand().c_str()) == 0;
}

bool writeStartup(bool on) {
    if (g.selftest) {
        g.fakeStartup = on;
        ++g.startupWrites;
        return true;
    }
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) !=
        ERROR_SUCCESS)
        return false;
    LONG e;
    if (on) {
        const std::wstring cmd = startupCommand();
        e = RegSetValueExW(k, kRunValue, 0, REG_SZ, reinterpret_cast<const BYTE*>(cmd.c_str()),
                           static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
    } else {
        e = RegDeleteValueW(k, kRunValue);
        if (e == ERROR_FILE_NOT_FOUND) e = ERROR_SUCCESS;
    }
    RegCloseKey(k);
    return e == ERROR_SUCCESS;
}

// MENU > SKETCH > OPEN EXPORTS FOLDER: makes the folder when needed and opens it in Explorer (not in
// the self-test, which only checks the folder is made).
void openExportsFolder() {
    const std::string folder = exportsFolder();
    if (folder.empty()) {
        g.router.note("No settings file, so there is no exports folder");
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(u8p(folder), ec);
    if (!std::filesystem::is_directory(u8p(folder), ec)) {
        g.router.note("Could not make " + folder);
        return;
    }
    if (!g.selftest) ShellExecuteW(g.hwnd, L"open", u8p(folder).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    g.router.note("Exports folder: " + folder);
}

// KEYBOARD CHANNEL or SEND CHANNEL picked from its drop-down: ch 0-15, or 16 (ANY / SAME); -1 changes nothing.
void setMidiChannel(bool keyboard, int ch) {
    if (ch < 0 || ch > 16) return;
    ChordRouter& r = g.router;
    const uint8_t keys = keyboard ? static_cast<uint8_t>(ch) : r.inputChannel;
    const uint8_t send = keyboard ? r.sendChannel : static_cast<uint8_t>(ch);
    memoryHoldEnd();
    ShortSender s;
    r.setChannels(keys, send, s);
    r.note(keysChannelText(r.inputChannel) + ", " + sendChannelText(r.sendChannel));
    r.dirty = true;
    saveIfChanged();
}

// ---- LOAD .SCL and SAVE .SCL (MENU > MIDI; .goal/tuning-plan.md) ---------------------------------------------
// Leia sends 12 equal steps; the tuning table is for the instrument, which loads the files SAVE .SCL writes.

// A path's file name without its folder and extension ("C:\x\rast.scl" -> "rast").
std::string fileStem(const std::string& path) {
    const size_t slash = path.find_last_of("\\/");
    std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    const size_t dot = name.find_last_of('.');
    if (dot != std::string::npos && dot > 0) name.erase(dot);
    return name;
}

// The same path with another extension (".kbm" beside the ".scl").
std::string withExtension(const std::string& path, const char* ext) {
    const size_t slash = path.find_last_of("\\/"), dot = path.find_last_of('.');
    return (dot != std::string::npos && (slash == std::string::npos || dot > slash) ? path.substr(0, dot) : path) + ext;
}

// A file name made from the tuning's name: letters, digits, spaces, '-' and '_' kept, the rest '-'.
std::string tuningFileName(const tuning::TuningTable& t) {
    std::string s;
    for (char c : t.any() ? t.name : std::string()) {
        const unsigned char u = static_cast<unsigned char>(c);
        s += (std::isalnum(u) || c == ' ' || c == '-' || c == '_') ? c : '-';
    }
    s = tuning::trimSpaces(s);
    return s.empty() ? std::string("leia-tuning") : s;
}

// Windows' open or save dialog for a .scl over the main window, in the exports folder; returns the chosen path
// or empty (CANCEL).
std::string askSclPath(bool save, const std::string& suggestedName) {
    const std::wstring folder = widen(exportsFolder());
    std::vector<wchar_t> buf(32768, L'\0');
    if (save) {
        const std::wstring name = widen(suggestedName + ".scl");
        std::copy(name.begin(), name.end(), buf.begin());
    }
    static const wchar_t kScl[] = L"Scala scale (*.scl)\0*.scl\0All files\0*.*\0";
    OPENFILENAMEW of{};
    of.lStructSize = sizeof(of);
    of.hwndOwner = g.hwnd;
    of.lpstrFilter = kScl;
    of.lpstrFile = buf.data();
    of.nMaxFile = static_cast<DWORD>(buf.size());
    of.lpstrInitialDir = folder.empty() ? nullptr : folder.c_str();
    of.lpstrDefExt = L"scl";
    of.Flags = (save ? OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST) |
               OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (!(save ? GetSaveFileNameW(&of) : GetOpenFileNameW(&of))) return std::string();
    return narrow(buf.data());
}

// LOAD .SCL: reads the .scl (and checks a .kbm of the same name beside it) into the tuning table, each note on
// the nearest of the 12 keys above KEY. A file that does not read changes nothing and says why. Returns whether
// the table was taken.
bool loadScl(const std::string& path) {
    ChordRouter& r = g.router;
    const std::string stem = fileStem(path);
    const char* kept = " Leia changed nothing; the synth can still load the file itself.";
    std::string text;
    if (!readFile(path, text)) {
        r.note("Could not read " + path + "." + kept);
        return false;
    }
    const uint16_t inScale = mpk225::SmartHarmony::scaleMask(0, r.map.settings().scale);
    const tuning::SclResult res = tuning::parseScl(text, stem, inScale);
    if (!res.ok) {
        r.note(stem + ".scl: " + res.error + kept);
        return false;
    }
    std::string kbmNote;
    const std::string kbmPath = withExtension(path, ".kbm");
    std::string kbm;
    std::error_code ec;
    if (std::filesystem::exists(u8p(kbmPath), ec) && readFile(kbmPath, kbm)) {
        const tuning::KbmResult k = tuning::parseKbm(kbm);
        if (!k.ok) {
            kbmNote = "; invalid .kbm ignored: " + k.error + "; 1/1 stays on KEY";
        } else if (k.mapSize && k.middle % 12u != r.map.settings().tonic % 12u)
            kbmNote = std::string("; its .kbm starts on ") + kTonicNames[k.middle % 12u] + ", Leia keeps 1/1 on KEY";
    }
    r.tuning = res.table;
    r.note("Tuning: " + r.tuning.name + ", " + tuning::tuningCentsList(r.tuning) + " cents" + kbmNote +
           "; SAVE .SCL writes it for your instrument");
    r.dirty = true;
    saveIfChanged();
    return true;
}

// SAVE .SCL: writes the tuning table as a 12-note .scl and a .kbm of the same name that puts 1/1 on KEY, for
// the synth to load. Returns whether both were written.
bool saveScl(const std::string& path) {
    ChordRouter& r = g.router;
    const std::string stem = fileStem(path), kbmPath = withExtension(path, ".kbm");
    if (!writeFile(path, tuning::sclText(r.tuning, stem)) ||
        !writeFile(kbmPath, tuning::kbmText(r.map.settings().tonic, stem))) {
        r.note("Could not write " + path);
        return false;
    }
    r.note("Wrote " + stem + ".scl and " + stem + ".kbm. Load this file in your instrument to hear the exact tuning.");
    return true;
}

// The self-test's fixed files in the exports folder, in place of the dialogs.
// Empty when there is no exports folder, so nothing is ever read or written at a drive's top.
std::string selftestSclPath(bool save) {
    const std::string dir = exportsFolder();
    return dir.empty() ? std::string() : dir + (save ? "\\selftest-save.scl" : "\\selftest-load.scl");
}

void loadSclAsk() {
    const std::string path = g.selftest || !g.hwnd ? selftestSclPath(false) : askSclPath(false, std::string());
    if (!path.empty()) loadScl(path);
}

void saveSclAsk() {
    if (!g.router.tuning.any()) return;  // greyed while there is no tuning table
    if (exportsFolder().empty()) {
        g.router.note("No settings file, so nowhere to save to");
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(u8p(exportsFolder()), ec);
    const std::string path =
        g.selftest || !g.hwnd ? selftestSclPath(true) : askSclPath(true, tuningFileName(g.router.tuning));
    if (!path.empty()) saveScl(path);
}

// A MENU cell's rectangle (canvas pixels): in the open menu `from`, else in MENU as it would open now.
Rect titleMenuCell(int cmd, const MenuRun* from) {
    if (from && cmd >= 0 && cmd < static_cast<int>(from->menu.p.cells.size())) return from->menu.p.cells[static_cast<size_t>(cmd)].r;
    const UseSize use(kZoomMetrics[zoomIndex(g.zoom)]);
    const Popup p = titleMenuPopup(g.view);
    return cmd >= 0 && cmd < static_cast<int>(p.cells.size()) ? p.cells[static_cast<size_t>(cmd)].r : Rect{};
}

// The help part that answers the trouble now, for a click on the status line: CONNECT A MUSIC PROGRAM while
// the output or the keyboard is not open, else FOLLOW THE TEMPO while CLOCK IN is set and not open (strum-plan.md
// 2.6), else MODES AND MUSIC while the line explains a STRUM row control (strum-plan.md 1.10), else START HERE.
// MENU > HELP and the tray's HELP open at START HERE. (MENU > CLOCK IN with no cable to offer names the part.)
int helpPartNow() {
    const View& v = g.view;
    if (!v.outOk || !v.inOk) return leiahelp::H_CONNECT;
    if (!g.router.clockPort.empty() && !g.clockIn.h) return leiahelp::H_CLOCK;
    const int id = v.hover >= 0 ? v.hover : v.focus;
    return v.popupHint.empty() && strumRowControl(id) ? leiahelp::H_MODES : leiahelp::H_START;
}

// The help window (PopupMenu::helpWindow, include\PopupMenuGui.h) under the title bar at the window's size,
// part `section` shown. It closes with Esc, CLOSE or a click outside; the MPK225 keeps playing meanwhile.
void openHelp(int section) {
    g.helpOpened = section;
    if (g.selftest || !g.hwnd || g_menu) return;
    MenuRun m;
    m.size = kZoomMetrics[zoomIndex(g.zoom)];
    {
        const UseSize use(m.size);
        m.menu = PopupMenu::helpWindow(section, screenArea());
    }
    (void)windowMenu(m, -1);
}

// A MENU command (TitleMenuCmd, include\PopupMenuGui.h). A drop-down (KEYBOARD CHANNEL, SEND CHANNEL, CONTROL)
// opens its list under its cell, over the open menu `from` when there is one.
void applyTitleMenu(int pick, MenuRun* from = nullptr) {
    if (pick >= MC_ZOOM0 && pick < MC_ZOOM0 + kZoomCount) {
        pickZoom(pick - MC_ZOOM0);
        saveIfChanged();
    } else switch (pick) {
        case MC_HELP: openHelp(leiahelp::H_START); break;  // MENU > HELP always opens at Start here
        case MC_DARK: setTheme(false); break;
        case MC_LIGHT: setTheme(true); break;
        case MC_CONTROL_COLOURS: g.controlColours=!g.controlColours;g.view.controlColours=g.controlColours;saveIfChanged();break;
        case MC_PLAY_PAD: togglePad(); break;
        case MC_MEM_WRAP:
            g.memory.setWrap(!g.memory.wrap());
            g.router.note(g.memory.wrap() ? "Sketch wraps: PLAY NEXT after the last chord plays the first again"
                                          : "Sketch stops at the ends: PLAY NEXT after the last chord does nothing");
            saveIfChanged();
            break;
        case MC_MEM_CLEAR:
            memoryHoldEnd();
            if (g.memory.clear()) g.router.note("Sketch cleared: UNDO SKETCH brings it back");
            saveIfChanged();
            break;
        case MC_ANYWHERE_KEY: {  // the key that flips the pad's KEYS switch, from any window
            const int i = listUnder(titleMenuCell(pick, from), anywhereKeyChoices(), anywhereToggleIndex(g.anywhereToggle), {},
                                    C_MENU, from);
            if (i < 0 || i >= static_cast<int>(kAnywhereToggleCount)) break;
            if (g.anywhereToggle != kAnywhereToggles[i].vk && g.anywhere.armed) anywhereLampOff();
            g.anywhereToggle = kAnywhereToggles[i].vk;
            if (g.anywhere.armed) g.anywhere.toggleKey = g.anywhereToggle;
            anywhereHotkey();
            anywhereLamp();
            g.router.note(g.anywhereToggle ? std::string("KEYS switch key: ") + anywhereToggleLabel()
                                           : std::string("The KEYS switch has no key: flip it on the pad or in the tray"));
            saveIfChanged();
            break;
        }
        case MC_LEARN_FOR: {
            const int i = listUnder(titleMenuCell(pick, from), learnChoices(), static_cast<int>(g.knob.target), {}, C_MENU, from);
            if (i >= 0) setChoice(C_LEARN_FOR, i);
            break;
        }
        case MC_KEYS_CH:
            setMidiChannel(true, listUnder(titleMenuCell(pick, from), channelChoices(false), g.router.inputChannel, {},
                                           C_MENU, from));
            break;
        case MC_SEND_CH:
            setMidiChannel(false, listUnder(titleMenuCell(pick, from), channelChoices(true), g.router.sendChannel, {},
                                            C_MENU, from));
            break;
        case MC_BASS_CH: {
            const int ch = listUnder(titleMenuCell(pick, from), channelChoices(true), g.router.bassChannel, {}, C_MENU, from);
            if (ch < 0 || ch > 16 || ch == g.router.bassChannel) break;
            memoryHoldEnd(); ShortSender s;
            g.router.setBassChannel(static_cast<uint8_t>(ch), s);
            g.router.note("BASS CHANNEL " + sendChannelValue(g.router.bassChannel));
            saveIfChanged();
            break;
        }
        case MC_CLOCK_IN: {  // NONE, or an input to follow the clock of (never SEND TO, KEYBOARD IN or the Leia port)
            g.inNames = inputNames();
            const std::vector<std::string> items = clockChoices();
            int cur = 0;
            for (size_t k = 1; k < items.size(); ++k)
                if (samePortName(items[k], g.router.clockPort)) cur = static_cast<int>(k);
            const int i = listUnder(titleMenuCell(pick, from), items, cur, {}, C_MENU, from);
            if (items.size() == 1)
                g.router.note("CLOCK IN: no other MIDI input to follow. Make a second loopMIDI cable (HELP > Follow the tempo)");
            if (i < 0 || i == cur) break;
            g.router.clockPort = i == 0 ? std::string() : items[static_cast<size_t>(i)];
            settleStrum();
            closeClock();
            rescan();
            g.router.note(i == 0 ? std::string("CLOCK IN: none (strums use TEMPO with SYNC TO TEMPO on)")
                                 : "CLOCK IN: " + g.router.clockPort + " (set your music program to send MIDI clock to it)");
            saveIfChanged();
            break;
        }
        case MC_TEMPO: {  // the internal clock: greyed while CLOCK IN is a port (M134, M136)
            if (!g.router.clockPort.empty()) break;
            const int i = listUnder(titleMenuCell(pick, from), tempoChoices(), tempoChoice(g.router.tempo), {}, C_MENU, from);
            if (i < 0) break;
            g.router.tempo = tempoAt(i);
            g.router.note("Tempo: " + std::to_string(g.router.tempo) + " BPM");
            saveIfChanged();
            break;
        }
        case MC_TAP: {  // four taps in a row set TEMPO from their mean gap; greyed while CLOCK IN is a port
            if (!g.router.clockPort.empty()) break;
            const unsigned bpm = g.tap.tap(nowMs());
            if (bpm) {
                g.router.tempo = bpm;
                g.router.note("Tempo: " + std::to_string(bpm) + " BPM (tapped)");
                saveIfChanged();
            } else {
                g.router.note("Tap: keep tapping the beat (four taps set TEMPO)");
            }
            break;
        }
        case MC_LOAD_SCL: loadSclAsk(); break;
        case MC_SAVE_SCL: saveSclAsk(); break;
        case MC_LEARN: act(C_LEARN); break;
        case MC_LEARN_CLEAR: act(C_CLEAR); break;
        case MC_EXPORT_MID: exportMemory(false); break;
        case MC_EXPORT_SHEET: exportMemory(true); break;
        case MC_OPEN_EXPORTS: openExportsFolder(); break;
        case MC_STARTUP:
            if (writeStartup(!g.startup)) {
                g.startup = readStartup();
                g.router.note(g.startup ? "Open Leia on startup on: Leia starts in the tray when you sign in"
                                        : "Open Leia on startup off");
            } else {
                g.router.note("Could not change Open Leia on startup");
            }
            break;
        case MC_QUIT: DestroyWindow(g.hwnd); break;
        case MC_REMEMBER:
            if (g.remember) {  // save the settings as they are now; from here on only the options are written
                saveIfChanged();
                g.keptIni = g.savedIni;
            }
            g.remember = !g.remember;
            g.router.note(g.remember ? "Remember settings on: saved now and loaded at every start"
                                     : "Remember settings off: the next start uses the defaults");
            saveIfChanged();
            break;
        case MC_TRAY_ON_CLOSE:
            g.trayOnClose = !g.trayOnClose;
            g.router.note(g.trayOnClose ? "X hides to tray on: the close button hides to the tray"
                                        : "X hides to tray off: the close button quits");
            saveIfChanged();
            break;
        default: break;
    }
}

// The MENU cells that stay open when picked: the theme, the sizes, the options, the drop-downs and PEDALS AND
// KNOBS. PLAY PAD closes it.
bool titleMenuKeeps(int pick) {
    return pick == MC_CONTROL_COLOURS || pick == MC_DARK || pick == MC_LIGHT || (pick >= MC_ZOOM0 && pick < MC_ZOOM0 + kZoomCount) ||
           pick == MC_REMEMBER || pick == MC_TRAY_ON_CLOSE || pick == MC_MEM_WRAP || pick == MC_STARTUP ||
           titleMenuDropDown(pick) || pick == MC_LEARN || pick == MC_LEARN_CLEAR || pick == MC_TAP;
}

// The MENU pop-up at the window's size now, canvas (0, 0) at its client corner. No size is greyed: one too
// big for this screen remains selectable.
void titleMenuBuild(MenuRun& m) {
    m.size = kZoomMetrics[zoomIndex(g.zoom)];
    m.k = zoomMult();
    m.origin = POINT{0, 0};
    if (g.hwnd) ClientToScreen(g.hwnd, &m.origin);
    const UseSize use(m.size);
    m.menu = PopupMenu::flat(titleMenuPopup(g.view));
}

void titleMenuKeepOpen(MenuRun& m) {
    m.keeps = titleMenuKeeps;
    m.apply = [&m](int pick) {
        applyTitleMenu(pick, &m);
        refreshAll();
    };
    m.again = titleMenuBuild;
}

// MENU: the drawn pop-up (titleMenuPopup) under the title bar at the window's right edge. A setting cell is
// applied at once and the pop-up stays open (titleMenuKeeps); returns
// the command that closed it (PLAY PAD) or -1. The self-test picks with g.testPick, and a drop-down's list then
// picks g.testThen.
int popupTitleMenu() {
    if (g.selftest || !g.hwnd) {
        const int pick = g.testPick;
        g.testPick = g.testThen;
        g.testThen = -1;
        return pick >= 0 && pick < MC_COUNT ? pick : -1;
    }
    if (g_menu) return -1;
    MenuRun m;
    titleMenuBuild(m);
    titleMenuKeepOpen(m);
    g.pressed = C_MENU;
    refreshAll();
    const int pick = runMenu(m);
    g.pressed = -1;
    refreshAll();
    return pick >= 0 ? pick : -1;
}

void loadPresetRef(const std::vector<std::string>& names, const PresetRef& p) {
    if (p.builtin) loadBuiltin(kBuiltinPresets[p.index]);
    else loadPresetNamed(names[p.index]);
}

// One character typed into NAME in PRESET's panel (8 is Backspace). False when it was refused.
bool typePresetName(unsigned ch) {
    if (!presetNameKey(g.view.presetName, ch)) return false;
    presetNameChanged();
    g.view.replaceArmed = false;  // a new name: CONFIRM REPLACE asks again
    return true;
}

// One pick in PRESET's panel (a click, Enter, or the app's PA_SAVE_ENTER). names: the saved presets, read
// again here after anything that changes them. run: the open panel, for SAVE's drop-down over it (nullptr in
// the self-test, where listUnder returns g.testPick). True: the panel closes (Enter on a preset).
bool presetPanelPick(PopupMenu& pm, std::vector<std::string>& names, int cmd, MenuRun* run) {
    View& v = g.view;
    ChordRouter& r = g.router;
    if (cmd != PA_DELETE) v.deleteArmed = false, g.deleteArmedName.clear();  // CONFIRM DELETE: the very next pick
    if (cmd != PA_SAVE && cmd != PA_SAVE_ENTER) v.replaceArmed = false;     // CONFIRM REPLACE likewise
    const auto renew = [&](bool follow) {
        names = listPresets(presetsFolder());
        pm.renew(presetMenu(names, v.preset), presetActs(v), follow);
    };
    switch (cmd) {
        case PA_COPY_TEXT: {
            std::vector<std::string> shown;
            for (const auto& s : saveChoices()) shown.push_back(choiceCaps(C_SAVE, s));
            const int cell = pm.find(PZ_ACTS, 4);
            const int pick = cell < 0 ? -1 : listUnder(pm.p.cells[static_cast<size_t>(cell)].r, shown, saveWithKeyDefault() ? 0 : 1, std::vector<bool>(), C_PRESET, run);
            if (pick >= 0) {
                const std::string name = v.presetName.empty() ? v.preset : v.presetName;
                r.note(putPresetClipboard(sharedPresetText(r, name, pick == 0)) ? "Current chord setup copied as text" : "Could not copy preset text");
            }
            pm.setActs(presetActs(v)); return false;
        }
        case PA_PASTE_TEXT: {
            std::string text, name, error; PresetReadReport report;
            if (!getPresetClipboard(text)) r.note("Clipboard needs valid preset text of up to 64 KB");
            else if (!importSharedPreset(presetsFolder(), text, name, error, report)) r.note("Preset not imported: " + error);
            else {
                r.note("Imported into USER: " + name + ". Select it to load" + (report.newer ? std::string("; made by a newer Leia") : std::string()) + (report.bad ? "; " + std::to_string(report.bad) + " lines not understood" : std::string()));
                pm.setEditing(false); renew(false); pm.choose(0);
                const auto& rows = pm.chosen().rows;
                for (size_t i = 0; i < rows.size(); ++i) if (!rows[i].heading && rows[i].label == name) { pm.selRow(static_cast<int>(i)); break; }
            }
            pm.setActs(presetActs(v)); return false;
        }
        case PA_NAME:
            pm.setEditing(true);
            pm.setActs(presetActs(v));
            return false;
        case PA_INIT: {
            memoryHoldEnd();
            r.stop(ShortSender{});
            keepBeforeLoad(true);  // undo INIT restores this exact setup, not an earlier browse
            if (initPreset(r)) {
                r.note("Could not initialize preset");
                g.loadUndo.valid=false;
                return false;
            }
            v.preset.clear();
            v.presetName.clear();
            presetNameChanged();
            pm.setEditing(false);
            loadDone();
            v.undoLoad=true;
            r.note("Preset initialized: default chord settings; pins and sketch kept");
            saveIfChanged();
            renew(true);
            return false;
        }
        case PA_UNDO_LOAD:
            undoPresetLoad();
            renew(true);
            return false;
        case PA_DELETE: {  // the lit row, never the typed name (audit bug 5)
            const PresetRef* ref = pm.selRef();
            if (!ref) {
                v.deleteArmed = false;
                r.note("Light a saved preset first: DELETE PRESET deletes the lit one");
            } else if (ref->builtin) {
                v.deleteArmed = false;
                r.note("Built-in presets cannot be deleted");
            } else {
                const std::string name = names[static_cast<size_t>(ref->index)];
                deletePressed(name);
            }
            renew(false);
            return false;
        }
        case PA_SAVE:
        case PA_SAVE_ENTER: {
            if (!v.presetNameOk) {  // Enter on an empty NAME saves nothing and keeps the panel (audit bug 2)
                r.note(presetsFolder().empty() ? "No settings file, so no presets" : "Type a preset name first: click NAME");
                pm.setActs(presetActs(v));
                return false;
            }
            if (v.presetExists && !v.replaceArmed) {  // never overwrites without asking (audit bug 1)
                v.replaceArmed = true;
                r.note("A preset named " + sanitizePresetName(v.presetName) +
                       " is already saved: pick CONFIRM REPLACE (or press Enter again) to replace it");
                pm.setActs(presetActs(v));
                return false;
            }
            std::vector<std::string> shown;  // with or without the KEY, under SAVE (audit bug 7)
            for (const std::string& s : saveChoices()) shown.push_back(choiceCaps(C_SAVE, s));
            const int cell = pm.find(PZ_ACTS, 1);
            const int i = cell < 0 ? -1
                                   : listUnder(pm.p.cells[static_cast<size_t>(cell)].r, shown, saveWithKeyDefault() ? 0 : 1,
                                               std::vector<bool>(), C_PRESET, run);
            v.replaceArmed = false;
            if (i < 0) {
                pm.setActs(presetActs(v));
                return false;
            }
            pm.setEditing(false);
            savePressed(i == 0);
            renew(true);
            return false;
        }
        default: break;
    }
    if (cmd >= 0 && cmd < static_cast<int>(pm.menu.order.size())) {
        const bool close = pm.pickedByKey;
        const PresetRef ref = pm.menu.order[static_cast<size_t>(cmd)];
        loadPresetRef(names, ref);
        renew(true);
        return close;
    }
    return false;
}

// The PRESET panel (Q162 layout A): one fixed panel in MENU's place, GROUPS on the left, the chosen group's
// presets in one scrolling list on the right, NAME | SAVE and UNDO | DELETE above. A click on a preset loads it
// and the panel stays open (Q163); Enter loads it and closes; a click on PRESET, Esc or a click outside close
// it. PC letters jump in the list; the MPK225 and the ALL WINDOWS hook keep playing meanwhile.
void pickPreset(const Control&) {
    if (g.selftest || !g.hwnd || g_menu) return;
    std::vector<std::string> names = listPresets(presetsFolder());
    MenuRun m;
    m.size = kZoomMetrics[zoomIndex(g.zoom)];
    {
        const UseSize use(m.size);
        m.menu = PopupMenu::presetPanel(presetMenu(names, g.view.preset), screenArea(), presetActs(g.view));
    }
    m.keeps = [&m](int cmd) {
        return isPresetAct(cmd) || (cmd >= 0 && cmd < static_cast<int>(m.menu.menu.order.size()) && !m.menu.pickedByKey);
    };
    m.apply = [&m, &names](int cmd) {
        {
            const UseSize use(m.size);
            presetPanelPick(m.menu, names, cmd, &m);
        }
        refreshAll();
    };
    m.typed = [](MenuRun& mm, unsigned ch) {
        if (!typePresetName(ch)) return;
        const UseSize use(mm.size);
        mm.menu.setActs(presetActs(g.view));
    };
    m.changed = [&names](MenuRun& mm) {
        View& v = g.view;
        const UseSize use(mm.size);
        if (v.deleteArmed) {  // CONFIRM DELETE belongs to the row it was armed on (R8 bug 8)
            const PresetRef* s = mm.menu.selRef();
            if (!s || s->builtin || names[static_cast<size_t>(s->index)] != g.deleteArmedName) {
                v.deleteArmed = false;
                g.deleteArmedName.clear();
                mm.menu.setActs(presetActs(v));
                InvalidateRect(mm.hwnd, nullptr, FALSE);
            }
        }
        const std::string hint = mm.menu.panelHint();
        if (hint != v.popupHint) {
            v.popupHint = hint;
            refreshAll();
        }
    };
    const int pick = windowMenu(m, C_PRESET);
    if (pick >= 0 && pick < static_cast<int>(m.menu.menu.order.size())) {  // Enter on a preset
        const PresetRef ref = m.menu.menu.order[static_cast<size_t>(pick)];
        loadPresetRef(names, ref);
    }
    View& v = g.view;
    v.popupHint.clear();
    v.deleteArmed = v.replaceArmed = false;
    g.deleteArmedName.clear();
    refreshAll();
}

// Mouse wheel over PRESET: the previous (wheel up) or next preset in menu order, loaded at once.
void wheelPreset(int notches) {
    const std::vector<std::string> names = listPresets(presetsFolder());
    const PresetMenu pm = presetMenu(names, g.view.preset);
    const int i = presetWheelStep(pm, notches);
    if (i < 0 || i == pm.current) return;
    loadPresetRef(names, pm.order[static_cast<size_t>(i)]);
}

void pickInput(const Control& c) {
    g.inNames = inputNames();
    // Never offers the Leia port or the port chords are sent to: both carry Leia's own chords, and
    // reading them back would loop. The last row is NONE (PLAY PAD ONLY), for a PC with no MIDI keyboard.
    std::vector<std::string> items;
    for (const auto& n : g.inNames)
        if (!n.empty() && !isLeiaPort(n) && !samePortName(n, g.router.outputPort)) items.push_back(n);
    items.push_back(kNoInputItem);
    const bool none = g.router.inputChosen && g.router.inputPort.empty();
    const int i = popupUnder(c, items, none ? static_cast<int>(items.size()) - 1 : findPortByName(items, g.router.inputPort));
    if (i < 0) return;
    g.router.inputPort = i + 1 == static_cast<int>(items.size()) ? std::string() : items[static_cast<size_t>(i)];
    g.router.inputChosen = true;  // the user's pick (NONE included) wins over the automatic one from now on
    closeInput();
    rescan();
}

void pickOutput(const Control& c) {
    g.outNames = outputNames();
    std::vector<std::string> items;  // with NEVER SEND ticked, never offers the input keyboard
    for (const auto& n : g.outNames)
        if (!n.empty() && !outputRefused(n)) items.push_back(n);
    const int i = popupUnder(c, items, findPortByName(items, g.router.outputPort));
    if (i < 0) return;
    g.router.outputPort = items[static_cast<size_t>(i)];
    g.router.outputChosen = true;  // the user's pick wins over the Leia / loopMIDI default from now on
    closeOutput();
    rescan();
}

// ---- window: activating controls ---------------------------------------------------
void applyCursorRow() {
    const View& v = g.view;
    if (v.listCursor < 0 || v.listCursor >= static_cast<int>(v.rows.size())) return;
    applyRow(g.router, static_cast<uint8_t>(v.selKey), v.rows[static_cast<size_t>(v.listCursor)]);
}

void act(int id) {
    ChordRouter& r = g.router;
    ShortSender send;
    const std::vector<Control> cs = controls(g.view);
    if (id < 0 || id >= C_COUNT || !cs[static_cast<size_t>(id)].enabled) return;
    if (id == C_SKETCH) return;  // text, not a button (Q230)
    if (id != C_DELETE) g.view.deleteArmed = false;  // CONFIRM must be the very next press
    if (id != C_CLEAR_PINS) g.view.clearPinsArmed = false;
    const Control& c = cs[static_cast<size_t>(id)];
    if (id >= C_TILE0 && id < C_TILE0 + 12) {
        g.selKey = id - C_TILE0;
    } else if (id >= C_TRAIL0 && id < C_TRAIL0 + kTrailCells) {
        r.pinTrail(id - C_TRAIL0);
    } else switch (id) {
        case C_LOGO: setTheme(!g.light); break;
        case C_MENU: applyTitleMenu(popupTitleMenu()); break;
        case C_INPUT: pickInput(c); break;
        case C_OUTPUT: pickOutput(c); break;
        case C_NEVER_SEND:
            r.protectInput = !r.protectInput;
            r.note(r.protectInput ? "Never sends to the input keyboard" : "May send to an output named like the input keyboard");
            closeOutput();
            rescan();
            break;
        case C_OFF: setMode(0); break;
        case C_SMART: setMode(1); break;
        case C_FREE: setMode(2); break;
        case C_SKETCH_MODE: setMode(3); break;
        case C_SCALE: {
            const auto items=scaleMenuItems();
            const int row=listUnder(c.r,items,scaleMenuRow(currentChoice(id,r)),std::vector<bool>{},id,nullptr);
            setChoice(id,scaleMenuModeAt(row));
            break;
        }
        case C_KEY: case C_LAYOUT: case C_COLOUR: case C_RANGE: case C_VOICING: case C_FAMILY:
        case C_TARGET: case C_STRUM_RATE: case C_STRUM_DIR: case C_STRUM_LENGTH:
            setChoice(id, popupUnder(c, choicesFor(id, &r), currentChoice(id, r)));
            break;
        case C_SNAP: r.snap = !r.snap; break;
        case C_LIST: applyCursorRow(); break;
        case C_RESET_NOTE:
            if (r.mode == ChordPlayMode::Free) { r.shape = 0; r.note("FREE shape back to the first in the family"); }
            else {
                r.map.resetKey(static_cast<uint8_t>(g.view.selKey));
                r.note(std::string(kTonicNames[g.view.selKey]) + " plays its default chord again");
            }
            break;
        case C_RESET_ALL: r.resetAll(); break;
        case C_PANIC: r.panic(send); break;
        case C_KEEP: r.pinNewest(); break;
        case C_UNDO: r.undoNewest(); break;  // pins only; a preset load is undone in the PRESET drop-down (bug 8)
        case C_CLEAR_PINS:
            if (!g.view.clearPinsArmed) {
                g.view.clearPinsArmed = true;
                r.note("Press CONFIRM UNPIN to unpin every key (any other button keeps them)");
            } else {
                g.view.clearPinsArmed = false;
                r.clearPins();
            }
            break;
        case C_LEARN_FOR:
            setChoice(id, popupUnder(c, choicesFor(id, &r), static_cast<int>(g.knob.target)));
            break;
        case C_LEARN:
            if (g.knob.learning) { g.knob.learning = false; r.note("Learn cancelled"); }
            else {
                knobStartLearn(g.knob);
                r.note(std::string("Learn: move a knob, slider or pedal") +
                       (g.knob.target == LearnTarget::ChordSelect ? "" : " (or press a pad or key)") + " for " +
                       learnTargetName(g.knob.target) + " (Esc or LEARN again cancels)");
            }
            break;
        case C_CLEAR:
            learnClear(r, g.knob);
            r.note(std::string(learnTargetName(g.knob.target)) + ": no control. It reaches the output again");
            break;
        case C_SYNC:  // SYNC TO TEMPO picks RATE's unit; each unit keeps its own value (M132)
            r.syncTempo = !r.syncTempo;
            r.note(r.syncTempo ? std::string("Sync to tempo: RATE is a note value, at the clock's tempo or TEMPO's")
                               : std::string("Sync to tempo off: RATE is in milliseconds"));
            break;
        case C_BASS: r.bassNote = !r.bassNote; break;
        case C_HUMANIZE: r.humanize = !r.humanize; r.note(r.humanize ? "Humanize on: slight timing and velocity variation" : "Humanize off"); break;
        case C_LATCH:
            r.latch = !r.latch;
            if (!r.latch) r.releaseLatched(nowMs(), send, -1);
            break;
        case C_STRUM: {  // switched off: how late the strummed notes went out (strum-plan.md 1.7)
            const bool was = r.strum;
            r.setStrum(!was, nowMs(), send);
            const std::string t = was ? strumTimingText() : std::string();
            if (!t.empty()) r.note(t);
            break;
        }
        case C_PRESET: pickPreset(c); break;
        case C_PRESET_NAME: break;  // a click only puts the caret there; Enter saves (onKey)
        case C_SAVE: {  // with or without the KEY; the way it would save anyway is ticked
            const int i = popupUnder(c, saveChoices(), saveWithKeyDefault() ? 0 : 1);
            if (i < 0) return;
            savePressed(i == 0);
            break;
        }
        case C_DELETE: deletePressed(sanitizePresetName(g.view.presetName)); break;
        case C_MEM_LEFT: g.memory.pageLeft(); break;
        case C_MEM_RIGHT: g.memory.pageRight(); break;
        case C_STORE: {
            const int i = g.memory.store(r.lastPlayed);
            if (i < 0) r.note("Nothing added: play a chord or a note first");
            else r.note("Added to the sketch as " + std::to_string(i + 1) + " of " + std::to_string(g.memory.size()) + ": " + itemLabel(r.lastPlayed, r.middleC));
            saveIfChanged();
            break;
        }
        case C_MEM_UNDO:
            memoryHoldEnd();
            if (g.memory.undo()) {
                r.note("Sketch: change undone, " + std::to_string(g.memory.size()) + " in it (REDO SKETCH or Ctrl+Y puts it back)");
                saveIfChanged();
            } else {
                r.note("Sketch: nothing to undo");
            }
            break;
        case C_MEM_REDO:
            memoryHoldEnd();
            if (g.memory.redo()) { r.note("Sketch: change redone, " + std::to_string(g.memory.size()) + " in it"); saveIfChanged(); }
            else r.note("Sketch: nothing to redo");
            break;
        default:
            // A memory or FITS NEXT cell, PREVIOUS or NEXT pressed and let go (the self-test, a click
            // whose press the mouse code did not see): a short tap.
            if (memoryHoldStart(id)) { memoryHoldEnd(); break; }
            return;
    }
    r.dirty = true;
    refreshAll();
}

// The learned sketch buttons the router saw in the last message: ADD TO SKETCH, PAGE < and PAGE > run as
// their window buttons do; NEXT and PREVIOUS sound their chord while the control is held, as the window's
// buttons do while the mouse is held on them.
void runLearnedButtons() {
    ChordRouter& r = g.router;
    if (g.holdButton != LearnTarget::ChordSelect && !r.actions.button(g.holdButton).down) {
        memoryHoldEnd();
        refreshAll();
    }
    for (unsigned n = r.takeListPresses(LearnTarget::Store); n > 0; --n) act(C_STORE);
    for (unsigned n = r.takeListPresses(LearnTarget::PageLeft); n > 0; --n) act(C_MEM_LEFT);
    for (unsigned n = r.takeListPresses(LearnTarget::PageRight); n > 0; --n) act(C_MEM_RIGHT);
    const LearnTarget steps[2] = {LearnTarget::Previous, LearnTarget::Next};
    for (const LearnTarget t : steps) {
        if (r.takeListPresses(t) == 0) continue;
        memoryHoldEnd();
        if (memoryHoldStart(t == LearnTarget::Next ? C_MEM_NEXT : C_MEM_PREV) && g.holdId >= 0) g.holdButton = t;
    }
}

// A tray menu command (TrayCmd, include\PopupMenuGui.h).
void onTrayCommand(int id) {
    if (id >= T_MODE0 && id < T_MODE0 + 4) setMode(id - T_MODE0);
    else if (id >= T_KEY0 && id < T_KEY0 + 12) setTonic(static_cast<unsigned>(id - T_KEY0));
    else if (id >= T_SCALE0 && id < T_SCALE0 + kScaleCount) setScale(static_cast<unsigned>(id - T_SCALE0));
    else if (id >= T_MIDDLEC0 && id < T_MIDDLEC0 + 3) setMiddleC(3u + static_cast<unsigned>(id - T_MIDDLEC0));
    else switch (id) {
        case T_PLAY_PAD: togglePad(); break;
        case T_ANYWHERE: anywhereToggle(); break;
        case T_SHOW: showWindow(); break;
        case T_HELP:
            if (!g.selftest) showWindow();
            refreshAll();
            openHelp(leiahelp::H_START);
            break;
        case T_PANIC: { ShortSender s; g.router.panic(s); break; }
        case T_QUIT: DestroyWindow(g.hwnd); return;
        default: return;
    }
    refreshAll();
}

// The tray pop-up for the settings now, laid out at m.size (its origin is left as it is).
void trayMenuBuild(MenuRun& m) {
    TrayState s;
    s.mode = modeIndex(g.router);
    s.tonic = g.router.map.settings().tonic;
    s.scale = static_cast<int>(g.router.map.settings().scale);
    s.middleC = g.router.middleC;
    s.playPad = g.padHwnd != nullptr;
    s.anywhere = g.anywhere.armed;
    const UseSize use(m.size);
    m.menu = PopupMenu::flat(trayPopup(s));
}

// The tray cells that stay open when picked: MODE, KEY, SCALE and MIDDLE C NAME. The tools and APP close it.
bool trayMenuKeeps(int pick) { return pick >= T_MODE0 && pick < T_MIDDLEC0 + 3; }

void trayMenuKeepOpen(MenuRun& m) {
    m.keeps = trayMenuKeeps;
    m.apply = onTrayCommand;
    m.again = trayMenuBuild;
}

// The tray icon's right-click menu (trayPopup), its bottom left corner at the mouse and kept on that screen,
// at the window's ZOOM size or the biggest smaller one that fits the screen. A setting cell is applied at once
// and the menu stays open (trayMenuKeeps).
void trayMenu() {
    if (g_menu) return;
    POINT pt;
    GetCursorPos(&pt);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    RECT wa{0, 0, 1 << 15, 1 << 15};
    if (GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi)) wa = mi.rcWork;
    MenuRun m;
    m.activate = true;  // nothing of Leia's may be in front, so the menu window takes the keys itself
    trayMenuKeepOpen(m);
    Rect b;
    for (int z = zoomIndex(g.zoom); z >= 0; --z) {
        m.size = kZoomMetrics[z];
        m.k = kZoomMult[z];
        trayMenuBuild(m);
        b = m.menu.p.bounds();
        if (b.w * m.k <= wa.right - wa.left && b.h * m.k <= wa.bottom - wa.top) break;
    }
    const int w = b.w * m.k, h = b.h * m.k;
    const int x = std::max(static_cast<int>(wa.left), std::min(static_cast<int>(pt.x), static_cast<int>(wa.right) - w));
    const int y = std::max(static_cast<int>(wa.top), std::min(static_cast<int>(pt.y) - h, static_cast<int>(wa.bottom) - h));
    m.origin = POINT{x - b.x * m.k, y - b.y * m.k};
    const int pick = runMenu(m);
    PostMessageW(g.hwnd, WM_NULL, 0, 0);
    if (pick >= 0) onTrayCommand(pick);
}

// ---- window: the saved cell menu (right-click on a saved chord) ------------------------
SavedCellState savedCellState(int index) {
    SavedCellState s;
    s.index = index;
    s.count = g.memory.size();
    if (const MemoryItem* m = g.memory.at(index)) s.label = upper(itemLabel(*m, g.router.middleC));
    s.played = g.router.lastPlayed.valid();
    s.full = g.memory.size() >= ChordMemory::kMaxItems;
    return s;
}

// One pick from the saved cell menu on item index. Every edit can be undone (UNDO SKETCH, Ctrl+Z).
// Returns whether the list changed.
bool savedCellCommand(int index, int cmd) {
    ChordRouter& r = g.router;
    const MemoryItem* at = g.memory.at(index);
    if (!at) return false;
    memoryHoldEnd();
    const std::string label = itemLabel(*at, r.middleC);
    const std::string where = std::to_string(index + 1);
    bool changed = false;
    switch (cmd) {
        case SC_INSERT:
            changed = g.memory.insert(index, r.lastPlayed);
            if (changed) r.note(itemLabel(r.lastPlayed, r.middleC) + " put in as " + where + " of " + std::to_string(g.memory.size()) + ": Ctrl+Z or UNDO SKETCH takes it out");
            break;
        case SC_REPLACE:
            changed = g.memory.replace(index, r.lastPlayed);
            if (changed) r.note(where + " (" + label + ") is now " + itemLabel(r.lastPlayed, r.middleC) + ": Ctrl+Z or UNDO SKETCH brings it back");
            break;
        case SC_LEFT:
        case SC_RIGHT: {
            const int to = index + (cmd == SC_LEFT ? -1 : 1);
            changed = g.memory.move(index, to);
            if (changed) {
                g.memory.setPage(to / ChordMemory::kCells);
                if (g.view.focus >= C_MEM0 && g.view.focus < C_MEM0 + kMemCells) g.view.focus = C_MEM0 + to % ChordMemory::kCells;
                r.note(label + " moved to " + std::to_string(to + 1) + " of " + std::to_string(g.memory.size()));
            }
            break;
        }
        case SC_DELETE:
            changed = g.memory.remove(index);
            if (changed) {
                r.note(where + " of " + std::to_string(g.memory.size() + 1) + " (" + label + ") removed, " + std::to_string(g.memory.size()) +
                       " left: Ctrl+Z or UNDO SKETCH brings it back");
                if (g.view.focus >= C_MEM0 && g.view.focus < C_MEM0 + kMemCells && g.memory.cellIndex(g.view.focus - C_MEM0) < 0)
                    g.view.focus = C_STORE;
            }
            break;
        default: return false;
    }
    if (changed) saveIfChanged();
    r.dirty = true;
    return changed;
}

// The saved cell menu for item index, its top left corner at screen point pt and kept on that screen, at the
// window's ZOOM size or the biggest smaller one that fits.
void savedCellMenu(int index, POINT pt) {
    if (g_menu || !g.memory.at(index)) return;
    memoryHoldEnd();
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    RECT wa{0, 0, 1 << 15, 1 << 15};
    if (GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi)) wa = mi.rcWork;
    MenuRun m;
    Rect b;
    for (int z = zoomIndex(g.zoom); z >= 0; --z) {
        m.size = kZoomMetrics[z];
        m.k = kZoomMult[z];
        const UseSize use(m.size);
        m.menu = PopupMenu::flat(savedCellPopup(savedCellState(index)));
        b = m.menu.p.bounds();
        if (b.w * m.k <= wa.right - wa.left && b.h * m.k <= wa.bottom - wa.top) break;
    }
    const int w = b.w * m.k, h = b.h * m.k;
    const int x = std::max(static_cast<int>(wa.left), std::min(static_cast<int>(pt.x), static_cast<int>(wa.right) - w));
    const int y = std::max(static_cast<int>(wa.top), std::min(static_cast<int>(pt.y), static_cast<int>(wa.bottom) - h));
    m.origin = POINT{x - b.x * m.k, y - b.y * m.k};
    const int pick = runMenu(m);
    if (pick >= 0) savedCellCommand(index, pick);
    refreshAll();
}

// A right-click (or the menu key) on control id: a saved cell opens its menu. Returns whether it did.
bool savedCellMenuAt(int id, POINT screen) {
    if (id < C_MEM0 || id >= C_MEM0 + kMemCells) return false;
    const std::vector<Control> cs = controls(g.view);
    if (!cs[static_cast<size_t>(id)].visible || !cs[static_cast<size_t>(id)].enabled) return false;
    const int i = g.memory.cellIndex(id - C_MEM0);
    if (i < 0) return false;
    if (!g.selftest) savedCellMenu(i, screen);
    return true;
}

// ---- window: mouse and keyboard ------------------------------------------------------
POINT toCanvas(int x, int y) {
    const int k = zoomMult();
    return POINT{x / k, y / k};
}

// CHORDS FOR's scroll bar and the mouse (Q190, ChordsGui.h scrollPress): a press on the drawn track drags
// the thumb or pages, the window keeps the mouse until the release, and the timer pages again while it is
// held. Only the first row shown changes: never the cursor row, the focus or the HINT line's control.
Rect listTrack() { return scrollTrack(layout(g.view).list); }
int listCount() { return static_cast<int>(g.view.rows.size()); }
void listBarSet(int first) {
    const int f = listTopFor(first, -1, listCount());
    if (f == g.view.listTop) return;
    g.view.listTop = f;
    refreshAll();
}
bool listBarPress(int x, int y) {
    ScrollHold h;
    const int f = scrollPress(h, listTrack(), listCount(), kListRows, g.view.listTop, x, y);
    if (!h.held()) return false;
    g.listBar = h;
    if (g.hwnd) {
        SetCapture(g.hwnd);
        if (h.paging() && !g.selftest) SetTimer(g.hwnd, TIMER_SCROLL, kScrollFirstDelayMs, nullptr);
    }
    listBarSet(f);
    return true;
}
void listBarRepeat() {
    if (!g.listBar.paging()) {
        if (g.hwnd) KillTimer(g.hwnd, TIMER_SCROLL);
        return;
    }
    if (g.hwnd && !g.selftest) SetTimer(g.hwnd, TIMER_SCROLL, kScrollRepeatMs, nullptr);
    listBarSet(scrollStep(g.listBar, listTrack(), listCount(), kListRows, g.view.listTop));
}
// The release, or the mouse taken away: the bar lets go.
void listBarEnd() {
    if (!g.listBar.held()) return;
    g.listBar = ScrollHold{};
    if (g.hwnd) {
        KillTimer(g.hwnd, TIMER_SCROLL);
        if (GetCapture() == g.hwnd) ReleaseCapture();
    }
}

// Sketch drag payloads are captured before any click/audition changes the view.
MemoryItem sketchSourceItem(int id, int row) {
    ChordRouter& r = g.router;
    if (id >= C_MEM0 && id < C_MEM0 + kMemCells) {
        const auto* m = g.memory.cell(id-C_MEM0);
        return m ? *m : MemoryItem{};
    }
    if (id >= C_FIT0 && id < C_FIT0+kFitCells)
        return g.view.fitSet[id-C_FIT0] ? g.view.fitItem[id-C_FIT0] : MemoryItem{};
    if (id >= C_TRAIL0 && id < C_TRAIL0+kTrailCells) {
        const int i=id-C_TRAIL0;
        if (i >= r.trail.size) return {};
        return memoryFromTrail(r.trail.newest(i), r.lastVelocity ? r.lastVelocity : 100);
    }
    const bool tile = id >= C_TILE0 && id < C_TILE0+12;
    const bool list = id == C_LIST && row >= 0 && row < static_cast<int>(g.view.rows.size()) && !g.view.rows[row].header;
    if (!tile && !list) return {};
    const int pc = tile ? id-C_TILE0 : g.view.selKey;
    const uint8_t key = static_cast<uint8_t>(60+pc);
    const uint8_t vel = r.lastVelocity ? r.lastVelocity : 100;
    if (r.bypass) return tile ? makeMemoryNote(key,vel) : MemoryItem{};
    // The tile/list names denote pitch classes, not the remapped physical keyboard positions.
    // Use a private router copy and the actual production voicing path, never send MIDI or mutate live choices.
    ChordRouter copy = r;
    if (copy.mode == ChordPlayMode::Sketch) copy.mode = ChordPlayMode::Smart;
    copy.layout = KeyLayout::Chromatic;
    copy.pins.clearAll();
    copy.strum = false;
    copy.latch = false;
    copy.lastPlayed = MemoryItem{};
    if (list && !applyRow(copy,static_cast<uint8_t>(pc),g.view.rows[row])) return {};
    auto silent = [](uint32_t) {};
    copy.play(key,vel,0,silent);
    return copy.lastPlayed;
}
void armSketchDrag(int id, int x, int y, int row = -1) {
    g.sketchDrag = App::SketchDrag{};
    const MemoryItem item = sketchSourceItem(id,row);
    if (!item.valid()) return;
    auto& d=g.sketchDrag;
    d.item=item; d.source=id; d.x=x; d.y=y; d.size=g.memory.size();
    d.sequenceRevision=g.memory.generation();d.sequenceChord=leia::seq::Chord::fromMemory(item);
    if(id>=C_TRAIL0&&id<C_TRAIL0+kTrailCells&&id-C_TRAIL0<g.router.trail.size){
        const auto& e=g.router.trail.newest(id-C_TRAIL0);
        auto exact=makeMemoryItem(e.notes,e.velocity,e.count,e.name);
        if(exact.valid())d.sequenceChord=leia::seq::Chord::fromMemory(exact);
    }
    if (id>=C_MEM0 && id<C_MEM0+kMemCells) d.from=g.memory.cellIndex(id-C_MEM0);
    if (id==C_LIST) { d.listPc=g.view.selKey; d.listRow=row; d.choice=g.view.rows[row]; }
}
int sketchDropCell(int x,int y) {
    const auto& l=layout(g.view);
    for(int i=0;i<kMemCells;++i) {
        Rect a=l.r[C_MEM0+i];
        if(i+1<kMemCells) a.w+=kGap;
        if(a.contains(x,y)) return i;
    }
    return -1;
}
bool sketchArea(int x,int y) {
    const auto& l=layout(g.view);
    return Rect{kMargin,l.rowMemActions,kContentW,l.rowMem+kCtlH-l.rowMemActions}.contains(x,y);
}
void clearSketchDrag() {
    g.sketchDrag=App::SketchDrag{};
    g.view.sketchDragging=false;
    g.view.sketchDrop=-1;
    g.view.sketchDragHint.clear();
    g.view.sketchDragLabel.clear();
    g.view.sketchDragX=g.view.sketchDragY=0;
    g.view.sketchLiftCell=-1;
}
void cancelSketchDrag() {
    if(g.sketchDrag.source<0) return;
    clearSketchDrag();
    g.pressed=-1;
    memoryHoldEnd();
    if(g.hwnd && GetCapture()==g.hwnd) ReleaseCapture();
    refreshAll();
}
bool detachedDropPoint(int x,int y,POINT& p){
    if(!g.sequenceWindow||!IsWindowVisible(g.sequenceWindow)||IsIconic(g.sequenceWindow))return false;
    p={x*zoomMult(),y*zoomMult()};ClientToScreen(g.hwnd,&p);
    auto target=WindowFromPoint(p);if(target!=g.sequenceWindow&&!IsChild(g.sequenceWindow,target))return false;
    ScreenToClient(g.sequenceWindow,&p);RECT a{};GetClientRect(g.sequenceWindow,&a);if(!PtInRect(&a,p))return false;
    p.x/=zoomMult();p.y/=zoomMult();return true;
}
bool updateSketchDrag(int x,int y) {
    auto& d=g.sketchDrag;
    if(d.source<0) return false;
    if(!d.active) {
        const int threshold=std::max(4,kPitch/4);
        if(std::abs(x-d.x)<threshold && std::abs(y-d.y)<threshold) return false;
        d.active=true;
        memoryHoldEnd();
        g.pressed=-1;
    }
    const auto& l=layout(g.view);
    int page=-1;
    if(l.r[C_MEM_LEFT].contains(x,y)) page=C_MEM_LEFT;
    if(l.r[C_MEM_RIGHT].contains(x,y)) page=C_MEM_RIGHT;
    if(page>=0 && page!=d.pageHover) {
        if(page==C_MEM_LEFT) g.memory.pageLeft(); else g.memory.pageRight();
    }
    d.pageHover=page;
    const int cell=sketchDropCell(x,y);
    const bool full=d.from<0 && g.memory.size()>=ChordMemory::kMaxItems;
    const int end=g.memory.size()-(d.from>=0?1:0);
    const int actual=cell<0||full ? -1 : std::min(g.memory.page()*kMemCells+cell,end)-g.memory.page()*kMemCells;
    const bool remove=d.from>=0 && !sketchArea(x,y);
    g.view.sketchDragging=true;
    g.view.sketchDrop=actual;
    const std::string label=itemLabel(d.item,g.router.middleC);
    g.view.sketchDragLabel=label;
    g.view.sketchDragX=x;
    g.view.sketchDragY=y;
    POINT detachedPoint{};
    if(detachedDropPoint(x,y,detachedPoint)){g.view.sketchDrop=-1;g.view.sketchDragHint="COPY TO SEQ; SHIFT REPLACES; ESC CANCELS";refreshAll();return true;}
    g.view.sketchDragHint=full ? "SKETCH FULL; ESC CANCELS" : cell>=0 ? (d.from>=0 ? "DROP TO MOVE " : "DROP TO INSERT ")+label+"; ESC CANCELS" :
        remove ? "DROP TO REMOVE "+label+"; ESC CANCELS" :
        page>=0 ? "MOVE TO A SKETCH CELL; ESC CANCELS" : "DRAG TO A SKETCH CELL; ESC CANCELS";
    refreshAll();
    return true;
}
void finishSketchDrag(int x,int y) {
    const auto d=g.sketchDrag;
    const int cell=sketchDropCell(x,y);
    clearSketchDrag();
    g.pressed=-1;
    memoryHoldEnd();
    if(g.hwnd && GetCapture()==g.hwnd) ReleaseCapture();
    bool changed=false;
    POINT detachedPoint{};
    if(detachedDropPoint(x,y,detachedPoint)){
        sequenceSync();changed=g.sequencePanel->externalDrop(d.sequenceChord,d.sequenceRevision,detachedPoint.x,detachedPoint.y,GetKeyState(VK_SHIFT)<0);
        if(changed)saveIfChanged();refreshAll();return;
    }
    const bool sourceOk=d.from<0 || (g.memory.size()==d.size && g.memory.at(d.from) && *g.memory.at(d.from)==d.item);
    if(sourceOk && cell>=0) {
        const int at=std::min(g.memory.size(),g.memory.page()*kMemCells+cell);
        if(d.from<0) changed=g.memory.insert(at,d.item);
        else if(!g.memory.empty()) changed=g.memory.move(d.from,std::min(at,g.memory.size()-1));
        if(changed) {
            const int to=d.from<0 ? at : std::min(at,g.memory.size()-1);
            g.memory.select(to);
            g.view.focus=C_MEM0+to%kMemCells;
            g.router.note("Sketch: "+itemLabel(d.item,g.router.middleC)+(d.from<0?" inserted":" moved")+"; UNDO SKETCH reverses it");
        }
    } else if(sourceOk && d.from>=0 && !sketchArea(x,y)) {
        changed=g.memory.remove(d.from);
        if(changed) {g.view.focus=C_STORE; g.router.note("Sketch: "+itemLabel(d.item,g.router.middleC)+" removed; UNDO SKETCH brings it back");}
    }
    if(changed) saveIfChanged();
    else if(!sourceOk) g.router.note("Sketch changed during drag; nothing moved or removed");
    refreshAll();
}

// The pointer moved to canvas point x, y (-1, -1: it left the window): the HINT line follows the control
// under it, else the focus (bug 6, P253). Redraws only when the control under the pointer changes. With
// CHORDS FOR's scroll bar held, the thumb follows the pointer instead.
void onMouseMove(int x, int y) {
    if (g.listBar.held()) {
        listBarSet(scrollMove(g.listBar, listTrack(), listCount(), kListRows, g.view.listTop, x, y));
        return;
    }
    if (updateSketchDrag(x,y)) return;
    const int id = x < 0 ? -1 : hitTest(controls(g.view), x, y);
    if (id == g.view.hover) return;
    g.view.hover = id;
    g.router.dirty = true;
    refreshAll();
}

// Canvas point x, y is on the LATEST line (connection errors link to HELP).
bool onStatusLine(int x, int y) {
    const int row = layout(g.view).foot;
    return x >= kMargin && x < kMargin + kContentW && y >= row && y < row + kFootPitch;
}

// second: the press is the second half of a double click (WM_LBUTTONDBLCLK); it counts as a press.
void onMouseDown(int x, int y, bool second = false) {
    (void)second;
    clearSketchDrag();
    const std::vector<Control> cs = controls(g.view);
    const int id = hitTest(cs, x, y);
    // M102: a click hides the focus ring and the list's cursor band until a focus key (onKey). Only the
    // list's scroll bar leaves them as they are, as a pop-up's does.
    auto hideCues = [] {
        if (!g.view.focusCues) return;
        g.view.focusCues = false;
        refreshAll();
    };
    if (id < 0 && !g.view.statusOk && onStatusLine(x, y)) {  // actual connection errors link to help
        hideCues();
        g.statusPress = true;
        return;
    }
    // The sketch header is text (Q230): a press on it does what a press on the background does.
    if (id < 0 || id == C_SKETCH || !cs[static_cast<size_t>(id)].enabled) return hideCues();
    View& v = g.view;
    if (id == C_LIST && listBarPress(x, y)) return;  // the scroll bar: the focus and the cursor row stay (Q190)
    if (v.focusCues) v.focusCues = false, g.router.dirty = true;  // redrawn below, or by the refresh timer
    if (canFocus(cs[static_cast<size_t>(id)])) v.focus = id;
    if (id == C_LIST) {
        const int row = listRowAt(v, x, y);
        if (row >= 0 && !v.rows[static_cast<size_t>(row)].header) {
            armSketchDrag(id,x,y,row);
            if(g.sketchDrag.source>=0) {
                g.pressed=id;
                if(g.hwnd) SetCapture(g.hwnd);
            } else {
                v.listCursor = row;
                applyCursorRow();
                g.router.dirty = true;
            }
        }
        refreshAll();
        return;
    }
    armSketchDrag(id,x,y);
    g.pressed = id;
    if (g.hwnd) SetCapture(g.hwnd);
    if (memoryHoldStart(id)) return;  // sounds until the button is let go
    refreshAll();
}

void onMouseUp(int x, int y) {
    if (g.listBar.held()) {
        listBarEnd();
        return;
    }
    if (g.statusPress) {
        g.statusPress = false;
        if (!g.view.statusOk && onStatusLine(x, y)) openHelp(helpPartNow());
        return;
    }
    if(g.sketchDrag.active) {finishSketchDrag(x,y);return;}
    if (g.pressed < 0) {clearSketchDrag();return;}
    const auto d=g.sketchDrag;
    clearSketchDrag();
    const int id = g.pressed;
    g.pressed = -1;
    if (GetCapture() == g.hwnd) ReleaseCapture();
    if(id==C_LIST && d.listRow>=0) {
        const int row=listRowAt(g.view,x,y);
        if(row>=0 && g.view.selKey==d.listPc && g.view.rows[row].value==d.choice.value && g.view.rows[row].name==d.choice.name) {
            g.view.listCursor=row; applyCursorRow(); g.router.dirty=true;
        }
        refreshAll();
        return;
    }
    if (id >= C_MEM0 && id < C_FIT0 + kFitCells && id != C_MEM_RIGHT && id != C_STORE) {  // a held cell
        memoryHoldEnd();
        refreshAll();
        return;
    }
    if (id == C_MEM_PREV || id == C_MEM_NEXT) {
        memoryHoldEnd();
        refreshAll();
        return;
    }
    if (hitTest(controls(g.view), x, y) == id) act(id);
    else refreshAll();
}

// Whole notches from one wheel message, keeping the remainder. A touchpad or smooth wheel sends many
// small deltas (say 30 each); plain delta / 120 made each of them 0, so the list never scrolled.
int wheelNotches(int delta) {
    if (g.wheelRest != 0 && (delta > 0) != (g.wheelRest > 0)) g.wheelRest = 0;  // direction changed
    g.wheelRest += delta;
    const int n = g.wheelRest / WHEEL_DELTA;
    g.wheelRest -= n * WHEEL_DELTA;
    return n;
}

void onWheel(int x, int y, int notches) {
    if (!notches) return;
    if(g.sketchDrag.source>=0) {
        if(g.sketchDrag.active && sketchArea(x,y)) {
            for(int i=0;i<std::abs(notches);++i) {if(notches>0) g.memory.pageLeft(); else g.memory.pageRight();}
            updateSketchDrag(x,y);
        }
        return;
    }
    const std::vector<Control> cs = controls(g.view);
    const int id = hitTest(cs, x, y);
    if (id < 0 || !cs[static_cast<size_t>(id)].enabled) return;
    View& v = g.view;
    if (id == C_LIST) {
        v.listTop = listTopFor(v.listTop - 3 * notches, -1, static_cast<int>(v.rows.size()));
    } else if (id == C_PRESET) {
        // Hovering PRESET is sufficient; keyboard focus does not gate wheel browsing.
        v.deleteArmed = false;
        wheelPreset(notches);
        g.router.dirty = true;
    } else if (cs[static_cast<size_t>(id)].kind == Kind::Picker && id != C_INPUT && id != C_OUTPUT && id != C_PRESET) {
        const int n = static_cast<int>(choicesFor(id, &g.router).size());
        const int cur = id == C_LEARN_FOR ? static_cast<int>(g.knob.target) : currentChoice(id, g.router);
        setChoice(id, std::max(0, std::min(n - 1, cur - notches)));  // wheel up = the choice above
    } else {
        return;
    }
    refreshAll();
}

void onKey(WPARAM key, LPARAM lp) {
    if(g.sketchDrag.source>=0) {if(key==VK_ESCAPE) cancelSketchDrag(); return;}
    View& v = g.view;
    const std::vector<Control> cs = controls(v);
    const bool repeat = (lp & (1 << 30)) != 0;
    const bool inList = v.focus == C_LIST;
    const int n = static_cast<int>(v.rows.size());
    auto moveCursor = [&](int to) {
        v.listCursor = to;
        v.listTop = listTopFor(v.listTop, v.listCursor, n);
    };
    if (memoryKey(key, lp, repeat)) return;
    // M102: a key that moves or uses the focus shows the focus ring and the list's cursor band (a click hid
    // them, onMouseDown). The window is redrawn by the key's own work or here.
    // In the preset name box, Space, Left, Right, Home, End and Delete edit the text, as letters do: not these.
    const bool editKey = key == VK_SPACE || key == VK_LEFT || key == VK_RIGHT || key == VK_HOME || key == VK_END ||
                         key == VK_DELETE;
    const bool focusKey = (key == VK_TAB || key == VK_UP || key == VK_DOWN || key == VK_RETURN || key == VK_PRIOR ||
                           key == VK_NEXT || key == VK_APPS || editKey) &&
                          !(editKey && v.focus == C_PRESET_NAME);
    if (focusKey && !v.focusCues) {
        v.focusCues = true;
        g.router.dirty = true;
    }
    const bool ctrl = g.selftest ? g.padCtrl : GetKeyState(VK_CONTROL) < 0;  // the self-test sets its own Ctrl
    // Insert or Ctrl+Enter: ADD TO SKETCH, wherever the focus is (bug 5).
    if (!repeat && (key == VK_INSERT || (ctrl && key == VK_RETURN)) && (g.selftest || GetKeyState(VK_MENU) >= 0)) {
        act(C_STORE);
        return;
    }
    if (v.focus != C_PRESET_NAME && !repeat && ctrl && (key == 'Z' || key == 'Y')) {
        sketchUndoKey(key == 'Y');
        return;
    }
    const bool onMemCell = v.focus >= C_MEM0 && v.focus < C_MEM0 + kMemCells;
    const int memIndex = onMemCell ? g.memory.cellIndex(v.focus - C_MEM0) : -1;
    if (memIndex >= 0 && !repeat && key == VK_DELETE) {  // Delete: removes the focused saved chord
        memoryHoldEnd();
        const std::string label = itemLabel(*g.memory.at(memIndex), g.router.middleC);
        if (g.memory.remove(memIndex)) g.router.note(std::to_string(memIndex + 1) + " of " + std::to_string(g.memory.size() + 1) + " (" + label +
                                                     ") removed, " + std::to_string(g.memory.size()) + " left: Ctrl+Z or UNDO SKETCH brings it back");
        saveIfChanged();
        if (g.memory.cellIndex(v.focus - C_MEM0) < 0) v.focus = C_STORE;  // the last one went: focus stays near
        g.router.dirty = true;
        refreshAll();
        return;
    }
    if (memIndex >= 0 && GetKeyState(VK_CONTROL) < 0 && (key == VK_LEFT || key == VK_RIGHT)) {  // moves it
        const int to = memIndex + (key == VK_LEFT ? -1 : 1);
        if (g.memory.move(memIndex, to)) {
            g.memory.setPage(to / ChordMemory::kCells);
            v.focus = C_MEM0 + to % ChordMemory::kCells;
            saveIfChanged();
        }
        g.router.dirty = true;
        refreshAll();
        return;
    }
    if ((key == VK_RETURN || key == VK_SPACE) && v.focus != C_PRESET_NAME) {  // a held cell sounds while held
        const int f = v.focus;
        const bool hold = (f >= C_MEM0 && f < C_MEM0 + kMemCells) || (f >= C_FIT0 && f < C_FIT0 + kFitCells) ||
                          f == C_MEM_PREV || f == C_MEM_NEXT;
        if (hold) {
            if (!repeat && cs[static_cast<size_t>(f)].enabled) {
                memoryHoldEnd();
                memoryHoldStart(f, key);
            }
            return;
        }
    }
    if (v.focus == C_PRESET_NAME) {  // typing: letters and Backspace arrive as WM_CHAR (onChar)
        if (key == VK_SPACE || key == VK_LEFT || key == VK_RIGHT) return;
        if (key == VK_RETURN) {  // saves straight away, the way SAVE would by default
            if (!repeat && cs[C_SAVE].enabled) {
                v.deleteArmed = false;
                savePressed(saveWithKeyDefault());
                g.router.dirty = true;
                refreshAll();
            }
            return;
        }
    }
    switch (key) {
        case VK_TAB: v.focus = tabNext(cs, v.focus, GetKeyState(VK_SHIFT) < 0); break;
        case VK_ESCAPE: {  // cancels a CONFIRM, a learn and name typing (section 5 item 7)
            std::string what;
            if (v.deleteArmed) { v.deleteArmed = false; what = "CONFIRM DELETE cancelled: the preset is kept"; }
            if (v.clearPinsArmed) { v.clearPinsArmed = false; what = "CONFIRM UNPIN cancelled: the pins are kept"; }
            if (g.knob.learning) { g.knob.learning = false; what = "Learn cancelled"; }
            if (v.focus == C_PRESET_NAME) { v.focus = C_PRESET; if (what.empty()) what = "Name typing stopped"; }
            if (what.empty()) return;
            g.router.note(what);
            g.router.dirty = true;
            break;
        }
        case VK_UP: if (inList) moveCursor(listMove(v.rows, v.listCursor, -1)); else v.focus = arrowNext(cs, v.focus, 0, -1); break;
        case VK_DOWN: if (inList) moveCursor(listMove(v.rows, v.listCursor, 1)); else v.focus = arrowNext(cs, v.focus, 0, 1); break;
        case VK_LEFT: v.focus = arrowNext(cs, v.focus, -1, 0); break;
        case VK_RIGHT: v.focus = arrowNext(cs, v.focus, 1, 0); break;
        case VK_PRIOR: if (!inList) return; moveCursor(listMove(v.rows, v.listCursor, -(kListRows - 1))); break;
        case VK_NEXT: if (!inList) return; moveCursor(listMove(v.rows, v.listCursor, kListRows - 1)); break;
        case VK_HOME: if (!inList) return; moveCursor(listMove(v.rows, -1, 1)); break;
        case VK_END: if (!inList) return; moveCursor(listMove(v.rows, -1, -1)); break;
        case VK_RETURN: case VK_SPACE:
            if (repeat) return;
            act(v.focus);
            return;
        default: return;
    }
    refreshAll();
}

// ---- window procedure ------------------------------------------------------------------
// Every change of router state happens while handling a window message (MIDI input, strum
// note, clicks, timers), so after each message: if something changed, make sure the refresh
// timer runs. The timer limits redraws to 20 a second and stops itself when idle (audit P4).
// The next strum note's timer is armed then too (the play pad, the pop-ups and the keyboard hook do the same).
void armRefresh() {
    if (!g.router.dirty || g.refreshTimerOn || !g.hwnd) return;
    g.refreshTimerOn = SetTimer(g.hwnd, TIMER_REFRESH, 50, nullptr) != 0;
}

LRESULT handleMessage(HWND h, UINT msg, WPARAM wp, LPARAM lp);
LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    const LRESULT res = handleMessage(h, msg, wp, lp);
    if (msg != WM_DESTROY && msg != WM_NCDESTROY) {
        if (g.hwnd) {if(g.sequence.armed()){sequenceAdvance(nowUs());sequenceArm();}armStrum();}
        armRefresh();
    }
    return res;
}

LRESULT handleMessage(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g.taskbarCreated && g.taskbarCreated) {
        g.trayAdded = false;
        updateTray();
        return 0;
    }
    switch (msg) {
        case MM_MIM_DATA:
            if (reinterpret_cast<HMIDIIN>(wp) == g.in && g.in) onShortIn(static_cast<uint32_t>(lp));
            return 0;
        case MM_MIM_LONGDATA:
        case MM_MIM_LONGERROR: {  // an error buffer must go back too, or SysEx input stops after 4 errors
            MIDIHDR* hdr = reinterpret_cast<MIDIHDR*>(lp);
            // MM_MIM_* messages are posted, so they can arrive after closeInput(). The guards are the handle
            // check, and MHDR_DONE: a reopen (even one reusing the handle value) resets and re-queues every
            // buffer, so a stale notice for a freed or re-queued buffer is ignored.
            if (!g.in || reinterpret_cast<HMIDIIN>(wp) != g.in) return 0;
            if (hdr < &g.inHdr[0] || hdr > &g.inHdr[kInBufs - 1] || !(hdr->dwFlags & MHDR_DONE)) return 0;
            if (msg == MM_MIM_LONGDATA) {
                g.sysex.feed(reinterpret_cast<const uint8_t*>(hdr->lpData), hdr->dwBytesRecorded,
                             [](const std::vector<uint8_t>& m) { g.router.consumeSysex(m.data(), m.size(), LongSender{}); });
            } else {  // broken or cut-off message: drop it; the next F0 starts clean
                ++g.sysex.dropped;
                g.sysex.cur.clear();
                g.sysex.inMsg = false;
            }
            g.midi->inAddBuffer(g.in, hdr, sizeof(MIDIHDR));
            return 0;
        }
        case MM_MIM_CLOSE: {
            const HMIDIIN closed = reinterpret_cast<HMIDIIN>(wp);
            const auto mine = std::find(g.closedIn.begin(), g.closedIn.end(), closed);
            if (mine != g.closedIn.end()) { g.closedIn.erase(mine); return 0; }  // our own close
            if (closed != g.in || !g.in) return 0;
            // The driver closed the keyboard input (fast unplug and replug): the name may still be
            // listed, so a rescan alone would keep the dead handle. Close it and reopen by name.
            const std::string name = g.inName;
            closeInput();
            g.inState = PortState::Missing;
            g.router.note(name + " was closed by the driver: reconnecting");
            g.router.dirty = true;
            SetTimer(h, TIMER_RESCAN_SOON, 300, nullptr);
            return 0;
        }
        case WM_APP_TICK:  // the timer sent a strum note: recorded (and the window redrawn); the next is armed after
            if (g.strumOut.state == App::StrumOut::Sent) settleStrum();
            return 0;
        case WM_APP_CLOCK: drainClock(); return 0;  // a start or stop redraws through router.dirty
        case WM_APP_TRAY:
            // One click toggles. A double-click also sends two button-ups, so its own message is ignored
            // (taking it too toggled the window three times).
            if (LOWORD(lp) == WM_LBUTTONUP) {
                if (IsWindowVisible(h) && !IsIconic(h)) ShowWindow(h, hideCommand());
                else showWindow();
            } else if (LOWORD(lp) == WM_RBUTTONUP || LOWORD(lp) == WM_CONTEXTMENU) {
                trayMenu();
            }
            return 0;
        case WM_APP_SHOW: showWindow(); return 0;
        case WM_APP_KEYS: anywhereKey(wp, lp); refreshAll(); return 0;  // a key ALL WINDOWS kept from another window
        case WM_HOTKEY:  // the KEYS switch key (F9), from any window (not the lamp fix Leia typed itself); opens a closed pad
            if (wp == kAnywhereHotkey && GetTickCount() - g.lampAt >= 250) { anywhereToggle(); refreshAll(); }
            return 0;
        case WM_INPUT:
            if (g.anywhere.armed) anywhereRawKey(lp);
            break;
        case WM_WTSSESSION_CHANGE:  // locked or switched away: nothing may keep playing from a hidden desk
            if (wp == WTS_SESSION_LOCK || wp == WTS_CONSOLE_DISCONNECT || wp == WTS_REMOTE_DISCONNECT) {
                anywhereOff("KEYS: PAD IN FRONT: the PC was locked");
                refreshAll();
            }
            return 0;
        case WM_DEVICECHANGE:
            if (wp == DBT_DEVNODES_CHANGED || wp == DBT_DEVICEARRIVAL || wp == DBT_DEVICEREMOVECOMPLETE)
                SetTimer(h, TIMER_RESCAN_SOON, 400, nullptr);
            return TRUE;
        case WM_TIMER:
            if (wp == TIMER_REFRESH) {
                if (g.router.dirty) refreshAll();
                else { KillTimer(h, TIMER_REFRESH); g.refreshTimerOn = false; }  // idle: stop waking up
            }
            else if (wp == TIMER_RESCAN_SOON) { KillTimer(h, TIMER_RESCAN_SOON); rescan(); }
            else if (wp == TIMER_RESCAN) rescan();
            else if (wp == TIMER_SAVE) saveIfChanged();
            else if (wp == TIMER_SCROLL) listBarRepeat();
            else if (wp == TIMER_SEQUENCE) sequenceCancelWake();
            else if (wp == TIMER_STRUM) KillTimer(h, TIMER_STRUM);  // armStrum runs after this message
            else if (wp == TIMER_CLOCK) { if (clockReadoutNow()) g.router.dirty = true; }  // CLOCK -- once ticks stop
            else if (wp == TIMER_ANYWHERE && g.witness.lost(GetTickCount())) {
                anywhereOff("KEYS: PAD IN FRONT: Windows removed the keyboard hook; turn ALL WINDOWS on again");
                refreshAll();
            }
            return 0;
        case WM_EXITSIZEMOVE:  // moved by its title bar: that top is the one to keep; still on a screen?
            g.zoom = shownZoom();  // the size picked is kept (zoomChosen); never dropped for a move
            sizeWindow();
            saveIfChanged();  // the new place
            return 0;
        case WM_MOVE:
            noteWindowPlace(h, g.winSet, g.winX, g.winY);
            break;
        case WM_DISPLAYCHANGE: case WM_SETTINGCHANGE:  // a screen or the taskbar changed: keep a size that fits
            if (msg == WM_SETTINGCHANGE && wp != SPI_SETWORKAREA) break;
            g.zoom = shownZoom();  // the size picked stays, even on a smaller monitor
            sizeWindow();
            break;
        case WM_SHOWWINDOW:
            if (wp && g.mainRasterDeferred) InvalidateRect(h, nullptr, FALSE);
            break;
        case WM_SIZE:
            if (wp == SIZE_MINIMIZED && g.trayAdded) ShowWindow(h, SW_HIDE);  // keep running in the tray
            if (wp != SIZE_MINIMIZED && g.mainRasterDeferred) InvalidateRect(h, nullptr, FALSE);
            return 0;
        case WM_ERASEBKGND: return 1;  // the canvas covers the whole client area
        case WM_APP_SEQUENCE:sequenceCancelWake();return 0;
        case WM_PAINT: {
            // Restoring a deferred main canvas must never expose stale MIDI/UI state.
            if (g.mainRasterDeferred && (g.selftest ? !g.testDeferMainRaster :
                IsWindowVisible(h) && !IsIconic(h))) refreshAll();
            PAINTSTRUCT ps;
            const PaintMark mark;
            HDC dc = BeginPaint(h, &ps);
            paint(dc, ps.rcPaint, g.canvas, g.drawnLight);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
            g.eatRelease = false;
            const POINT p = toCanvas(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            initSequencePanel();auto& panel=*g.sequencePanel;
            if(panel.active()&&!g.sequenceWindow){SetCapture(h);panel.press(p.x,p.y);refreshAll();return 0;}
            if(panel.mainPress(p.x,p.y)){SetCapture(h);return 0;}
            onMouseDown(p.x, p.y, msg == WM_LBUTTONDBLCLK);
            return 0;
        }
        case WM_LBUTTONUP: {
            if (g.eatRelease) {
                g.eatRelease = false;
                return 0;
            }
            if (edgeDragEnd()) return 0;
            const POINT p = toCanvas(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            initSequencePanel();auto& panel=*g.sequencePanel;
            if(panel.mainRelease(p.x,p.y)){if(GetCapture()==h){g.sequenceReleasing=true;ReleaseCapture();g.sequenceReleasing=false;}if(g.sequenceWindow)SetForegroundWindow(g.sequenceWindow);refreshAll();return 0;}
            if(panel.active()&&!g.sequenceWindow){panel.release(p.x,p.y);if(GetCapture()==h){g.sequenceReleasing=true;ReleaseCapture();g.sequenceReleasing=false;}refreshAll();return 0;}
            onMouseUp(p.x, p.y);
            return 0;
        }
        case WM_RBUTTONUP: {  // a saved cell: its menu (Q126)
            if(g.sequencePanel&&g.sequencePanel->active()&&!g.sequenceWindow)return 0;
            if (g.eatRelease) {
                g.eatRelease = false;
                return 0;
            }
            const POINT p = toCanvas(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            POINT s{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ClientToScreen(h, &s);
            if (g.view.focusCues) g.view.focusCues = false, g.router.dirty = true;  // M102: a click hides them
            if (savedCellMenuAt(hitTest(controls(g.view), p.x, p.y), s)) return 0;
            break;
        }
        case WM_CONTEXTMENU: {  // the menu key or Shift+F10 on a focused saved cell
            if(g.sequencePanel&&g.sequencePanel->active()&&!g.sequenceWindow)return 0;
            if (GET_X_LPARAM(lp) != -1 || GET_Y_LPARAM(lp) != -1) break;  // a mouse right-click: WM_RBUTTONUP did it
            if (!g.view.focusCues) g.view.focusCues = true, g.router.dirty = true;  // M102: a key shows them
            const std::vector<Control> cs = controls(g.view);
            const int f = g.view.focus;
            if (f < 0 || f >= static_cast<int>(cs.size())) break;
            const Rect& r = cs[static_cast<size_t>(f)].r;
            POINT s{r.x * zoomMult(), (r.y + r.h) * zoomMult()};
            ClientToScreen(h, &s);
            if (savedCellMenuAt(f, s)) return 0;
            break;
        }
        case WM_NCHITTEST: return edgeHitTest(h, wp, lp);
        case WM_SETCURSOR:
            if (edgeCursor(LOWORD(lp))) return TRUE;
            break;
        case WM_NCLBUTTONDOWN:
            if (edgeDragStart(h, static_cast<int>(wp))) return 0;
            break;
        case WM_MOUSEMOVE: {
            if (g.dragWnd == h) { edgeDragMove(); refreshAll(); return 0; }
            const POINT p = toCanvas(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            if(g.sequencePanel&&(g.sequencePanel->active()||g.sequencePanel->mainOverlay())&&!g.sequenceWindow){g.sequencePanel->move(p.x,p.y);if(GetCapture()==h)refreshAll();return 0;}
            if (g.view.hover < 0) {  // ask for WM_MOUSELEAVE, so the hint goes back to the focus
                TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0};
                TrackMouseEvent(&t);
            }
            onMouseMove(p.x, p.y);
            return 0;
        }
        case WM_MOUSELEAVE:
            if (!g.listBar.held() && g.sketchDrag.source<0) onMouseMove(-1, -1);
            return 0;
        case WM_CAPTURECHANGED:
            if (reinterpret_cast<HWND>(lp) != h) {listBarEnd();cancelSketchDrag();if(g.sequencePanel&&!g.sequenceWindow&&!g.sequenceReleasing)g.sequencePanel->cancel();}
            edgeDragEnd();
            if (g.pressed >= 0) { g.pressed = -1; memoryHoldEnd(); refreshAll(); }
            return 0;
        case WM_KEYUP:  // a memory item held by its key stops sounding
            if (g.holdId >= 0 && g.holdKey && g.holdKey == memoryHoldKeyOf(wp, lp)) { memoryHoldEnd(); refreshAll(); }
            return 0;
        case WM_CANCELMODE:
            cancelSketchDrag();
            break;
        case WM_KILLFOCUS:  // another window gets the keys: a held memory item stops
            if(g.sequencePanel&&!g.sequenceWindow)g.sequencePanel->cancel();
            cancelSketchDrag();
            if (g.holdId >= 0) { memoryHoldEnd(); refreshAll(); }
            break;
        case WM_MOUSEWHEEL: {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(h, &pt);
            const POINT p = toCanvas(pt.x, pt.y);
            if(g.sequencePanel&&(g.sequencePanel->active()||g.sequencePanel->mainOverlay())&&!g.sequenceWindow){g.sequencePanel->wheel(wheelNotches(GET_WHEEL_DELTA_WPARAM(wp)));refreshAll();return 0;}
            onWheel(p.x, p.y, wheelNotches(GET_WHEEL_DELTA_WPARAM(wp)));
            return 0;
        }
        case WM_KEYDOWN: if(g.sequencePanel&&(g.sequencePanel->active()||g.sequencePanel->mainOverlay())&&!g.sequenceWindow){sequenceKeyboard(wp,lp);refreshAll();return 0;} onKey(wp, lp); return 0;
        case WM_CHAR: if(g.sequencePanel&&g.sequencePanel->active()&&!g.sequenceWindow){if(wp>=32&&wp<127)g.sequencePanel->key(static_cast<PopKey>(-1),int(wp),false,false);refreshAll();return 0;} onChar(static_cast<unsigned>(wp)); return 0;
        case WM_CLOSE:  // the close button (the tray menu's Quit destroys the window directly)
            if (closeToTray()) return 0;
            break;
        case WM_ENDSESSION:  // shutdown or sign-out: WM_DESTROY may never arrive, so end the notes, close and save now
            if (wp) {
                anywhereOff("");  // the hook goes and its notes end before the output closes
                settleStrum();
                closeClock();
                closeInput();
                closeOutput();  // note-offs for everything still sounding go out first
                saveIfChanged();
            }
            return 0;
        case WM_POWERBROADCAST:  // after sleep the ports are often dead though still open: reopen both
            if (wp == PBT_APMSUSPEND) anywhereOff("KEYS: PAD IN FRONT: the PC went to sleep");
            if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND) {
                settleStrum();
                closeClock();
                closeInput();
                closeOutput();
                rescan();
                g.router.note("Back from sleep: ports reopened");
                refreshAll();
            }
            return TRUE;
        case WM_DESTROY:
            sequenceStop();sequenceDetach(false);if(g.sequencePanel)g.sequencePanel->cancel();
            settleStrum();
            KillTimer(h, TIMER_REFRESH);
            g.refreshTimerOn = false;
            KillTimer(h, TIMER_RESCAN);
            KillTimer(h, TIMER_SAVE);
            anywhereOff("");
            if (g.hotkeyOn) UnregisterHotKey(h, kAnywhereHotkey);
            g.hotkeyOn = false;
            if (!g.selftest) WTSUnRegisterSessionNotification(h);
            closePad();  // normally gone already (owned windows are destroyed first); keys=pad stays as it was
            closeClock();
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
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = g.inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kClassName;
    wc.hIcon = appIcon(1, false);
    wc.hIconSm = appIcon(1, true);
    RegisterClassExW(&wc);
    WNDCLASSEXW pc = wc;  // the play pad: same icon and cursor, its own procedure
    pc.lpfnWndProc = padWndProc;
    pc.lpszClassName = kPadClassName;
    RegisterClassExW(&pc);
    WNDCLASSEXW mc = wc;  // the drawn pop-up menus
    mc.style = 0;
    mc.lpfnWndProc = menuWndProc;
    mc.lpszClassName = kMenuClassName;
    RegisterClassExW(&mc);
    g.zoom = shownZoom();  // reopens at the size picked (zoomChosen, never rewritten to 1X)
    const RECT f = frameFor(g.zoom);
    // Where it was last put (sizeWindow below keeps it on the nearest screen), else where Windows puts it.
    g.hwnd = CreateWindowExW(0, kClassName, L"Leia", kStyle, g.winSet ? g.winX : CW_USEDEFAULT,
                             g.winSet ? g.winY : CW_USEDEFAULT, f.right - f.left,
                             f.bottom - f.top, nullptr, nullptr, g.inst, nullptr);
    if (!g.hwnd) return false;
    g.zoom = shownZoom();  // now against the monitor the window landed on
    sizeWindow();
    applyTitleBar();
    g.taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    if (visible) ShowWindow(g.hwnd, SW_SHOW);
    return true;
}

// ---- self-test (no MIDI devices touched) ---------------------------------------
int fail(int code, const char* what) {
    std::printf("FAIL %d: %s\n", code, what);
    return code;
}

std::wstring g_snapshot;

// Fake MIDI ports for the self-test: names, handles and results are set by the test; nothing reaches winmm.
struct FakeMidi {
    std::vector<std::string> inNames, outNames;
    uintptr_t nextHandle = 0x7100;
    bool reuseHandle = false;  // the next open hands out the last handle value again
    MMRESULT outResult = MMSYSERR_NOERROR;  // what every send returns
    unsigned failOnSend = 0;  // optional single failing short send, for accepted-prefix tests
    unsigned inOpens = 0, inCloses = 0, outOpens = 0, outCloses = 0, outSends = 0;
    std::vector<uint32_t> sent;
};
FakeMidi fk;

uintptr_t fakeHandle() { return fk.reuseHandle ? fk.nextHandle : ++fk.nextHandle; }
MMRESULT WINAPI fkInOpen(LPHMIDIIN h, UINT, DWORD_PTR, DWORD_PTR, DWORD) {
    ++fk.inOpens;
    *h = reinterpret_cast<HMIDIIN>(fakeHandle());
    return MMSYSERR_NOERROR;
}
MMRESULT WINAPI fkInHdr(HMIDIIN, LPMIDIHDR, UINT) { return MMSYSERR_NOERROR; }
MMRESULT WINAPI fkInPlain(HMIDIIN) { return MMSYSERR_NOERROR; }
MMRESULT WINAPI fkInClose(HMIDIIN) { ++fk.inCloses; return MMSYSERR_NOERROR; }
MMRESULT WINAPI fkOutOpen(LPHMIDIOUT h, UINT, DWORD_PTR, DWORD_PTR, DWORD) {
    ++fk.outOpens;
    *h = reinterpret_cast<HMIDIOUT>(fakeHandle());
    return MMSYSERR_NOERROR;
}
MMRESULT WINAPI fkOutShort(HMIDIOUT, DWORD m) {
    ++fk.outSends;
    const MMRESULT result = fk.failOnSend == fk.outSends ? MMSYSERR_ERROR : fk.outResult;
    if (result == MMSYSERR_NOERROR) fk.sent.push_back(m);
    return result;
}
MMRESULT WINAPI fkOutHdr(HMIDIOUT, LPMIDIHDR, UINT) { return MMSYSERR_NOERROR; }
MMRESULT WINAPI fkOutLong(HMIDIOUT, LPMIDIHDR, UINT) { ++fk.outSends; return fk.outResult; }
MMRESULT WINAPI fkOutReset(HMIDIOUT) { return MMSYSERR_NOERROR; }
MMRESULT WINAPI fkOutClose(HMIDIOUT) { ++fk.outCloses; return MMSYSERR_NOERROR; }
std::vector<std::string> fkInNames() { return fk.inNames; }
std::vector<std::string> fkOutNames() { return fk.outNames; }
const MidiApi kFakeMidi{&fkInOpen,  &fkInHdr,    &fkInHdr,  &fkInHdr,   &fkInPlain,  &fkInPlain,
                        &fkInPlain, &fkInClose,  &fkOutOpen, &fkOutShort, &fkOutHdr, &fkOutHdr,
                        &fkOutLong, &fkOutReset, &fkOutClose, &fkInNames, &fkOutNames};

// CPU time this thread has used, in ms (user + kernel, so GDI drawing counts too). Unlike the
// wall clock it does not grow when other programs keep the machine busy.
ULONGLONG threadCpuMs() {
    FILETIME created, ended, kernel, user;
    if (!GetThreadTimes(GetCurrentThread(), &created, &ended, &kernel, &user)) return GetTickCount64();
    auto ticks = [](const FILETIME& t) { return (static_cast<ULONGLONG>(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
    return (ticks(kernel) + ticks(user)) / 10000u;  // 100 ns units
}

// Write the mockups and the live window, in both themes, into dir: the 1X set under its own names, then
// the redrawn sizes (1.2X, 1.5X) with the size in the name, the play pad too.
bool snapshot(const std::wstring& dir) {
    if (dir.empty()) return true;
    CreateDirectoryW(dir.c_str(), nullptr);
    const std::string d = narrow(dir);
    std::string err;
    bool ok = writeMockups(d, err);
    for (int size = 1; size < kMetricsCount && ok; ++size) ok = writeMockups(d, err, size) && writePadMockups(d, err, size);
    for (int size = 0; size < kMetricsCount && ok; ++size) ok = writeMenuMockups(d, err, size);
    if (!ok) {
        std::printf("%s\n", err.c_str());
        return false;
    }
    const UseSize oneX(0);  // the live window is saved at 1X whatever size this screen let it open at
    View v = g.view;
    v.light = false;
    if (!writeViewPng(d + "/chords-live-dark.png", v)) return false;
    v.light = true;
    return writeViewPng(d + "/chords-live-light.png", v);
}

// Q189 A: on a drawn scroll bar (canvas c, the thumb at th less the offset ox, oy), found from the pixels
// alone: a flat thumb, a one-pixel R_LINE outline round one face colour with no bevel, and a grip of a dark
// line over a light line on the same x range, with as many face pixels left of it as right (at least one
// each) and as many face rows above the pair as below (at least one each); every other inside pixel is face.
// Pixels are theme roles, so this holds for dark and light alike; the palettes are checked to keep the light
// line lighter than the face and the dark line darker in both.
static bool gripCentred(const Canvas& c, Rect th, int ox, int oy) {
    if (th.w < 5 || th.h < 6) return false;
    auto lum = [](uint32_t v) { return 299 * ((v >> 16) & 255) + 587 * ((v >> 8) & 255) + 114 * (v & 255); };
    for (const bool light : {false, true}) {
        const uint32_t* p = palette(light);
        if (lum(p[R_FACE_HI]) <= lum(p[R_FACE]) || lum(p[R_FACE]) <= lum(p[R_FACE_LO])) return false;
    }
    const int x0 = th.x - ox, y0 = th.y - oy, x1 = x0 + th.w - 1, y1 = y0 + th.h - 1;
    const int inL = x0 + 1, inR = x1 - 1, inT = y0 + 1, inB = y1 - 1, mx = x0 + th.w / 2;
    for (int x = x0; x <= x1; ++x)
        if (c.at(x, y0) != R_LINE || c.at(x, y1) != R_LINE) return false;
    for (int y = y0; y <= y1; ++y)
        if (c.at(x0, y) != R_LINE || c.at(x1, y) != R_LINE) return false;
    int gy = inT;
    while (gy <= inB && c.at(mx, gy) != R_FACE_LO) ++gy;
    if (gy > inB) return false;
    int ly = gy + 1;
    while (ly <= inB && c.at(mx, ly) == R_FACE) ++ly;
    if (ly > inB || c.at(mx, ly) != R_FACE_HI || ly - gy > 2) return false;
    int a = inL, b = inR;
    while (a <= b && c.at(a, gy) == R_FACE) ++a;
    while (b >= a && c.at(b, gy) == R_FACE) --b;
    if (a > b || a - inL < 1 || a - inL != inR - b) return false;
    for (int y = inT; y <= inB; ++y)
        for (int x = inL; x <= inR; ++x) {
            const bool isGripPixel = x >= a && x <= b && (y == gy || y == ly);
            if (c.at(x, y) != (!isGripPixel ? R_FACE : y == gy ? R_FACE_LO : R_FACE_HI)) return false;
        }
    const int up = gy - inT, down = inB - ly;
    return up >= 1 && up == down;
}

int outputDeliverySelftest() {
    g.selftest = true;
    g.midi = &kFakeMidi;
    g.strumOut.fake = true;
    applyAppDefaults(g.router);
    sendShortRaw(pack(0x90,60,100));
    if (!g.delivered.pitches().empty()) return fail(51,"closed port claimed delivery");
    g.outState = openOutput(0,"LEIA OUTPUT TEST");
    if (!outRunning() || !g.delivered.pitches().empty()) return fail(51,"new output session not empty");
    sendShortRaw(pack(0x90,60,100));
    sendShortRaw(pack(0x91,60,100));
    sendShortRaw(pack(0x80,60,0));
    if (!g.delivered.pitches().has(60)) return fail(51,"cross-channel ownership lost");
    sendShortRaw(pack(0x91,60,0));
    if (!g.delivered.pitches().empty()) return fail(51,"zero-velocity note-on not released");
    std::vector<uint32_t> captured;
    g.capture = &captured;
    sendShortRaw(pack(0x90,64,100));
    g.capture = nullptr;
    if (captured.size()!=1 || !g.delivered.pitches().empty()) return fail(51,"capture mistaken for delivery");
    sendShortRaw(pack(0x90,60,100));
    sendShortRaw(pack(0xB0,64,127));
    if (!g.delivered.pitches().has(60)) return fail(51,"sustain cleared outstanding note");
    sendShortRaw(pack(0xB0,123,0));
    if (!g.delivered.pitches().empty()) return fail(51,"accepted All Notes Off not accounted");
    sendShortRaw(pack(0x91,67,100));
    sendShortRaw(0xFF);
    if (!g.delivered.pitches().empty()) return fail(51,"system reset not accounted");
    auto& r = g.router;
    auto& slot = g.strumOut;
    r.mode=ChordPlayMode::Free;r.family=ChordFamily::Major;r.shape=0;r.bypass=false;
    r.bassNote=false;r.latch=false;r.humanize=false;r.strumLength=StrumLength::OneStep;r.strumMs=100;
    { ShortSender send; r.setStrum(true,nowMs(),send); }
    r.consume(pack(0x90,60,100),nowMs(),ShortSender{});
    bool partial=false;
    for(unsigned i=0;i<12 && r.needsTick();++i){
        const auto before=g.delivered.pitches();
        armStrum();
        if(slot.state!=App::StrumOut::Armed || g.delivered.pitches()!=before)
            return fail(51,"armed strum claimed delivery before timer");
        const auto step=slot.step;
        if(step.count==2){
            fk.failOnSend=fk.outSends+2;
            strumFire();
            if(slot.acceptedCount!=1||!slot.failed) return fail(51,"timer did not record accepted prefix");
            settleStrum();
            const unsigned cut=(step.msgs[0]>>8)&127u, skipped=(step.msgs[1]>>8)&127u;
            if(g.outState!=PortState::Lost||g.delivered.pitches().has(cut)||g.delivered.pitches().has(skipped))
                return fail(51,"partly accepted timer delivery accounted incorrectly");
            partial=true;break;
        }
        strumFire();settleStrum();
        if(step.count && !g.delivered.pitches().has(step.note)) return fail(51,"accepted timer note not recorded");
    }
    if(!partial) return fail(51,"two-message timer negative control not reached");
    const auto oldGeneration=g.outputGeneration;
    fk.failOnSend=0;
    closeOutput();
    g.outState=openOutput(0,"LEIA OUTPUT TEST");
    if(!outRunning()||g.outputGeneration==oldGeneration||!g.delivered.pitches().empty())return fail(51,"reopen not a new empty session");
    r.consume(pack(0x90,62,100),nowMs(),ShortSender{});
    armStrum();
    if(slot.state!=App::StrumOut::Armed)return fail(51,"replacement fixture did not arm");
    closeOutput();
    g.outState=openOutput(0,"LEIA OUTPUT TEST");
    strumFire();settleStrum();
    if(!g.delivered.pitches().empty())return fail(51,"old timer populated replacement port");
    sendShortRaw(pack(0x90,60,100));
    fk.outResult=MMSYSERR_ERROR;
    sendShortRaw(pack(0x80,60,0));
    if(outRunning()||!g.delivered.pitches().has(60))return fail(51,"rejected note-off was forgotten");
    fk.outResult=MMSYSERR_NOERROR;
    closeOutput();
    g.outState=PortState::Missing;
    std::puts("PASS: fake WinMM accepted delivery, capture, channel reset, partial strum, replacement and rejected release");
    return 0;
}
int sequenceSelftestFixture(std::vector<uint32_t>& sent,ChordRouter& r){
    {
        using namespace leia::seq;
        using leia::plugin::SequenceAction;
        const auto oldMemory=g.memory;
        g.capture=&sent;sequenceStop();{ShortSender send;r.panic(send);}sent.clear();
        g.memory=ChordMemory{};refreshAll();
        const uint8_t notes[]{67,60,64},vel[]{90,100,80};
        const auto chord=makeMemoryItem(notes,vel,3,"C");
        if(g.memory.store(chord)<0)return fail(55,"sequence legacy seed");
        const auto first=g.memory.document().state().edit;
        auto click=[&](HWND w,int x,int y){
            LPARAM at=MAKELPARAM(x*zoomMult(),y*zoomMult());
            SendMessageW(w,WM_LBUTTONDOWN,MK_LBUTTON,at);SendMessageW(w,WM_LBUTTONUP,0,at);
        };
        auto nav=[&](int col){click(g.hwnd,gM.margin+col*gM.colPitch+gM.colW/2,gM.titleBtnY+gM.ctlH/2);};
        auto page=[&](int col,int row,int cols=1){click(g.hwnd,gM.margin+col*gM.colPitch+(cols*gM.colPitch-gM.gap)/2,gM.row0+row*gM.pitch+gM.ctlH/2);};
        nav(4);page(6,1,2);
        auto id=g.memory.document().state().edit;
        if(id==first||!g.memory.empty()||g.memory.document().state().find(first)->steps.size()!=1)return fail(55,"sequence MAIN navigation/new target");
        page(0,0,2);r.lastPlayed=chord;++r.lastPlayedCount;refreshAll();
        auto rect=layout(g.view).r[C_STORE];click(g.hwnd,rect.x+rect.w/2,rect.y+rect.h/2);
        if(g.memory.size()!=1||*g.memory.at(0)!=chord)return fail(55,"sequence MAIN exact capture");
        nav(4);page(9,19,3);
        if(g.memory.size()!=2||g.memory.at(0)->count)return fail(55,"sequence explicit rest");
        int x=gM.margin+gM.colPitch+gM.colW/2,y=gM.row0+9*gM.pitch+gM.ctlH/2;
        SendMessageW(g.hwnd,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x*zoomMult(),y*zoomMult()));
        SendMessageW(g.hwnd,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM((x+gM.colPitch)*zoomMult(),y*zoomMult()));
        SendMessageW(g.hwnd,WM_LBUTTONUP,0,MAKELPARAM((x+gM.colPitch)*zoomMult(),y*zoomMult()));
        if(*g.memory.at(0)!=chord||g.memory.at(1)->count)return fail(55,"sequence drag reorder");
        page(4,0,2);
        const int px=gM.margin+2*gM.colPitch+gM.colW/2,py=gM.row0+4*gM.pitch+gM.ctlH/2;
        const int bx=gM.margin+gM.colW/2,by=gM.row0+11*gM.pitch+gM.ctlH/2;
        SendMessageW(g.hwnd,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(px*zoomMult(),py*zoomMult()));
        SendMessageW(g.hwnd,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(bx*zoomMult(),by*zoomMult()));
        SendMessageW(g.hwnd,WM_LBUTTONUP,0,MAKELPARAM(bx*zoomMult(),by*zoomMult()));
        const auto& document=g.memory.document();
        if(document.state().arrangement.size()!=1||document.state().arrangement[0].sequence!=id)return fail(55,"linked arrangement drop");
        auto saved=g.memory.saveLines();SequenceMemory restored;
        if(restored.loadText(saved)||restored.saveLines()!=saved||restored.size()!=2||restored.at(1)->count)return fail(55,"versioned standalone sequence restore");
        auto beforeBad=restored.saveLines();
        if(!restored.loadText("memseq=incorrect")||restored.saveLines()!=beforeBad)return fail(55,"malformed sequence must not change state");
        // Independent ownership: a held manual chord survives sequencer gate/release.
        {ShortSender send;sent.clear();r.auditionOn(chord,send);
         r.sequenceOn(notes,vel,3,send);if(sent.size()!=3)return fail(55,"duplicate sequence attack");
         r.auditionOff(send);if(sent.size()!=3)return fail(55,"sequence cut by audition release");
         r.sequenceOff(send);if(sent.size()!=6)return fail(55,"sequence shared release");}
        {ShortSender send;const auto oldStrum=r.strum;const auto oldMs=r.strumMs;const auto oldSync=r.syncTempo;const auto oldDir=r.strumDir;const auto oldLength=r.strumLength;
         r.strum=true;r.strumMs=30;r.syncTempo=false;r.strumDir=StrumDirection::Up;r.strumLength=StrumLength::OneStep;sent.clear();
         r.sequenceOn(notes,vel,3,send,1000,120,40);if(sent.size()!=1||r.pending.size()!=1)return fail(55,"sequence strum gate placement");
         r.tick(1030,send);if(sent.size()!=3||r.sequenceHeld.count()!=1)return fail(55,"sequence strum one-step");
         r.sequenceOff(send);if(sent.size()!=4||r.needsTick())return fail(55,"sequence strum release");
         r.sequenceOn(notes,vel,3,send,2000,120,200);r.stop(send);if(!r.sequenceHeld.any()||r.pending.size()!=2)return fail(55,"MAIN stop preserves sequence strum");
         r.sequenceOff(send);if(r.needsTick()||r.sequenceHeld.any())return fail(55,"gate cancels sequence strum");
         r.strum=oldStrum;r.strumMs=oldMs;r.syncTempo=oldSync;r.strumDir=oldDir;r.strumLength=oldLength;}
        g.sequenceTempo=1000;sent.clear();refreshAll();
        page(6,0,2);
        if(!g.sequence.armed()||sent.size()!=3)return fail(55,"native arrangement play");
        click(g.hwnd,gM.margin+10*gM.colPitch+gM.colW/2,gM.titleBtnY+gM.ctlH/2);
        if(!g.sequenceWindow||!IsWindow(g.sequenceWindow)||!g.sequence.armed())return fail(55,"native detached sequence");
        click(g.sequenceWindow,gM.margin+10*gM.colPitch+gM.colW/2,gM.titleBtnY+gM.ctlH/2);
        if(g.sequenceWindow||!g.sequence.armed())return fail(55,"dock retains transport");
        page(8,0,2);
        if(g.sequence.armed()||sent.size()!=6||r.sequenceHeld.any())return fail(55,"explicit sequence stop");
        // MIDI clock uses real follower and adapter with deterministic virtual arrivals.
        const auto oldClock=g.clockIn.h;const bool oldFake=g.clockIn.fake;
        g.clockIn.h=reinterpret_cast<HMIDIIN>(UINT_PTR(1));g.clockIn.fake=true;r.clock.reset();
        g.sequenceClock=1;g.sequenceTempo=120000;g.sequencePanicEpoch=r.sequencePanicEpoch;
        if(!sequencePublish()||!g.sequence.start(Scope::Sequence,id,sequenceRelease))return fail(55,"MIDI clock arm");
        uint64_t t=nowUs();g.sequenceLastUs=t;g.sequenceClockAnchored=false;sent.clear();
        sequenceAdvance(t+1);if(!sent.empty()||g.sequence.running())return fail(55,"MIDI waits for valid clock");
        auto clock=[&](uint8_t b,uint64_t us){r.clockByte(b,int64_t(us));sequenceClockByte(b,us);sequenceAdvance(us);};
        clock(0xFA,t+2);
        for(unsigned i=0;i<14;++i)clock(0xF8,t+100+i*20833);
        if(!g.sequence.running()||!r.sequenceHeld.any()||sent.size()!=3)return fail(55,"MIDI clock onset");
        clock(0xFC,t+300000);
        if(g.sequence.running()||r.sequenceHeld.any()||sent.size()!=6)return fail(55,"MIDI STOP release");
        clock(0xFB,t+400000);
        for(unsigned i=0;i<14;++i)clock(0xF8,t+401000+i*20833);
        if(!g.sequence.running()||sent.size()!=6)return fail(55,"MIDI CONTINUE no historical chase");
        clock(0xFA,t+700000);
        for(unsigned i=0;i<14;++i)clock(0xF8,t+701000+i*20833);
        if(!r.sequenceHeld.any()||sent.size()!=9)return fail(55,"MIDI START restarts");
        sequenceAdvance(t+1300000);
        if(g.sequence.running()||r.sequenceHeld.any()||sent.size()!=12)return fail(55,"MIDI clock loss releases");
        sequenceStop();g.clockIn.h=oldClock;g.clockIn.fake=oldFake;r.clock.reset();
        g.sequenceClock=0;g.sequenceTempo=120000;g.memory=oldMemory;g.sequencePanel->state.page=Page::Main;
        refreshAll();sent.clear();
        std::puts("PASS: native standalone MAIN capture, rest/drag, ARRANGE, shared ownership, persistence, pop-out/dock, INTERNAL and MIDI START/STOP/CONTINUE/loss");
    }
    return 0;
}
int sequenceSelftest(){
    g.selftest=true;g.midi=&kFakeMidi;g.strumOut.fake=true;
    applyAppDefaults(g.router);std::vector<uint32_t> sent;g.capture=&sent;
    if(!createMainWindow(false))return fail(55,"sequence native test window");
    refreshAll();const int result=sequenceSelftestFixture(sent,g.router);
    sequenceStop();sequenceDetach(false);DestroyWindow(g.hwnd);g.hwnd=nullptr;g.capture=nullptr;
    return result;
}
int selftest() {
    g.selftest = true;
    g.midi = &kFakeMidi;  // first: from here on no MIDI call can reach a real device
    g.strumOut.fake = true;  // no real timer: the strum checks below fire the armed note by hand
    applyAppDefaults(g.router);
    g.knob = KnobLearn{};
    std::vector<uint32_t> sent;
    g.capture = &sent;
    ChordRouter& r = g.router;
    // 0. Clock and wheel helpers. 200 days at a 1 GHz counter overflowed ticks * 1000 before.
    {
        const uint64_t ghz = 1000000000ull, ticks = 200ull * 86400ull * ghz + 5000000ull;  // + 5 ms
        if (ticksToMs(ticks, ghz) != 200ull * 86400000ull + 5ull) return fail(18, "clock overflows after long uptime");
        if (ticksToMs(12345, 10000000) != 1) return fail(18, "clock rounding");
        g.wheelRest = 0;
        if (wheelNotches(40) != 0 || wheelNotches(40) != 0 || wheelNotches(40) != 1) return fail(18, "small wheel steps lost");
        if (wheelNotches(-120) != -1 || wheelNotches(240) != 2 || wheelNotches(-30) != 0 || wheelNotches(-90) != -1)
            return fail(18, "wheel direction or size");
        g.wheelRest = 0;
    }
    // 37. STRUM's note sender (strum-plan.md 1.7). With the timer faked: an armed note sends nothing until it
    //     fires; a change before it fires cancels it; a note that fired is recorded before any change (a new
    //     chord or a key-up between the send and WM_APP_TICK included), so what the synth heard and sounding[]
    //     agree; the window redraws only when a note played. Then the real multimedia timer, for lateness.
    {
        App::StrumOut& so = g.strumOut;
        const unsigned rateWas = r.strumMs;
        const StrumLength lengthWas = r.strumLength;
        const uint8_t ch = static_cast<uint8_t>(r.chordChannel());
        const auto key = [&](uint8_t n, bool down) {
            ShortSender s;
            r.consume(pack(static_cast<uint8_t>((down ? 0x90 : 0x80) | ch), n, down ? 100 : 0), nowMs(), s);
        };
        const auto fireAndSettle = [&] { armStrum(); strumFire(); so.fakePosted = false; settleStrum(); };
        // Per pitch on the chord channel: the notes on minus the notes off in sent, never above 1 or below 0,
        // and the same as sounding[] at the end.
        const auto balanced = [&]() {
            int on[128]{};
            for (uint32_t m : sent) {
                const unsigned st = m & 0xF0u, n = (m >> 8) & 0x7Fu, vel = (m >> 16) & 0x7Fu;
                if ((m & 0x0Fu) != ch || (st != 0x90 && st != 0x80)) continue;
                on[n] += st == 0x90 && vel ? 1 : -1;
                if (on[n] < 0 || on[n] > 1) return false;
            }
            for (int n = 0; n < 128; ++n) if ((on[n] == 1) != r.sounding[n]) return false;
            return true;
        };
        { ShortSender s; r.setStrum(true, nowMs(), s); }
        for (int pass = 0; pass < 2; ++pass) {
            r.strumLength = pass ? StrumLength::OneStep : StrumLength::Ring;
            r.strumMs = 100;
            sent.clear();
            key(60, true);
            const size_t waiting = r.pending.size();
            if (waiting < 2) return fail(37, "STRUM: a chord should leave notes waiting");
            const size_t first = sent.size();
            armStrum();
            if (so.state != App::StrumOut::Armed || so.step.note != r.pending.front().note)
                return fail(37, "STRUM: the first waiting note should be armed");
            { ShortSender s; }  // any change before the timer fires: cancelled, nothing sent
            if (so.state != App::StrumOut::Idle || sent.size() != first || r.pending.size() != waiting)
                return fail(37, "STRUM: a cancelled note must not go out");
            r.dirty = false;
            armStrum();
            if (r.dirty) return fail(37, "STRUM: arming alone must not redraw");
            const ChordRouter::StrumStep st = so.step;
            strumFire();
            if (so.state != App::StrumOut::Sent || !so.fakePosted || sent.size() != first + st.count)
                return fail(37, "STRUM: a fired note should go out once");
            so.fakePosted = false;
            settleStrum();  // its WM_APP_TICK
            if (!r.dirty || r.pending.size() != waiting - 1 || !r.sounding[st.note] || !balanced())
                return fail(37, "STRUM: a note that went out should be recorded");
            r.dirty = false;
            if (so.state == App::StrumOut::Sent) settleStrum();  // a second, stale WM_APP_TICK
            if (r.dirty) return fail(37, "STRUM: a stale tick must not redraw");
            // The race: the timer sends, then a new chord comes before WM_APP_TICK; then again with a key-up.
            armStrum();
            strumFire();
            key(64, true);
            if (so.state != App::StrumOut::Idle || !balanced()) return fail(37, "STRUM: a note sent just before a new chord was lost");
            armStrum();
            strumFire();
            key(60, false);
            key(64, false);
            if (so.state != App::StrumOut::Idle || !balanced()) return fail(37, "STRUM: a note sent just before a key-up was lost");
            for (int guard = 0; r.needsTick() && guard < 64; ++guard) fireAndSettle();
            bool any = false;
            for (bool b : r.sounding) any = any || b;
            if (any || r.needsTick() || !balanced()) return fail(37, "STRUM: notes still sounding after every key is up");
        }
        if (so.mismatches) return fail(37, "STRUM: the router changed under an armed note");
        // The real timer: a 6-chord run at 20 ms with no window, the slot polled. The lateness goes in the log.
        so.fake = false;
        so.notes = so.duringPaint = 0;
        so.maxLateUs = so.sumLateUs = 0;
        r.strumLength = StrumLength::Ring;
        r.strumMs = 20;
        sent.clear();
        const uint8_t roots[] = {60, 62, 64, 65, 67, 69};
        for (uint8_t n : roots) {
            key(n, true);
            const uint64_t until = nowMs() + 400;
            while (nowMs() < until) {
                bool out;
                {
                    std::lock_guard<std::mutex> hold(so.lock);
                    out = so.state == App::StrumOut::Sent;
                }
                if (out) settleStrum();
                armStrum();
                if (!r.needsTick() && so.state == App::StrumOut::Idle) break;
                Sleep(0);
            }
            key(n, false);
        }
        settleStrum();
        so.fake = true;
        if (r.needsTick() || so.mismatches || !balanced()) return fail(37, "STRUM: the real timer lost or doubled a note");
        if (!so.notes) return fail(37, "STRUM: the real timer sent nothing");
        std::printf("  %s\n", strumTimingText().c_str());
        { ShortSender s; r.setStrum(false, nowMs(), s); }
        r.strumMs = rateWas;
        r.strumLength = lengthWas;
        sent.clear();
    }
    // Combined HUMANIZE and BASS CH: the actual sender, including timer races across channels.
    {
        const ChordRouter before = r;
        App::StrumOut& so = g.strumOut;
        { ShortSender s; r.stop(s); r.setBassChannel(1, s); }
        r.mode = ChordPlayMode::Fixed; r.engine.setChordType(ChordType::Major);
        r.bassNote = true; r.humanize = true; r.latch = false; r.bypass = false;
        r.inputChannel = 0; r.sendChannel = ChordRouter::kSameChannel;
        r.syncTempo = false; r.strumMs = 20;
        const auto key = [&](uint8_t n, bool down) {
            ShortSender s; r.consume(pack(down ? 0x90 : 0x80, n, down ? 90 : 0), nowMs(), s);
        };
        const auto balanced = [&]() {
            int on[16][128]{};
            for (uint32_t m : sent) {
                unsigned st=m&0xF0u, ch=m&15u, n=(m>>8)&127u, vel=(m>>16)&127u;
                if(st!=0x90 && st!=0x80) continue;
                on[ch][n] += st==0x90 && vel ? 1 : -1;
                if(on[ch][n]<0 || on[ch][n]>1) return false;
            }
            for(unsigned ch=0;ch<16;++ch) for(unsigned n=0;n<128;++n)
                if((on[ch][n]!=0)!=r.outOn(ch,static_cast<uint8_t>(n))) return false;
            return true;
        };
        for(bool strummed : {false,true}) for(auto dir : {StrumDirection::Up,StrumDirection::Down})
            for(auto length : {StrumLength::Ring,StrumLength::OneStep}) {
                r.strum=strummed; r.strumDir=dir; r.strumLength=length; sent.clear();
                key(60,true);
                if(!r.needsTick() || !balanced()) return fail(37,"Combined performance: first note or queue");
                armStrum(); strumFire(); key(64,true); // sender must settle the fired event before revoicing
                if(!balanced() || so.mismatches) return fail(37,"Combined performance: timer/revoice race");
                for(int i=0;i<32 && r.needsTick();++i){armStrum();strumFire();so.fakePosted=false;settleStrum();}
                key(60,false); key(64,false);
                if(!balanced() || r.needsTick() || so.mismatches) return fail(37,"Combined performance: release or queue");
                for(bool b:r.sounding) if(b) return fail(37,"Combined performance: chord note stranded");
                for(bool b:r.bassSounding) if(b) return fail(37,"Combined performance: bass note stranded");
                bool bassOn=false,chordOn=false;
                for(uint32_t m:sent) if((m&0xF0u)==0x90 && ((m>>16)&127u)){bassOn|=(m&15u)==1;chordOn|=(m&15u)==0;}
                if(!bassOn || !chordOn) return fail(37,"Combined performance: separate channels not heard");
            }
        r.strum=false; r.strumLength=StrumLength::Ring; sent.clear(); so.fake=false;
        key(60,true); const uint64_t until=nowMs()+250;
        while(nowMs()<until){
            bool out; {std::lock_guard<std::mutex> hold(so.lock);out=so.state==App::StrumOut::Sent;}
            if(out) settleStrum(); armStrum();
            if(!r.needsTick() && so.state==App::StrumOut::Idle) break;
            Sleep(0);
        }
        settleStrum();
        if(r.needsTick() || !r.bassSounding[48] || !r.sounding[60] || !r.sounding[64] || !r.sounding[67] || !balanced())
            return fail(37,"Combined performance: real timer lost a note");
        key(60,false); settleStrum(); so.fake=true;
        if(!balanced() || r.needsTick() || so.mismatches) return fail(37,"Combined performance: real timer release");
        r=before; sent.clear();
        printf("PASS: combined HUMANIZE/BASS CH application timer, revoice races, release and channel ownership\n");
    }

    // 1. Pass-through: pads (always), knobs K1-K4, wheels, sustain, real-time. None of these
    //    may be taken as K5 while the chord knob waits to be learned.
    const uint32_t through[] = {pack(0x99, 36, 100), pack(0x89, 36, 0), pack(0xD9, 40, 0), pack(0xB0, 7, 64),
                                pack(0xB0, 15, 3), pack(0xE0, 0, 64), pack(0xB0, 1, 9), pack(0xB0, 64, 127),
                                pack(0xF8, 0, 0), pack(0xFA, 0, 0), pack(0xFC, 0, 0)};
    for (uint32_t m : through) {
        sent.clear();
        onShortIn(m);
        if (sent.size() != 1 || sent[0] != m) return fail(1, "pass-through changed a message");
    }
    if (r.controls.knobs[0] >= 0 || !g.knob.awaitK5) return fail(1, "a stock control was taken as K5");
    // 2. SMART chord from one key, and its release.
    sent.clear();
    onShortIn(pack(0x90, 60, 100));
    if (sent.size() < 3) return fail(2, "SMART key did not play a chord");
    const size_t on = sent.size();
    std::vector<uint8_t> chordOns;
    for (uint32_t m : sent)
        if ((m & 0xF0u) == 0x90u) chordOns.push_back(static_cast<uint8_t>((m >> 8) & 0x7Fu));
    const std::string chordNames = noteNamesText(chordOns.data(), static_cast<unsigned>(chordOns.size()), g.router.middleC,
                                                   g.router.sentSpeller);
    sent.clear();
    onShortIn(pack(0x80, 60, 0));
    if (sent.size() != on) return fail(2, "chord release count differs");
    // 3. SysEx forwarded whole.
    sent.clear();
    const uint8_t sx[] = {0xF0, 0x47, 0x00, 0x23, 0x10, 0xF7};
    g.sysex.feed(sx, sizeof(sx), [](const std::vector<uint8_t>& m) { g.router.consumeSysex(m.data(), m.size(), LongSender{}); });
    if (sent.size() != sizeof(sx) || sent[0] != 0x1F0u || sent.back() != 0x1F7u) return fail(3, "SysEx not forwarded");
    // 4. Window: tiles. Hidden; no tray, no MIDI ports.
    if (!createMainWindow(false)) return fail(4, "window not created");
    refreshAll();
    const View& v = g.view;
    if (v.tiles[0].chord != "Cmaj7" || v.tiles[0].numeral != "Imaj7") return fail(4, "C tile should read Cmaj7 / Imaj7");
    if (v.tiles[9].chord != "Am7" || v.tiles[9].numeral != "vi7") return fail(4, "A tile should read Am7 / vi7");
    if (v.tiles[1].inScale || !v.tiles[2].inScale) return fail(4, "in-scale marks wrong");
    if (v.selKey != 0) return fail(4, "last played key C should be selected");
    // 19. The notes sent show with the chord and on the LAST line.
    if (v.sent != chordNames || v.sent.find("C4") == std::string::npos) return fail(19, "sent notes not shown with the chord");
    if (v.lastLine.find(capsKeepChords("notes: " + chordNames)) == std::string::npos) return fail(19, "sent notes missing from the LAST line");
    // 19b. The tray's "Middle C name" renames the notes shown, nothing else; back to C4 after.
    onTrayCommand(T_MIDDLEC0 + 2);
    if (g.router.middleC != 5u || v.sent != noteNamesText(chordOns.data(), static_cast<unsigned>(chordOns.size()), 5, g.router.sentSpeller) ||
        v.sent.find("C5") == std::string::npos || settingsText().find("\nmiddlec=5\n") == std::string::npos)
        return fail(19, "Middle C name C5 not shown or not saved");
    onTrayCommand(T_MIDDLEC0 + 1);
    if (g.router.middleC != 4u || v.sent != chordNames) return fail(19, "Middle C name C4 not restored");
    // 5. A tile click lists its chords, grouped.
    act(C_TILE0 + 9);
    if (v.selKey != 9 || v.rows.empty() || !v.rows[0].header) return fail(5, "A list missing or not grouped");
    if (v.rows[0].name.find("Main") != 0) return fail(5, "first group should be Main");
    if (v.listCursor < 0 || !v.rows[static_cast<size_t>(v.listCursor)].current) return fail(5, "list cursor not on the playing chord");
    if (!snapshot(g_snapshot)) return fail(13, "snapshot not written");
    // 6. Choosing from the list, and RESET NOTE.
    size_t pick = 0;
    for (size_t i = 0; i < v.rows.size() && !pick; ++i)
        if (!v.rows[i].header && !v.rows[i].current) pick = i;
    if (!pick) return fail(6, "no other chord to choose");
    const std::string want = v.rows[pick].name;
    g.view.listCursor = static_cast<int>(pick);
    act(C_LIST);
    if (v.tiles[9].chord != want + " *") return fail(6, "choosing from the list did not change A's chord");
    act(C_RESET_NOTE);
    if (v.tiles[9].chord != "Am7") return fail(6, "reset did not restore A's default");
    // 20. VOICING lists every style; Rootless leaves the root out, and BASS puts it back underneath.
    {
        const std::vector<std::string> vs = choicesFor(C_VOICING);
        if (vs.size() != static_cast<size_t>(VoicingStyle::Count) || vs[4] != "Drop-2" || vs[5] != "Rootless")
            return fail(20, "VOICING should list Drop-2 and Rootless");
        setChoice(C_VOICING, 5);
        refreshAll();
        if (r.style != VoicingStyle::Rootless || v.voicing != "Rootless") return fail(20, "VOICING did not pick Rootless");
        sent.clear();
        onShortIn(pack(0x90, 60, 100));
        for (uint32_t m : sent)
            if ((m & 0xF0u) == 0x90u && ((m >> 8) & 0x7Fu) % 12u == 0u) return fail(20, "Rootless sent the root");
        onShortIn(pack(0x80, 60, 0));
        r.bassNote = true;
        sent.clear();
        onShortIn(pack(0x90, 60, 100));
        if (sent.empty() || ((sent[0] >> 8) & 0x7Fu) % 12u != 0u) return fail(20, "BASS should add the root under Rootless");
        onShortIn(pack(0x80, 60, 0));
        r.bassNote = false;
        setChoice(C_VOICING, static_cast<int>(VoicingStyle::Smooth));
        sent.clear();
    }
    // 21. LEAD TO vi: E's list gains chords that lead into Am; choosing E7b9 sends its F; Off plays E's default.
    {
        const std::vector<std::string> ts = choicesFor(C_TARGET, &r);
        if (ts.size() < 7 || ts[0] != "Off" || ts[6] != "vi (Am)") return fail(21, "LEAD TO choices wrong");
        setChoice(C_TARGET, 6);
        refreshAll();  // the keys played in step 20 move the list first; then the tile click picks E
        act(C_TILE0 + 4);
        if (v.target != "vi (Am)") return fail(21, "LEAD TO not shown");
        int leadRow = -1;
        for (size_t i = 0; i < v.rows.size(); ++i)
            if (!v.rows[i].header && v.rows[i].numeral == "V7b9/vi" && v.rows[i].purpose == capsKeepChords("secondary dominant (V of Am)"))
                leadRow = static_cast<int>(i);
        if (leadRow < 0) return fail(21, "E's list has no V7b9/vi");
        g.view.listCursor = leadRow;
        act(C_LIST);
        if (v.tiles[4].chord.find(" *") == std::string::npos) return fail(21, "choosing the lead chord did not change E");
        auto sendsF = [&]() {
            sent.clear();
            onShortIn(pack(0x90, 64, 100));
            bool f = false;
            for (uint32_t m : sent) f = f || ((m & 0xF0u) == 0x90u && ((m >> 8) & 0x7Fu) % 12u == 5u);
            onShortIn(pack(0x80, 64, 0));
            return f;
        };
        if (!sendsF()) return fail(21, "E7b9 did not send F");
        setChoice(C_TARGET, 0);
        refreshAll();
        if (v.target != "Off" || sendsF()) return fail(21, "with LEAD TO off, E should play its default");
        act(C_RESET_NOTE);
        sent.clear();
    }
    // 22. Presets, in a temporary folder (never the real presets): names made file-safe, typing in the
    //     NAME field, Enter saves, REPLACE PRESET shows before a preset is replaced, loading releases every
    //     sounding note and keeps ports and OFF, DELETE PRESET needs CONFIRM DELETE as the very next press.
    {
        wchar_t tmp[MAX_PATH];
        const DWORD tn = GetTempPathW(MAX_PATH, tmp);
        const std::string top = narrow(std::wstring(tmp, tn)) + "leia-selftest-" + std::to_string(GetCurrentProcessId());
        std::error_code ec;
        std::filesystem::remove_all(u8p(top), ec);
        g.presetDir = top + "\\presets";
        auto failP = [&](const char* what) {
            std::error_code e;
            std::filesystem::remove_all(u8p(top), e);
            g.presetDir.clear();
            return fail(22, what);
        };
        if (sanitizePresetName("  My/Song: A?  ") != "MySong A" || !sanitizePresetName("CON").empty() ||
            !sanitizePresetName("nul.txt").empty() || !sanitizePresetName(" ... ").empty() ||
            sanitizePresetName(std::string(40, 'x')).size() != kPresetNameMax)
            return failP("preset names not made file-safe");
        g.view.preset.clear();
        g.view.presetName.clear();
        presetNameChanged();
        // PRESET's panel as the app runs it, its picks made straight (presetPanelPick; SAVE's drop-down
        // returns g.testPick).
        std::vector<std::string> pnames;
        auto panelPick = [&](int cmd) {
            pnames = listPresets(g.presetDir);
            PopupMenu pm = PopupMenu::presetPanel(presetMenu(pnames, v.preset), Rect{0, 0, 1 << 12, 728}, presetActs(v));
            return presetPanelPick(pm, pnames, cmd, nullptr);
        };
        // Typed into NAME in the PRESET panel: / and Tab are refused, Backspace takes the x off.
        for (char ch : std::string("Song/1x")) typePresetName(static_cast<unsigned char>(ch));
        typePresetName(8);
        if (typePresetName(9) || v.presetName != "Song1") return failP("typing the preset name");
        if (presetExists(g.presetDir, "Song1")) return failP("typing the name saved a preset");
        {
            const std::vector<Control> cs = controls(v);
            if (cs[C_SAVE].label != "SAVE PRESET" || !cs[C_SAVE].enabled || cs[C_DELETE].enabled)
                return failP("SAVE should be ready and DELETE off for a new name");
        }
        {
            const std::string before = saveIni(r); const std::string current = v.preset;
            std::string name, error, name2, stored; PresetReadReport report;
            const auto shared = sharedPresetText(r, "Sharing test", false);
            if (!importSharedPreset(g.presetDir, shared, name, error, report) || name != "Sharing test") return failP(("preset import failed: " + error).c_str());
            if (!importSharedPreset(g.presetDir, shared, name2, error, report) || name2 != "Sharing test (2)") return failP("preset collision failed");
            if (!loadPresetFile(g.presetDir, name, stored) || stored != shared || presetTextHasKey(stored)) return failP("import changed the shared text");
            if (importSharedPreset(g.presetDir, "not a preset", stored, error, report)) return failP("invalid clipboard text imported");
            if (saveIni(r) != before || v.preset != current) return failP("import changed the playing configuration");
            if (!deletePreset(g.presetDir, name) || !deletePreset(g.presetDir, name2)) return failP("could not clean up import tests");
        }
        const std::string inPort = r.inputPort, outPort = r.outputPort;
        const bool wasBypass = r.bypass, wasLatch = r.latch;
        const unsigned savedTonic = r.map.settings().tonic;
        g.testPick = -1;
        panelPick(PA_SAVE_ENTER);  // Enter on NAME: the SAVE drop-down, closed: nothing saved
        if (presetExists(g.presetDir, "Song1")) return failP("closing SAVE's drop-down saved a preset");
        g.testPick = 0;
        if (panelPick(PA_SAVE_ENTER)) return failP("Enter on NAME should keep the panel open");
        refreshAll();
        if (!presetExists(g.presetDir, "Song1") || v.preset != "Song1") return failP("Enter did not save the preset");
        // Enter on a saved name asks first (audit bug 1): CONFIRM REPLACE, then the drop-down.
        {
            std::string before, after;
            loadPresetFile(g.presetDir, "Song1", before);
            panelPick(PA_SAVE_ENTER);
            loadPresetFile(g.presetDir, "Song1", after);
            if (!v.replaceArmed || !presetActs(v).replaceArmed || after != before) return failP("Enter on a saved name should ask CONFIRM REPLACE");
            panelPick(PA_NAME);
            if (v.replaceArmed) return failP("another pick should cancel CONFIRM REPLACE");
            g.view.presetName.clear();
            presetNameChanged();
            if (panelPick(PA_SAVE_ENTER) || listPresets(g.presetDir) != std::vector<std::string>{"Song1"})
                return failP("Enter on an empty NAME should save nothing and keep the panel open");
            g.view.presetName = "Song1";
            presetNameChanged();
        }
        if (controls(v)[C_SAVE].label != "REPLACE PRESET") return failP("SAVE should read REPLACE PRESET for a saved name");
        if (settingsText().find("\npreset=Song1\n") == std::string::npos) return failP("last preset not in the settings file");
        // Change the setup, latch one chord and hold another key, then load: everything sounding stops.
        setTonic((savedTonic + 2) % 12);
        r.latch = true;
        sent.clear();
        onShortIn(pack(0x90, 62, 100));
        onShortIn(pack(0x80, 62, 0));
        onShortIn(pack(0x90, 60, 100));
        int balance[128] = {};
        auto count = [&]() {
            for (uint32_t m : sent) {
                const uint32_t st = m & 0xF0u, note = (m >> 8) & 0x7Fu, vel = (m >> 16) & 0x7Fu;
                if (st == 0x90u && vel) ++balance[note];
                else if (st == 0x80u || st == 0x90u) --balance[note];
            }
            sent.clear();
        };
        count();
        bool sounding = false;
        for (int b : balance) sounding = sounding || b > 0;
        if (!sounding) return failP("test chord did not sound");
        if (!loadPresetNamed("Song1")) return failP("preset did not load");
        count();
        for (int b : balance)
            if (b != 0) return failP("a note kept sounding (or got two note-offs) when the preset loaded");
        onShortIn(pack(0x80, 60, 0));
        if (!sent.empty()) return failP("the key let go after loading sent another note-off");
        if (r.map.settings().tonic != savedTonic || !r.latch) return failP("preset did not restore its saved key and preserve active latch");
        r.latch = wasLatch;  // restore the fixture for the following unrelated checks
        if (r.inputPort != inPort || r.outputPort != outPort || r.bypass != wasBypass) return failP("preset changed the ports or OFF");
        refreshAll();
        if (v.preset != "Song1" || v.lastLine.find(capsKeepChords("Preset loaded: Song1")) == std::string::npos) return failP("loaded preset not shown");
        // A file of the typed name that appeared after the name was typed: SAVE turns into REPLACE PRESET first.
        g.view.presetName = "Other";
        presetNameChanged();
        if (!savePreset(g.presetDir, "Other", "# made by hand\n")) return failP("could not write the test file");
        g.testPick = 0;
        act(C_SAVE);
        std::string text;
        if (!loadPresetFile(g.presetDir, "Other", text) || text != "# made by hand\n" || controls(v)[C_SAVE].label != "REPLACE PRESET")
            return failP("SAVE replaced a preset without showing REPLACE PRESET");
        g.testPick = 0;
        act(C_SAVE);
        if (!loadPresetFile(g.presetDir, "Other", text) || text == "# made by hand\n") return failP("REPLACE PRESET did not replace it");
        if (listPresets(g.presetDir) != std::vector<std::string>{"Other", "Song1"}) return failP("preset list wrong");
        // DELETE, CONFIRM; any other button in between keeps the preset.
        act(C_DELETE);
        if (!v.deleteArmed || controls(v)[C_DELETE].label != "CONFIRM DELETE" || !presetExists(g.presetDir, "Other"))
            return failP("DELETE should ask for CONFIRM first");
        act(C_BASS);
        act(C_BASS);
        if (v.deleteArmed || !presetExists(g.presetDir, "Other")) return failP("another button should cancel DELETE");
        act(C_DELETE);
        act(C_DELETE);
        if (presetExists(g.presetDir, "Other") || controls(v)[C_DELETE].enabled || controls(v)[C_SAVE].label != "SAVE PRESET")
            return failP("CONFIRM did not delete the preset");
        if (listPresets(g.presetDir) != std::vector<std::string>{"Song1"}) return failP("preset list after delete");
        // In the panel DELETE acts on the lit preset, never the typed name (audit bug 5), and any other pick
        // disarms it.
        if (!loadPresetNamed("Song1")) return failP("Song1 did not load for the panel's DELETE");
        g.view.presetName = "Typed";
        presetNameChanged();
        panelPick(PA_DELETE);
        if (!v.deleteArmed || g.deleteArmedName != "Song1") return failP("the panel's DELETE should arm for the lit preset");
        panelPick(PA_NAME);
        if (v.deleteArmed || !presetExists(g.presetDir, "Song1")) return failP("another pick should cancel the panel's DELETE");
        g.view.presetName = "Song1";
        presetNameChanged();
        // A built-in: the KEY stays, it plays, nothing is written to the folder, and it cannot be deleted.
        {
            const std::string setup = presetText(r);  // put back afterwards
            const BuiltinPreset& b = kBuiltinPresets[0];
            setTonic(5);
            loadBuiltin(b);
            refreshAll();
            if (r.map.settings().tonic != 5u) return failP("a built-in preset changed the KEY");
            if (v.preset != b.name || v.lastLine.find(capsKeepChords("Built-in preset loaded: " + builtinLabel(b))) == std::string::npos)
                return failP("loaded built-in not shown");
            if (listPresets(g.presetDir) != std::vector<std::string>{"Song1"}) return failP("a built-in was written to the folder");
            if (settingsText().find("\npreset=" + std::string(b.name) + "\n") == std::string::npos)
                return failP("last built-in not in the settings file");
            sent.clear();
            onShortIn(pack(0x90, 64, 100));
            onShortIn(pack(0x80, 64, 0));
            if (sent.size() < 4) return failP("a built-in played no chord");
            if (controls(v)[C_DELETE].enabled) return failP("DELETE should be off for a built-in");
            panelPick(PA_DELETE);  // the panel opens with the built-in lit
            panelPick(PA_DELETE);
            refreshAll();
            if (v.deleteArmed || v.lastLine.find(capsKeepChords("Built-in presets cannot be deleted")) == std::string::npos)
                return failP("deleting a built-in was not refused");
            sent.clear();
            applyPresetText(setup, r);
        }
        // SAVE without KEY (Q72, as in d144fc2): closing the SAVE menu saves nothing; Without KEY writes no
        // tonic= line; it loads in the KEY that is set; SAVE then ticks Without KEY, and Enter keeps that form.
        {
            const std::string setup = presetText(r);
            const unsigned before = r.map.settings().tonic, other = (before + 7u) % 12u;
            g.view.presetName = "Any key";
            presetNameChanged();
            act(C_SAVE);
            if (presetExists(g.presetDir, "Any key")) return failP("closing the SAVE menu saved a preset");
            if (!saveWithKeyDefault() || saveChoices().size() != 2) return failP("a new preset should save with its KEY");
            g.testPick = 1;
            act(C_SAVE);
            std::string nk;
            if (!loadPresetFile(g.presetDir, "Any key", nk) || presetTextHasKey(nk) || nk.find("\ntonic=") != std::string::npos ||
                nk.find("scale=") == std::string::npos)
                return failP("SAVE without KEY wrote a KEY line");
            if (saveWithKeyDefault()) return failP("a preset saved without KEY should save that way again");
            setTonic(other);
            if (!loadPresetNamed("Any key")) return failP("preset without KEY did not load");
            refreshAll();
            if (r.map.settings().tonic != other) return failP("a preset without KEY changed the KEY");
            if (v.lastLine.find(capsKeepChords("(no KEY: plays in ")) == std::string::npos) return failP("no-KEY load not shown");
            panelPick(PA_SAVE_ENTER);  // CONFIRM REPLACE
            g.testPick = saveWithKeyDefault() ? 0 : 1;  // the drop-down opens on Without KEY
            panelPick(PA_SAVE_ENTER);
            if (!loadPresetFile(g.presetDir, "Any key", nk) || presetTextHasKey(nk)) return failP("Enter put a KEY into a no-KEY preset");
            setTonic(before);
            if (!deletePreset(g.presetDir, "Any key")) return failP("could not remove the no-KEY test preset");
            applyPresetText(setup, r);
            g.view.presetName = "Song1";
            presetNameChanged();
            refreshAll();
        }
        // Mouse wheel over PRESET: down = the next preset in menu order (USER, then the groups), up = back,
        // wrapping at the ends; each step loads the preset and shows its name.
        {
            const std::string setup = presetText(r);
            if (!loadPresetNamed("Song1")) return failP("preset did not load for the wheel");
            refreshAll();
            const Control pc = controls(v)[C_PRESET];
            const int cx = pc.r.x + pc.r.w / 2, cy = pc.r.y + pc.r.h / 2;
            const PresetMenu pm = presetMenu(listPresets(g.presetDir), "Song1");
            const BuiltinPreset& first = kBuiltinPresets[pm.order[1].index];
            const BuiltinPreset& last = kBuiltinPresets[pm.order.back().index];
            g.view.focus = C_SMART;
            onWheel(cx, cy, -1);
            // First wheel tick must load a preset even with focus on SMART.
            if (v.preset != first.name || v.lastLine.find(capsKeepChords("Built-in preset loaded: " + builtinLabel(first))) == std::string::npos ||
                controls(v)[C_PRESET].value != first.name)
                return failP("wheel down over PRESET did not load the next preset");
            onWheel(cx, cy, 1);
            if (v.preset != "Song1" || v.lastLine.find(capsKeepChords("Preset loaded: Song1")) == std::string::npos)
                return failP("wheel up over PRESET did not go back");
            onWheel(cx, cy, 1);
            if (v.preset != last.name) return failP("wheel up from the first preset did not wrap to the last");
            onWheel(cx, cy, -1);
            if (v.preset != "Song1") return failP("wheel down from the last preset did not wrap to the first");
            // A preset load can be undone (C27) from the PRESET drop-down's UNDO PRESET LOAD row (Q157). UNDO PIN
            // keeps its name and only undoes pins (bug 8): pressing it after a load leaves the load alone.
            g.loadUndo.valid = false;  // the wheel loads above were one browse: start a new one from Song1
            const std::string song1 = presetText(r);
            onWheel(cx, cy, -1);
            refreshAll();
            if (!v.undoLoad || !presetActs(v).undoLoad || controls(v)[C_UNDO].label != "UNDO PIN")
                return failP("after a preset load UNDO PRESET LOAD should be ready and UNDO PIN keep its name");
            act(C_UNDO);
            refreshAll();
            if (!v.undoLoad || v.preset == "Song1" || controls(v)[C_UNDO].label != "UNDO PIN")
                return failP("UNDO PIN undid a preset load");
            onWheel(cx, cy, -1);  // still browsing: the undo keeps the setup from before the first load
            refreshAll();
            if (!v.undoLoad || v.preset == "Song1") return failP("a second wheel load should keep UNDO PRESET LOAD ready");
            undoPresetLoad();
            refreshAll();
            if (v.preset != "Song1" || presetText(r) != song1 || v.undoLoad || v.lastLine.find(capsKeepChords("Preset load undone")) == std::string::npos)
                return failP("UNDO PRESET LOAD did not go back to the setup from before the browsing");
            onWheel(cx, cy, -1);
            setTonic((r.map.settings().tonic + 1) % 12);
            refreshAll();
            if (v.undoLoad) return failP("a change after a preset load should end UNDO PRESET LOAD");
            // INIT PRESET uses the real panel action. It resets musical settings,
            // preserves local settings and memory, and has its own undo point.
            {
                const ChordRouter original=r;
                const auto originalMemory=g.memory;
                const auto originalPreset=v.preset, originalName=v.presetName;
                r.mode=ChordPlayMode::Sketch;
                r.bypass=false;
                r.map.setTonic(8);
                r.bassNote=r.latch=r.strum=r.humanize=true;
                r.sketchStart=62;
                const uint8_t pitches[]={60,64,67};
                r.pins.set(60,pitches,3,"C");
                g.memory.store(makeMemoryNote(69,91));
                g.view.preset="Song1"; g.view.presetName="Song1";
                const auto prior=saveIni(r);
                const auto priorPins=r.pins.saveLines();
                const auto priorItems=g.memory.items();
                const auto priorPresets=listPresets(g.presetDir);
                ChordRouter defaults; applyAppDefaults(defaults);
                g.loadUndo.valid=true; g.loadUndo.after=prior;
                g.loadUndo.before=presetText(defaults);
                panelPick(PA_INIT); refreshAll();
                if(presetText(r)!=presetText(defaults) || r.mode!=ChordPlayMode::Smart ||
                   !v.preset.empty() || !v.presetName.empty() || !v.undoLoad ||
                   r.pins.saveLines()!=priorPins || g.memory.items()!=priorItems ||
                   listPresets(g.presetDir)!=priorPresets || r.sketchStart!=62)
                    return failP("INIT PRESET resets musical settings and preserves personal data");
                panelPick(PA_UNDO_LOAD); refreshAll();
                if(saveIni(r)!=prior || v.preset!="Song1" || v.presetName!="Song1" || v.undoLoad ||
                   g.memory.items()!=priorItems || listPresets(g.presetDir)!=priorPresets)
                    return failP("INIT PRESET undo restores immediate prior setup");
                r=original; g.memory=originalMemory;
                g.view.preset=originalPreset; g.view.presetName=originalName; presetNameChanged();
                g.loadUndo.valid=false;
                printf("PASS: INIT PRESET, defaults, local settings, pins, sketch, saved presets and immediate undo\n");
            }
            g.view.focus = C_SMART;
            sent.clear();
            applyPresetText(setup, r);
        }
        std::filesystem::remove_all(u8p(top), ec);
        g.presetDir.clear();
        g.view.preset.clear();
        g.view.presetName.clear();
        presetNameChanged();
        g.view.focus = C_SMART;
        refreshAll();
        sent.clear();
    }
    // 7-8. Modes.
    act(C_FREE);
    if (r.mode != ChordPlayMode::Free || v.rows.empty() || v.rows[0].name != "Major") return fail(7, "FREE view");
    act(C_OFF);
    sent.clear();
    onShortIn(pack(0x90, 64, 90));
    if (!r.bypass || sent.size() != 1 || sent[0] != pack(0x90, 64, 90)) return fail(8, "OFF should pass keys raw");
    act(C_SMART);
    sent.clear();
    onShortIn(pack(0x80, 64, 0));
    if (r.bypass || sent.size() != 1 || sent[0] != pack(0x80, 64, 0)) return fail(8, "key held across OFF not released raw");
    // 9. Chord knob: waits for K5, learns any knob, clears.
    if (v.knobText != "CHORD SELECT: K5: turn it once to learn") return fail(9, "knob box should wait for K5");
    sent.clear();
    onShortIn(pack(0xB0, 16, 70));
    refreshAll();
    if (r.controls.knobs[0] != 16 || r.controls.knobChannel != 0 || v.knobText != "CHORD SELECT: K5 (CC 16, ch 1)")
        return fail(9, "first unknown knob should be learned as K5");
    if (sent.size() != 1 || sent[0] != pack(0xB0, 16, 0)) return fail(9, "learning should send that CC at 0 once, not the move");
    sent.clear();
    onShortIn(pack(0xB0, 16, 71));
    if (!sent.empty()) return fail(9, "the chord knob should no longer pass through");
    // The chord list follows the knob: the cursor moves to the new chord and the list scrolls to show it.
    onShortIn(pack(0x90, 60, 100));
    onShortIn(pack(0x80, 60, 0));
    refreshAll();
    // The list was on A (a tile click); pressing C again, even as the same key as before, shows C's list.
    if (v.selKey != static_cast<int>(r.targetKey(60) % 12)) return fail(9, "pressing a key again should show its chord list");
    {
        const int startRow = currentRow(v.rows);
        for (int val = 72; val <= 127; ++val) {  // a long turn, then the knob held at its end
            onShortIn(pack(0xB0, 16, static_cast<uint8_t>(val)));
            refreshAll();
        }
        for (int i = 0; i < 12; ++i) {
            onShortIn(pack(0xB0, 16, 127));
            refreshAll();
        }
        const int cur = currentRow(v.rows);
        if (cur <= startRow || cur < kListRows || v.listCursor != cur || cur < v.listTop || cur >= v.listTop + kListRows)
            return fail(9, "the chord list should follow the chord knob and scroll to it");
        std::printf("  knob follow: row %d -> %d, list top %d\n", startRow, cur, v.listTop);
    }
    sent.clear();
    onShortIn(pack(0xB0, 7, 50));
    if (sent.size() != 1 || sent[0] != pack(0xB0, 7, 50)) return fail(9, "K1 should still pass through");
    act(C_LEARN);
    if (!g.knob.learning || v.knobText != "CHORD SELECT: Learning: move a control") return fail(9, "LEARN should wait for a knob");
    onShortIn(pack(0xE0, 0, 64));  // something unlearnable: LEARN keeps waiting and says what it heard
    refreshAll();
    if (!g.knob.learning || v.lastLine.find(capsKeepChords("Learn heard pitch bend ch 1")) == std::string::npos)
        return fail(9, "LEARN should say what it heard when it cannot learn it");
    sent.clear();
    onShortIn(pack(0xB1, 20, 5));
    refreshAll();
    if (v.knobText != "CHORD SELECT: CC 20 ch 2" || sent.size() != 1) return fail(9, "LEARN should take CC 20 on channel 2");
    act(C_CLEAR);
    sent.clear();
    onShortIn(pack(0xB1, 20, 6));
    if (v.knobText != "CHORD SELECT: None" || sent.size() != 1 || sent[0] != pack(0xB1, 20, 6)) return fail(9, "CLEAR should free the knob");
    act(C_LEARN);
    onShortIn(pack(0xB1, 20, 7));
    refreshAll();
    if (v.knobText != "CHORD SELECT: CC 20 ch 2") return fail(9, "relearn");
    // 10. Settings file round trip, with the window lines.
    {
        const std::string file = saveIni(r) + guiIni(true, 2, g.knob);
        ChordRouter copy;
        applyAppDefaults(copy);
        KnobLearn k;
        GuiPrefs p;
        const std::string rest = splitGuiIni(file, p, k);
        if (loadIni(rest, copy) != 0) return fail(11, "settings file has lines the router rejects");
        finishKnobLoad(copy, k, p);
        if (!p.light || !p.themeSet || p.zoom != 2 || saveIni(copy) != saveIni(r) || knobText(copy, k) != knobText(r, g.knob))
            return fail(11, "settings round trip");
        ChordRouter t, t2;
        applyAppDefaults(t);
        applyAppDefaults(t2);
        KnobLearn tk, tk2;
        GuiPrefs tp;
        if (!knobLearnCc(t, tk, 0, 16)) return fail(11, "K5 learn");
        if (loadIni(splitGuiIni(saveIni(t) + guiIni(false, 0, tk), tp, tk2), t2) != 0) return fail(11, "K5 settings");
        finishKnobLoad(t2, tk2, tp);
        if (knobText(t2, tk2) != "K5 (CC 16, ch 1)" || tp.light || tp.zoom != 0) return fail(11, "K5 round trip");
    }
    // 11. Keyboard: arrows, Tab, Enter / Space; every focusable control is reachable with Tab.
    g.view.focus = C_OFF;
    onKey(VK_RIGHT, 0);
    if (v.focus != C_SMART) return fail(12, "Right from OFF should reach SMART");
    g.view.focus = C_FREE;
    onKey(VK_RETURN, 0);
    if (r.mode != ChordPlayMode::Free) return fail(12, "Enter should press FREE");
    g.view.focus = C_SMART;
    onKey(VK_SPACE, 0);
    if (r.mode != ChordPlayMode::Smart) return fail(12, "Space should press SMART");
    {
        std::vector<bool> seen(C_COUNT, false);
        for (int i = 0; i < C_COUNT * 2; ++i) {
            onKey(VK_TAB, 0);
            seen[static_cast<size_t>(v.focus)] = true;
        }
        const std::vector<Control> cs = controls(v);
        for (const Control& c : cs)
            if (canFocus(c) && !seen[static_cast<size_t>(c.id)]) return fail(12, "a control cannot be reached with Tab");
    }
    g.view.focus = C_LIST;
    const int before = v.listCursor;
    onKey(VK_DOWN, 0);
    if (v.listCursor == before || v.rows[static_cast<size_t>(v.listCursor)].header) return fail(12, "Down should move in the list");
    {  // M102: a click on STRUM moves the focus there with no ring; Tab (a focus key) shows the ring again
        auto ringShown = [&](int id) {
            const Rect f = inset(controls(v)[static_cast<size_t>(id)].r, -gM.focusOut);
            refreshAll();
            return g.canvas.at(f.x, f.y + f.h / 2) == R_TEXT && g.canvas.at(f.x + 1, f.y + f.h / 2) == R_TEXT;
        };
        if (!v.focusCues || !ringShown(v.focus)) return fail(12, "after the arrow key the focus ring should show");
        const Rect sr = controls(v)[C_STRUM].r;
        const int strumX = sr.x + sr.w / 2, strumY = sr.y + sr.h / 2;
        const bool strumWas = r.strum;
        onMouseDown(strumX, strumY);
        onMouseUp(strumX, strumY);
        if (v.focus != C_STRUM || v.focusCues || ringShown(C_STRUM)) return fail(12, "a click on STRUM should hide the focus ring");
        onKey(VK_TAB, 0);
        if (!v.focusCues || v.focus == C_STRUM || !ringShown(v.focus)) return fail(12, "Tab after a click should show the focus ring");
        if (r.strum != strumWas) act(C_STRUM);
        refreshAll();
    }
    // 12. Theme: MENU > DARK / LIGHT and the logo switch it; MENU > a size picks that size; MENU > STAY IN TRAY
    //     makes the close button hide instead of quit; closing the menu without a choice does nothing.
    const bool wasLight = g.light;
    auto menuPick = [&](int item, int then = -1) {  // then: the row a drop-down's list picks
        g.testPick = item;
        g.testThen = then;
        act(C_MENU);
        refreshAll();
    };
    auto menuOn = [&](int cmd) { return titleMenuPopup(v).cells[static_cast<size_t>(cmd)].on; };
    {
        const Popup pm = titleMenuPopup(v);
        if (pm.cells.size() != MC_COUNT || pm.cells[MC_DARK].label != "DARK" || pm.cells[MC_LIGHT].label != "LIGHT" ||
            pm.cells[MC_ZOOM0].label != "1X" || pm.cells[MC_CONTROL_COLOURS].label != "COLOUR-CODED CONTROLS" || pm.cells[MC_PLAY_PAD].label != "PLAY PAD" ||
            pm.cells[MC_REMEMBER].label != "REMEMBER SETTINGS" || pm.cells[MC_TRAY_ON_CLOSE].label != "X HIDES TO TRAY" ||
            pm.cells[MC_STARTUP].label != "OPEN LEIA ON STARTUP" || pm.cells[MC_QUIT].label != "QUIT" ||
            pm.cells[MC_OPEN_EXPORTS].label != "OPEN EXPORTS FOLDER")
            return fail(14, "MENU should hold DARK, LIGHT, the sizes, PLAY PAD, the SKETCH, MIDI and APP groups");
        if (!g.remember || g.trayOnClose || !menuOn(MC_REMEMBER) || menuOn(MC_TRAY_ON_CLOSE))
            return fail(14, "Remember settings should start on and Stay in tray when closed off");
    }
    menuPick(g.light ? MC_DARK : MC_LIGHT);
    if (g.light == wasLight || v.light == wasLight) return fail(14, "MENU > DARK / LIGHT should switch the theme");
    if (!menuOn(g.light ? MC_LIGHT : MC_DARK) || menuOn(g.light ? MC_DARK : MC_LIGHT))
        return fail(14, "MENU should light the theme in use");
    act(C_LOGO);
    if (g.light != wasLight) return fail(14, "the logo should switch the theme back");
    const bool coloursWas=g.controlColours;
    menuPick(MC_CONTROL_COLOURS);
    if(g.controlColours==coloursWas||v.controlColours!=g.controlColours||menuOn(MC_CONTROL_COLOURS)!=g.controlColours)return fail(14,"colour preference did not toggle");
    menuPick(MC_CONTROL_COLOURS);
    if(g.controlColours!=coloursWas||v.controlColours!=coloursWas)return fail(14,"colour preference did not restore");
    {
        const int zoomWas = g.zoomPicked ? g.zoomChosen : g.zoom;  // the size picked (the shown size may be 1X)
        const bool pickedWas = g.zoomPicked;
        const int zoomTo = nextZoom(zoomWas, zoomFits);
        menuPick(MC_ZOOM0 + zoomTo);
        if (g.zoomChosen != zoomTo || g.zoom != shownZoom() || r.log.empty() || r.log.back().rfind("ZOOM ", 0) != 0)
            return fail(14, "MENU > a size should pick it and say so");
        if (!menuOn(MC_ZOOM0 + g.zoomChosen)) return fail(14, "MENU should light the size in use");
        g.zoomChosen = zoomWas;
        g.zoomPicked = pickedWas;
        applyZoom();
        const unsigned hidesWas = g.hides;
        if (closeToTray() || g.hides != hidesWas) return fail(14, "the close button should quit while Stay in tray is off");
        menuPick(MC_TRAY_ON_CLOSE);
        if (!g.trayOnClose || !v.trayOnClose || !menuOn(MC_TRAY_ON_CLOSE))
            return fail(14, "MENU > STAY IN TRAY should tick it");
        const bool trayWas = g.trayAdded;
        g.trayAdded = false;
        if (closeToTray() || g.hides != hidesWas) return fail(14, "the close button should quit when there is no tray icon");
        g.trayAdded = true;
        const bool hid = closeToTray();
        g.trayAdded = trayWas;
        if (!hid || g.hides != hidesWas + 1) return fail(14, "the close button should hide while Stay in tray is on");
        menuPick(MC_TRAY_ON_CLOSE);
        if (g.trayOnClose || menuOn(MC_TRAY_ON_CLOSE)) return fail(14, "a second pick should untick it");
        const bool lightNow = g.light;
        menuPick(-1);
        if (g.light != lightNow || g.zoom != zoomWas || g.trayOnClose || !g.remember)
            return fail(14, "MENU closed without a choice should change nothing");
        // MENU > MIDI: KEYBOARD CHANNEL: 1 and SEND CHANNEL: SAME by default, each a drop-down (1-16, then ANY /
        // SAME); a row picked from its list sets the channel and saves it, a list closed changes nothing.
        const auto menuValue = [&](int cmd) { return titleMenuPopup(v).cells[static_cast<size_t>(cmd)].value; };
        if (r.inputChannel != 0 || r.sendChannel != ChordRouter::kSameChannel || menuValue(MC_KEYS_CH) != "1" ||
            menuValue(MC_SEND_CH) != "SAME" || titleMenuPopup(v).cells[MC_KEYS_CH].kind != Kind::Picker)
            return fail(14, "MENU > MIDI should start at KEYBOARD CHANNEL: 1 and SEND CHANNEL: SAME, both drop-downs");
        if (menuValue(MC_BASS_CH) != "SAME" || !titleMenuKeeps(MC_BASS_CH)) return fail(14, "Bass channel default or menu behavior");
        menuPick(MC_BASS_CH, 2);
        if (r.bassChannel != 2 || menuValue(MC_BASS_CH) != "3" || settingsText().find("basschannel=3\n") == std::string::npos) return fail(14, "Bass channel pick and persistence");
        menuPick(MC_BASS_CH, -1);
        if (r.bassChannel != 2) return fail(14, "Bass channel cancel changed setting");
        menuPick(MC_BASS_CH, 16);
        if (r.bassChannel != 16 || menuValue(MC_BASS_CH) != "SAME") return fail(14, "Bass channel SAME");
        const bool humanWas = r.humanize;
        act(C_HUMANIZE);
        if (r.humanize == humanWas || controls(v)[C_HUMANIZE].on != r.humanize) return fail(14, "Humanize control not bound");
        act(C_HUMANIZE);
        if (r.humanize != humanWas) return fail(14, "Humanize toggle restore");
        menuPick(MC_KEYS_CH, 1);
        menuPick(MC_SEND_CH, 15);
        if (r.inputChannel != 1 || r.sendChannel != 15 || settingsText().find("keyboardchannel=2\n") == std::string::npos ||
            settingsText().find("sendchannel=16\n") == std::string::npos || menuValue(MC_KEYS_CH) != "2" ||
            menuValue(MC_SEND_CH) != "16")
            return fail(14, "MENU > MIDI: a channel picked from its drop-down should set it, show it and save it");
        menuPick(MC_KEYS_CH, -1);
        if (r.inputChannel != 1) return fail(14, "MENU > MIDI: a channel list closed should change nothing");
        // MENU > CLOCK IN, TEMPO and TAP in one row, and the main window's SYNC TO TEMPO (M132, M134): NONE,
        // 120 BPM and SYNC off by default (RATE lists milliseconds); SYNC on turns RATE into note values and is
        // saved; TEMPO picked is set, shown and saved; four taps set TEMPO; TAP and the drop-downs keep MENU open.
        if (menuValue(MC_CLOCK_IN) != "NONE" || menuValue(MC_TEMPO) != "120 BPM" || r.noteValuesShown() || v.syncTempo ||
            titleMenuPopup(v).cells[MC_TAP].kind != Kind::Button || !titleMenuKeeps(MC_TAP) ||
            !titleMenuKeeps(MC_TEMPO) || !titleMenuKeeps(MC_CLOCK_IN) || !titleMenuPopup(v).cells[MC_TEMPO].enabled ||
            !titleMenuPopup(v).cells[MC_TAP].enabled)
            return fail(38, "MENU should start at CLOCK IN: NONE and TEMPO: 120 BPM, SYNC off; TAP a button; all keep MENU open");
        {
            const unsigned msWas = r.strumMs, rateWas = r.strumRate;
            act(C_SYNC);
            if (!r.syncTempo || !v.syncTempo || !r.noteValuesShown() || settingsText().find("\nstrumsync=on\n") == std::string::npos ||
                choicesFor(C_STRUM_RATE, &r).size() != std::size(kNoteValues) || v.strumRate != kNoteValues[r.strumRate].box)
                return fail(38, "SYNC TO TEMPO on should turn RATE into note values and be saved");
            menuPick(MC_TEMPO, tempoChoice(90));
            if (r.tempo != 90 || menuValue(MC_TEMPO) != "90 BPM" || settingsText().find("\ntempo=90\n") == std::string::npos)
                return fail(38, "MENU > TEMPO should set 90 BPM, show it and save it");
            menuPick(MC_TEMPO, -1);
            if (r.tempo != 90) return fail(38, "MENU > TEMPO closed should change nothing");
            const uint64_t t = nowMs();
            g.tap = TapTempo{};
            (void)g.tap.tap(t - 1500), (void)g.tap.tap(t - 1000), (void)g.tap.tap(t - 500);
            menuPick(MC_TAP);  // the fourth tap, about 500 ms after the third: about 120 BPM
            if (r.tempo < 116 || r.tempo > 121) return fail(38, "MENU > TAP: four taps 500 ms apart should set about 120 BPM");
            g.tap = TapTempo{};
            menuPick(MC_TAP);
            if (r.tempo < 116 || r.tempo > 121 || r.log.empty() || r.log.back().find("keep tapping") == std::string::npos)
                return fail(38, "MENU > TAP: one tap should only ask for more");
            r.strumMs = msWas;
            r.strumRate = rateWas;
            menuPick(MC_TEMPO, tempoChoice(120));
            act(C_SYNC);
            if (r.tempo != 120 || r.syncTempo || r.noteValuesShown() || settingsText().find("\nstrumsync=off\n") == std::string::npos ||
                choicesFor(C_STRUM_RATE, &r).size() == std::size(kNoteValues))
                return fail(38, "SYNC TO TEMPO off should bring RATE's milliseconds back");
        }
        menuPick(MC_KEYS_CH, 16);
        if (r.inputChannel != ChordRouter::kAnyChannel || menuValue(MC_KEYS_CH) != "ANY")
            return fail(14, "MENU > MIDI: ANY should be the last row of KEYBOARD CHANNEL");
        menuPick(MC_KEYS_CH, 0);
        menuPick(MC_SEND_CH, 16);
        if (r.inputChannel != 0 || r.sendChannel != ChordRouter::kSameChannel) return fail(14, "MENU > MIDI should set them back");
        {  // MENU > MIDI: SAVE .SCL greyed with no tuning table, LOAD .SCL never; LOAD .SCL reads the self-test's
           // file, a bad one changes nothing; SAVE .SCL writes a .scl and .kbm that read back the same. All in a
           // temporary exports folder, removed afterwards.
            wchar_t tmp[MAX_PATH];
            const DWORD tn = GetTempPathW(MAX_PATH, tmp);
            const std::string top =
                narrow(std::wstring(tmp, tn)) + "leia-selftest-scl-zo\xC3\xAB-" + std::to_string(GetCurrentProcessId());
            std::error_code ec;
            std::filesystem::remove_all(u8p(top), ec);
            std::filesystem::create_directories(u8p(top), ec);
            g.exportDir = top;
            const auto menuEnabled = [&](int cmd) { return titleMenuPopup(v).cells[static_cast<size_t>(cmd)].enabled; };
            const char* const err = [&]() -> const char* {
                r.tuning.clear();
                refreshAll();
                if (!menuEnabled(MC_LOAD_SCL) || menuEnabled(MC_SAVE_SCL) || titleMenuKeeps(MC_LOAD_SCL))
                    return "MENU > MIDI: with no tuning table, SAVE .SCL should be greyed and LOAD .SCL not";
                const std::string good = "! rast.scl\nMaqam Rast, test\n 7\n!\n 9/8\n 350.\n 4/3\n 3/2\n 27/16\n 1050.0\n 2/1\n";
                if (!writeFile(selftestSclPath(false), good)) return "could not write the test .scl";
                menuPick(MC_LOAD_SCL);
                if (r.tuning.name != "Maqam Rast, test" || r.tuning.mask != 0xAB5u || std::fabs(r.tuning.cents[4] - 350.0) > 1e-9 ||
                    std::fabs(r.tuning.cents[7] - 701.955) > 1e-3 ||
                    settingsText().find("\ntuningname=Maqam Rast, test\n") == std::string::npos ||
                    settingsText().find("\ntuningkeys=0:0,2:203.91,4:350,") == std::string::npos)
                    return "LOAD .SCL should take the file's notes, name and cents, and save them";
                if (!menuEnabled(MC_SAVE_SCL) || settingsText().find("\ntuning=") != std::string::npos)
                    return "a tuning table should ungrey SAVE .SCL, with no tuning= line saved";
                const tuning::TuningTable loaded = r.tuning;
                if (!writeFile(selftestSclPath(false), "Too many\n 13\n")) return "could not write the bad .scl";
                menuPick(MC_LOAD_SCL);
                if (r.tuning != loaded || r.log.empty() || r.log.back().find("changed nothing") == std::string::npos)
                    return "a .scl that does not read should change nothing and say so";
                menuPick(MC_SAVE_SCL);
                std::string scl, kbm;
                if (!readFile(selftestSclPath(true), scl) || !readFile(withExtension(selftestSclPath(true), ".kbm"), kbm))
                    return "SAVE .SCL should write a .scl and a .kbm";
                const tuning::SclResult back = tuning::parseScl(scl, "selftest-save");
                const tuning::KbmResult kb = tuning::parseKbm(kbm);
                if (!back.ok || back.notes != 12 || std::fabs(back.table.cents[4] - 350.0) > 1e-3 ||
                    std::fabs(back.table.cents[7] - 701.955) > 1e-3 || back.table.name != loaded.name || !kb.ok ||
                    kb.middle != 60u + r.map.settings().tonic)
                    return "SAVE .SCL should read back as the same tuning, 1/1 on KEY";
                if (r.log.empty() || r.log.back().find("Load this file in your instrument to hear the exact tuning.") == std::string::npos)
                    return "SAVE .SCL should tell the user to load the file in their instrument";
                {
                    const auto originalTable = r.tuning;
                    const auto originalMap = r.map;
                    const auto originalPrevious = r.previous;
                    const unsigned originalScale = static_cast<unsigned>(r.map.settings().scale);
                    setScale(originalScale);
                    if (!(r.tuning == originalTable)) return "Selecting the same SCALE cleared tuning";
                    setScale((originalScale + 1) % static_cast<unsigned>(ScaleMode::Count));
                    if (r.tuning.any()) return "Changing SCALE retained stale tuning";
                    r.map = originalMap; r.previous = originalPrevious;
                    if (!writeFile(selftestSclPath(false), good)) return "Could not restore valid Scala test fixture"; const auto companion = withExtension(selftestSclPath(false), ".kbm");
                    if (!writeFile(companion, "invalid keyboard map\n")) return "Could not write invalid companion test";
                    const bool imported = loadScl(selftestSclPath(false));
                    std::error_code removeError; std::filesystem::remove(u8p(companion), removeError);
                    if (!imported || !(r.tuning == originalTable)) return "Invalid companion prevented valid Scala import";
                    if (r.log.empty() || r.log.back().find("invalid .kbm ignored") == std::string::npos) return "Invalid companion warning missing";
                    printf("PASS: tuning lifecycle and invalid companion handling\n");
                }
                r.tuning.clear();
                r.dirty = true;
                saveIfChanged();
                refreshAll();
                if (settingsText().find("\ntuningkeys=") != std::string::npos || menuEnabled(MC_SAVE_SCL))
                    return "no table should save no tuning table and grey SAVE .SCL";
                return nullptr;
            }();
            std::filesystem::remove_all(u8p(top), ec);
            g.exportDir.clear();
            if (err) return fail(14, err);
        }
        {  // MIDI CC > CONTROL: the same drop-down, every job in its list
            const int was = static_cast<int>(g.knob.target), to = (was + 1) % kLearnTargets;
            menuPick(MC_LEARN_FOR, to);
            if (static_cast<int>(g.knob.target) != to ||
                menuValue(MC_LEARN_FOR) != learnTargetName(static_cast<LearnTarget>(to)))
                return fail(14, "MENU > MIDI CC > CONTROL should pick the job from its list");
            menuPick(MC_LEARN_FOR, was);
        }
        // MENU > APP > OPEN LEIA ON STARTUP: off by default; ticking writes (here the stand-in, never the
        // registry), unticking removes it.
        if (g.startup || menuOn(MC_STARTUP)) return fail(14, "OPEN LEIA ON STARTUP should start off");
        menuPick(MC_STARTUP);
        if (!g.startup || !g.fakeStartup || !menuOn(MC_STARTUP) || g.startupWrites != 1)
            return fail(14, "MENU > OPEN LEIA ON STARTUP should tick it");
        menuPick(MC_STARTUP);
        if (g.startup || g.fakeStartup || g.startupWrites != 2) return fail(14, "a second pick should untick it");
        if (!titleMenuKeeps(MC_STARTUP) || !titleMenuKeeps(MC_KEYS_CH) || !titleMenuKeeps(MC_SEND_CH) ||
            !titleMenuKeeps(MC_LEARN_FOR) || titleMenuKeeps(MC_QUIT))
            return fail(14, "the options and drop-downs should keep MENU open; QUIT should not");
    }
    // The tray icon follows the theme: the light icons in the light theme, the dark ones in the dark.
    for (int pass = 0; pass < 2; ++pass) {
        const auto calls = g.trayCalls;
        menuPick(g.light ? MC_DARK : MC_LIGHT);
        const int* set = g.light ? kModeIconLight : kModeIconDark;
        if (trayIconId() != set[modeIndex(r)] || g.trayCalls == calls) return fail(14, "tray icon should follow the theme");
    }
    // The drawn menu window itself (off the screen): the keys and the mouse reach it, a click hits exactly the
    // drawn cell, a greyed size and a click outside pick nothing, and a PRESET group opens its list on hover.
    {
        const int size = kZoomMetrics[zoomIndex(g.zoom)], k = zoomMult();
        auto runWith = [&](PopupMenu pm, std::vector<MSG> script) {
            MenuRun m;
            m.menu = std::move(pm);
            m.size = size;
            m.k = k;
            m.origin = POINT{-30000, -30000};
            m.script = std::move(script);
            return runMenu(m);
        };
        auto key = [](WPARAM vk) {
            MSG x{};
            x.message = WM_KEYDOWN;
            x.wParam = vk;
            return x;
        };
        // Canvas pixel (cx, cy) of a menu whose bounds are b, as the menu window's client point.
        auto mouse = [&](UINT what, const Rect& b, int cx, int cy) {
            MSG x{};
            x.message = what;
            x.lParam = MAKELPARAM((cx - b.x) * k + k / 2, (cy - b.y) * k + k / 2);
            return x;
        };
        const UseSize use(size);
        const Popup tm = titleMenuPopup(v);
        const Rect tb = tm.bounds();
        PopupMenu keys = PopupMenu::flat(tm);
        keys.key(PK_RIGHT);
        keys.key(PK_DOWN);
        const int byKeys = keys.key(PK_ENTER);
        if (byKeys < 0 || runWith(PopupMenu::flat(tm), {key(VK_RIGHT), key(VK_DOWN), key(VK_RETURN)}) != byKeys)
            return fail(14, "MENU: Right, Down, Enter should pick the lit cell");
        if (runWith(PopupMenu::flat(tm), {key(VK_DOWN), key(VK_ESCAPE)}) != kPopClose) return fail(14, "MENU: Esc should close it");
        const Rect pp = tm.cells[MC_PLAY_PAD].r;
        if (runWith(PopupMenu::flat(tm), {mouse(WM_MOUSEMOVE, tb, pp.x, pp.y),
                                          mouse(WM_LBUTTONUP, tb, pp.x + pp.w - 1, pp.y + pp.h - 1)}) != MC_PLAY_PAD)
            return fail(14, "MENU: a click on PLAY PAD's last pixel should pick it");
        if (runWith(PopupMenu::flat(tm), {mouse(WM_LBUTTONUP, tb, pp.x + pp.w, pp.y + pp.h), key(VK_ESCAPE)}) != kPopClose)
            return fail(14, "MENU: a click just past a cell should pick nothing");
        if (runWith(PopupMenu::flat(tm), {mouse(WM_LBUTTONDOWN, tb, tb.x - 1, tb.y + 4)}) != kPopClose)
            return fail(14, "MENU: a click outside should close it");
        bool onlyOne[kZoomCount] = {true};
        const Popup tz = titleMenuPopup(v, onlyOne);
        const Rect zr = tz.cells[MC_ZOOM0 + kZoomCount - 1].r;
        if (runWith(PopupMenu::flat(tz), {mouse(WM_LBUTTONUP, tb, zr.x + 1, zr.y + 1)}) != MC_ZOOM0 + kZoomCount - 1)
            return fail(14, "MENU: every size can be picked, even one too big for the screen");
        const std::vector<Control> cs = controls(v);
        // PRESET's panel (Q162 A), opened on a built-in: the current preset lit and in view; a click on a
        // preset row picks it (the app loads it and keeps the panel open); a click on a group shows that
        // group and picks nothing; Enter on the lit preset picks it (the app loads it and closes); Esc and a
        // click outside close it; the wheel scrolls the list.
        const PresetMenu pmn = presetMenu({}, kBuiltinPresets[0].name);
        const Rect area{0, 0, 1 << 12, 728};
        auto panel = [&] { return PopupMenu::presetPanel(pmn, area); };
        PopupMenu sim = panel();
        const Rect pb = sim.p.bounds();
        const int lit = sim.find(PZ_ROWS, sim.pv.sel);
        if (sim.pv.sel < 0 || lit < 0 || sim.pv.group != pmn.currentGroup) return fail(14, "PRESET: the loaded preset should be lit and in view");
        const Rect lr = sim.p.cells[static_cast<size_t>(lit)].r;
        if (runWith(panel(), {mouse(WM_MOUSEMOVE, pb, lr.x + 1, lr.y + 1), mouse(WM_LBUTTONUP, pb, lr.x + 1, lr.y + 1)}) !=
            sim.p.info[static_cast<size_t>(lit)].cmd)
            return fail(14, "PRESET: a click on a preset row should pick it");
        if (runWith(panel(), {key(VK_RETURN)}) != pmn.current) return fail(14, "PRESET: Enter on the lit preset should pick it");
        const int other = sim.find(PZ_GROUPS, pmn.currentGroup == 1 ? 2 : 1);
        if (other < 0) return fail(14, "PRESET: no second group");
        const Rect gr = sim.p.cells[static_cast<size_t>(other)].r;
        sim.click(gr.x + 1, gr.y + 1);
        if (sim.p.bounds().w != pb.w || sim.p.bounds().h != pb.h) return fail(14, "PRESET: the frame should keep its size");
        const int row = sim.find(PZ_ROWS, sim.leafNear(0));
        if (row < 0) return fail(14, "PRESET: the chosen group shows no preset");
        const Rect pr = sim.p.cells[static_cast<size_t>(row)].r;
        if (runWith(panel(), {mouse(WM_LBUTTONUP, pb, gr.x + 1, gr.y + 1), mouse(WM_LBUTTONUP, pb, pr.x + 1, pr.y + 1)}) !=
            sim.p.info[static_cast<size_t>(row)].cmd)
            return fail(14, "PRESET: a click on a group then on one of its presets should pick that preset");
        if (runWith(panel(), {key(VK_DOWN), key(VK_ESCAPE)}) != kPopClose) return fail(14, "PRESET: Esc should close it");
        if (runWith(panel(), {mouse(WM_LBUTTONDOWN, pb, pb.x - 1, pb.y + 4)}) != kPopClose)
            return fail(14, "PRESET: a click outside should close it");
        {
            PopupMenu w = panel();
            const int was = w.pv.first;
            w.wheel(3, lr.x + 1);
            if (w.pv.first == was && w.rowCount() > w.panelRows()) return fail(14, "PRESET: the wheel should scroll the list");
        }
        // PRESET drawn at 1X, 1.2X and 1.5X (Q175): the presets are on a screen, the sub-type headings are
        // CHORDS FOR bands (R_DISP_OFF) that are not cells, every row and heading starts at one left edge, the
        // chosen group is a tab in the screen's colour, the lit preset a bright band, and the scroll bar is
        // Leia's one bar (its width per size, centred between the rows and the screen's frame line, a flat
        // thumb of the face's colour one pixel inside the track, at least two controls tall; M78).
        for (int z = 0; z < 3; ++z) {
            const UseSize useZ(kZoomMetrics[z]);
            const PopupMenu pz = PopupMenu::presetPanel(pmn, area);
            const Rect zb = pz.p.bounds();
            Canvas zc(zb.w, zb.h, R_BG);
            drawPopup(zc, pz.p, -zb.x, -zb.y);
            const Rect t = pz.p.track, th = listThumb(pz.p);
            const Rect sc = pz.p.screens.empty() ? Rect{} : pz.p.screens[0];
            bool ok = pz.p.listShown < pz.p.listTotal && t.w == gM.scrollT && t.x + t.w + scrollGap() + 1 == sc.x + sc.w &&
                      th.x - t.x == 1 && t.x + t.w - (th.x + th.w) == 1 &&
                      th.h >= std::min(thumbMinH(), t.h) && zc.at(th.x + th.w / 2 - zb.x, th.y + 3 - zb.y) == R_FACE;
            int bands = 0, left = -1;
            for (const PopText& pt : pz.p.texts)
                if (pt.band) {
                    ++bands;
                    if (left < 0) left = pt.x;
                    ok = ok && pt.x == left && hitTest(pz.p.cells, pt.x + 1, pt.y + 1) < 0 &&
                         zc.at(pt.x + 1 - zb.x, pt.y + kCtlH / 2 - zb.y) == R_DISP_OFF;
                }
            for (size_t i = 0; i < pz.p.info.size(); ++i)
                if (pz.p.info[i].list == PZ_ROWS) ok = ok && pz.p.cells[i].r.x == left && pz.p.info[i].plain;
            const int cg = pz.find(PZ_GROUPS, pz.pv.group);
            ok = ok && bands > 0 && cg >= 0 && pz.p.cursor >= 0 && pz.p.info[static_cast<size_t>(pz.p.cursor)].list == PZ_ROWS;
            // The loaded preset and its group are marked (">", Q175).
            const int lp = pz.find(PZ_ROWS, pz.menu.currentRow), lg = pz.find(PZ_GROUPS, pz.menu.currentGroup);
            ok = ok && pz.menu.current >= 0 && lp >= 0 && lg >= 0 && pz.p.cells[static_cast<size_t>(lp)].on &&
                 pz.p.cells[static_cast<size_t>(lg)].on;
            if (ok) {
                const Rect gr2 = pz.p.cells[static_cast<size_t>(cg)].r, lr2 = pz.p.cells[static_cast<size_t>(pz.p.cursor)].r;
                ok = zc.at(gr2.x + 2 - zb.x, gr2.y + 2 - zb.y) == R_DISP_BG && zc.at(lr2.x + 1 - zb.x, lr2.y + 1 - zb.y) == R_DISP_MID;
            }
            if (!ok) return fail(14, "PRESET: a screen with band headings at one left edge, the chosen group a screen-coloured tab, the lit preset a band, Leia's one scroll bar");
            if (!gripCentred(zc, th, zb.x, zb.y)) return fail(14, "Q189: PRESET's scroll thumb should be flat (outline round one face colour) with its grip centred across and down");
        }

        // A drop-down list (M65), here KEYBOARD CHANNEL's (1 ... 16, ANY) with 1 lit: the keys, a typed
        // character, a click on a row and a click outside.
        {
            const std::vector<std::string> chs = channelChoices(false);
            const Rect ca = tm.cells[MC_KEYS_CH].r;
            auto dd = [&] { return PopupMenu::dropDown(chs, 0, ca, area); };
            auto chr = [](WPARAM ch) {
                MSG x{};
                x.message = WM_CHAR;
                x.wParam = ch;
                return x;
            };
            if (runWith(dd(), {key(VK_DOWN), key(VK_RETURN)}) != 1 || runWith(dd(), {key(VK_END), key(VK_RETURN)}) != 16 ||
                runWith(dd(), {key(VK_END), key(VK_HOME), key(VK_RETURN)}) != 0 ||
                runWith(dd(), {key(VK_NEXT), key(VK_RETURN)}) <= 1 || runWith(dd(), {key(VK_SPACE)}) != 0)
                return fail(14, "a drop-down list: Down, End, Home, Page Down, Enter and Space should pick by keys");
            if (runWith(dd(), {chr('a'), key(VK_RETURN)}) != 16 || runWith(dd(), {chr('1'), key(VK_RETURN)}) != 9)
                return fail(14, "a drop-down list: a typed character should jump to the next row starting with it");
            if (runWith(dd(), {key(VK_DOWN), key(VK_ESCAPE)}) != kPopClose) return fail(14, "a drop-down list: Esc should close it");
            const PopupMenu dsim = dd();
            const Rect db = dsim.p.bounds();
            int row3 = -1;
            for (size_t i = 0; i < dsim.p.info.size(); ++i)
                if (dsim.p.info[i].cmd == 3) row3 = static_cast<int>(i);
            if (row3 < 0) return fail(14, "a drop-down list should show its first rows");
            const Rect rr = dsim.p.cells[static_cast<size_t>(row3)].r;
            if (runWith(dd(), {mouse(WM_MOUSEMOVE, db, rr.x + 1, rr.y + 1), mouse(WM_LBUTTONUP, db, rr.x + 1, rr.y + 1)}) != 3)
                return fail(14, "a drop-down list: a click on a row should pick it");
            if (runWith(dd(), {mouse(WM_LBUTTONDOWN, db, db.x - 1, db.y + 2)}) != kPopClose)
                return fail(14, "a drop-down list: a click outside should close it");
            // M79 at 1X, 1.2X and 1.5X: hovering a row draws a thin outline round it and nothing else; the lit
            // choice, its row and the hovered row's inside and text are as they were; no band without the keys.
            for (int z = 0; z < 3; ++z) {
                const UseSize useZ(kZoomMetrics[z]);
                PopupMenu hz = PopupMenu::dropDown(chs, 0, Rect{colX(2), 100, colsW(2), kCtlH}, area);
                const Rect hb = hz.p.bounds();
                auto drawZ = [&] {
                    Canvas c(hb.w, hb.h, R_BG);
                    drawPopup(c, hz.p, -hb.x, -hb.y);
                    return c;
                };
                int r0 = -1, r2 = -1;
                bool band = false;
                for (size_t i = 0; i < hz.p.info.size(); ++i) {
                    if (hz.p.info[i].cmd == 0) r0 = static_cast<int>(i);
                    if (hz.p.info[i].cmd == 2) r2 = static_cast<int>(i);
                    band = band || hz.p.info[i].open;
                }
                if (r0 < 0 || r2 < 0 || band) return fail(14, "M79: a drop-down opened by the mouse shows its first rows and no band");
                const Canvas h0 = drawZ();
                if (hz.p.listShown < hz.p.listTotal && !gripCentred(h0, listThumb(hz.p), hb.x, hb.y))
                    return fail(14, "Q189: a drop-down's scroll thumb should be flat (outline round one face colour) with its grip centred across and down");
                const Rect a = hz.p.cells[static_cast<size_t>(r2)].r, litR = hz.p.cells[static_cast<size_t>(r0)].r, ai = inset(a, 2);
                hz.hover(a.x + a.w / 2, a.y + kCtlH / 2);
                const Canvas h1 = drawZ();
                bool ok = hz.lit == 0 && hz.p.hot == r2 && h1.at(a.x - hb.x, a.y - hb.y) == R_DISP_MID;
                for (int y = litR.y; ok && y < litR.y + litR.h; ++y)
                    for (int x = litR.x; ok && x < litR.x + litR.w; ++x) ok = h0.at(x - hb.x, y - hb.y) == h1.at(x - hb.x, y - hb.y);
                for (int y = ai.y; ok && y < ai.y + ai.h; ++y)
                    for (int x = ai.x; ok && x < ai.x + ai.w; ++x) ok = h0.at(x - hb.x, y - hb.y) == h1.at(x - hb.x, y - hb.y);
                for (const PopInfo& in : hz.p.info) ok = ok && !in.open;
                if (!ok) return fail(14, "M79: hovering a drop-down row should draw only its outline, the lit row and its fill unchanged");
            }
            // Over MENU: a drop-down picked in the open MENU opens its list on top; MENU keeps the mouse and keys
            // after the list closes and stays open until Esc.
            int inner = -2;
            bool nestedSeen = false;
            MenuRun outer;
            outer.menu = PopupMenu::flat(tm);
            outer.size = size;
            outer.k = k;
            outer.origin = POINT{-30000, -30000};
            outer.keeps = [](int c) { return c == MC_KEYS_CH; };
            outer.apply = [&](int) {
                inner = runWith(dd(), {key(VK_DOWN), key(VK_DOWN), key(VK_RETURN)});
                nestedSeen = g_menu == &outer && !outer.nested;
                PostMessageW(outer.hwnd, WM_KEYDOWN, VK_ESCAPE, 0);
            };
            outer.script = {mouse(WM_MOUSEMOVE, tb, ca.x + 1, ca.y + 1), mouse(WM_LBUTTONUP, tb, ca.x + 1, ca.y + 1)};
            if (runMenu(outer) != kPopClose || inner != 2 || !nestedSeen || g_menu)
                return fail(14, "a MENU drop-down should open its list over MENU, which stays open until Esc");
            // Q161: a click on the drop-down whose list is open shuts the list and does not open it again.
            int opened = 0;
            MenuRun again;
            again.menu = PopupMenu::flat(tm);
            again.size = size;
            again.k = k;
            again.origin = POINT{-30000, -30000};
            again.keeps = [](int c) { return c == MC_KEYS_CH; };
            again.apply = [&](int) {
                if (++opened == 1) {
                    (void)runWith(dd(), {mouse(WM_LBUTTONDOWN, db, ca.x + 1, ca.y + 1)});
                    const MSG up = mouse(WM_LBUTTONUP, tb, ca.x + 1, ca.y + 1);
                    PostMessageW(again.hwnd, up.message, up.wParam, up.lParam);
                }
                PostMessageW(again.hwnd, WM_KEYDOWN, VK_ESCAPE, 0);
            };
            again.script = {mouse(WM_MOUSEMOVE, tb, ca.x + 1, ca.y + 1), mouse(WM_LBUTTONUP, tb, ca.x + 1, ca.y + 1)};
            if (runMenu(again) != kPopClose || opened != 1 || g.eatRelease)
                return fail(14, "a click on an open drop-down should shut its list, not open it again");
        }
        // MENU > HELP (Q147 A): Leia's own help window, drawn at 1X, 1.2X and 1.5X on a 1024 x 768 screen (work
        // area 728): on the screen, on the grid of its size, every line inside its slot. Then the keys, the
        // wheel and the mouse at this size: a part picked shows from its top, Esc, CLOSE and a click outside
        // close it.
        {
            const Rect wa{0, 0, 1024, 728};
            for (int z = 0; z < 3; ++z) {
                const UseSize useZ(kZoomMetrics[z]);
                for (int s = 0; s < leiahelp::H_COUNT; ++s) {
                    const PopupMenu hw = PopupMenu::helpWindow(s, wa);
                    const Rect hb = hw.p.bounds();
                    Canvas hc(hb.w, hb.h, R_BG);
                    drawPopup(hc, hw.p, -hb.x, -hb.y);
                    bool ok = hb.x >= wa.x && hb.y >= wa.y && hb.x + hb.w <= wa.x + wa.w && hb.y + hb.h <= wa.y + wa.h &&
                              hw.p.cells.size() == 1 + static_cast<size_t>(leiahelp::H_COUNT) &&
                              hw.p.listShown >= 1 && hw.p.listShown <= hw.p.listTotal && hw.helpSection == s &&
                              hw.p.cursor == hw.find(HZ_PARTS, s) && (hb.w - colsW(helpCols(wa))) == 2 * kMargin;
                    for (const PopText& t : hw.p.texts) ok = ok && popTextW(t) <= t.w;
                    for (const HelpLine& l : helpLines(s, helpTextW(wa))) ok = ok && !l.cut;
                    ok = ok && hw.p.texts.size() > 1 && hw.p.texts[1].bold;
                    // The parts' rows sit one gap inside their screen (Q175), which is on the grid.
                    for (size_t i = 0; i < hw.p.cells.size(); ++i)
                        ok = ok && (hw.p.cells[i].r.x - (hw.p.info[i].list == HZ_PARTS ? kGap : 0) - hb.x - kMargin) % kColPitch == 0;
                    for (const Rect& sr : hw.p.screens) ok = ok && (sr.x - hb.x - kMargin) % kColPitch == 0;
                    if (!ok) return fail(14, "HELP should fit a 1024 x 768 screen at 1X, 1.2X and 1.5X, on its grid, every line in its slot, no word cut, the title bold");
                    // Q182: the text box one gutter (kGap) after the parts' screen, as PRESET's groups to its
                    // presets; M85: the part's title and the text's lines start on one left edge, the panel
                    // text inset inside that box, and in pixels their ink starts there and ends at least that
                    // inset before the scroll bar.
                    const Rect ps = hw.p.screens[0];
                    const int bx0 = ps.x + ps.w + kGap, tx0 = bx0 + helpTextDx();
                    bool q182 = hw.p.texts[1].x == tx0 && helpTextDx() == kPanelTextDx;
                    int flush = 0;
                    for (const PopText& t : hw.p.texts)
                        if (t.body) {
                            q182 = q182 && t.x >= tx0 && (t.x - tx0) % kFontAdvance == 0;
                            flush += t.x == tx0;
                        }
                    int inkLo = hb.x + hb.w, inkHi = -1;
                    for (int y = ps.y - kCtlH; y < ps.y + ps.h; ++y)
                        for (int x = bx0; x < hw.p.track.x; ++x)
                            if (!hw.p.cells[0].r.contains(x, y) && hc.at(x - hb.x, y - hb.y) == R_TEXT)
                                inkLo = std::min(inkLo, x), inkHi = std::max(inkHi, x);
                    if (!q182 || flush == 0 || inkLo != tx0 || inkHi < inkLo || hw.p.track.x - 1 - inkHi < helpTextDx())
                        return fail(14, "M85: HELP's title and text should start the panel text inset inside the text box, one gutter after the parts' list, on one left edge, and stop that inset before the scroll bar");
                    if (hw.p.listShown < hw.p.listTotal && !gripCentred(hc, listThumb(hw.p), hb.x, hb.y))
                        return fail(14, "Q189: HELP's scroll thumb should be flat (outline round one face colour) with its grip centred across and down");
                }
            }
            auto hwin = [&] { return PopupMenu::helpWindow(leiahelp::H_CONNECT, wa); };
            const PopupMenu h0 = hwin();
            const Rect hb = h0.p.bounds();
            const Rect cr = h0.p.cells[0].r, sr = h0.p.cells[1 + leiahelp::H_START].r;
            if (runWith(hwin(), {key(VK_ESCAPE)}) != kPopClose ||
                runWith(hwin(), {key(VK_DOWN), key(VK_NEXT), key(VK_END), key(VK_HOME), key(VK_UP), key(VK_RETURN),
                                 key(VK_RIGHT), key(VK_RETURN)}) != kPopClose)
                return fail(14, "HELP: the keys should move and scroll it, Esc and Enter on CLOSE close it");
            if (runWith(hwin(), {mouse(WM_MOUSEMOVE, hb, cr.x + 1, cr.y + 1), mouse(WM_LBUTTONUP, hb, cr.x + 1, cr.y + 1)}) != kPopClose ||
                runWith(hwin(), {mouse(WM_LBUTTONUP, hb, sr.x + 1, sr.y + 1), mouse(WM_LBUTTONDOWN, hb, hb.x - 1, hb.y + 4)}) != kPopClose)
                return fail(14, "HELP: a click on a part should pick it, CLOSE and a click outside close it");
            PopupMenu hs = hwin();
            if (hs.click(sr.x + 1, sr.y + 1) != kPopNone || hs.helpSection != leiahelp::H_START || hs.helpFirst != 0)
                return fail(14, "HELP: a click on a part should show it from its top");
            hs.wheel(3);
            const bool scrolls = hs.p.listTotal > hs.p.listShown;
            if (scrolls != (hs.helpFirst == std::min(3, hs.p.listTotal - hs.p.listShown)))
                return fail(14, "HELP: the wheel should scroll the text three rows a notch");
            (void)hs.key(PK_END);
            if (hs.helpFirst != std::max(0, hs.p.listTotal - hs.p.listShown)) return fail(14, "HELP: End should show the last rows");
            (void)hs.key(PK_DOWN);
            if (hs.helpSection != leiahelp::H_CONNECT || hs.helpFirst != 0) return fail(14, "HELP: Down should pick the next part");
            // M81: the text can be selected and copied, and its links opened, through the menu window's own
            // mouse and keys, with a fake clipboard and a fake browser (helpIo): nothing reaches the real ones.
            {
                const HelpIo saved = helpIo();
                std::vector<std::string> clip, opened;
                helpIo().copy = [&](const std::string& s) { clip.push_back(s); };
                helpIo().open = [&](const std::string& s) { opened.push_back(s); };
                const std::string loop = "https://www.tobias-erichsen.de/software/loopmidi.html";
                auto runHelp = [&](PopupMenu pm, std::vector<MSG> s, std::vector<MSG> ctx, PopupMenu& out) {
                    MenuRun m;
                    m.menu = std::move(pm);
                    m.size = size;
                    m.k = k;
                    m.origin = POINT{-30000, -30000};
                    m.script = std::move(s);
                    m.ctxScript = std::move(ctx);
                    const int r = runMenu(m);
                    out = m.menu;
                    return r;
                };
                bool ok = !openHelpLink("https://example.com/") && !openHelpLink("http://www.tobias-erichsen.de/software/loopmidi.html") &&
                          opened.empty() && openHelpLink(loop) && opened.size() == 1 && opened[0] == loop;
                opened.clear();
                // Tab from the part's row lights the first link (scrolled into view); Enter opens it.
                PopupMenu tl = hwin();
                tl.helpTab(false);
                ok = ok && tl.helpLink == 0 && tl.helpLinkUrl(0) == loop && !tl.p.links.empty() && tl.p.linkFocus == 0;
                ok = ok && tl.key(PK_ENTER) == kPopNone && opened.size() == 1 && opened[0] == loop;
                opened.clear();
                if (!ok) return fail(14, "M81: HELP should open only https addresses written in its text, and Tab then Enter should open the first link");
                // A click on a link opens it (the hand over it, the text beam over the text, the arrow on CLOSE);
                // a press on it dragged away selects instead.
                const PopLink lk = tl.p.links[0];
                const int lx = lk.r.x + lk.r.w / 2, ly = lk.r.y + lk.r.h / 2;
                const PopText* t0 = nullptr;
                for (const PopText& t : tl.p.texts)
                    if (t.body && t.line >= 0 && !t.s.empty() && t.line != lk.line) {
                        t0 = &t;
                        break;
                    }
                if (!t0) return fail(14, "M81: HELP should show a text line beside the link");
                const int wx = t0->x + helpAdvance(t0->bold) + 1, wy = t0->y + kTextDy + kFontH / 2;
                ok = tl.helpCursorAt(lx, ly) == 2 && tl.helpCursorAt(wx, wy) == 1 &&
                     tl.helpCursorAt(tl.p.cells[0].r.x + 1, tl.p.cells[0].r.y + 1) == 0 && tl.helpLinkAt(wx, wy) < 0;
                PopupMenu out = tl;
                const Rect helpB = tl.p.bounds();
                ok = ok && runHelp(tl, {mouse(WM_LBUTTONDOWN, helpB, lx, ly), mouse(WM_LBUTTONUP, helpB, lx, ly), key(VK_ESCAPE)}, {}, out) == kPopClose &&
                     opened.size() == 1 && opened[0] == loop && !out.hasSel();
                opened.clear();
                ok = ok && runHelp(tl, {mouse(WM_LBUTTONDOWN, helpB, lx, ly), mouse(WM_MOUSEMOVE, helpB, wx, wy), mouse(WM_LBUTTONUP, helpB, wx, wy), key(VK_ESCAPE)}, {}, out) == kPopClose &&
                     opened.empty() && out.hasSel() && !out.textHeld;
                if (!ok) return fail(14, "M81: a click on a HELP link should open it, a drag from it select, and the pointer show the hand, the text beam or the arrow");
                // A double click selects the word; the right-click menu's COPY copies the selection as shown.
                const std::vector<MSG> dbl = {mouse(WM_LBUTTONDOWN, helpB, wx, wy), mouse(WM_LBUTTONUP, helpB, wx, wy),
                                              mouse(WM_LBUTTONDOWN, helpB, wx, wy), mouse(WM_LBUTTONUP, helpB, wx, wy)};
                std::vector<MSG> s = dbl;
                s.push_back(mouse(WM_RBUTTONUP, helpB, wx, wy));
                s.push_back(key(VK_ESCAPE));
                const Popup cq = helpContextAt(tl, POINT{wx, wy}, "", false, screenArea()).p;
                const Rect cb = cq.bounds(), copyCell = cq.cells[0].r;
                ok = runHelp(tl, s, {mouse(WM_LBUTTONUP, cb, copyCell.x + 1, copyCell.y + 1)}, out) == kPopClose &&
                     out.hasSel() && clip.size() == 1 && !clip[0].empty() && clip[0].find(' ') == std::string::npos &&
                     clip[0] == out.helpCopyText() && cq.cells[0].label == "COPY" && cq.cells[1].label == "SELECT ALL";
                clip.clear();
                // The right-click menu on a link: COPY LINK copies its address.
                const Popup cl = helpContextAt(tl, POINT{lx, ly}, loop, false, screenArea()).p;
                const Rect clb = cl.bounds(), copyLink = cl.cells[1].r;
                ok = ok && cl.cells[0].label == "OPEN LINK" && cl.cells[1].label == "COPY LINK" &&
                     runHelp(tl, {mouse(WM_RBUTTONUP, helpB, lx, ly), key(VK_ESCAPE)}, {mouse(WM_LBUTTONUP, clb, copyLink.x + 1, copyLink.y + 1)}, out) == kPopClose &&
                     clip.size() == 1 && clip[0] == loop && opened.empty();
                clip.clear();
                // The menu key opens it from the keys (here closed with Esc, HELP staying open); then SELECT ALL
                // and copy: every line, the steps' numbers kept, Windows line breaks.
                PopupMenu all = hwin();
                ok = ok && runHelp(all, {key(VK_APPS), key(VK_ESCAPE)}, {key(VK_ESCAPE)}, out) == kPopClose;
                all.helpSelectAll();
                const std::string text = all.helpCopyText();
                ok = ok && all.helpCopy() && clip.size() == 1 && clip[0] == text && text.find("1. Download") != std::string::npos &&
                     text.find(loop) != std::string::npos && text.find("\r\n") != std::string::npos;
                for (size_t i = 0; i < text.size(); ++i)
                    if (text[i] == '\n' && (i == 0 || text[i - 1] != '\r')) ok = false;
                helpIo() = saved;
                if (!ok) return fail(14, "M81: HELP's text should select by double click and copy from the right-click menu, its links copy, and SELECT ALL copy every line with Windows line breaks");
            }
        }
        // Q190 at 1X, 1.2X and 1.5X: every scroll bar takes the mouse, in the drawn menu window (a long
        // drop-down, PRESET, HELP) and in CHORDS FOR. A press on the thumb and a drag past either end stops at
        // that end, and the drag keeps following off the bar and outside the window; a press on the track pages
        // toward it and the held button (the timer) pages again until the thumb is under the pointer. None of
        // it picks, closes, or moves the lit choice, PRESET's preset or group, HELP's part, CHORDS FOR's cursor
        // row or the focus: Enter afterwards still picks what was lit.
        {
            auto timer = [] {
                MSG x{};
                x.message = WM_TIMER;
                x.wParam = kMenuBarTimer;
                return x;
            };
            auto barRun = [&](int sz, const PopupMenu& pm, std::vector<MSG> s, PopupMenu& out) {
                MenuRun m;
                m.menu = pm;
                m.size = sz;
                m.k = k;
                m.origin = POINT{-30000, -30000};
                m.script = std::move(s);
                const int r = runMenu(m);
                out = m.menu;
                return r;
            };
            // pm scrolls; enter: Enter picks what was lit (else Esc closes, expected kPopClose).
            auto barOk = [&](int sz, PopupMenu pm, bool enter) {
                pm.setFirst(0);
                const Rect b = pm.p.bounds(), t = pm.p.track;
                const int total = pm.p.listTotal, shown = pm.p.listShown, last = total - shown;
                if (shown >= total || pm.p.listFirst != 0) return false;
                const std::vector<MSG> close = enter ? std::vector<MSG>{key(VK_RETURN), key(VK_ESCAPE)} : std::vector<MSG>{key(VK_ESCAPE)};
                PopupMenu out = pm;
                const int expected = barRun(sz, pm, close, out);
                const Rect th = listThumb(pm.p);
                const int cx = th.x + th.w / 2, gy = th.y + th.h / 2, below = t.y + t.h + 40, away = b.x - 40;
                std::vector<MSG> s = {mouse(WM_LBUTTONDOWN, b, cx, gy), mouse(WM_MOUSEMOVE, b, cx, gy + 1),
                                      mouse(WM_MOUSEMOVE, b, cx, below), mouse(WM_MOUSEMOVE, b, away, below),
                                      mouse(WM_LBUTTONUP, b, away, below), key(VK_ESCAPE)};
                bool ok = barRun(sz, pm, s, out) == kPopClose && out.p.listFirst == last && !out.bar.held();
                PopupMenu end = pm;
                end.setFirst(last);
                const Rect te = listThumb(end.p);
                s = {mouse(WM_LBUTTONDOWN, b, cx, te.y + 1), mouse(WM_MOUSEMOVE, b, cx, t.y - 40),
                     mouse(WM_LBUTTONUP, b, cx, t.y - 40), key(VK_ESCAPE)};
                ok = ok && barRun(sz, end, s, out) == kPopClose && out.p.listFirst == 0;
                s = {mouse(WM_LBUTTONDOWN, b, cx, t.y + t.h - 1)};
                for (int i = 0; i <= total; ++i) s.push_back(timer());
                s.push_back(mouse(WM_LBUTTONUP, b, cx, t.y + t.h - 1));
                s.push_back(key(VK_ESCAPE));
                ok = ok && barRun(sz, pm, s, out) == kPopClose && out.p.listFirst == last;
                s = {mouse(WM_LBUTTONDOWN, b, cx, t.y + t.h - 1), mouse(WM_LBUTTONUP, b, cx, t.y + t.h - 1),
                     mouse(WM_LBUTTONDOWN, b, cx, t.y)};
                for (int i = 0; i <= total; ++i) s.push_back(timer());
                s.push_back(mouse(WM_LBUTTONUP, b, cx, t.y));
                s.insert(s.end(), close.begin(), close.end());
                PopupMenu before = pm;  // the state at the top again, before the Enter or Esc that closes it
                std::vector<MSG> open(s.begin(), s.end() - static_cast<std::ptrdiff_t>(close.size()));
                open.push_back(key(VK_ESCAPE));
                ok = ok && barRun(sz, pm, open, before) == kPopClose && before.p.cursor == pm.p.cursor;
                ok = ok && barRun(sz, pm, s, out) == expected && out.p.listFirst == 0 && out.lit == pm.lit &&
                     out.pv.sel == pm.pv.sel && out.pv.group == pm.pv.group && out.helpSection == pm.helpSection;
                return ok;
            };
            std::vector<std::string> many;
            for (int i = 1; i <= 80; ++i) many.push_back("ROW " + std::to_string(i));
            const Rect wa{0, 0, 1024, 728};
            for (int z = 0; z < 3; ++z) {
                const UseSize useZ(kZoomMetrics[z]);
                const PopupMenu dd = PopupMenu::dropDown(many, 5, Rect{colX(2), 100, colsW(2), kCtlH}, area);
                if (dd.p.listShown >= dd.p.listTotal || runWith(dd, {key(VK_RETURN), key(VK_ESCAPE)}) != 5 ||
                    !barOk(kZoomMetrics[z], dd, true))
                    return fail(14, "Q190: a long drop-down's scroll bar should drag and page with the mouse, stay open and keep its lit choice");
                if (!barOk(kZoomMetrics[z], PopupMenu::presetPanel(pmn, area), true))
                    return fail(14, "Q190: PRESET's scroll bar should drag and page with the mouse, stay open and keep the lit preset");
                int helps = 0;
                for (int s = 0; s < leiahelp::H_COUNT; ++s) {
                    const PopupMenu hw = PopupMenu::helpWindow(s, wa);
                    if (hw.p.listShown >= hw.p.listTotal) continue;
                    ++helps;
                    if (!barOk(kZoomMetrics[z], hw, false))
                        return fail(14, "Q190: HELP's scroll bar should drag and page with the mouse, stay open and keep the part");
                }
                if (helps == 0) return fail(14, "Q190: no HELP part long enough to scroll");
                // CHORDS FOR, through the main window's own mouse handlers.
                const int n = listCount(), last = listTopFor(n, -1, n), focusWas = v.focus, curWas = v.listCursor,
                          topWas = v.listTop;
                if (last <= 0) return fail(14, "Q190: CHORDS FOR should be long enough to scroll here");
                listBarSet(0);
                const Rect t = listTrack(), th = scrollThumb(t, n, kListRows, 0);
                const int cx = th.x + th.w / 2, gy = th.y + th.h / 2;
                onMouseDown(cx, gy);
                onMouseMove(cx, gy + 1);
                bool ok = g.listBar.held();
                onMouseMove(cx, t.y + t.h + 40);
                onMouseMove(t.x - 200, t.y + t.h + 40);
                ok = ok && v.listTop == last;
                onMouseUp(t.x - 200, t.y + t.h + 40);
                ok = ok && !g.listBar.held();
                onMouseDown(cx, scrollThumb(t, n, kListRows, last).y + 1);
                onMouseMove(cx, t.y - 40);
                ok = ok && v.listTop == 0;
                onMouseUp(cx, t.y - 40);
                onMouseDown(cx, t.y + t.h - 1);
                ok = ok && v.listTop == listTopFor(scrollPage(kListRows), -1, n);
                for (int i = 0; i <= n; ++i) listBarRepeat();
                ok = ok && v.listTop == last;
                onMouseUp(cx, t.y + t.h - 1);
                onMouseDown(cx, t.y);
                for (int i = 0; i <= n; ++i) listBarRepeat();
                ok = ok && v.listTop == 0;
                onMouseUp(cx, t.y);
                ok = ok && !g.listBar.held() && v.focus == focusWas && v.listCursor == curWas;
                listBarSet(topWas);
                if (!ok) return fail(14, "Q190: CHORDS FOR's scroll bar should drag and page with the mouse and keep the cursor row and the focus");
                // M90: MENU's own drop-downs (ANYWHERE KEY, LEARN, KEYBOARD IN and SEND TO channels) are the same
                // drop-down: on a screen short enough that they scroll, their bar drags and pages too.
                const UseSize useSub(kZoomMetrics[z]);  // CHORDS FOR's handlers above set the app's own size
                const std::vector<std::vector<std::string>> subs = {anywhereKeyChoices(), learnChoices(),
                                                                    channelChoices(false), channelChoices(true)};
                int subsTried = 0;
                for (const auto& items : subs) {
                    bool tried = false;
                    for (int h = 728; h > 100 + 4 * kCtlH && !tried; h -= kPitch) {
                        const PopupMenu sd = PopupMenu::dropDown(items, 0, Rect{colX(2), 100, colsW(2), kCtlH}, Rect{0, 0, 1024, h});
                        if (sd.p.listShown >= sd.p.listTotal || sd.p.listShown < 3) continue;
                        tried = true;
                        ++subsTried;
                        if (!barOk(kZoomMetrics[z], sd, true))
                            return fail(14, "M90: a MENU drop-down's scroll bar should drag and page with the mouse, stay open and keep its lit choice");
                    }
                }
                if (subsTried < 2) return fail(14, "M90: MENU's channel drop-downs should scroll on a short screen");
            }
            // M90: the pop-ups that never scroll (MENU, the tray menu, a sketch cell's menu, EXPORT) draw no bar.
            for (const Popup& fp : {titleMenuPopup(v), trayPopup(TrayState{}), savedCellPopup(savedCellState(0)),
                                    exportPopup(g.exportPrefs, false), exportPopup(g.exportPrefs, true)})
                if (fp.track.w != 0 || fp.track.h != 0) return fail(14, "M90: a pop-up that never scrolls should draw no scroll bar");
            std::printf("  Q190/M90 scroll bars: drag, clamp and paging by the mouse in every drop-down (MENU's too), PRESET, HELP and CHORDS FOR; no bar on pop-ups that never scroll\n");
        }
    }
    // HELP opens from MENU (HELP | QUIT, the last row, no group label) and from the tray at Start here, even
    // with NO OUTPUT; a click on the status line (opened on the release; a release off the line opens nothing)
    // opens at the part that matters now.
    {
        const bool outWas = g.view.outOk;
        g.view.outOk = false;
        g.helpOpened = -1;
        menuPick(MC_HELP);
        bool start = g.helpOpened == leiahelp::H_START;
        g.view.outOk = outWas;
        g.helpOpened = -1;
        menuPick(MC_HELP);
        start = start && g.helpOpened == leiahelp::H_START;
        g.helpOpened = -1;
        onTrayCommand(T_HELP);
        const bool tray = g.helpOpened == leiahelp::H_START;
        const Popup mp = titleMenuPopup(v), tp = trayPopup(TrayState{});
        const Rect hr = mp.cells[MC_HELP].r, qr = mp.cells[MC_QUIT].r;
        bool last = hr.x == colX(6) && hr.w == colsW(3) && qr.x == colX(9) && qr.w == hr.w && qr.y == hr.y &&
                    mp.texts.back().s == "APP";
        for (const Control& k : mp.cells)
            if (k.id != MC_HELP && k.id != MC_QUIT && k.r.y >= hr.y) last = false;
        if (!start || !tray || !last || mp.cells[MC_HELP].label != "HELP" || mp.cells[MC_QUIT].label != "QUIT" ||
            tp.cells[T_HELP].label != "HELP" || tp.cells[T_SHOW].r.y != tp.cells[T_QUIT].r.y)
            return fail(14, "MENU > HELP (beside QUIT on the last row) and the tray's HELP should open the help at Start here");
        const int sy = layout(v).foot + 1;
        g.helpOpened = -1;
        g.view.statusOk = true;
        onMouseDown(kMargin + 1, sy);
        onMouseUp(kMargin + 1, sy);
        if (g.helpOpened != -1 || g.statusPress) return fail(14, "healthy status must not open help");
        g.view.statusOk = false;
        g.view.outOk = false;
        g.view.focusCues = false;
        onMouseDown(kMargin + 1, sy);
        onMouseUp(kMargin + 1, sy);
        const bool opened = g.helpOpened == leiahelp::H_CONNECT;
        g.helpOpened = -1;
        onMouseDown(kMargin + 1, sy);
        onMouseUp(kMargin + 1, sy + 4 * kPitch);
        if (!opened || g.helpOpened != -1 || g.statusPress) return fail(14, "only actual connection errors should open help on release");
        refreshAll();
    }
    // The menus stay open on a setting: MENU > the other theme, then another size, then Esc. The pop-up is built
    // again after each pick (at the new scale after the size, the picked cell lit) and only Esc closes it. The
    // tray menu likewise after a MODE. PLAY PAD, PANIC, SHOW WINDOW and QUIT still close their menu.
    if (titleMenuKeeps(MC_PLAY_PAD) || !titleMenuKeeps(MC_DARK) || !titleMenuKeeps(MC_ZOOM0) || !titleMenuKeeps(MC_REMEMBER) ||
        titleMenuKeeps(MC_HELP) || trayMenuKeeps(T_HELP) ||
        trayMenuKeeps(T_PLAY_PAD) || trayMenuKeeps(T_PANIC) || trayMenuKeeps(T_SHOW) || trayMenuKeeps(T_QUIT) ||
        !trayMenuKeeps(T_MODE0) || !trayMenuKeeps(T_MIDDLEC0 + 2))
        return fail(14, "the setting cells should keep their menu open and the actions close it");
    {
        auto esc = [] {
            MSG x{};
            x.message = WM_KEYDOWN;
            x.wParam = VK_ESCAPE;
            return x;
        };
        // A move onto cell cmd and a click on it, as the menu window's client points.
        auto clickOn = [](const MenuRun& m, int cmd, std::vector<MSG>& out) {
            const Rect b = m.menu.p.bounds(), c = m.menu.p.cells[static_cast<size_t>(cmd)].r;
            MSG x{};
            x.lParam = MAKELPARAM((c.x + 1 - b.x) * m.k + m.k / 2, (c.y + 1 - b.y) * m.k + m.k / 2);
            x.message = WM_MOUSEMOVE;
            out.push_back(x);
            x.message = WM_LBUTTONUP;
            out.push_back(x);
        };
        const POINT away{-30000, -30000};
        const int zoomWas = g.zoomPicked ? g.zoomChosen : g.zoom, zoomTo = nextZoom(zoomWas, zoomFits);
        const bool pickedWas = g.zoomPicked;
        const bool lightWas = g.light;
        const int theme = lightWas ? MC_DARK : MC_LIGHT;
        int agains = 0;
        MenuRun m;
        titleMenuBuild(m);
        titleMenuKeepOpen(m);
        m.origin = away;
        m.again = [&](MenuRun& x) {
            titleMenuBuild(x);
            x.origin = away;
            ++agains;
        };
        clickOn(m, theme, m.script);  // the theme moves nothing, so the size cell is still where it was
        if (zoomTo != zoomWas) clickOn(m, MC_ZOOM0 + zoomTo, m.script);
        m.script.push_back(esc());
        const int last = zoomTo != zoomWas ? MC_ZOOM0 + zoomTo : theme;
        if (runMenu(m) != kPopClose || agains != (zoomTo != zoomWas ? 2 : 1))
            return fail(14, "MENU: a theme or size pick should keep the pop-up open until Esc");
        if (g.light == lightWas || g.zoomChosen != zoomTo) return fail(14, "MENU: a theme or size picked in the open pop-up should apply at once");
        if (m.size != kZoomMetrics[zoomIndex(g.zoom)] || m.k != zoomMult() || !m.menu.p.cells[static_cast<size_t>(theme)].on ||
            !m.menu.p.cells[static_cast<size_t>(MC_ZOOM0 + zoomTo)].on || m.menu.p.cursor != last)
            return fail(14, "MENU: the open pop-up should be built again at the new scale, the new state and the picked cell lit");
        setTheme(lightWas);
        g.zoomChosen = zoomWas;
        g.zoomPicked = pickedWas;
        applyZoom();
        refreshAll();
        const int modeWas = modeIndex(r), modeTo = modeWas == 1 ? 2 : 1;
        agains = 0;
        MenuRun t;
        t.size = kZoomMetrics[zoomIndex(g.zoom)];
        t.k = zoomMult();
        t.origin = away;
        trayMenuKeepOpen(t);
        trayMenuBuild(t);
        t.again = [&](MenuRun& x) {
            trayMenuBuild(x);
            ++agains;
        };
        clickOn(t, T_MODE0 + modeTo, t.script);
        t.script.push_back(esc());
        if (runMenu(t) != kPopClose || agains != 1 || modeIndex(r) != modeTo ||
            !t.menu.p.cells[static_cast<size_t>(T_MODE0 + modeTo)].on || t.menu.p.cursor != T_MODE0 + modeTo)
            return fail(14, "tray: a MODE should apply at once and keep the menu open until Esc");
        setMode(modeWas);
        if (modeIndex(r) != modeWas) return fail(14, "tray: mode not restored");
    }
    if (g.light != wasLight) return fail(14, "theme not restored");
    // 13. Tray text.
    if (trayTip(r, true, true) != "Leia: SMART, C Major") return fail(10, "tray text");
    if (trayTip(r, false, true).find("not connected") == std::string::npos) return fail(10, "tray text, unplugged");
    // 14. Icons are in the exe.
    for (int id = 1; id <= 6; ++id)
        if (!resourceIcon(id, true) || !resourceIcon(id, false)) return fail(15, "icon resource missing (build with the .res)");
    // 15. Every note in every scale and mode gets a tile and a list.
    for (unsigned sc = 0; sc < static_cast<unsigned>(ScaleMode::Count); ++sc)
        for (int mode = 1; mode <= 2; ++mode) {
            setScale(sc);
            setMode(mode);
            for (int pc = 0; pc < 12; ++pc) {
                g.selKey = pc;
                refreshAll();
                if (v.tiles[pc].chord.empty() || v.rows.empty()) return fail(16, "empty tile or list");
            }
        }
    // 16. Many chords in a row: the tray is not re-sent while playing, and refreshes stay fast.
    //     (Re-sending the tray icon on every refresh used to make the window lag after many chords.)
    setScale(0);
    setMode(1);
    refreshAll();
    const unsigned trayBefore = g.trayCalls;
    // Timed in thread CPU time, so a busy machine does not make the check fail (audit P7).
    const ULONGLONG wall0 = GetTickCount64();
    const ULONGLONG t0 = threadCpuMs();
    ULONGLONG firstPart = 0, lastPart = 0;  // CPU time for the first and the last 500 chords
    for (int i = 0; i < 3000; ++i) {
        if (i == 500) firstPart = threadCpuMs() - t0;
        if (i == 2500) lastPart = threadCpuMs();
        const uint8_t k = static_cast<uint8_t>(48 + (i * 7) % 24);
        onShortIn(pack(0x90, k, 100));
        refreshAll();
        onShortIn(pack(0x80, k, 0));
        refreshAll();
        sent.clear();
    }
    const ULONGLONG ms = threadCpuMs() - t0;
    lastPart = threadCpuMs() - lastPart;
    const ULONGLONG wallMs = GetTickCount64() - wall0;
    if (g.trayCalls - trayBefore > 2) return fail(17, "tray icon re-sent while playing (causes lag)");
    if (ms > 30000) return fail(17, "6000 refreshes took over 30 s of CPU time");
    if (lastPart > firstPart * 2 + 500) return fail(17, "refreshes get slower the more chords are played");
    std::printf("  many chords: 3000 chords, %u tray updates, %llu ms CPU (%llu ms wall) for 6000 refreshes "
                "(first 500: %llu ms, last 500: %llu ms CPU)\n",
                g.trayCalls - trayBefore, static_cast<unsigned long long>(ms), static_cast<unsigned long long>(wallMs),
                static_cast<unsigned long long>(firstPart), static_cast<unsigned long long>(lastPart));
    // Hidden main window keeps MIDI, tray, pad and list state live without touching its raster.
    {
        const auto oldPixels = g.canvas.px;
        g.testDeferMainRaster = true;
        sent.clear();
        for (int i = 0; i < 24; ++i) {
            const uint8_t key = static_cast<uint8_t>(48 + i);
            onShortIn(pack(0x90, key, 100)); refreshAll();
            onShortIn(pack(0x80, key, 0)); refreshAll();
        }
        if (!g.mainRasterDeferred || g.canvas.px != oldPixels || sent.empty() || g.router.dirty)
            return fail(17, "hidden main raster or live MIDI state changed incorrectly");
        Canvas expected(kW, layout(g.view).h);
        render(g.view, expected, g.controlScratch);g.sequencePanel->drawMain(expected,g.view);
        g.testDeferMainRaster = false;
        wndProc(g.hwnd, WM_PAINT, 0, 0);
        if (g.mainRasterDeferred || g.canvas.px != expected.px)
            return fail(17, "restoring deferred main raster should draw the latest view");
        std::puts("PASS: hidden main raster defers and restores current state");
        if (GetEnvironmentVariableW(L"LEIA_HIDDEN_BENCH", nullptr, 0)) {
            for (int trial = 0; trial < 5; ++trial) for (int mode = 0; mode < 2; ++mode) {
                g.testDeferMainRaster = mode != 0;
                const ULONGLONG start = threadCpuMs();
                for (int i = 0; i < 600; ++i) {
                    const uint8_t key = static_cast<uint8_t>(48 + (i * 7) % 24);
                    onShortIn(pack(0x90, key, 100)); refreshAll();
                    onShortIn(pack(0x80, key, 0)); refreshAll(); sent.clear();
                }
                std::printf("HIDDEN BENCH %d %d %llu ms CPU\n", trial, mode,
                    static_cast<unsigned long long>(threadCpuMs() - start));
            }
            g.testDeferMainRaster = false; refreshAll();
        }
        sent.clear();
    }
    // 23. Output port dies (fake ports): the first failed send marks it Lost, the status line, port box
    //     and tray say so, nothing more is sent to the dead handle, and a rescan reopens it by name.
    {
        r.inputPort = "Test Keyboard";  // the fake keyboard the port tests below open
        fk = FakeMidi{};
        fk.inNames = {r.inputPort};
        fk.outNames = {"Other port", r.outputPort};
        g.capture = nullptr;
        rescan();
        bool ok = false;
        (void)statusText(ok);
        if (!g.in || !outRunning() || !ok || fk.outOpens != 1) return fail(23, "fake ports did not open");
        onShortIn(pack(0x90, 60, 100));
        onShortIn(pack(0x80, 60, 0));
        if (fk.sent.size() < 6) return fail(23, "chord not sent to the fake output");
        fk.outResult = MMSYSERR_INVALHANDLE;
        fk.outSends = 0;
        onShortIn(pack(0x90, 62, 100));
        if (g.outState != PortState::Lost || fk.outSends != 1) return fail(23, "a failed send should mark the output Lost at once");
        onShortIn(pack(0x80, 62, 0));
        const uint8_t idReq[] = {0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7};
        g.router.consumeSysex(idReq, sizeof(idReq), LongSender{});
        if (fk.outSends != 1) return fail(23, "kept sending to a dead output");
        refreshAll();
        if (v.statusOk || v.status.find("STOPPED WORKING") == std::string::npos) return fail(23, "lost output must remain visible in LATEST");
        if (statusText(ok).find("STOPPED WORKING") == std::string::npos || ok || v.outOk ||
            v.output.find("NOT RUNNING") == std::string::npos ||
            std::none_of(r.log.begin(), r.log.end(), [](const std::string& l) { return l.find("stopped working") != std::string::npos; }))
            return fail(23, "a dead output should show in the status line and the port box");
        if (trayTip(r, g.in != nullptr, outRunning()).find("output") == std::string::npos) return fail(23, "tray text, dead output");
        fk.outResult = MMSYSERR_NOERROR;
        fk.sent.clear();
        rescan();
        if (!outRunning() || fk.outCloses != 1 || fk.outOpens != 2) return fail(23, "rescan should close and reopen the dead output");
        refreshAll();
        if (!v.statusOk) return fail(23, "reconnection must restore ordinary LATEST messages");
        onShortIn(pack(0x90, 60, 100));
        onShortIn(pack(0x80, 60, 0));
        if (fk.sent.size() < 6) return fail(23, "reopened output does not send");
        // A port that is simply gone is not reopened.
        fk.outNames = {"Other port"};
        rescan();
        if (g.out || g.outState != PortState::Missing || fk.outOpens != 2) return fail(23, "a missing port should stay closed");
        closeInput();
        g.capture = &sent;
        g.inState = g.outState = PortState::Missing;
        refreshAll();
        KillTimer(g.hwnd, TIMER_RESCAN);
        KillTimer(g.hwnd, TIMER_RESCAN_SOON);
    }
    {  // 24. Hiding must never strand the window: without a tray icon it minimises to the taskbar.
        const bool was = g.trayAdded;
        g.trayAdded = true;
        const int withIcon = hideCommand();
        g.trayAdded = false;
        const int noIcon = hideCommand();
        g.trayAdded = was;
        if (withIcon != SW_HIDE || noIcon != SW_MINIMIZE) return fail(24, "hide without a tray icon must minimise, not hide");
        // C23: the pad goes under the main window, beside it when there is no room below, always on the screen.
        const RECT work{0, 0, 1920, 1040};
        const POINT under = padPlace(RECT{100, 100, 700, 600}, work, 500, 300);
        const POINT right = padPlace(RECT{100, 300, 700, 1000}, work, 500, 300);
        const POINT left = padPlace(RECT{1300, 300, 1900, 1000}, work, 500, 300);
        const POINT none = padPlace(RECT{0, 0, 1920, 1040}, work, 500, 300);
        if (under.x != 100 || under.y != 600 || right.x != 700 || right.y != 300 || left.x != 800 || left.y != 300 ||
            none.x != 0 || none.y != 740)
            return fail(24, "the pad should open under the main window, else beside it, on the screen");
        // C29: window places survive the settings file; old files without them leave them unset.
        GuiPrefs pp;
        KnobLearn kk;
        splitGuiIni(placesIni(true, -1280, 40, true, 5, 900), pp, kk);
        if (!pp.winSet || pp.winX != -1280 || pp.winY != 40 || !pp.padSet || pp.padX != 5 || pp.padY != 900)
            return fail(24, "window= and padwindow= should load as saved");
        GuiPrefs old;
        splitGuiIni("theme=dark\nwindow=12\npadwindow=a,b\n", old, kk);
        if (old.winSet || old.padSet) return fail(24, "a broken window= line must leave the place unset");
    }
    // 28. The refresh timer starts after a message that changed something, and stops when idle.
    {
        KillTimer(g.hwnd, TIMER_REFRESH);
        g.refreshTimerOn = false;
        g.router.dirty = false;
        wndProc(g.hwnd, WM_NULL, 0, 0);
        if (g.refreshTimerOn) return fail(28, "refresh timer started with nothing to draw");
        g.router.dirty = true;
        wndProc(g.hwnd, WM_NULL, 0, 0);
        if (!g.refreshTimerOn) return fail(28, "refresh timer not started after a change");
        wndProc(g.hwnd, WM_TIMER, TIMER_REFRESH, 0);
        if (g.router.dirty || !g.refreshTimerOn) return fail(28, "refresh tick should draw and keep the timer");
        wndProc(g.hwnd, WM_TIMER, TIMER_REFRESH, 0);
        if (g.refreshTimerOn) return fail(28, "refresh timer keeps running while idle");
        onShortIn(pack(0x90, 60, 100));  // a played key, as MM_MIM_DATA would deliver it
        wndProc(g.hwnd, WM_NULL, 0, 0);
        if (!g.refreshTimerOn) return fail(28, "refresh timer not restarted by a played key");
        onShortIn(pack(0x80, 60, 0));
        refreshAll();
        KillTimer(g.hwnd, TIMER_REFRESH);
        g.refreshTimerOn = false;
        sent.clear();
    }
    // 29. Every ZOOM size draws its own picture at its own size, and painting only the changed part puts every
    // pixel exactly where a full paint does.
    {
        refreshAll();
        const int bw = zoomW(kZoomCount - 1), bh = zoomH(kZoomCount - 1);
        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = bw;
        bmi.bmiHeader.biHeight = -bh;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        void* bitsA = nullptr;
        void* bitsB = nullptr;
        HDC dcA = CreateCompatibleDC(nullptr), dcB = CreateCompatibleDC(nullptr);
        HBITMAP bmA = CreateDIBSection(dcA, &bmi, DIB_RGB_COLORS, &bitsA, nullptr, 0);
        HBITMAP bmB = CreateDIBSection(dcB, &bmi, DIB_RGB_COLORS, &bitsB, nullptr, 0);
        if (!dcA || !dcB || !bmA || !bmB || !bitsA || !bitsB) return fail(29, "could not make test bitmaps");
        HGDIOBJ oldA = SelectObject(dcA, bmA), oldB = SelectObject(dcB, bmB);
        const uint32_t* pa = static_cast<const uint32_t*>(bitsA);
        uint32_t* pb = static_cast<uint32_t*>(bitsB);
        const size_t count = static_cast<size_t>(bw) * static_cast<size_t>(bh);
        const int savedZoom = g.zoom;
        const char* bad = nullptr;
        for (int z = 0; z < kZoomCount && !bad; ++z) {  // every size
            g.zoom = z;
            refreshAll();  // drawn in that size's own numbers
            const int k = zoomMult();
            const LONG ww = g.canvas.w * k, wh = g.canvas.h * k;
            const RECT fr = frameFor(z);
            RECT cl{0, 0, ww, wh};
            AdjustWindowRect(&cl, kStyle, FALSE);
            if (gM.id != kZoomMetrics[z] || g.canvas.w != kW || g.canvas.h != gM.H ||
                ww != zoomW(z) || wh != zoomH(z) ||
                fr.right - fr.left != cl.right - cl.left || fr.bottom - fr.top != cl.bottom - cl.top) {
                bad = "a ZOOM size is not drawn at its own size";
                break;
            }
            if (g.padHwnd && (g.padCanvas.w * k != zoomPadW(z) || g.padCanvas.h * k != zoomPadH(z))) {
                bad = "the play pad does not follow a ZOOM size";
                break;
            }
            for (const Control& c : controls(g.view))
                if (c.r.x < 0 || c.r.y < 0 || c.r.x + c.r.w > g.canvas.w || c.r.y + c.r.h > g.canvas.h) bad = "a control is outside the picture";
            if (bad) break;
            std::fill(static_cast<uint32_t*>(bitsA), static_cast<uint32_t*>(bitsA) + count, 0u);
            const RECT whole{0, 0, ww, wh};
            paint(dcA, whole, g.canvas, g.drawnLight);
            GdiFlush();
            // Cover the whole window with small parts of odd sizes and offsets, painted one by one,
            // then the result must equal the full paint pixel for pixel. The parts grow with the size (so 4X
            // stays quick) but never line up with the k x k blocks.
            const LONG sizes[][4] = {{7, 5, 0, 0}, {11, 13, 3, 2}, {1, 3, 0, 1}};
            for (const auto& s : sizes) {
                const LONG e = k > 1 ? 1 : 0;
                const LONG sz[4] = {s[0] * k + e, s[1] * k + e, s[2] * k + e, s[3] * k + e};
                std::fill(pb, pb + count, 0x00FF00FFu);
                for (LONG y = -sz[3]; y < wh; y += sz[1])
                    for (LONG x = -sz[2]; x < ww; x += sz[0]) paint(dcB, RECT{x, y, x + sz[0], y + sz[1]}, g.canvas, g.drawnLight);
                GdiFlush();
                for (LONG y = 0; y < wh && !bad; ++y)
                    for (LONG x = 0; x < ww; ++x) {
                        const size_t i = static_cast<size_t>(y) * static_cast<size_t>(bw) + static_cast<size_t>(x);
                        if (pa[i] != pb[i]) { bad = "painting in parts differs from the full paint"; break; }
                    }
                if (bad) break;
            }
        }
        g.zoom = savedZoom;
        refreshAll();
        SelectObject(dcA, oldA);
        SelectObject(dcB, oldB);
        DeleteObject(bmA);
        DeleteObject(bmB);
        DeleteDC(dcA);
        DeleteDC(dcB);
        if (bad) return fail(29, bad);
    }
    // 27. The exe path is read whole even when the first buffer is too small.
    {
        const std::wstring full = exePath();
        if (full.size() < 5 || exePath(4) != full || exePath(static_cast<DWORD>(full.size())) != full)
            return fail(27, "exe path cut off when the buffer is too small");
    }
    // 26. The second copy keeps looking for the first copy's window for a while.
    {
        int calls = 0;
        const HWND found = waitForWindow([&] { return ++calls >= 3 ? g.hwnd : nullptr; }, 5, 0);
        int never = 0;
        const HWND none = waitForWindow([&]() -> HWND { ++never; return nullptr; }, 4, 0);
        if (found != g.hwnd || calls != 3 || none || never != 4) return fail(26, "second copy gives up on the first window too soon");
    }
    // 25. Input closed under us (fake ports): the late close notice of our own close is ignored even
    //     when the new open got the same handle value; a close by the driver closes and reopens the input.
    {
        fk = FakeMidi{};
        fk.inNames = {r.inputPort};
        fk.outNames = {r.outputPort};
        g.capture = nullptr;
        g.closedIn.clear();
        rescan();
        const HMIDIIN first = g.in;
        if (!first || fk.inOpens != 1) return fail(25, "fake input did not open");
        closeInput();
        fk.reuseHandle = true;  // the reopen gets the same handle value
        fk.nextHandle = reinterpret_cast<uintptr_t>(first);
        rescan();
        if (g.in != first || fk.inOpens != 2) return fail(25, "fake input did not reopen with the same handle");
        wndProc(g.hwnd, MM_MIM_CLOSE, reinterpret_cast<WPARAM>(first), 0);  // late notice of our own close
        if (g.in != first || fk.inCloses != 1 || !g.closedIn.empty()) return fail(25, "our own late close notice closed the new input");
        wndProc(g.hwnd, MM_MIM_CLOSE, reinterpret_cast<WPARAM>(first), 0);  // now the driver closes it
        if (g.in || fk.inCloses != 2) return fail(25, "a close by the driver should close the input");
        if (std::none_of(r.log.begin(), r.log.end(), [](const std::string& l) { return l.find("closed by the driver") != std::string::npos; }))
            return fail(25, "no note about the driver closing the input");
        rescan();
        if (!g.in || g.inState != PortState::Open || fk.inOpens != 3) return fail(25, "rescan should reopen the input by name");
        wndProc(g.hwnd, MM_MIM_CLOSE, 0x1234, 0);  // a stranger handle: ignored
        if (!g.in || fk.inCloses != 2) return fail(25, "an unknown close notice closed the input");
        closeInput();
        closeOutput();
        g.closedIn.clear();
        g.capture = &sent;
        g.inState = g.outState = PortState::Missing;
        refreshAll();
        KillTimer(g.hwnd, TIMER_RESCAN);
        KillTimer(g.hwnd, TIMER_RESCAN_SOON);
    }
    // 38. CLOCK IN (fake ports, strum-plan.md 2.2): it never lists or opens KEYBOARD IN's or SEND TO's port;
    //     the driver's callback fills the ring and WM_APP_CLOCK drains it into the router; a full ring passes
    //     its dropped ticks on with the next one; the readout follows start, tempo and stop; a close by the
    //     driver reconnects; a missing or refused port says so on the status line; NONE closes it.
    {
        fk = FakeMidi{};
        fk.inNames = {r.inputPort, "Host Clock", r.outputPort};
        fk.outNames = {r.outputPort};
        g.capture = nullptr;
        g.closedIn.clear();
        g.clockIn.fake = true;
        rescan();
        const std::vector<std::string> cc = clockChoices();
        if (cc.size() != 2 || cc[0] != "NONE" || cc[1] != "Host Clock")
            return fail(38, "CLOCK IN should list NONE and the inputs that are not KEYBOARD IN or SEND TO");
        g.testPick = MC_CLOCK_IN;
        g.testThen = 1;
        act(C_MENU);
        refreshAll();
        if (r.clockPort != "Host Clock" || !g.clockIn.h || g.clockIn.state != PortState::Open || fk.inOpens != 2 ||
            settingsText().find("\nclockin=Host Clock\n") == std::string::npos || g.view.clockText != "CLOCK --" ||
            r.syncTempo)
            return fail(38, "MENU > CLOCK IN should open the port, save it and show CLOCK --, leaving SYNC as it was");
        if (titleMenuPopup(g.view).cells[MC_TEMPO].enabled || titleMenuPopup(g.view).cells[MC_TAP].enabled)
            return fail(38, "with CLOCK IN a port and no clock yet, TEMPO and TAP should already be greyed (M136)");
        {
            const unsigned keep = r.tempo;
            for (const int cmd : {static_cast<int>(MC_TEMPO), static_cast<int>(MC_TAP)}) {
                g.testPick = cmd;
                g.testThen = tempoChoice(90);
                act(C_MENU);
                refreshAll();
            }
            if (r.tempo != keep) return fail(38, "a greyed TEMPO or TAP should change nothing (M136)");
        }
        r.tempo = 100;  // the clock's 120 BPM replaces it once the clock stops (M134)
        const int64_t gap = 20833;  // 120 BPM
        int64_t t = static_cast<int64_t>(nowUs()) - 49 * gap;
        clockInByte(0xFA, t);
        clockInByte(0x90, t);  // not a clock byte: never stored
        for (int i = 0; i < 48; ++i) clockInByte(0xF8, t += gap);
        if (!g.clockIn.posted || g.clockIn.head - g.clockIn.tail != 49) return fail(38, "the ring should hold FA and 48 ticks");
        drainClock();
        if (g.clockIn.posted || g.clockIn.head != g.clockIn.tail || !r.clockTempo() || std::fabs(r.clock.bpm() - 120.0) > 0.2)
            return fail(38, "WM_APP_CLOCK should hand the ring to the router: 120 BPM");
        refreshAll();
        if (g.view.clockText != "CLOCK 120.0 BPM" || !g.view.clockRunning) return fail(38, "the readout should say CLOCK 120.0 BPM");
        {
            const auto mp = titleMenuPopup(g.view);
            if (mp.cells[MC_TEMPO].enabled || mp.cells[MC_TAP].enabled || mp.cells[MC_TEMPO].value != "120 BPM" || r.tempo != 100)
                return fail(38, "while the clock runs, MENU > TEMPO and TAP should be greyed and TEMPO show the clock's 120 BPM");
        }
        for (int i = 0; i < 300; ++i) clockInByte(0xF8, t += gap);  // no drain: the ring fills
        if (g.clockIn.head - g.clockIn.tail != App::ClockIn::kRing || g.clockIn.dropped != 300 - App::ClockIn::kRing)
            return fail(38, "a full ring should count the ticks it drops");
        drainClock();
        clockInByte(0xF8, t += gap);
        if (g.clockIn.dropped || g.clockIn.ring[(g.clockIn.head - 1) % App::ClockIn::kRing].lost != 300 - App::ClockIn::kRing)
            return fail(38, "the next tick should carry the dropped count");
        drainClock();
        clockInByte(0xFC, t += gap);
        drainClock();
        refreshAll();
        if (g.view.clockText != "CLOCK STOPPED" || g.view.clockRunning || !r.clockTempo() || r.tempo != 120 ||
            titleMenuPopup(g.view).cells[MC_TEMPO].enabled || titleMenuPopup(g.view).cells[MC_TAP].enabled ||
            titleMenuPopup(g.view).cells[MC_TEMPO].value != "120 BPM")
            return fail(38, "a stop should show CLOCK STOPPED, keep the tempo (Q219) and leave TEMPO greyed at 120 BPM (M136)");
        clockInProc(nullptr, MIM_CLOSE, 0, 0, 0);  // the driver closed it
        drainClock();
        if (g.clockIn.h || r.clockTempo() || std::none_of(r.log.begin(), r.log.end(), [](const std::string& l) {
                return l.find("CLOCK IN: Host Clock was closed by the driver") != std::string::npos; }))
            return fail(38, "a close by the driver should close CLOCK IN and say so");
        rescan();
        if (!g.clockIn.h || fk.inOpens != 3) return fail(38, "rescan should reopen CLOCK IN by name");
        bool ok = true;
        r.clockPort = r.outputPort;  // saved by hand onto SEND TO's port
        rescan();
        if (g.clockIn.h || g.clockIn.state != PortState::Refused || statusText(ok).find("CLOCK IN REFUSED") == std::string::npos || ok)
            return fail(38, "CLOCK IN on SEND TO's port should be refused and say so");
        r.clockPort = "Gone Clock";
        rescan();
        if (g.clockIn.h || statusText(ok).find("CLOCK IN MISSING: GONE CLOCK") == std::string::npos || ok ||
            g.view.clockText != "CLOCK X")
            return fail(38, "a missing CLOCK IN should say so");
        refreshAll();
        if (g.view.inOk && g.view.outOk && helpPartNow() != leiahelp::H_CLOCK)
            return fail(38, "a click on the status line should open the help at Follow the tempo");
        r.clockPort = "Host Clock";
        rescan();
        g.testPick = MC_CLOCK_IN;
        g.testThen = 0;
        act(C_MENU);
        refreshAll();
        if (g.clockIn.h || !r.clockPort.empty() || r.noteValuesShown() || !g.view.clockText.empty() ||
            settingsText().find("\nclockin=") != std::string::npos || fk.inCloses != fk.inOpens - 1)
            return fail(38, "MENU > CLOCK IN: NONE should close the port and forget it");
        if (!titleMenuPopup(g.view).cells[MC_TEMPO].enabled || !titleMenuPopup(g.view).cells[MC_TAP].enabled)
            return fail(38, "with CLOCK IN at NONE, TEMPO and TAP should be live again (M136)");
        g.clockIn.fake = false;
        closeInput();
        closeOutput();
        g.closedIn.clear();
        g.capture = &sent;
        g.inState = g.outState = PortState::Missing;
        refreshAll();
        KillTimer(g.hwnd, TIMER_RESCAN);
        KillTimer(g.hwnd, TIMER_RESCAN_SOON);
    }
    // 30. NEVER SEND TO THE INPUT KEYBOARD and the first input (fake ports): with no input chosen the
    //     first input that is not loopMIDI is taken; an output named like it is refused while the box is
    //     ticked, opens when it is unticked and closes again when it is ticked; with only loopMIDI ports
    //     no input is chosen and the status line says so.
    {
        const std::string keepIn = r.inputPort, keepOut = r.outputPort;
        fk = FakeMidi{};
        fk.inNames = {"loopMIDI Port", "Test Keyboard"};
        fk.outNames = {"loopMIDI Port", "Test Keyboard"};
        g.capture = nullptr;
        g.closedIn.clear();
        r.inputPort.clear();
        r.protectInput = true;
        rescan();
        if (r.inputPort != "Test Keyboard" || !g.in) return fail(30, "with no input chosen, the first keyboard input should be taken");
        if (!outRunning() || g.outName != "loopMIDI Port") return fail(30, "the loopMIDI output should open");
        // C38: a note held on another channel (passed through raw) gets its note-off when the output closes.
        onShortIn(pack(0x93, 70, 90));
        fk.sent.clear();
        closeOutput();
        if (std::count(fk.sent.begin(), fk.sent.end(), pack(0x83, 70, 0)) != 1)
            return fail(30, "closing the output should send a note-off for a raw note still held");
        r.outputPort = "Test Keyboard";
        r.outputChosen = true;
        rescan();
        bool ok = true;
        if (g.out || g.outState != PortState::Refused) return fail(30, "the input keyboard was opened as the output");
        if (statusText(ok).find("NEVER SEND") == std::string::npos || ok) return fail(30, "a refused output should say why");
        if (settingsText().find("protectinput=on") == std::string::npos) return fail(30, "protectinput=on not saved");
        act(C_NEVER_SEND);
        if (r.protectInput || !outRunning()) return fail(30, "unticked, the output named like the input should open");
        if (settingsText().find("protectinput=off") == std::string::npos) return fail(30, "protectinput=off not saved");
        act(C_NEVER_SEND);
        if (!r.protectInput || g.out || g.outState != PortState::Refused) return fail(30, "ticked again, that output should close");
        closeInput();
        closeOutput();
        r.inputPort.clear();
        r.outputPort = keepOut;
        r.outputChosen = false;
        fk.inNames = {"loopMIDI Port"};
        rescan();
        if (!r.inputPort.empty() || g.in || statusText(ok).find("KEYBOARD IN MISSING") == std::string::npos)
            return fail(30, "with only loopMIDI ports, no input should be chosen");
        // The Leia port (driver installed): the default output, never the keyboard input, even when saved
        // as the input; a saved output pick still wins; without the driver, back to loopMIDI.
        closeInput();
        closeOutput();
        fk.inNames = {"Leia", "Test Keyboard"};
        fk.outNames = {"loopMIDI Port", "Leia"};
        r.inputPort = "Leia";
        rescan();
        if (r.outputPort != "Leia" || !outRunning() || g.outName != "Leia") return fail(30, "the Leia output should be the default");
        if (r.inputPort != "Test Keyboard" || g.inName != "Test Keyboard") return fail(30, "the Leia input was taken as the keyboard");
        if (settingsText().find("outputchosen=off") == std::string::npos) return fail(30, "outputchosen=off not saved");
        r.outputPort = "loopMIDI Port";
        r.outputChosen = true;
        rescan();
        if (g.outName != "loopMIDI Port") return fail(30, "the saved output pick should win over Leia");
        r.outputChosen = false;
        fk.outNames = {"loopMIDI Port"};
        fk.inNames = {"Test Keyboard"};
        r.outputPort = "Leia";
        rescan();
        if (r.outputPort != "loopMIDI Port" || g.outName != "loopMIDI Port") return fail(30, "without Leia, loopMIDI should be used");
        // Not chosen by the user (AUTO): an MPK225 plugged in later is taken over the first keyboard; a
        // user's pick is kept; NONE (PLAY PAD ONLY) waits for no input and the status line is green.
        fk.inNames = {"Test Keyboard", "MPK225 Port A"};
        const int keepKnob = r.controls.knobs[0];
        const KnobLearn keepLearn = g.knob;
        r.controls.knobs[0] = -1;
        g.knob.learning = false;
        g.knob.awaitK5 = true;
        rescan();
        if (r.inputPort != "MPK225 Port A" || g.inName != "MPK225 Port A")
            return fail(30, "with no input chosen, an MPK225 plugged in later should be taken");
        if (!g.knob.k5Port || !knobWanted(r, g.knob)) return fail(30, "on an MPK225 CHORD SELECT should wait for K5");
        r.inputChosen = true;
        r.inputPort = "Test Keyboard";
        closeInput();
        rescan();
        if (g.inName != "Test Keyboard" || r.inputPort != "Test Keyboard") return fail(30, "the user's input pick should be kept");
        if (g.knob.k5Port || knobWanted(r, g.knob) || knobShortText(r, g.knob) != "NONE" ||
            knobLearnCc(r, g.knob, 0, 16))
            return fail(30, "on another keyboard no knob should be taken as K5");
        closeInput();
        r.inputPort.clear();
        rescan();
        if (g.in || statusText(ok).find("PLAY PAD") == std::string::npos || !ok)
            return fail(30, "NONE (PLAY PAD ONLY) should open no input and show a green status");
        if (settingsText().find("inputchosen=on") == std::string::npos) return fail(30, "inputchosen=on not saved");
        r.inputChosen = false;
        r.outputPort = "Leia";
        fk.outNames = {};
        rescan();
        if (statusText(ok).find("NO OUTPUT") == std::string::npos || statusText(ok).find("loopMIDI") != std::string::npos) return fail(30, "a missing output should say what to do");
        g.knob = keepLearn;
        g.knob.k5Port = true;  // later tests use the default
        r.controls.knobs[0] = keepKnob;
        closeInput();
        closeOutput();
        r.outputPort = keepOut;
        r.outputChosen = false;
        r.inputPort = keepIn;
        g.closedIn.clear();
        g.capture = &sent;
        g.inState = g.outState = PortState::Missing;
        refreshAll();
        KillTimer(g.hwnd, TIMER_RESCAN);
        KillTimer(g.hwnd, TIMER_RESCAN_SOON);
    }
    // 31. Settings of the earlier version: with leia.ini missing, mpk225-chords-app.ini is read once and
    //     saved as leia.ini (the old file is kept); the next start reads leia.ini.
    {
        wchar_t tmp[MAX_PATH];
        const DWORD tn = GetTempPathW(MAX_PATH, tmp);
        const std::string top = narrow(std::wstring(tmp, tn)) + "leia-selftest-ini-zo\xC3\xAB-" + std::to_string(GetCurrentProcessId());
        std::error_code ec;
        std::filesystem::remove_all(u8p(top), ec);
        std::filesystem::create_directories(u8p(top), ec);
        const std::string oldP = top + "\\" + kOldIniName, newP = top + "\\leia.ini";
        auto failI = [&](const char* what) {
            std::error_code e;
            std::filesystem::remove_all(u8p(top), e);
            g.iniPath.clear();
            return fail(31, what);
        };
        std::string oldText = settingsText();
        const auto h = oldText.find('\n');
        oldText = "# MPK225 Chords app settings\n" + (h == std::string::npos ? oldText : oldText.substr(h + 1));
        if (!writeFile(oldP, oldText)) return failI("could not write the old settings file");
        r.log.clear();
        if (!loadSettings(newP, oldP)) return failI("the old settings file was not read");
        std::string got;
        if (!readFile(newP, got) || got.rfind("# Leia settings", 0) != 0) return failI("leia.ini not written from the old file");
        if (!std::filesystem::exists(u8p(oldP))) return failI("the old settings file should be kept");
        if (r.log.empty() || r.log.back().find("earlier version") == std::string::npos)
            return failI("no note about bringing the old settings over");
        if (!writeFile(oldP, "# old\nmode=off\n")) return failI("could not rewrite the old settings file");
        if (!loadSettings(newP, oldP) || r.log.back().find("Settings loaded from") == std::string::npos)
            return failI("the second start should read leia.ini, not the old file");
        // Remember settings off: the file keeps its other lines as they were, a later change is not written,
        // Stay in tray when closed is still saved, and the next start does not load the rest.
        {
            const bool lightKept = g.light;
            g.testPick = MC_REMEMBER;
            act(C_MENU);
            if (g.remember || !readFile(newP, got) || got.find("\nremember=off\n") == std::string::npos)
                return failI("Remember settings off should be saved");
            g.light = !lightKept;
            saveIfChanged();
            g.testPick = MC_TRAY_ON_CLOSE;
            act(C_MENU);
            GuiPrefs gp;
            KnobLearn gk;
            if (!readFile(newP, got)) return failI("settings file gone");
            splitGuiIni(got, gp, gk);
            if (gp.light != lightKept || gp.remember || !gp.trayOnClose)
                return failI("with Remember settings off only the options should be written");
            if (got.find("# Leia settings") != 0) return failI("Remember settings off should keep the other lines");
            g.light = lightKept;
            g.remember = true;
            g.trayOnClose = false;
            r.log.clear();
            if (!loadSettings(newP, oldP) || g.remember || !g.trayOnClose || r.log.empty() ||
                r.log.back().find("Remember settings is off") == std::string::npos)
                return failI("a start with Remember settings off should read only the options");
            g.testPick = MC_REMEMBER;
            act(C_MENU);
            if (!g.remember || !readFile(newP, got) || got.find("\nremember=on\n") == std::string::npos ||
                got.find("\ntrayclose=on\n") == std::string::npos)
                return failI("Remember settings on again should save everything");
            g.trayOnClose = false;
        }
        std::filesystem::remove_all(u8p(top), ec);
        g.iniPath.clear();
    }
    // 32. Chord memory and MIDI learn (fake ports). PIN LAST is learned from a pedal on CC 64 and never
    //     reaches the output; a press pins the last chord; the pinned key keeps its notes across a key
    //     change, a voicing change and CHORD SELECT; UNDO PIN, the Trail cells and CLEAR PINS work; the
    //     settings file keeps the pins and the learned control.
    {
        fk = FakeMidi{};
        fk.inNames = {r.inputPort};
        fk.outNames = {r.outputPort};
        g.capture = nullptr;
        rescan();
        if (!g.in || !outRunning()) return fail(32, "fake ports did not open");
        setMode(1);
        r.pins.clearAll();
        r.trail.clear();
        refreshAll();
        if (controls(v)[C_KEEP].enabled || controls(v)[C_UNDO].enabled || controls(v)[C_TRAIL0].enabled)
            return fail(32, "PIN LAST, UNDO PIN and the Trail should be off with nothing played");
        setChoice(C_LEARN_FOR, static_cast<int>(LearnTarget::KeepLast));
        act(C_LEARN);
        refreshAll();
        if (!g.knob.learning || v.knobText != "PIN LAST: Learning: move a control or press a pad or key")
            return fail(32, "LEARN for PIN LAST");
        act(C_LEARN);
        refreshAll();
        if (g.knob.learning || v.knobText != "PIN LAST: None") return fail(32, "a second LEARN should cancel");
        act(C_LEARN);
        fk.sent.clear();
        onShortIn(pack(0xB0, 64, 127));
        refreshAll();
        if (g.knob.learning || v.knobText != "PIN LAST: CC 64 ch 1" || v.knobShort != "CC 64 CH 1" ||
            fk.sent.size() != 1 || fk.sent[0] != pack(0xB0, 64, 0))
            return fail(32, "PIN LAST should take CC 64, not pass the press on, and send CC 64 at 0 once");
        onShortIn(pack(0xB0, 64, 0));
        onShortIn(pack(0x90, 60, 100));
        onShortIn(pack(0x80, 60, 0));
        refreshAll();
        if (r.trail.size != 1 || !v.trailSet[0] || v.trailSet[1] || r.pins.pinned(60)) return fail(32, "Trail after one chord");
        uint8_t kept[6]{};
        const uint8_t keptCount = r.sentCount;
        for (int i = 0; i < 6; ++i) kept[i] = r.sentNotes[i];
        fk.sent.clear();
        onShortIn(pack(0xB0, 64, 127));
        onShortIn(pack(0xB0, 64, 0));
        refreshAll();
        if (!fk.sent.empty()) return fail(32, "the PIN LAST pedal reached the output");
        if (!r.pins.holds(60, kept, keptCount) || !v.trailOn[0] || !v.anyPinned || !v.tilePinned[r.targetKey(60) % 12])
            return fail(32, "PIN LAST did not pin the last chord to C4");
        auto playsKept = [&]() {
            onShortIn(pack(0x90, 60, 100));
            onShortIn(pack(0x80, 60, 0));
            if (r.sentCount != keptCount) return false;
            for (int i = 0; i < keptCount; ++i)
                if (r.sentNotes[i] != kept[i]) return false;
            return true;
        };
        const unsigned oldTonic = r.map.settings().tonic;
        const VoicingStyle oldStyle = r.style;
        setTonic((oldTonic + 5) % 12);
        r.style = VoicingStyle::Wide;
        if (!playsKept()) return fail(32, "a pinned key changed with the key or voicing");
        onShortIn(pack(0xB1, 20, 100));  // CHORD SELECT (CC 20 ch 2 from step 9)
        if (!playsKept()) return fail(32, "CHORD SELECT changed a pinned key");
        setTonic(oldTonic);
        r.style = oldStyle;
        // The settings file keeps the pin and PIN LAST; a preset does not.
        {
            const std::string file = saveIni(r) + guiIni(false, 0, g.knob);
            ChordRouter copy;
            applyAppDefaults(copy);
            KnobLearn k;
            GuiPrefs gp;
            if (loadIni(splitGuiIni(file, gp, k), copy) != 0) return fail(32, "settings with pins have bad lines");
            if (!copy.pins.holds(60, kept, keptCount) || !copy.actions.keep.cc.is(0, 64))
                return fail(32, "settings round trip lost the pin or PIN LAST");
        }
        act(C_UNDO);
        refreshAll();
        if (r.pins.pinned(60) || v.trailOn[0] || v.anyPinned) return fail(32, "UNDO PIN should unpin C4 again");
        act(C_TRAIL0);
        refreshAll();
        if (!r.pins.holds(60, kept, keptCount) || !v.trailOn[0]) return fail(32, "a Trail click should pin");
        act(C_TRAIL0);
        refreshAll();
        if (r.pins.pinned(60) || v.trailOn[0]) return fail(32, "a click on a pinned Trail cell should unpin");
        act(C_KEEP);
        act(C_CLEAR_PINS);
        refreshAll();
        if (!v.clearPinsArmed || controls(v)[C_CLEAR_PINS].label != "CONFIRM UNPIN" || !r.pins.pinned(60))
            return fail(32, "CLEAR PINS should ask for CONFIRM first");
        act(C_BASS);
        act(C_BASS);
        refreshAll();
        if (v.clearPinsArmed || !r.pins.pinned(60)) return fail(32, "another button should keep the pins");
        act(C_CLEAR_PINS);
        act(C_CLEAR_PINS);
        refreshAll();
        if (r.pins.pinned(60) || v.anyPinned) return fail(32, "CONFIRM did not unpin");
        act(C_CLEAR);
        setChoice(C_LEARN_FOR, static_cast<int>(LearnTarget::ChordSelect));
        refreshAll();
        // CHORD SELECT has been moved since it was learned, so both texts end with its last value.
        if (r.actions.keep.cc.valid() || v.knobText.rfind("CHORD SELECT: CC 20 ch 2, last value ", 0) != 0 ||
            v.knobShort.rfind("CC 20 CH 2 =", 0) != 0)
            return fail(32, "CLEAR for PIN LAST");
        fk.sent.clear();
        onShortIn(pack(0xB0, 64, 127));
        if (fk.sent.size() != 1 || fk.sent[0] != pack(0xB0, 64, 127)) return fail(32, "a cleared pedal should pass through");
        onShortIn(pack(0xB0, 64, 0));
        // A pad (note 36 on channel 10) learned for ADD TO SKETCH, a key for PLAY NEXT: neither reaches the output, the
        // pad stores the last chord, the key sounds the next saved chord while held. CHORD SELECT takes no note.
        {
            g.memory = ChordMemory{};
            onShortIn(pack(0x90, 60, 100));
            onShortIn(pack(0x80, 60, 0));
            act(C_LEARN);  // CHORD SELECT is picked: a note is played, not learned
            onShortIn(pack(0x99, 36, 100));
            if (!g.knob.learning || r.actions.find(9, 36, true) != LearnTarget::ChordSelect)
                return fail(32, "CHORD SELECT should not learn a pad");
            onShortIn(pack(0x89, 36, 0));
            act(C_LEARN);
            setChoice(C_LEARN_FOR, static_cast<int>(LearnTarget::Store));
            act(C_LEARN);
            fk.sent.clear();
            onShortIn(pack(0x99, 36, 100));
            onShortIn(pack(0x89, 36, 0));
            refreshAll();
            if (g.knob.learning || !r.actions.store.cc.isNote(9, 36) || !fk.sent.empty() || g.memory.size() != 0 ||
                v.knobText != "ADD TO SKETCH: Note 36 ch 10, last value 0")  // the release, after the learn
                return fail(32, "ADD TO SKETCH should learn the pad without storing or passing it on");
            onShortIn(pack(0x99, 36, 100));
            onShortIn(pack(0x89, 36, 0));
            if (g.memory.size() != 1 || !fk.sent.empty()) return fail(32, "the learned pad should store, silently");
            setChoice(C_LEARN_FOR, static_cast<int>(LearnTarget::Next));
            act(C_LEARN);
            onShortIn(pack(0x90, 48, 100));
            onShortIn(pack(0x80, 48, 0));
            if (!r.actions.next.cc.isNote(0, 48)) return fail(32, "NEXT should learn key 48");
            fk.sent.clear();
            onShortIn(pack(0x90, 48, 100));
            if (g.holdId != C_MEM_NEXT || fk.sent.empty()) return fail(32, "the learned NEXT key should sound the next chord");
            onShortIn(pack(0x80, 48, 0));
            if (g.holdId >= 0) return fail(32, "letting go of the learned NEXT key should end the chord");
            act(C_CLEAR);
            setChoice(C_LEARN_FOR, static_cast<int>(LearnTarget::Store));
            act(C_CLEAR);
            setChoice(C_LEARN_FOR, static_cast<int>(LearnTarget::ChordSelect));
            fk.sent.clear();
            onShortIn(pack(0x99, 36, 100));
            onShortIn(pack(0x89, 36, 0));
            if (g.memory.size() != 1 || fk.sent.empty()) return fail(32, "a cleared pad should play again");
            g.memory = ChordMemory{};
        }
        closeOutput();
        closeInput();
        g.capture = &sent;
        g.inState = g.outState = PortState::Missing;
        refreshAll();
        KillTimer(g.hwnd, TIMER_RESCAN);
        KillTimer(g.hwnd, TIMER_RESCAN_SOON);
    }
    // 33. The play pad (docs\QWERTY_MODE_DESIGN.md, Step 1), driven by fake key messages. MENU > PLAY PAD
    //     opens it; keys play only while it is in front with PLAY KEYS on; a repeat never retriggers;
    //     losing focus, an Alt key-up, PLAY KEYS off and closing the pad end every note; Pause and the
    //     second panic key end all notes; numpad -/+, the arrows, Enter and Backspace do what the pad's
    //     help lines say; Alt+F4 stays Windows' own; SMART, FREE, OFF and LATCH work from PC keys; the
    //     keys* lines round-trip.
    {
        auto keyLp = [](uint8_t scan, bool ext, bool down, bool rep, bool alt = false) {
            uint32_t lp = 1u | (static_cast<uint32_t>(scan) << 16);
            if (ext) lp |= 1u << 24;
            if (alt) lp |= 1u << 29;
            if (rep || !down) lp |= 1u << 30;
            if (!down) lp |= 1u << 31;
            return static_cast<LPARAM>(lp);
        };
        auto press = [&](uint8_t vkc, uint8_t scan, bool ext = false, bool rep = false) {
            return padKey(WM_KEYDOWN, vkc, keyLp(scan, ext, true, rep));
        };
        auto lift = [&](uint8_t vkc, uint8_t scan, bool ext = false) {
            return padKey(WM_KEYUP, vkc, keyLp(scan, ext, false, false));
        };
        auto noteOns = [&]() {
            unsigned n = 0;
            for (uint32_t m : sent)
                if ((m & 0xF0u) == 0x90u && ((m >> 16) & 0x7Fu)) ++n;
            return n;
        };
        auto noteOffs = [&]() {
            unsigned n = 0;
            for (uint32_t m : sent)
                if ((m & 0xF0u) == 0x80u || ((m & 0xF0u) == 0x90u && !((m >> 16) & 0x7Fu))) ++n;
            return n;
        };
        auto sentCc = [&](uint8_t cc) {
            for (uint32_t m : sent)
                if ((m & 0xF0u) == 0xB0u && ((m >> 8) & 0x7Fu) == cc) return true;
            return false;
        };
        const uint8_t kZ = 0x2C, kX = 0x2D, kC = 0x2E;
        setMode(1);
        r.latch = false;
        r.pins.clearAll();
        r.trail.clear();
        refreshAll();
        if (g.padHwnd || v.playPad || menuOn(MC_PLAY_PAD)) return fail(33, "the play pad should start closed");
        menuPick(MC_PLAY_PAD);
        if (!g.padHwnd || !v.playPad || !menuOn(MC_PLAY_PAD) || !g.padWanted || !g.padPainted)
            return fail(33, "MENU > PLAY PAD did not open the pad");
        sent.clear();
        if (!press('Z', kZ) || !sent.empty() || g.keys.soundingCount())
            return fail(33, "a key should play nothing (and type nothing) before the pad is in front");
        SendMessageW(g.padHwnd, WM_SETFOCUS, 0, 0);
        if (!g.padActive) return fail(33, "focus did not make the pad active");
        if (g.keys.base() != 48) return fail(33, "Z should start on MIDI note 48");
        if (!press('Z', kZ) || noteOns() < 3 || !g.keys.sounding(kZ, false) || !padView().down[kZ])
            return fail(33, "Z should play a SMART chord and light its key");
        const size_t sentBefore = sent.size();
        if (!press('Z', kZ, false, true) || sent.size() != sentBefore) return fail(33, "an autorepeat retriggered Z");
        sent.clear();
        if (!lift('Z', kZ) || !noteOffs() || g.keys.soundingCount()) return fail(33, "the key-up should end Z's chord");
        if (r.trail.empty() || r.trail.newest(0).key != 48) return fail(33, "Z's chord should be in the Trail on C3");
        press('X', kX);
        sent.clear();
        SendMessageW(g.padHwnd, WM_KILLFOCUS, 0, 0);
        if (g.padActive || g.keys.soundingCount() || !noteOffs()) return fail(33, "losing focus should end every note");
        sent.clear();
        lift('X', kX);
        if (!sent.empty()) return fail(33, "a key-up after focus loss sent something");
        SendMessageW(g.padHwnd, WM_SETFOCUS, 0, 0);
        if (padKey(WM_SYSKEYDOWN, VK_F4, keyLp(0x3E, false, true, false, true)))
            return fail(33, "Alt+F4 should stay Windows' own");
        if (!padKey(WM_SYSKEYDOWN, 'Z', keyLp(kZ, false, true, false, true)) || !sent.empty())
            return fail(33, "Alt+Z should play nothing and stay off the menu");
        if (SendMessageW(g.padHwnd, WM_SYSKEYDOWN, VK_MENU, keyLp(0x38, false, true, false, true)) != 0 ||
            SendMessageW(g.padHwnd, WM_SYSKEYDOWN, VK_F10, keyLp(0x44, false, true, false)) != 0)
            return fail(33, "a lone Alt or F10 should be swallowed");
        press('C', kC);
        sent.clear();
        if (!padKey(WM_SYSKEYUP, 'C', keyLp(kC, false, false, false, true)) || !noteOffs() || g.keys.soundingCount())
            return fail(33, "an Alt key-up should end the chord");
        if (!press(VK_ADD, 0x4E) || g.keys.octave != 4 || g.keys.base() != 60 || padView().lowerC.empty())
            return fail(33, "numpad + should raise the octave");
        if (!press(VK_SUBTRACT, 0x4A) || g.keys.octave != 3) return fail(33, "numpad - should lower the octave");
        press('Z', kZ);
        lift('Z', kZ);
        const unsigned steps = r.chordSteps;
        if (!press(VK_DOWN, 0x50, true) || !press(VK_UP, 0x48, true) || r.chordSteps != steps + 2)
            return fail(33, "Up/Down should step CHORD SELECT");
        if (!press(VK_RIGHT, 0x4D, true) || !press(VK_LEFT, 0x4B, true)) return fail(33, "Left/Right should step the group");
        if (!press(VK_RETURN, 0x1C) || !r.pins.pinned(48)) return fail(33, "Enter should keep the last chord");
        if (!press(VK_BACK, 0x0E) || r.pins.pinned(48)) return fail(33, "Backspace should undo the pin");
        if (!press(VK_PRIOR, 0x49, true) || g.keys.octave != 4 || !press(VK_NEXT, 0x51, true) || g.keys.octave != 3)
            return fail(33, "Page Up / Page Down should change the octave");
        {
            const uint8_t vel = g.keys.velocity;
            if (!press(VK_DIVIDE, 0x35, true) || g.keys.velocity != vel - QwertyKeys::kVelocityStep ||
                !press(VK_MULTIPLY, 0x37) || g.keys.velocity != vel)
                return fail(33, "number pad / and * should change the velocity");
            const int listBefore = g.memory.size();
            press('Z', kZ);
            lift('Z', kZ);
            if (!press(VK_INSERT, 0x52, true) || g.memory.size() != listBefore + 1) return fail(33, "Insert should ADD TO SKETCH");
            // Ctrl+Z / Ctrl+Y (bug 9): outside the sketch group they change nothing and the status line says why.
            const int focusWas = v.focus;
            g.view.focus = C_SMART;
            sent.clear();
            g.padCtrl = true;
            const bool outside = press('Z', kZ);
            g.padCtrl = false;
            refreshAll();
            if (!outside || noteOns() || g.memory.size() != listBefore + 1 ||
                v.lastLine.find(capsKeepChords("ACTS ON THE SKETCH")) == std::string::npos && v.lastLine.find(capsKeepChords("acts on the sketch")) == std::string::npos)
                return fail(33, "Ctrl+Z outside the sketch group should change nothing and say why");
            g.view.focus = C_MEM_UNDO;
            sent.clear();
            g.padCtrl = true;
            const bool undo = press('Z', kZ);
            g.padCtrl = false;
            if (!undo || noteOns() || g.memory.size() != listBefore) return fail(33, "Ctrl+Z should undo the store, playing nothing");
            g.padCtrl = true;
            press('Y', 0x15);
            g.padCtrl = false;
            if (g.memory.size() != listBefore + 1) return fail(33, "Ctrl+Y should redo the store");
            g.view.focus = focusWas;
            g.memory.setPage(static_cast<int>(listBefore) / ChordMemory::kCells);  // the page that shows the new chord
            const int cell = static_cast<int>(listBefore) % ChordMemory::kCells + 1;
            const uint8_t kNum[9] = {0, 0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48};
            sent.clear();
            if (cell < 1 || cell > 8 || !press(static_cast<uint8_t>(VK_NUMPAD0 + cell), kNum[cell]) || g.holdId < 0 || !noteOns())
                return fail(33, "number pad 1-8 should sound a saved chord on the pad");
            sent.clear();
            if (!lift(static_cast<uint8_t>(VK_NUMPAD0 + cell), kNum[cell]) || g.holdId >= 0 || !noteOffs())
                return fail(33, "its key-up should end the saved chord");
            act(C_MEM_UNDO);  // the list as it was
        }
        r.latch = true;
        press('Z', kZ);
        lift('Z', kZ);
        sent.clear();
        SendMessageW(g.padHwnd, WM_KILLFOCUS, 0, 0);
        if (!noteOffs()) return fail(33, "losing focus should end a latched chord too");
        SendMessageW(g.padHwnd, WM_SETFOCUS, 0, 0);
        press('Z', kZ);
        sent.clear();
        lift('Z', kZ);
        if (noteOffs()) return fail(33, "LATCH should hold Z's chord after the key-up");
        if (!press(VK_PAUSE, 0x45) || !noteOffs() || !sentCc(123)) return fail(33, "panic should end the latched chord");
        r.latch = false;
        press('Z', kZ);
        sent.clear();
        if (!press(VK_ESCAPE, 0x01) || g.keys.soundingCount() || !sentCc(123)) return fail(33, "Escape should end all notes");
        lift('Z', kZ);
        {
            const uint8_t keep = g.keys.panicKey;
            g.keys.panicKey = VK_F10;
            press('Z', kZ);
            sent.clear();
            const bool used = padKey(WM_SYSKEYDOWN, VK_F10, keyLp(0x44, false, true, false));
            g.keys.panicKey = keep;
            if (!used || g.keys.soundingCount() || !sentCc(123)) return fail(33, "F10 as the panic key should end all notes");
            lift('Z', kZ);
        }
        press('Z', kZ);
        sent.clear();
        if (!press(VK_PAUSE, 0x45) || g.keys.soundingCount() || !sentCc(123)) return fail(33, "Pause should end all notes");
        sent.clear();
        if (!lift('Z', kZ) || !sent.empty()) return fail(33, "the key-up after Pause sent something");
        g.keys.panicKey2 = 0x7A;  // F11 (Scroll Lock is never a panic key: bug 10)
        press('Z', kZ);
        sent.clear();
        if (!press(0x7A, 0x57) || g.keys.soundingCount() || !sentCc(123)) return fail(33, "the second panic key");
        lift('Z', kZ);
        setMode(0);
        sent.clear();
        press('Z', kZ);
        if (noteOns() != 1 || sent.back() != pack(static_cast<uint8_t>(0x90 | r.keysChannel()), 48, g.keys.velocity))
            return fail(33, "with OFF Z should send one note, C3");
        lift('Z', kZ);
        setMode(2);
        sent.clear();
        press('Z', kZ);
        if (noteOns() < 2) return fail(33, "FREE should play a chord from Z");
        lift('Z', kZ);
        setMode(1);
        {
            g.keys.octave = 5;
            g.keys.velocity = 90;
            g.keys.accent = 0;
            const std::string text = settingsText();
            GuiPrefs gp;
            KnobLearn k;
            ChordRouter copy;
            applyAppDefaults(copy);
            if (loadIni(splitGuiIni(withoutMemLines(text), gp, k), copy) != 0)
                return fail(33, "settings with keys lines have bad lines");
            if (text.find("\nkeys=pad\n") == std::string::npos || text.find("\nkeyspanic2=f11\n") == std::string::npos ||
                !gp.keys.pad || gp.keys.octave != 5 || gp.keys.velocity != 90 || gp.keys.accent != 0 ||
                gp.keys.panic != vk::kPause || gp.keys.panic2 != 0x7A)
                return fail(33, "keys lines did not round-trip");
            const std::string pt = "\n" + presetText(r);
            if (pt.find("\nkeys") != std::string::npos) return fail(33, "a preset should not keep the keys lines");
            g.keys.octave = QwertyKeys::kOctaveDefault;
            g.keys.velocity = QwertyKeys::kVelocityDefault;
            g.keys.accent = QwertyKeys::kAccentDefault;
            g.keys.panicKey2 = vk::kEscape;
        }
        press('Z', kZ);
        sent.clear();
        SendMessageW(g.padHwnd, WM_CLOSE, 0, 0);
        refreshAll();
        if (g.padHwnd || g.padWanted || v.playPad || g.keys.soundingCount() || !noteOffs())
            return fail(33, "closing the pad should end its notes");
        menuPick(MC_PLAY_PAD);
        menuPick(MC_PLAY_PAD);
        if (g.padHwnd || g.padWanted) return fail(33, "PLAY PAD twice should close the pad again");
        sent.clear();
    }
    // 36. The pad's KEYS switch (include\PlayAnywhere.h; after 33, as it uses the pad), with a fake hook: it
    //     starts on PAD IN FRONT with the pad closed; the F9 hotkey opens the pad on ALL WINDOWS; a key the
    //     hook hands over plays; the pad's KEYS cell, sleep, locking the PC, a panic key and closing the pad
    //     end every note; the tray and MENU show it; keysarm= round-trips and keysanywhere= is dropped.
    {
        auto noteOns = [&]() {
            unsigned n = 0;
            for (uint32_t m : sent)
                if ((m & 0xF0u) == 0x90u && ((m >> 16) & 0x7Fu)) ++n;
            return n;
        };
        auto noteOffs = [&]() {
            unsigned n = 0;
            for (uint32_t m : sent)
                if ((m & 0xF0u) == 0x80u || ((m & 0xF0u) == 0x90u && !((m >> 16) & 0x7Fu))) ++n;
            return n;
        };
        auto handed = [&](uint8_t vkc, uint8_t scan, bool up) {  // as the hook posts it
            SendMessageW(g.hwnd, WM_APP_KEYS, vkc, static_cast<LPARAM>(scan | (up ? 0x200 : 0)));
            refreshAll();
        };
        auto hotkey = [&]() {
            SendMessageW(g.hwnd, WM_HOTKEY, kAnywhereHotkey, 0);
            refreshAll();
        };
        auto trayOn = [&]() {
            TrayState ts;
            ts.anywhere = g.anywhere.armed;
            return trayPopup(ts).cells[T_ANYWHERE].on;
        };
        const auto menuValue = [&](int cmd) { return titleMenuPopup(v).cells[static_cast<size_t>(cmd)].value; };
        const uint8_t kZ = 0x2C;
        g.fakeHook = true;
        setMode(1);
        r.latch = false;
        refreshAll();
        if (g.anywhere.armed || g.padHwnd || g.hook) return fail(36, "KEYS should start on PAD IN FRONT, with the pad closed");
        if (g.anywhereToggle != vk::kF9 || menuValue(MC_ANYWHERE_KEY) != "F9")
            return fail(36, "MENU should show SWITCH KEY: F9");
        handed('Z', kZ, false);
        if (!sent.empty()) return fail(36, "a handed-over key should play nothing on PAD IN FRONT");
        hotkey();
        if (!g.anywhere.armed || !g.padHwnd || !padView().anywhere || !g.padWanted)
            return fail(36, "F9 with the pad closed should open it on KEYS: ALL WINDOWS");
        if (padControls(padView())[P_KEYS].label != "KEYS: ALL WINDOWS" || !trayOn() || !anywhereIcon(trayIconId()))
            return fail(36, "the pad's KEYS cell and the tray should show ALL WINDOWS");
        sent.clear();
        handed('Z', kZ, false);
        if (noteOns() < 1 || !g.keys.soundingCount()) return fail(36, "a handed-over Z should play");
        handed('Z', kZ, true);
        if (!noteOffs() || g.keys.soundingCount()) return fail(36, "a handed-over Z key-up should end it");
        handed('Z', kZ, false);
        sent.clear();
        {
            const Rect kb = padControls(padView())[P_KEYS].r;
            const LPARAM at = MAKELPARAM(kb.x * zoomMult() + 1, kb.y * zoomMult() + 1);
            SendMessageW(g.padHwnd, WM_LBUTTONDOWN, MK_LBUTTON, at);
            SendMessageW(g.padHwnd, WM_LBUTTONUP, 0, at);
            refreshAll();
        }
        if (g.anywhere.armed || g.keys.soundingCount() || !noteOffs() || !g.padHwnd || padView().anywhere)
            return fail(36, "the pad's KEYS cell should go back to PAD IN FRONT, end the notes and keep the pad");
        if (padControls(padView())[P_KEYS].label != "KEYS: PAD IN FRONT" || trayOn())
            return fail(36, "the pad's KEYS cell and the tray should show PAD IN FRONT");
        sent.clear();
        handed('Z', kZ, false);
        if (!sent.empty()) return fail(36, "a key posted just before it went off should play nothing");
        onTrayCommand(T_ANYWHERE);
        if (!g.anywhere.armed) return fail(36, "the tray should turn ALL WINDOWS on");
        handed('Z', kZ, false);
        sent.clear();
        SendMessageW(g.hwnd, WM_POWERBROADCAST, PBT_APMSUSPEND, 0);
        refreshAll();
        if (g.anywhere.armed || !noteOffs() || !g.padHwnd) return fail(36, "sleep should go back to PAD IN FRONT and end the notes");
        hotkey();
        handed('Z', kZ, false);
        if (!g.keys.soundingCount()) return fail(36, "F9 with the pad open should turn ALL WINDOWS on");
        sent.clear();
        handed(VK_PAUSE, 0x45, false);
        if (g.keys.soundingCount() || !noteOffs()) return fail(36, "a panic key handed over should end all notes");
        SendMessageW(g.hwnd, WM_WTSSESSION_CHANGE, WTS_SESSION_LOCK, 0);
        refreshAll();
        if (g.anywhere.armed || !g.padHwnd) return fail(36, "locking the PC should go back to PAD IN FRONT");
        hotkey();
        hotkey();
        if (g.anywhere.armed || !g.padHwnd) return fail(36, "F9 twice should go back to PAD IN FRONT and keep the pad");
        hotkey();
        handed('Z', kZ, false);
        sent.clear();
        menuPick(MC_PLAY_PAD);
        if (g.padHwnd || g.anywhere.armed || g.keys.soundingCount() || !noteOffs())
            return fail(36, "closing the pad should go back to PAD IN FRONT and end the notes");
        // SWITCH KEY and the settings lines.
        menuPick(MC_ANYWHERE_KEY, 2);
        if (g.anywhereToggle != vk::kScroll || menuValue(MC_ANYWHERE_KEY) != "SCROLL LOCK")
            return fail(36, "SWITCH KEY: SCROLL LOCK should be picked");
        {
            const std::string text = settingsText();
            GuiPrefs gp;
            KnobLearn k;
            ChordRouter copy;
            applyAppDefaults(copy);
            if (loadIni(splitGuiIni(withoutMemLines(text) + "keysanywhere=strip\n", gp, k), copy) != 0)
                return fail(36, "settings with keysarm= (and an old keysanywhere=) have bad lines");
            if (text.find("\nkeysarm=scrolllock\n") == std::string::npos || text.find("keysanywhere") != std::string::npos ||
                gp.keys.arm != vk::kScroll)
                return fail(36, "keysarm= did not round-trip, or keysanywhere= was written");
            if (("\n" + presetText(r)).find("\nkeysarm") != std::string::npos) return fail(36, "a preset should not keep keysarm=");
        }
        menuPick(MC_ANYWHERE_KEY, 0);
        if (g.padHwnd || g.anywhere.armed || g.anywhereToggle != vk::kF9) return fail(36, "the end state should be F9, pad closed");
        g.fakeHook = false;
        sent.clear();
    }
    // 34. The sketch (docs\CHORD_MEMORY_STAGES_2_4.md): ADD TO SKETCH keeps what was played; nine items page
    //     as 8 + 1; a cell, PREVIOUS/NEXT and keys 1-8 sound only while held; NEXT wraps unless MENU >
    //     MEMORY: WRAP AT THE ENDS is off; UNDO/REDO, Delete and CLEAR SKETCH then UNDO; FITS NEXT
    //     fills and plays; the settings file keeps the list and a preset does not; both exports are
    //     written to a temporary folder named with the process id.
    {
        auto noteOns = [&]() {
            unsigned n = 0;
            for (uint32_t m : sent)
                if ((m & 0xF0u) == 0x90u && ((m >> 16) & 0x7Fu)) ++n;
            return n;
        };
        auto noteOffs = [&]() {
            unsigned n = 0;
            for (uint32_t m : sent)
                if ((m & 0xF0u) == 0x80u || ((m & 0xF0u) == 0x90u && !((m >> 16) & 0x7Fu))) ++n;
            return n;
        };
        auto mainKey = [&](UINT msg, WPARAM vkc, bool rep = false) {
            LPARAM lp = 1;
            if (rep || msg == WM_KEYUP) lp |= static_cast<LPARAM>(1u << 30);
            if (msg == WM_KEYUP) lp |= static_cast<LPARAM>(1u << 31);
            SendMessageW(g.hwnd, msg, vkc, lp);
        };
        auto centre = [&](int id, int& x, int& y) {
            const Control c = controls(v)[static_cast<size_t>(id)];
            x = c.r.x + c.r.w / 2;
            y = c.r.y + c.r.h / 2;
            return c.enabled;
        };
        auto menuEnabled = [&](int cmd) { return titleMenuPopup(v).cells[static_cast<size_t>(cmd)].enabled; };
        setMode(1);
        r.latch = false;
        r.pins.clearAll();
        g.memory = ChordMemory{};  // an empty list with no history
        refreshAll();
        if (!controls(v)[C_STORE].visible || !controls(v)[C_MEM0].visible) return fail(34, "SKETCH should always be shown");
        if (v.memAny || v.memState != "SKETCH EMPTY: PLAY, THEN ADD" || controls(v)[C_MEM0].enabled ||
            controls(v)[C_MEM_NEXT].enabled || controls(v)[C_MEM_UNDO].enabled || menuEnabled(MC_MEM_CLEAR) ||
            menuEnabled(MC_EXPORT_MID) || !menuOn(MC_MEM_WRAP))
            return fail(34, "the empty list: cells, NEXT, UNDO, CLEAR SKETCH and EXPORT off, WRAP on");
        uint8_t firstNotes[6]{};
        uint8_t firstCount = 0;
        for (int k = 0; k < 9; ++k) {
            onShortIn(pack(0x90, static_cast<uint8_t>(60 + k), 100));
            onShortIn(pack(0x80, static_cast<uint8_t>(60 + k), 0));
            refreshAll();
            if (!controls(v)[C_STORE].enabled) return fail(34, "ADD TO SKETCH should be on after a chord");
            if (k == 0) {
                firstCount = r.lastPlayed.count;
                for (int i = 0; i < 6; ++i) firstNotes[i] = r.lastPlayed.notes[i];
            }
            act(C_STORE);
        }
        refreshAll();
        // ADD TO SKETCH keeps the page being played: nine stored items still show page 1, item 9 is current.
        if (g.memory.size() != 9 || g.memory.page() != 0 || g.memory.cursor() != 8 || !v.memSet[7] ||
            !v.memCanRight)
            return fail(34, "nine stored items should stay on page 1 with item 9 current");
        act(C_MEM_RIGHT);
        refreshAll();
        if (g.memory.page() != 1 || !v.memSet[0] || v.memSet[1] || !v.memCanLeft || v.memCanRight)
            return fail(34, "> should show page 2 with one item");
        act(C_MEM_LEFT);
        refreshAll();
        if (g.memory.page() != 0 || !v.memSet[7] || v.memCanLeft || !v.memCanRight)
            return fail(34, "< should show page 1 with eight items");
        if (g.memory.at(0)->count != firstCount ||
            !std::equal(firstNotes, firstNotes + firstCount, g.memory.at(0)->notes))
            return fail(34, "item 1 should be exactly the chord played");
        // A cell pressed with the mouse sounds item 1 until it is let go.
        int x = 0, y = 0;
        if (!centre(C_MEM0, x, y)) return fail(34, "cell 1 should be on");
        sent.clear();
        onMouseDown(x, y);
        if (noteOns() != firstCount || noteOffs() || g.memory.cursor() != 0 || !v.memOn[0] ||
            v.memState != "SKETCH 1/9: " + v.mem[0] + ", PAGE 1/2")
            return fail(34, "pressing cell 1 should select and sound item 1");
        onMouseUp(x, y);
        if (noteOffs() != firstCount) return fail(34, "letting go of cell 1 should end its notes");
        // Drag tests use the same mouse handlers as the actual app; restore the original sketch after.
        {
            const auto sketchBefore=g.memory;
            const ChordRouter beforeRouter=r;
            const auto at=[&](int id){const Rect a=layout(v).r[id];return POINT{a.x+a.w/2,a.y+a.h/2};};
            const auto drag=[&](POINT a,POINT b){onMouseDown(a.x,a.y);onMouseMove(b.x,b.y);onMouseUp(b.x,b.y);};
            const auto first=*g.memory.at(0);
            const auto third=*g.memory.at(2);
            sent.clear();
            // Lift is a paint-only operation: source stays in memory, ghost moves,
            // destination tracks the actual pointer. Verify no label truncation.
            {
                const auto a=at(C_MEM0), b=at(C_MEM0+2), c=at(C_MEM0+4);
                onMouseDown(a.x,a.y);
                if(v.sketchDragging || !v.sketchDragLabel.empty()) return fail(34,"lift before threshold");
                onMouseMove(b.x,b.y);
                if(!v.sketchDragging || v.sketchLiftCell!=0 || v.sketchDrop!=2 ||
                   v.sketchDragLabel!=itemLabel(first,r.middleC) || v.sketchDragX!=b.x ||
                   v.sketchDragY!=b.y || g.memory.items()!=sketchBefore.items())
                    return fail(34,"lift state/source vacancy/target");
                const Rect old=sketchLiftRect(v,layout(v));
                onMouseMove(c.x,c.y);
                const Rect moved=sketchLiftRect(v,layout(v));
                if(moved.x<=old.x || v.sketchDrop!=4 || g.memory.items()!=sketchBefore.items())
                    return fail(34,"lift follows pointer");
                onMouseMove(b.x,b.y);
                if(!g_snapshot.empty()) {
                    const std::string path=narrow(g_snapshot);
                    for(int z=0;z<kMetricsCount;++z) {
                        UseSize use(z);
                        for(bool light:{false,true}) {
                            View image=v; image.light=light; image.statusOk=true;
                            const auto lay=layout(image); const Rect target=lay.r[C_MEM0+2];
                            image.sketchDragX=target.x+target.w/2; image.sketchDragY=target.y+target.h/2;
                            const Rect lift=sketchLiftRect(image,lay);
                            Canvas canvas(kW,lay.h); std::vector<TextMark> marks; canvas.marks=&marks;
                            render(image,canvas);
                            bool label=false;
                            for(const auto& mark:marks) if(mark.s==image.sketchDragLabel && lift.contains(mark.x,mark.y)) label=true;
                            if(!label || labelW(image.sketchDragLabel)>lift.w-gM.centrePad ||
                               canvas.at(lift.x,lift.y)!=R_ACCENT || canvas.at(target.x,target.y)!=R_ACCENT ||
                               lift.y+lift.h>target.y)
                                return fail(34,"lift render label/target/position");
                            if(!writeViewPng(path+"/sketch-lift-"+std::to_string(z)+(light?"-light.png":"-dark.png"),image))
                                return fail(34,"lift snapshot failed");
                            // Even long names remain fully readable and inside the canvas at edges.
                            image.sketchDragLabel="Cmaj7add13#11/E CUSTOM";
                            for(int edgeX:{-50,kW/2,kW+50}) for(int edgeY:{-50,lay.h/2,lay.h+50}) {
                                image.sketchDragX=edgeX; image.sketchDragY=edgeY;
                                const Rect edge=sketchLiftRect(image,lay);
                                if(edge.x<0 || edge.y<0 || edge.x+edge.w>kW || edge.y+edge.h>lay.h ||
                                   labelW(image.sketchDragLabel)>edge.w-gM.centrePad)
                                    return fail(34,"lift long label or edge clipping");
                            }
                        }
                    }
                }
                onMouseUp(b.x,b.y);
                if(v.sketchDragging || v.sketchLiftCell!=-1 || !v.sketchDragLabel.empty())
                    return fail(34,"lift cleanup on drop");
            }
            if(g.memory.size()!=9 || *g.memory.at(2)!=first || *g.memory.at(1)!=third || noteOns()!=noteOffs() || g.sketchDrag.active)
                return fail(34,"drag reorder, balanced audition or cleanup");
            if(!g.memory.undo() || g.memory.items()!=sketchBefore.items()) return fail(34,"drag reorder undo");
            refreshAll();
            drag(at(C_MEM0),POINT{4,4});
            if(g.memory.size()!=8 || !g.memory.undo() || g.memory.items()!=sketchBefore.items()) return fail(34,"drag outside removal/undo");
            refreshAll();
            auto a=at(C_MEM0),b=at(C_MEM0+2);
            onMouseDown(a.x,a.y);onMouseMove(b.x,b.y);onKey(VK_ESCAPE,0);onMouseUp(b.x,b.y);
            if(g.memory.items()!=sketchBefore.items() || g.holdId>=0 || g.view.sketchDragging ||
               g.view.sketchLiftCell!=-1 || !g.view.sketchDragLabel.empty()) return fail(34,"drag escape cancel");
            // Tiny pointer movement remains a hold; losing capture cancels, never deletes.
            a=at(C_MEM0); b=at(C_MEM0+1);
            sent.clear();
            onMouseDown(a.x,a.y); onMouseMove(a.x+1,a.y+1); onMouseUp(a.x+1,a.y+1);
            if(g.memory.items()!=sketchBefore.items() || noteOns()!=noteOffs() || g.sketchDrag.source>=0)
                return fail(34,"small movement must not edit the sketch");
            onMouseDown(a.x,a.y);onMouseMove(b.x,b.y);
            SendMessageW(g.hwnd,WM_CAPTURECHANGED,0,0);
            onMouseUp(b.x,b.y);
            if(g.memory.items()!=sketchBefore.items() || g.holdId>=0 || g.view.sketchDragging)
                return fail(34,"lost capture must cancel a sketch drag");
            auto tile=at(C_TILE0+4);
            const auto expected=sketchSourceItem(C_TILE0+4,-1);
            const auto settings=saveIni(r);
            drag(tile,at(C_MEM0+1));
            if(!expected.valid() || g.memory.size()!=10 || *g.memory.at(1)!=expected || saveIni(r)!=settings || !g.memory.undo())
                return fail(34,"tile drag insert without changing harmony");
            refreshAll();
            if(!v.fitSet[0]) return fail(34,"missing FITS NEXT test fixture");
            {
                const auto fit=v.fitItem[0];
                drag(at(C_FIT0),at(C_MEM0+1));
                if(g.memory.size()!=10 || *g.memory.at(1)!=fit || !g.memory.undo()) return fail(34,"fits drag insert");
                refreshAll();
            }
            if(!v.trailSet[0]) return fail(34,"missing LAST PLAYED test fixture");
            {
                const auto trail=sketchSourceItem(C_TRAIL0,-1);
                drag(at(C_TRAIL0),at(C_MEM0+1));
                if(g.memory.size()!=10 || *g.memory.at(1)!=trail || !g.memory.undo()) return fail(34,"trail drag insert");
                refreshAll();
            }
            const int row=listMove(v.rows,-1,1);
            if(row<0) return fail(34,"missing chord-list drag fixture");
            g.view.listTop=listTopFor(0,row,static_cast<int>(v.rows.size()));
            {
                const auto m=sketchSourceItem(C_LIST,row);
                const auto ini=saveIni(r);
                const auto l=layout(v);
                drag(POINT{l.list.x+8,l.listRow0+(row-v.listTop)*kListRowH+kListRowH/2},at(C_MEM0+1));
                if(!m.valid() || g.memory.size()!=10 || *g.memory.at(1)!=m || saveIni(r)!=ini || !g.memory.undo())
                    return fail(34,"chord-list drag insert without changing settings");
                refreshAll();
            }
            g.memory.setPage(0);refreshAll();
            a=at(C_MEM0);b=at(C_MEM_RIGHT);
            onMouseDown(a.x,a.y);onMouseMove(b.x,b.y);
            if(g.memory.page()!=1 || v.sketchLiftCell!=-1 || v.sketchDragLabel!=itemLabel(first,r.middleC))
                return fail(34,"drag page navigation/lift source");
            b=at(C_MEM0);onMouseMove(b.x,b.y);onMouseUp(b.x,b.y);
            if(*g.memory.at(8)!=first || !g.memory.undo() || g.memory.items()!=sketchBefore.items()) return fail(34,"cross-page move/undo");
            // Empty cells append without holes. The highlight marks the actual insertion index.
            g.memory=ChordMemory{};refreshAll();
            a=at(C_TILE0+4);b=at(C_MEM0+6);
            onMouseDown(a.x,a.y);onMouseMove(b.x,b.y);
            if(!v.sketchDragging || v.sketchDrop!=0 || v.sketchLiftCell!=-1 || v.sketchDragLabel.empty())
                return fail(34,"empty sketch drop highlight/lift");
            if(!g_snapshot.empty()) {
                const std::string path=narrow(g_snapshot);
                const auto preview=v;
                for(int z=0;z<kMetricsCount;++z) {
                    UseSize use(z);
                    for(bool light:{false,true}) {
                        View image=preview;image.light=light;image.statusOk=true;
                        const Rect target=layout(image).r[C_MEM0+6];
                        image.sketchDragX=target.x+target.w/2;image.sketchDragY=target.y+target.h/2;
                        if(!writeViewPng(path+"/sketch-drag-"+std::to_string(z)+(light?"-light.png":"-dark.png"),image))
                            return fail(34,"sketch drag snapshot failed");
                    }
                }
            }
            onMouseUp(b.x,b.y);
            if(g.memory.size()!=1 || !g.memory.undo() || !g.memory.empty()) return fail(34,"empty sketch append/undo");
            // A stored single note follows the same move/remove/undo rules.
            g.memory.store(makeMemoryNote(64,93));refreshAll();
            drag(at(C_MEM0),POINT{4,4});
            if(!g.memory.empty() || !g.memory.undo() || g.memory.size()!=1 || *g.memory.at(0)!=makeMemoryNote(64,93))
                return fail(34,"single-note drag removal/undo");
            g.memory=sketchBefore;r=beforeRouter;g.view.focus=C_MEM0;sent.clear();refreshAll();
            printf("PASS: sketch drag insert, move, remove, cancellation, page navigation and undo\n");
        }
        // Actual app input/control path: MIDI sketch performance, page switch, mode release.
        {
            const ChordRouter beforeRouter = r;
            const auto sketchBefore = g.memory;
            act(C_SKETCH_MODE);
            refreshAll();
            if (r.mode != ChordPlayMode::Sketch || r.bypass || controls(v)[C_KEEP].enabled)
                return fail(34,"SKETCH mode button or PIN protection");
            r.setSketchStart(60, ShortSender{});
            sent.clear();
            onShortIn(pack(0x90,60,100)); refreshAll();
            if (noteOns()!=firstCount || noteOffs() || !v.memOn[0] || g.memory.cursor()!=0)
                return fail(34,"SKETCH app MIDI cell 1");
            act(C_MEM_RIGHT); refreshAll();
            onShortIn(pack(0x80,60,0)); refreshAll();
            if(noteOffs()!=firstCount || g.memory.page()!=1)
                return fail(34,"SKETCH app held page change");
            sent.clear();
            onShortIn(pack(0x90,60,100)); refreshAll();
            if(noteOns()!=g.memory.at(8)->count || g.memory.cursor()!=8 || !v.memOn[0])
                return fail(34,"SKETCH app page 2 MIDI cell 1");
            act(C_SMART); refreshAll();
            if(noteOns()!=noteOffs() || r.mode!=ChordPlayMode::Smart)
                return fail(34,"SKETCH app mode release");
            r=beforeRouter; g.memory=sketchBefore; sent.clear(); refreshAll();
            printf("PASS: SKETCH app mode button, MIDI slot routing, held page change, PIN protection and mode release\n");
        }
        // Keys 1-8: key 3 sounds item 3 while held; a repeat does not retrigger.
        g.view.focus = C_STORE;
        sent.clear();
        mainKey(WM_KEYDOWN, '3');
        const unsigned on3 = noteOns();
        mainKey(WM_KEYDOWN, '3', true);
        if (!on3 || noteOns() != on3 || noteOffs() || g.memory.cursor() != 2) return fail(34, "key 3 should hold item 3");
        mainKey(WM_KEYUP, '3');
        if (noteOffs() != on3) return fail(34, "letting go of key 3 should end item 3");
        // NEXT from the last item wraps to item 1; with WRAP off it stays on the last.
        g.memory.select(8);
        sent.clear();
        if (!centre(C_MEM_NEXT, x, y)) return fail(34, "NEXT should be on");
        onMouseDown(x, y);
        onMouseUp(x, y);
        if (g.memory.cursor() != 0 || g.memory.page() != 0 || !noteOns() || noteOns() != noteOffs())
            return fail(34, "NEXT at item 9 should wrap to item 1 and sound it while held");
        menuPick(MC_MEM_WRAP);
        if (g.memory.wrap() || menuOn(MC_MEM_WRAP)) return fail(34, "MENU > MEMORY: WRAP should turn off");
        g.memory.select(8);
        act(C_MEM_NEXT);
        if (g.memory.cursor() != 8) return fail(34, "with WRAP off NEXT should stay on item 9");
        g.memory.select(0);
        act(C_MEM_PREV);
        if (g.memory.cursor() != 0) return fail(34, "with WRAP off PREVIOUS should stay on item 1");
        menuPick(MC_MEM_WRAP);
        if (!g.memory.wrap()) return fail(34, "WRAP should turn back on");
        // SKETCH always shown (Q230): its header is text, never focused; a click or double click on it
        // changes nothing (the window keeps its height, the cells stay); keys 1-8, number pad 1-8,
        // ADD TO SKETCH and UNDO SKETCH work.
        {
            g.memory.setPage(0);
            refreshAll();
            const Control hc = controls(v)[C_SKETCH];
            if (!hc.visible || hc.focusable || !controls(v)[C_MEM0].visible || !controls(v)[C_MEM_REDO].visible ||
                v.memState.find(", PAGE ") == std::string::npos)
                return fail(34, "SKETCH: header text with the page, never focused; cells and REDO SKETCH shown");
            const int hWas = g.canvas.h;
            const auto sizeWas = g.memory.size();
            const int cursorWas = g.memory.cursor();
            x = hc.r.x + hc.r.w / 2;
            y = hc.r.y + hc.r.h / 2;
            auto click = [&](UINT down) {  // the window's own mouse messages, as Windows sends them
                const int k = zoomMult();
                const LPARAM at = MAKELPARAM(x * k + k / 2, y * k + k / 2);
                SendMessageW(g.hwnd, down, MK_LBUTTON, at);
                SendMessageW(g.hwnd, WM_LBUTTONUP, 0, at);
                refreshAll();
            };
            sent.clear();
            click(WM_LBUTTONDOWN);
            click(WM_LBUTTONDBLCLK);
            if (g.canvas.h != hWas || !controls(v)[C_MEM0].visible || g.memory.size() != sizeWas ||
                g.memory.cursor() != cursorWas || noteOns() || g.pressed >= 0)
                return fail(34, "a click on the SKETCH header should change nothing");
            g.view.focus = C_STORE;
            sent.clear();
            mainKey(WM_KEYDOWN, '2');
            const unsigned on2 = noteOns();
            mainKey(WM_KEYUP, '2');
            if (!on2 || noteOffs() != on2 || g.memory.cursor() != 1) return fail(34, "key 2 should hold item 2");
            sent.clear();
            SendMessageW(g.hwnd, WM_KEYDOWN, VK_NUMPAD4, static_cast<LPARAM>(1 | (0x4B << 16)));
            const unsigned on4 = noteOns();
            SendMessageW(g.hwnd, WM_KEYUP, VK_NUMPAD4, static_cast<LPARAM>(1 | (0x4B << 16) | (1u << 30) | (1u << 31)));
            if (!on4 || noteOffs() != on4 || g.memory.cursor() != 3) return fail(34, "number pad 4 should hold item 4");
            const auto listWas = g.memory.size();
            onShortIn(pack(0x90, 72, 100));
            onShortIn(pack(0x80, 72, 0));
            act(C_STORE);
            if (g.memory.size() != listWas + 1 || g.canvas.h != hWas) return fail(34, "ADD TO SKETCH should store");
            act(C_MEM_UNDO);
            if (g.memory.size() != listWas) return fail(34, "UNDO SKETCH");
        }
        // Delete on a focused cell, then UNDO and REDO.
        g.memory.setPage(0);
        refreshAll();
        g.view.focus = C_MEM0 + 1;
        mainKey(WM_KEYDOWN, VK_DELETE);
        if (g.memory.size() != 8) return fail(34, "Delete should remove the focused item");
        act(C_MEM_UNDO);
        if (g.memory.size() != 9 || !controls(v)[C_MEM_REDO].enabled) return fail(34, "UNDO should bring the item back");
        act(C_MEM_REDO);
        act(C_MEM_UNDO);
        if (g.memory.size() != 9) return fail(34, "REDO then UNDO");
        // Q126: the saved cell menu: insert, replace, move and delete, each undone by UNDO SKETCH.
        {
            const MemoryItem one = *g.memory.at(1), two = *g.memory.at(2), played = r.lastPlayed;
            if (!savedCellMenuAt(C_MEM0 + 1, POINT{}) || savedCellMenuAt(C_STORE, POINT{}))
                return fail(34, "a right-click should open the menu on a saved cell only");
            const Popup first = savedCellPopup(savedCellState(0)), last = savedCellPopup(savedCellState(8));
            if (first.cells[SC_LEFT].enabled || !first.cells[SC_RIGHT].enabled || last.cells[SC_RIGHT].enabled ||
                !first.cells[SC_INSERT].enabled || !first.cells[SC_REPLACE].enabled || first.texts.empty() ||
                first.texts[0].s.rfind("SKETCH 1/9: ", 0) != 0)
                return fail(34, "the saved cell menu: MOVE LEFT off on the first, MOVE RIGHT off on the last");
            if (!savedCellCommand(1, SC_INSERT) || g.memory.size() != 10 || !(*g.memory.at(1) == played) || !(*g.memory.at(2) == one))
                return fail(34, "INSERT LAST PLAYED HERE should put the last chord before the cell");
            act(C_MEM_UNDO);
            if (g.memory.size() != 9 || !(*g.memory.at(1) == one)) return fail(34, "UNDO SKETCH should take the insert out");
            if (!(one == played)) {
                if (!savedCellCommand(1, SC_REPLACE) || !(*g.memory.at(1) == played) || g.memory.size() != 9)
                    return fail(34, "REPLACE WITH LAST PLAYED should swap the cell's chord");
                act(C_MEM_UNDO);
                if (!(*g.memory.at(1) == one)) return fail(34, "UNDO SKETCH should bring the replaced chord back");
            }
            if (!savedCellCommand(1, SC_RIGHT) || !(*g.memory.at(2) == one) || !(*g.memory.at(1) == two))
                return fail(34, "MOVE RIGHT should swap the cell with the next");
            act(C_MEM_UNDO);
            if (savedCellCommand(0, SC_LEFT)) return fail(34, "MOVE LEFT on the first cell should do nothing");
            if (!savedCellCommand(1, SC_LEFT) || !(*g.memory.at(0) == one)) return fail(34, "MOVE LEFT should swap the cell with the one before");
            act(C_MEM_UNDO);
            if (!savedCellCommand(1, SC_DELETE) || g.memory.size() != 8 || !(*g.memory.at(1) == two))
                return fail(34, "DELETE should remove the cell");
            act(C_MEM_UNDO);
            if (g.memory.size() != 9 || !(*g.memory.at(1) == one) || !(*g.memory.at(2) == two))
                return fail(34, "UNDO SKETCH should bring the deleted chord back");
            refreshAll();
        }
        // FITS NEXT: filled from the current item; a fit cell sounds while held.
        g.memory.select(0);
        refreshAll();
        if (!v.fitSet[0] || v.fit[0].empty() || !controls(v)[C_FIT0].enabled) return fail(34, "FITS NEXT is empty");
        const MemoryItem fit0 = v.fitItem[0];
        if (!centre(C_FIT0, x, y)) return fail(34, "the first fit cell should be on");
        sent.clear();
        onMouseDown(x, y);
        if (noteOns() != fit0.count) return fail(34, "a fit cell should sound its chord");
        onMouseUp(x, y);
        if (noteOffs() != fit0.count || g.memory.size() != 9) return fail(34, "a fit cell should end and store nothing");
        // Six-note sketch persistence through the application settings path.
        {
            const auto savedMemory = g.memory;
            const auto savedLast = r.lastPlayed;
            const uint8_t notes[] = {48,55,62,63,70,77};
            const uint8_t velocities[] = {81,82,83,84,85,86};
            r.lastPlayed = makeMemoryItem(notes, velocities, 6, "Cm11KB");
            const auto countBefore = g.memory.size();
            act(C_STORE);
            if (g.memory.size() != countBefore + 1) return fail(34, "Six-note ADD TO SKETCH failed");
            const std::string stored = g.memory.saveLines();
            const std::string settings = settingsText();
            if (settings.find("memitem=48:81,55:82,62:83,63:84,70:85,77:86") == std::string::npos) return fail(34, "Six-note sketch settings lost notes or velocities");
            leia::seq::SequenceMemory restored;
            if (restored.loadText(settings) != 0 || restored.size() != g.memory.size() || restored.saveLines() != stored) return fail(34, "Six-note sketch settings roundtrip failed");
            g.memory = savedMemory; r.lastPlayed = savedLast; saveIfChanged();
            printf("PASS: six-note sketch application STORE and settings roundtrip\n");
        }
        // The settings file keeps the list and WRAP; a preset keeps neither.
        {
            menuPick(MC_MEM_WRAP);
            const std::string text = settingsText();
            leia::seq::SequenceMemory copy;
            if (copy.loadText(text) != 0 || copy.size() != 9 || copy.wrap() || copy.at(0)->count != firstCount ||
                !std::equal(firstNotes, firstNotes + firstCount, copy.at(0)->notes))
                return fail(34, "the settings file did not keep the list and WRAP");
            const std::string preset = presetText(r);
            if (preset.find("memitem") != std::string::npos || preset.find("memwrap") != std::string::npos)
                return fail(34, "a preset should not keep the memory list");
            ChordRouter pr;
            applyAppDefaults(pr);
            if (applyPresetText(preset + "memwrap=off\nmemitem=60:100,64:100\n", pr) != 0)
                return fail(34, "a preset file with memory lines should load without bad lines");
            menuPick(MC_MEM_WRAP);
        }
        // Both exports, into a temporary folder; nothing is replaced on a second export.
        {
            wchar_t tmp[MAX_PATH];
            const DWORD tn = GetTempPathW(MAX_PATH, tmp);
            const std::string top =
                narrow(std::wstring(tmp, tn)) + "leia-selftest-export-zo\xC3\xAB-" + std::to_string(GetCurrentProcessId());
            std::error_code ec;
            std::filesystem::remove_all(u8p(top), ec);
            g.exportDir = top;
            auto failE = [&](const char* what) {
                std::error_code e;
                std::filesystem::remove_all(u8p(top), e);
                g.exportDir.clear();
                return fail(34, what);
            };
            if (!menuEnabled(MC_EXPORT_MID) || !menuEnabled(MC_EXPORT_SHEET)) return failE("EXPORT should be on");
            menuPick(MC_EXPORT_MID);
            menuPick(MC_EXPORT_MID);
            menuPick(MC_EXPORT_SHEET);
            int mids = 0, sheets = 0;
            for (const auto& e : std::filesystem::directory_iterator(u8p(top), ec)) {
                const std::string ext = e.path().extension().string();
                if (ext == ".mid" && std::filesystem::file_size(e.path(), ec) > 14) ++mids;
                if (ext == ".txt" && std::filesystem::file_size(e.path(), ec) > 0) ++sheets;
            }
            if (mids != 2 || sheets != 1) return failE("EXPORT should write two .mid files and one chord sheet");
            // The EXPORT panel's options reach the file and the settings file: 90 BPM, 2 bars, channel 2.
            const ExportPrefs was = g.exportPrefs;
            g.exportPrefs = ExportPrefs{};
            for (int cmd : {int(EX_BPM_DOWN10), int(EX_BPM_DOWN10), int(EX_BPM_DOWN10), int(EX_STEP0 + 4), int(EX_CH_UP)})
                applyExportCmd(g.exportPrefs, cmd);
            const std::string mid = exportMemory(false);
            std::string bytes;
            const bool readOk = !mid.empty() && readFile(mid, bytes);
            // 90 BPM is 666667 microseconds a beat; channel 2 is note-on status 0x91; 2 bars a step is 3840 ticks.
            const bool tempoOk = bytes.find(std::string("\xFF\x51\x03\x0A\x2C\x2B", 6)) != std::string::npos;
            const bool channelOk = bytes.find('\x91') != std::string::npos &&
                                   bytes.find(std::string("\x9E\x00", 2)) != std::string::npos;
            const bool iniOk = settingsText().find("\nexport=90,8,2\n") != std::string::npos;
            g.exportPrefs = was;
            if (!readOk || !tempoOk || !channelOk) return failE("EXPORT should use the panel's tempo and channel");
            if (!iniOk) return failE("the EXPORT options should be in the settings file");
            std::filesystem::remove_all(u8p(top), ec);
            g.exportDir.clear();
        }
        // CLEAR SKETCH, then UNDO brings the list back.
        menuPick(MC_MEM_CLEAR);
        if (!g.memory.empty() || !controls(v)[C_MEM_UNDO].enabled) return fail(34, "CLEAR SKETCH");
        act(C_MEM_UNDO);
        if (g.memory.size() != 9) return fail(34, "UNDO after CLEAR SKETCH should bring the list back");
        g.memory = ChordMemory{};
        refreshAll();
        sent.clear();
    }
    // 35. The audit fixes (layout B, .goal\audit2\MERGED.md sections 2 and 5), with the fake MIDI ports above.
    {
        auto has = [](const std::string& s, const std::string& what) { return upper(s).find(upper(what)) != std::string::npos; };
        auto tap = [&](uint8_t key) {
            onShortIn(pack(0x90, key, 100));
            onShortIn(pack(0x80, key, 0));
        };
        setMode(1);
        r.pins.clearAll();
        g.memory = ChordMemory{};
        g.view.focus = C_SMART;
        refreshAll();
        // Bug 1: C4 pinned, then C3 played: the C tile shows no pin mark; C4 again shows it.
        tap(60);
        act(C_KEEP);
        tap(48);
        refreshAll();
        const unsigned pcC = r.targetKey(48) % 12u;
        if (!r.pins.pinned(60) || v.tilePinned[pcC]) return fail(35, "bug 1: a pin on C4 marked the C tile after C3 played");
        tap(60);
        refreshAll();
        if (!v.tilePinned[pcC]) return fail(35, "bug 1: C4 pinned and played should mark the C tile");
        // Bug 8: UNDO PIN keeps its name and undoes the pin.
        if (controls(v)[C_UNDO].label != "UNDO PIN") return fail(35, "bug 8: UNDO PIN should keep its name");
        act(C_UNDO);
        refreshAll();
        if (r.pins.pinned(60)) return fail(35, "bug 8: UNDO PIN did not undo the pin");
        // Item 7: Escape cancels CONFIRM UNPIN, keeps the pins, and the play pad's panic key lets it through.
        act(C_KEEP);
        act(C_CLEAR_PINS);
        refreshAll();
        if (!v.clearPinsArmed) return fail(35, "CLEAR PINS did not arm");
        if (padKey(WM_KEYDOWN, VK_ESCAPE, 0x00010001)) return fail(35, "item 7: the panic key took the Escape that cancels CONFIRM");
        onKey(VK_ESCAPE, 0x00010001);
        refreshAll();
        if (v.clearPinsArmed || !r.pins.pinned(60) || !has(v.lastLine, "CONFIRM UNPIN cancelled"))
            return fail(35, "item 7: Escape should cancel CONFIRM UNPIN and keep the pins");
        r.pins.clearAll();
        // Bug 5: Insert and Ctrl+Enter add to the sketch from the main window, wherever the focus is.
        tap(64);
        const int n0 = g.memory.size();
        onKey(VK_INSERT, 0);
        g.padCtrl = true;
        onKey(VK_RETURN, 0);
        g.padCtrl = false;
        if (g.memory.size() != n0 + 2) return fail(35, "bug 5: Insert and Ctrl+Enter should ADD TO SKETCH");
        // Bug 9: Ctrl+Z outside the sketch group changes nothing and says so; inside it undoes.
        g.view.focus = C_SMART;
        g.padCtrl = true;
        onKey('Z', 0);
        g.padCtrl = false;
        refreshAll();
        if (g.memory.size() != n0 + 2 || !has(v.lastLine, "acts on the sketch")) return fail(35, "bug 9: Ctrl+Z outside the sketch changed it");
        g.view.focus = C_MEM_UNDO;
        g.padCtrl = true;
        onKey('Z', 0);
        g.padCtrl = false;
        if (g.memory.size() != n0 + 1) return fail(35, "bug 9: Ctrl+Z in the sketch group should undo");
        // Bug 6, item 3: the HINT follows the mouse, else the focus.
        g.view.focus = C_SMART;
        refreshAll();
        {
            const Control b = controls(v)[C_BASS];
            onMouseMove(b.r.x + b.r.w / 2, b.r.y + b.r.h / 2);
            if (v.hover != C_BASS || hintText(v, controls(v)) != upper(controlHelp(C_BASS)))
                return fail(35, "bug 6: the HINT should name the control under the mouse");
            onMouseMove(-1, -1);
            if (v.hover != -1 || hintText(v, controls(v)) != upper(controlHelp(C_SMART)))
                return fail(35, "bug 6: with the mouse gone the HINT should follow the focus");
        }
        // Bug 4, item 2: a control that greys out keeps the focus and the HINT says why.
        g.memory = ChordMemory{};
        g.view.focus = C_MEM_NEXT;
        refreshAll();
        if (v.focus != C_MEM_NEXT || controls(v)[C_MEM_NEXT].enabled || hintText(v, controls(v)) != greyReason(C_MEM_NEXT))
            return fail(35, "bug 4: a greyed control lost the focus or did not say why");
        // Bug 2: a chord only heard is not ranked from, so FITS NEXT stays where it was.
        g.view.focus = C_SMART;
        tap(62);
        refreshAll();
        std::vector<std::string> fits(std::begin(v.fitFull), std::end(v.fitFull));
        {
            const MemoryItem was = r.lastPlayed;
            r.lastPlayed.notes[0] = static_cast<uint8_t>(r.lastPlayed.notes[0] + 5);
            ++r.lastPlayedCount;
            r.lastHeard = true;
            refreshAll();
            if (std::vector<std::string>(std::begin(v.fitFull), std::end(v.fitFull)) != fits)
                return fail(35, "bug 2: FITS NEXT re-ranked from a chord only heard");
            r.lastHeard = false;
            r.lastPlayed = was;
        }
        // Bug 3: the sketch cell menu keeps the chord name's case.
        {
            SavedCellState s;
            s.count = 1;
            s.label = "Dm7";
            if (savedCellPopup(s).texts.empty() || savedCellPopup(s).texts[0].s.find("Dm7") == std::string::npos)
                return fail(35, "bug 3: the sketch cell menu upper-cased the chord name");
        }
        // Bug 7, item 1: a missing output says so in at most 115 characters and names no other program.
        {
            const PortState inWas = g.inState, outWas = g.outState;
            const std::string portWas = r.outputPort;
            g.inState = PortState::Open;
            g.outState = PortState::Missing;
            r.outputPort = "A VERY LONG NAME FOR A VIRTUAL MIDI CABLE THAT IS NOT THERE 1";
            const int zoomWas = g.zoom;
            const bool pickedWas = g.zoomPicked;
            const int chosenWas = g.zoomChosen;
            bool ok = true;
            const std::string st = statusText(ok);
            if (ok) return fail(35, "missing output must be an error");
            for (int z=0; z<kZoomCount; ++z) {
                g.zoom = g.zoomChosen = z; g.zoomPicked = true;
                bool errorOk = true;
                if (shownZoom()!=z || statusText(errorOk)!=st || errorOk)
                    return fail(35, "zoom must not hide an actual connection error");
            }
            g.outState = PortState::Open;
            const std::string clockWas = r.clockPort;
            r.clockPort.clear();
            const std::string healthy = statusText(ok);
            if (!ok || !has(healthy,"RUNNING:")) return fail(35,"healthy status expected");
            for (int z=0; z<kZoomCount; ++z) {
                g.zoom = g.zoomChosen = z;
                if (shownZoom()!=z || statusText(ok)!=healthy || !ok)
                    return fail(35,"chosen zoom must not generate a status warning");
            }
            r.clockPort = clockWas;
            g.zoom = zoomWas; g.zoomPicked = pickedWas; g.zoomChosen = chosenWas;
            ok = false;
            g.inState = inWas;
            g.outState = outWas;
            r.outputPort = portWas;
            if (ok || st.size() > kStatusMax || has(st, "loopMIDI") || !has(st, "NO OUTPUT"))
                return fail(35, ("bug 7: the missing-output status is too long or names another program: " + st).c_str());
        }
        // Bugs 10 and 11 are checked in tests\test_chords_gui.cpp (settings reader, help lengths).
        g.memory = ChordMemory{};
        r.pins.clearAll();
        g.view.focus = C_SMART;
        refreshAll();
        sent.clear();
    }
    if(const int seqTest=sequenceSelftestFixture(sent,r))return seqTest;
    DestroyWindow(g.hwnd);
    g.hwnd = nullptr;
    g.capture = nullptr;
    std::printf("PASS: Leia app self-test (pass-through, SMART, SysEx, window, list choice, OFF, "
                "CHORD SELECT learn/clear, settings, keyboard, theme, tray text, icons, many chords, PRESET panel, "
                "never send to the input, first input, old settings file, "
                "chord memory: Trail, pins, PIN LAST, UNDO PIN, CLEAR PINS, play pad keys, "
                "KEYS: ALL WINDOWS: F9 opens the pad, handed keys, KEYS cell, panic, sleep, lock, close, key choice, "
                "sketch: ADD TO SKETCH, pages, held cells and keys 1-8, WRAP, UNDO, FITS NEXT, export, "
                "audit fixes: pins per key, UNDO PIN, Escape, Insert, Ctrl+Z scope, HINT, greyed focus, status, help window)\n");
    return 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    g.inst = inst;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool tray = false, test = false, outputTest = false, sequenceTest=false, useIni = true;
    std::string ini = exeDir() + "leia.ini", oldIni = exeDir() + kOldIniName;
    for (int i = 1; i < argc; ++i) {
        const std::wstring a = argv[i];
        if (a == L"--tray") tray = true;
        else if (a == L"--selftest") test = true;
        else if (a == L"--selftest-output") outputTest = true;
        else if (a == L"--selftest-sequence") sequenceTest=true;
        else if (a == L"--no-ini") useIni = false;
        else if (a == L"--snapshot" && i + 1 < argc) g_snapshot = argv[++i];
        else if (a == L"--ini" && i + 1 < argc) { ini = narrow(argv[++i]); oldIni.clear(); }
    }
    LocalFree(argv);
    if (test || outputTest || sequenceTest) {
        // Output already redirected (pipe or file): keep it. Otherwise write to the parent console.
        HANDLE so = GetStdHandle(STD_OUTPUT_HANDLE);
        const bool redirected = so && so != INVALID_HANDLE_VALUE && GetFileType(so) != FILE_TYPE_UNKNOWN &&
                                GetFileType(so) != FILE_TYPE_CHAR;
        if (!redirected && AttachConsole(ATTACH_PARENT_PROCESS)) {
            FILE* f = nullptr;
            freopen_s(&f, "CONOUT$", "w", stdout);
        }
        const int rc = sequenceTest ? sequenceSelftest() : outputTest ? outputDeliverySelftest() : selftest();
        std::fflush(stdout);
        return rc;
    }
    installHelpIo();  // M81: HELP copies to the clipboard and opens its links in the browser

    // One copy only: the keyboard input can be opened by one program at a time.
    HANDLE once = CreateMutexW(nullptr, TRUE, L"Local\\LeiaApp");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND other = waitForWindow([] { return FindWindowW(kClassName, nullptr); }, 20, 50)) {  // up to 1 s
            // This copy was just started by the user, so it may hand the foreground to the first copy;
            // without this Windows may only flash its taskbar button.
            DWORD pid = 0;
            GetWindowThreadProcessId(other, &pid);
            if (pid) AllowSetForegroundWindow(pid);
            PostMessageW(other, WM_APP_SHOW, 0, 0);
        }
        return 0;
    }
    SetProcessDPIAware();

    applyAppDefaults(g.router);
    g.light = systemPrefersLight();
    if (useIni) loadSettings(ini, oldIni);
    g.startup = readStartup();
    if (g.router.mode == ChordPlayMode::Fixed) g.router.mode = ChordPlayMode::Smart;
    if (outputRefused(g.router.outputPort)) {  // back to the default: Leia when installed, else loopMIDI
        g.router.outputPort = kLoopMidiPort;
        g.router.outputChosen = false;
    }
    presetNameChanged();
    if (!g.view.presetExists && !findBuiltin(g.view.preset))
        g.view.preset = g.view.presetName = std::string();  // deleted since
    presetNameChanged();

    if (!createMainWindow(!tray)) return 1;
    rescan();
    refreshAll();  // adds the tray icon
    if (tray && !g.trayAdded) ShowWindow(g.hwnd, SW_SHOWMINNOACTIVE);  // no tray icon: keep a taskbar button
    if (g.padWanted && !tray) openPad();  // keys=pad; a start in the tray leaves it closed until PLAY PAD
    anywhereHotkey();  // the KEYS switch starts on PAD IN FRONT; its key works from any window
    WTSRegisterSessionNotification(g.hwnd, NOTIFY_FOR_THIS_SESSION);  // locking the PC turns it off
    g.router.dirty = true;  // one more refresh once the window is up; the timer then stops when idle
    armRefresh();
    SetTimer(g.hwnd, TIMER_SAVE, 2000, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (once) CloseHandle(once);
    return 0;
}
