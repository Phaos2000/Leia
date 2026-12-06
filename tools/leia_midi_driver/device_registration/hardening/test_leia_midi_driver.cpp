// Test of the Leia WinMM user-mode MIDI driver (tools\leia_midi_driver).
//
// The test loads the built driver DLL with LoadLibrary and calls its exports
// (DriverProc, modMessage, midMessage) directly, the way WinMM would. It does
// not use the registry, does not install anything and does not touch any
// real MIDI device. Every run uses its own object-name prefix through the
// LeiaTestSetNamespace export, so it never shares a ring with a real install.
//
// Usage:
//   test_leia_midi_driver.exe --dll <driver.drv> [--child-exe <other exe> --child-dll <other drv>]
//     Runs every test. With --child-exe/--child-dll it also runs a reader
//     process of the other architecture (64-bit writer to 32-bit reader or
//     the reverse).
//   test_leia_midi_driver.exe --child <driver.drv> <namespace> <ready event name>
//     Internal: the reader process for the cross-process tests.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <mmddk.h>
#include <sddl.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

typedef LRESULT(CALLBACK* DriverProcFn)(DWORD_PTR, HDRVR, UINT, LPARAM, LPARAM);
typedef DWORD(APIENTRY* MsgFn)(UINT, UINT, DWORD_PTR, DWORD_PTR, DWORD_PTR);
typedef int(WINAPI* SetNsFn)(const wchar_t*);

DriverProcFn g_drvProc = nullptr;
MsgFn g_mod = nullptr;
MsgFn g_mid = nullptr;
SetNsFn g_setNs = nullptr;

int g_checks = 0;
int g_failures = 0;

#define CHECK(c)                                                    \
    do {                                                            \
        ++g_checks;                                                 \
        if (!(c)) {                                                 \
            ++g_failures;                                           \
            std::printf("FAIL line %d: %s\n", __LINE__, #c);        \
        }                                                           \
    } while (0)

// ---------------------------------------------------------------------------
// Callback collector
// ---------------------------------------------------------------------------

struct Event {
    UINT msg;
    DWORD_PTR p1;
    DWORD_PTR p2;
    std::string bytes;
    DWORD flags;
};

struct Collector {
    CRITICAL_SECTION cs;
    std::vector<Event> ev;
    volatile LONG blockOnce = 0;
    HANDLE entered = nullptr;
    HANDLE gate = nullptr;

    Collector() { InitializeCriticalSection(&cs); }
    ~Collector() { DeleteCriticalSection(&cs); }
    Collector(const Collector&) = delete;
    Collector& operator=(const Collector&) = delete;

    size_t Count() {
        EnterCriticalSection(&cs);
        size_t n = ev.size();
        LeaveCriticalSection(&cs);
        return n;
    }
    std::vector<Event> Since(size_t mark) {
        EnterCriticalSection(&cs);
        std::vector<Event> out;
        if (mark < ev.size()) out.assign(ev.begin() + (ptrdiff_t)mark, ev.end());
        LeaveCriticalSection(&cs);
        return out;
    }
};

void CALLBACK CollectCb(HDRVR, UINT msg, DWORD_PTR user, DWORD_PTR p1, DWORD_PTR p2) {
    Collector* c = reinterpret_cast<Collector*>(user);
    Event e{msg, p1, p2, std::string(), 0};
    if ((msg == MIM_LONGDATA || msg == MIM_LONGERROR || msg == MOM_DONE) && p1) {
        const MIDIHDR* h = reinterpret_cast<const MIDIHDR*>(p1);
        e.flags = h->dwFlags;
        if (msg != MOM_DONE) e.bytes.assign(h->lpData, h->dwBytesRecorded);
    }
    EnterCriticalSection(&c->cs);
    c->ev.push_back(e);
    LeaveCriticalSection(&c->cs);
    if (msg == MIM_DATA && InterlockedExchange(&c->blockOnce, 0)) {
        SetEvent(c->entered);
        WaitForSingleObject(c->gate, 10000);
    }
}

bool WaitNew(Collector& c, size_t mark, size_t n, DWORD ms = 3000) {
    ULONGLONG end = GetTickCount64() + ms;
    while (c.Count() < mark + n) {
        if (GetTickCount64() > end) return false;
        Sleep(2);
    }
    return true;
}

size_t CountOf(const std::vector<Event>& v, UINT msg) {
    size_t n = 0;
    for (const Event& e : v)
        if (e.msg == msg) ++n;
    return n;
}

std::string Bytes(std::initializer_list<int> b) {
    std::string s;
    for (int x : b) s.push_back((char)(uint8_t)x);
    return s;
}

// ---------------------------------------------------------------------------
// Driver helpers
// ---------------------------------------------------------------------------

struct Buf {
    MIDIHDR h;
    char data[256];
};

void Prep(Buf& b, DWORD len) {
    std::memset(&b.h, 0, sizeof b.h);
    std::memset(b.data, 0, sizeof b.data);
    b.h.lpData = b.data;
    b.h.dwBufferLength = len;
    b.h.dwFlags = MHDR_PREPARED;
}

DWORD OpenPort(MsgFn fn, UINT openMsg, DWORD_PTR* user, DWORD_PTR cb, DWORD_PTR inst, DWORD flags, UINT_PTR fake) {
    MIDIOPENDESC d;
    std::memset(&d, 0, sizeof d);
    d.hMidi = reinterpret_cast<HMIDI>(fake);
    d.dwCallback = cb;
    d.dwInstance = inst;
    return fn(0, openMsg, (DWORD_PTR)user, (DWORD_PTR)&d, flags);
}

DWORD OpenInFn(DWORD_PTR* user, Collector& c, UINT_PTR fake) {
    return OpenPort(g_mid, MIDM_OPEN, user, (DWORD_PTR)&CollectCb, (DWORD_PTR)&c, CALLBACK_FUNCTION, fake);
}

DWORD Short(DWORD_PTR out, DWORD msg) { return g_mod(0, MODM_DATA, out, msg, 0); }

Buf g_sendBuf;

DWORD Long(DWORD_PTR out, const std::string& bytes) {
    Prep(g_sendBuf, (DWORD)bytes.size());
    std::memcpy(g_sendBuf.data, bytes.data(), bytes.size());
    return g_mod(0, MODM_LONGDATA, out, (DWORD_PTR)&g_sendBuf.h, sizeof(MIDIHDR));
}

DWORD AddBuf(DWORD_PTR in, Buf& b, DWORD len) {
    Prep(b, len);
    return g_mid(0, MIDM_ADDBUFFER, in, (DWORD_PTR)&b.h, sizeof(MIDIHDR));
}

bool LoadDriver(const wchar_t* path) {
    HMODULE m = LoadLibraryW(path);
    if (!m) {
        std::printf("cannot load %ls (error %lu)\n", path, GetLastError());
        return false;
    }
    g_drvProc = reinterpret_cast<DriverProcFn>(GetProcAddress(m, "DriverProc"));
    g_mod = reinterpret_cast<MsgFn>(GetProcAddress(m, "modMessage"));
    g_mid = reinterpret_cast<MsgFn>(GetProcAddress(m, "midMessage"));
    g_setNs = reinterpret_cast<SetNsFn>(GetProcAddress(m, "LeiaTestSetNamespace"));
    if (!g_drvProc || !g_mod || !g_mid || !g_setNs) {
        std::printf("missing export in %ls\n", path);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Child process (reader in another process)
// ---------------------------------------------------------------------------

constexpr DWORD kChildFirst = 0x00402090;
constexpr DWORD kChildLast = 0x00004090;

int ChildMain(const wchar_t* dll, const wchar_t* ns, const wchar_t* readyName) {
    if (!LoadDriver(dll) || !g_setNs(ns)) return 3;
    Collector c;
    DWORD_PTR in = 0;
    if (OpenInFn(&in, c, 0x5000) != MMSYSERR_NOERROR) return 3;
    static Buf bufs[2];
    for (Buf& b : bufs)
        if (AddBuf(in, b, 64) != MMSYSERR_NOERROR) return 3;
    g_mid(0, MIDM_START, in, 0, 0);
    HANDLE ready = OpenEventW(EVENT_MODIFY_STATE, FALSE, readyName);
    if (!ready) return 3;
    SetEvent(ready);
    CloseHandle(ready);

    // Expected: MIM_OPEN, kChildFirst, the SysEx F0 7D 11 22 F7, kChildLast.
    int result = 2;
    ULONGLONG end = GetTickCount64() + 10000;
    while (GetTickCount64() < end) {
        std::vector<Event> v = c.Since(0);
        if (!v.empty() && v.back().msg == MIM_DATA && v.back().p1 == kChildLast) {
            result = 1;
            if (v.size() == 4 && v[0].msg == MIM_OPEN && v[1].msg == MIM_DATA && v[1].p1 == kChildFirst &&
                v[2].msg == MIM_LONGDATA && v[2].bytes == Bytes({0xF0, 0x7D, 0x11, 0x22, 0xF7}))
                result = 0;
            break;
        }
        Sleep(2);
    }
    g_mid(0, MIDM_RESET, in, 0, 0);
    g_mid(0, MIDM_CLOSE, in, 0, 0);
    return result;
}

struct Child {
    PROCESS_INFORMATION pi;
    HANDLE ready;
};

bool SpawnChild(const std::wstring& exe, const std::wstring& dll, const std::wstring& ns, int k, Child& c) {
    std::memset(&c, 0, sizeof c);
    std::wstring readyName = L"Local\\" + ns + L".Ready." + std::to_wstring(k);
    c.ready = CreateEventW(nullptr, TRUE, FALSE, readyName.c_str());
    if (!c.ready) return false;
    std::wstring cmd = L"\"" + exe + L"\" --child \"" + dll + L"\" " + ns + L" " + readyName;
    STARTUPINFOW si;
    std::memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si,
                        &c.pi)) {
        std::printf("cannot start child %ls (error %lu)\n", exe.c_str(), GetLastError());
        CloseHandle(c.ready);
        c.ready = nullptr;
        return false;
    }
    return true;
}

bool WaitReady(Child& c) {
    HANDLE w[2] = {c.ready, c.pi.hProcess};
    return WaitForMultipleObjects(2, w, FALSE, 10000) == WAIT_OBJECT_0;
}

DWORD FinishChild(Child& c) {
    DWORD code = 99;
    if (WaitForSingleObject(c.pi.hProcess, 15000) != WAIT_OBJECT_0) {
        TerminateProcess(c.pi.hProcess, 98);
        WaitForSingleObject(c.pi.hProcess, 2000);
    }
    GetExitCodeProcess(c.pi.hProcess, &code);
    CloseHandle(c.pi.hProcess);
    CloseHandle(c.pi.hThread);
    CloseHandle(c.ready);
    return code;
}

void SendChildSequence(DWORD_PTR out) {
    CHECK(Short(out, kChildFirst) == MMSYSERR_NOERROR);
    CHECK(Long(out, Bytes({0xF0, 0x7D, 0x11, 0x22, 0xF7})) == MMSYSERR_NOERROR);
    CHECK(Short(out, kChildLast) == MMSYSERR_NOERROR);
}

void CrossProcess(DWORD_PTR out, const std::wstring& exe, const std::wstring& dll, const std::wstring& ns, int k0,
                  int count, const char* label) {
    std::vector<Child> kids((size_t)count);
    bool allReady = true;
    for (int i = 0; i < count; ++i) {
        if (!SpawnChild(exe, dll, ns, k0 + i, kids[(size_t)i])) {
            CHECK(!"child process starts");
            return;
        }
    }
    for (Child& c : kids) allReady = WaitReady(c) && allReady;
    CHECK(allReady);
    SendChildSequence(out);
    for (Child& c : kids) {
        DWORD code = FinishChild(c);
        if (code != 0) std::printf("%s: child exit code %lu\n", label, code);
        CHECK(code == 0);
    }
}

// ---------------------------------------------------------------------------
// The tests
// ---------------------------------------------------------------------------

void TestDriverProcAndCommon() {
    CHECK(g_drvProc(0, nullptr, DRV_LOAD, 0, 0) == 1);
    CHECK(g_drvProc(0, nullptr, DRV_ENABLE, 0, 0) == 1);
    CHECK(g_drvProc(0, nullptr, DRV_OPEN, 0, 0) != 0);
    CHECK(g_drvProc(0, nullptr, DRV_QUERYCONFIGURE, 0, 0) == 0);
    CHECK(g_drvProc(0, nullptr, DRV_INSTALL, 0, 0) == DRVCNF_OK);
    CHECK(g_drvProc(0, nullptr, DRV_CLOSE, 0, 0) == 1);
    CHECK(g_drvProc(0, nullptr, DRV_DISABLE, 0, 0) == 1);
    CHECK(g_drvProc(0, nullptr, DRV_FREE, 0, 0) == 1);

    for (MsgFn fn : {g_mod, g_mid}) {
        CHECK(fn(0, DRVM_INIT, 0, 0, 0) == MMSYSERR_NOERROR);
        CHECK(fn(0, DRVM_ENABLE, 0, 0, 0) == MMSYSERR_NOERROR);
        CHECK(fn(0, DRVM_INIT_EX, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
        CHECK(fn(0, DRVM_MAPPER, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
        CHECK(fn(0, 0x7777, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
        CHECK(fn(0, DRV_QUERYDEVICEINTERFACESIZE, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
    }
    CHECK(g_mod(0, MODM_GETNUMDEVS, 0, 0, 0) == 1);
    CHECK(g_mid(0, MIDM_GETNUMDEVS, 0, 0, 0) == 1);
    CHECK(g_mod(0, MODM_PREPARE, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
    CHECK(g_mod(0, MODM_UNPREPARE, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
    CHECK(g_mod(0, MODM_GETVOLUME, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
    CHECK(g_mod(0, MODM_SETVOLUME, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
    CHECK(g_mod(0, MODM_CACHEPATCHES, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
    CHECK(g_mod(0, MODM_STRMDATA, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
    CHECK(g_mod(0, MODM_PROPERTIES, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
    CHECK(g_mid(0, MIDM_PREPARE, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
    CHECK(g_mid(0, MIDM_UNPREPARE, 0, 0, 0) == MMSYSERR_NOTSUPPORTED);
}

void TestCaps() {
    MIDIOUTCAPSW oc;
    std::memset(&oc, 0xCC, sizeof oc);
    CHECK(g_mod(0, MODM_GETDEVCAPS, 0, (DWORD_PTR)&oc, sizeof oc) == MMSYSERR_NOERROR);
    CHECK(std::wcscmp(oc.szPname, L"Leia") == 0);
    CHECK(oc.wMid == 0xFFFF && oc.wPid == 0xFFFF);
    CHECK(oc.wTechnology == MOD_MIDIPORT);
    CHECK(oc.wChannelMask == 0xFFFF);
    CHECK(oc.dwSupport == 0);

    MIDIOUTCAPS2W oc2;
    std::memset(&oc2, 0xCC, sizeof oc2);
    CHECK(g_mod(0, MODM_GETDEVCAPS, 0, (DWORD_PTR)&oc2, sizeof oc2) == MMSYSERR_NOERROR);
    CHECK(std::wcscmp(oc2.szPname, L"Leia") == 0);
    GUID zero;
    std::memset(&zero, 0, sizeof zero);
    CHECK(std::memcmp(&oc2.NameGuid, &zero, sizeof zero) == 0);

    // Partial size: only the first 4 bytes are written.
    unsigned char raw[16];
    std::memset(raw, 0xCC, sizeof raw);
    CHECK(g_mod(0, MODM_GETDEVCAPS, 0, (DWORD_PTR)raw, 4) == MMSYSERR_NOERROR);
    CHECK(raw[0] == 0xFF && raw[3] == 0xFF && raw[4] == 0xCC && raw[15] == 0xCC);

    CHECK(g_mod(0, MODM_GETDEVCAPS, 0, 0, sizeof oc) == MMSYSERR_INVALPARAM);
    CHECK(g_mod(0, MODM_GETDEVCAPS, 0, (DWORD_PTR)&oc, 0) == MMSYSERR_INVALPARAM);
    CHECK(g_mod(1, MODM_GETDEVCAPS, 0, (DWORD_PTR)&oc, sizeof oc) == MMSYSERR_BADDEVICEID);

    MIDIINCAPSW ic;
    std::memset(&ic, 0xCC, sizeof ic);
    CHECK(g_mid(0, MIDM_GETDEVCAPS, 0, (DWORD_PTR)&ic, sizeof ic) == MMSYSERR_NOERROR);
    CHECK(std::wcscmp(ic.szPname, L"Leia") == 0);
    CHECK(ic.wMid == 0xFFFF && ic.dwSupport == 0);
    CHECK(g_mid(0, MIDM_GETDEVCAPS, 0, 0, sizeof ic) == MMSYSERR_INVALPARAM);
    CHECK(g_mid(2, MIDM_GETDEVCAPS, 0, (DWORD_PTR)&ic, sizeof ic) == MMSYSERR_BADDEVICEID);
}

void TestOpenErrors() {
    Collector c;
    DWORD_PTR user = 0;
    MIDIOPENDESC d;
    std::memset(&d, 0, sizeof d);
    CHECK(g_mod(0, MODM_OPEN, 0, (DWORD_PTR)&d, CALLBACK_NULL) == MMSYSERR_INVALPARAM);
    CHECK(g_mod(0, MODM_OPEN, (DWORD_PTR)&user, 0, CALLBACK_NULL) == MMSYSERR_INVALPARAM);
    CHECK(g_mid(0, MIDM_OPEN, 0, (DWORD_PTR)&d, CALLBACK_NULL) == MMSYSERR_INVALPARAM);
    CHECK(g_mid(0, MIDM_OPEN, (DWORD_PTR)&user, 0, CALLBACK_NULL) == MMSYSERR_INVALPARAM);
    CHECK(g_mod(0, MODM_OPEN, (DWORD_PTR)&user, (DWORD_PTR)&d, 0x00040000) == MMSYSERR_INVALFLAG);
    CHECK(g_mid(0, MIDM_OPEN, (DWORD_PTR)&user, (DWORD_PTR)&d, 0x00070000) == MMSYSERR_INVALFLAG);
    CHECK(g_mod(0, MODM_OPEN, (DWORD_PTR)&user, (DWORD_PTR)&d, CALLBACK_NULL | 0x2) == MMSYSERR_NOTSUPPORTED);
    CHECK(g_mod(1, MODM_OPEN, (DWORD_PTR)&user, (DWORD_PTR)&d, CALLBACK_NULL) == MMSYSERR_BADDEVICEID);
    CHECK(g_mid(1, MIDM_OPEN, (DWORD_PTR)&user, (DWORD_PTR)&d, CALLBACK_NULL) == MMSYSERR_BADDEVICEID);
    CHECK(user == 0);
}

void TestMain(DWORD_PTR out, Collector& co) {
    Collector ca, cb;
    DWORD_PTR a = 0, b = 0;
    CHECK(OpenInFn(&a, ca, 0x1001) == MMSYSERR_NOERROR);
    CHECK(OpenInFn(&b, cb, 0x1002) == MMSYSERR_NOERROR);
    CHECK(a != 0 && b != 0 && a != b);
    CHECK(ca.Count() == 1 && ca.Since(0)[0].msg == MIM_OPEN);
    CHECK(cb.Count() == 1 && cb.Since(0)[0].msg == MIM_OPEN);

    // Nothing is delivered before midiInStart.
    CHECK(Short(out, 0x000107B0) == MMSYSERR_NOERROR);
    Sleep(150);
    CHECK(ca.Count() == 1 && cb.Count() == 1);

    static Buf bufA[8];
    static Buf bufB[6];
    for (Buf& x : bufA) CHECK(AddBuf(a, x, 16) == MMSYSERR_NOERROR);
    for (Buf& x : bufB) CHECK(AddBuf(b, x, 256) == MMSYSERR_NOERROR);
    CHECK((bufA[0].h.dwFlags & MHDR_INQUEUE) != 0);
    CHECK(g_mid(0, MIDM_START, a, 0, 0) == MMSYSERR_NOERROR);
    CHECK(g_mid(0, MIDM_START, b, 0, 0) == MMSYSERR_NOERROR);
    CHECK(g_mid(0, MIDM_START, a, 0, 0) == MMSYSERR_NOERROR);  // second start changes nothing
    Sleep(120);

    // Short messages, running status, real-time.
    size_t ma = ca.Count(), mb = cb.Count();
    CHECK(Short(out, 0x00643C90) == MMSYSERR_NOERROR);
    CHECK(Short(out, 0x0000403E) == MMSYSERR_NOERROR);  // running status: 90 3E 40
    CHECK(Short(out, 0x000000F8) == MMSYSERR_NOERROR);
    CHECK(Short(out, 0x000005C0) == MMSYSERR_NOERROR);
    CHECK(Short(out, 0x00000007) == MMSYSERR_NOERROR);  // running status: C0 07
    CHECK(WaitNew(ca, ma, 5) && WaitNew(cb, mb, 5));
    const DWORD expectShort[5] = {0x00643C90, 0x00403E90, 0x000000F8, 0x000005C0, 0x000007C0};
    for (Collector* c : {&ca, &cb}) {
        std::vector<Event> v = c->Since(c == &ca ? ma : mb);
        CHECK(v.size() == 5);
        for (size_t i = 0; i < v.size() && i < 5; ++i) {
            CHECK(v[i].msg == MIM_DATA);
            CHECK(v[i].p1 == expectShort[i]);
        }
        if (!v.empty()) {
            // Timestamp: milliseconds since midiInStart (the test waited 120 ms).
            CHECK(v[0].p2 >= 100 && v[0].p2 < 5000);
            CHECK(v.back().p2 >= v[0].p2);
        }
    }

    // SysEx in one long buffer: 35 bytes, split into 16 + 16 + 3 for A, whole for B.
    std::string sx = Bytes({0xF0, 0x7D});
    for (int i = 1; i <= 0x20; ++i) sx.push_back((char)i);
    sx += Bytes({0xF7});
    ma = ca.Count();
    mb = cb.Count();
    size_t mo = co.Count();
    CHECK(Long(out, sx) == MMSYSERR_NOERROR);
    {
        std::vector<Event> d = co.Since(mo);
        CHECK(d.size() == 1 && d[0].msg == MOM_DONE && d[0].p1 == (DWORD_PTR)&g_sendBuf.h);
        CHECK(!d.empty() && (d[0].flags & MHDR_DONE) && !(d[0].flags & MHDR_INQUEUE));
    }
    CHECK(WaitNew(ca, ma, 3) && WaitNew(cb, mb, 1));
    {
        std::vector<Event> v = ca.Since(ma);
        CHECK(v.size() == 3);
        if (v.size() == 3) {
            CHECK(v[0].msg == MIM_LONGDATA && v[0].bytes == sx.substr(0, 16));
            CHECK(v[1].msg == MIM_LONGDATA && v[1].bytes == sx.substr(16, 16));
            CHECK(v[2].msg == MIM_LONGDATA && v[2].bytes == sx.substr(32));
            CHECK((v[0].flags & MHDR_DONE) && !(v[0].flags & MHDR_INQUEUE));
            CHECK(v[0].p1 == (DWORD_PTR)&bufA[0].h && v[2].p1 == (DWORD_PTR)&bufA[2].h);
        }
        std::vector<Event> w = cb.Since(mb);
        CHECK(w.size() == 1 && w[0].msg == MIM_LONGDATA && w[0].bytes == sx);
    }

    // Long buffer with running status: 90 40 7F 41 7F 42 00.
    ma = ca.Count();
    mb = cb.Count();
    CHECK(Long(out, Bytes({0x90, 0x40, 0x7F, 0x41, 0x7F, 0x42, 0x00})) == MMSYSERR_NOERROR);
    CHECK(WaitNew(ca, ma, 3) && WaitNew(cb, mb, 3));
    {
        std::vector<Event> v = ca.Since(ma);
        CHECK(v.size() == 3 && CountOf(v, MIM_DATA) == 3);
        if (v.size() == 3) CHECK(v[0].p1 == 0x007F4090 && v[1].p1 == 0x007F4190 && v[2].p1 == 0x00004290);
    }

    // Real-time byte inside a SysEx: delivered at once, SysEx unchanged.
    ma = ca.Count();
    mb = cb.Count();
    CHECK(Long(out, Bytes({0xF0, 0x7D, 0x01, 0xF8, 0x02, 0xF7})) == MMSYSERR_NOERROR);
    CHECK(WaitNew(ca, ma, 2) && WaitNew(cb, mb, 2));
    {
        std::vector<Event> v = ca.Since(ma);
        CHECK(v.size() == 2);
        if (v.size() == 2) {
            CHECK(v[0].msg == MIM_DATA && v[0].p1 == 0xF8);
            CHECK(v[1].msg == MIM_LONGDATA && v[1].bytes == Bytes({0xF0, 0x7D, 0x01, 0x02, 0xF7}));
        }
    }

    // One SysEx spread over two long buffers.
    ma = ca.Count();
    mb = cb.Count();
    CHECK(Long(out, Bytes({0xF0, 0x7D, 0x01, 0x02})) == MMSYSERR_NOERROR);
    CHECK(Long(out, Bytes({0x03, 0xF7})) == MMSYSERR_NOERROR);
    CHECK(WaitNew(ca, ma, 1) && WaitNew(cb, mb, 1));
    {
        const std::string whole = Bytes({0xF0, 0x7D, 0x01, 0x02, 0x03, 0xF7});
        std::vector<Event> v = ca.Since(ma);
        CHECK(v.size() == 1 && v[0].msg == MIM_LONGDATA && v[0].bytes == whole);
        std::vector<Event> w = cb.Since(mb);
        CHECK(w.size() == 1 && w[0].msg == MIM_LONGDATA && w[0].bytes == whole);
    }

    // Output reset: note-off for every held note (3C, 3E, 40, 41 on channel 1).
    ma = ca.Count();
    CHECK(g_mod(0, MODM_RESET, out, 0, 0) == MMSYSERR_NOERROR);
    CHECK(WaitNew(ca, ma, 4));
    Sleep(50);
    {
        std::vector<Event> v = ca.Since(ma);
        CHECK(v.size() == 4);
        if (v.size() == 4)
            CHECK(v[0].p1 == 0x00003C80 && v[1].p1 == 0x00003E80 && v[2].p1 == 0x00004080 && v[3].p1 == 0x00004180);
    }
    // A second reset has nothing left to turn off.
    ma = ca.Count();
    CHECK(g_mod(0, MODM_RESET, out, 0, 0) == MMSYSERR_NOERROR);
    Sleep(60);
    CHECK(ca.Count() == ma);

    // midiInStop returns the partly filled buffer; empty buffers stay queued.
    ma = ca.Count();
    mb = cb.Count();
    CHECK(Long(out, Bytes({0xF0, 0x7D, 0x01})) == MMSYSERR_NOERROR);
    {
        ULONGLONG end = GetTickCount64() + 3000;
        while (bufA[5].h.dwBytesRecorded < 3 && GetTickCount64() < end) Sleep(2);
    }
    CHECK(bufA[5].h.dwBytesRecorded == 3);
    CHECK(g_mid(0, MIDM_STOP, a, 0, 0) == MMSYSERR_NOERROR);
    {
        std::vector<Event> v = ca.Since(ma);
        CHECK(v.size() == 1 && v[0].msg == MIM_LONGDATA && v[0].bytes == Bytes({0xF0, 0x7D, 0x01}));
    }
    CHECK((bufA[6].h.dwFlags & MHDR_INQUEUE) != 0);
    CHECK(Long(out, Bytes({0xF7})) == MMSYSERR_NOERROR);
    CHECK(WaitNew(cb, mb, 1));
    Sleep(60);
    CHECK(ca.Count() == ma + 1);  // stopped input gets nothing more
    {
        std::vector<Event> w = cb.Since(mb);
        CHECK(w.size() == 1 && w[0].msg == MIM_LONGDATA && w[0].bytes == Bytes({0xF0, 0x7D, 0x01, 0xF7}));
    }

    // Close with queued buffers is refused; reset hands every buffer back.
    CHECK(g_mid(0, MIDM_CLOSE, a, 0, 0) == MIDIERR_STILLPLAYING);
    ma = ca.Count();
    CHECK(g_mid(0, MIDM_RESET, a, 0, 0) == MMSYSERR_NOERROR);
    {
        std::vector<Event> v = ca.Since(ma);
        CHECK(v.size() == 2 && CountOf(v, MIM_LONGDATA) == 2);
        for (const Event& e : v) CHECK(e.bytes.empty());
    }
    for (Buf& x : bufA) CHECK(!(x.h.dwFlags & MHDR_INQUEUE) && (x.h.dwFlags & MHDR_DONE));

    CHECK(g_mid(0, MIDM_CLOSE, b, 0, 0) == MIDIERR_STILLPLAYING);
    CHECK(g_mid(0, MIDM_RESET, b, 0, 0) == MMSYSERR_NOERROR);
    mb = cb.Count();
    CHECK(g_mid(0, MIDM_CLOSE, b, 0, 0) == MMSYSERR_NOERROR);
    CHECK(cb.Count() == mb + 1 && cb.Since(mb)[0].msg == MIM_CLOSE);
    ma = ca.Count();
    CHECK(g_mid(0, MIDM_CLOSE, a, 0, 0) == MMSYSERR_NOERROR);
    CHECK(ca.Count() == ma + 1 && ca.Since(ma)[0].msg == MIM_CLOSE);

    // Closed handles are unknown now.
    CHECK(g_mid(0, MIDM_START, a, 0, 0) == MMSYSERR_INVALHANDLE);
    CHECK(g_mid(0, MIDM_CLOSE, b, 0, 0) == MMSYSERR_INVALHANDLE);
}

void TestBadArguments(DWORD_PTR out) {
    CHECK(g_mod(0, MODM_DATA, 0x1234, 0x90, 0) == MMSYSERR_INVALHANDLE);
    CHECK(g_mod(0, MODM_DATA, 0, 0x90, 0) == MMSYSERR_INVALHANDLE);
    CHECK(g_mid(0, MIDM_START, out, 0, 0) == MMSYSERR_INVALHANDLE);  // an output handle is not an input
    CHECK(Short(out, 0x000000F0) == MMSYSERR_INVALPARAM);
    CHECK(Short(out, 0x000000F7) == MMSYSERR_INVALPARAM);

    Buf h;
    Prep(h, 4);
    h.h.dwFlags = 0;
    CHECK(g_mod(0, MODM_LONGDATA, out, (DWORD_PTR)&h.h, sizeof(MIDIHDR)) == MIDIERR_UNPREPARED);
    h.h.dwFlags = MHDR_PREPARED | MHDR_INQUEUE;
    CHECK(g_mod(0, MODM_LONGDATA, out, (DWORD_PTR)&h.h, sizeof(MIDIHDR)) == MIDIERR_STILLPLAYING);
    h.h.dwFlags = MHDR_PREPARED;
    CHECK(g_mod(0, MODM_LONGDATA, out, 0, sizeof(MIDIHDR)) == MMSYSERR_INVALPARAM);
    CHECK(g_mod(0, MODM_LONGDATA, out, (DWORD_PTR)&h.h, 8) == MMSYSERR_INVALPARAM);

    Collector c;
    DWORD_PTR in = 0;
    CHECK(OpenInFn(&in, c, 0x2001) == MMSYSERR_NOERROR);
    Prep(h, 16);
    h.h.dwFlags = 0;
    CHECK(g_mid(0, MIDM_ADDBUFFER, in, (DWORD_PTR)&h.h, sizeof(MIDIHDR)) == MIDIERR_UNPREPARED);
    h.h.dwFlags = MHDR_PREPARED | MHDR_INQUEUE;
    CHECK(g_mid(0, MIDM_ADDBUFFER, in, (DWORD_PTR)&h.h, sizeof(MIDIHDR)) == MIDIERR_STILLPLAYING);
    h.h.dwFlags = MHDR_PREPARED;
    CHECK(g_mid(0, MIDM_ADDBUFFER, in, (DWORD_PTR)&h.h, 8) == MMSYSERR_INVALPARAM);
    CHECK(g_mid(0, MIDM_ADDBUFFER, in, 0, sizeof(MIDIHDR)) == MMSYSERR_INVALPARAM);
    h.h.dwBufferLength = 0;
    CHECK(g_mid(0, MIDM_ADDBUFFER, in, (DWORD_PTR)&h.h, sizeof(MIDIHDR)) == MMSYSERR_INVALPARAM);
    CHECK(g_mod(0, MODM_DATA, in, 0x90, 0) == MMSYSERR_INVALHANDLE);  // an input handle is not an output
    CHECK(g_mid(0, MIDM_CLOSE, in, 0, 0) == MMSYSERR_NOERROR);
}

void DrainQueue() {
    MSG m;
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
    }
}

bool WaitPosted(HWND hwnd, UINT msg, LPARAM expect, DWORD ms = 3000) {
    ULONGLONG end = GetTickCount64() + ms;
    MSG m;
    while (GetTickCount64() < end) {
        while (PeekMessageW(&m, hwnd, msg, msg, PM_REMOVE)) {
            if (m.lParam == expect) return true;
        }
        Sleep(2);
    }
    return false;
}

void TestCallbackKinds(DWORD_PTR out) {
    // CALLBACK_EVENT
    {
        HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        DWORD_PTR in = 0;
        CHECK(OpenPort(g_mid, MIDM_OPEN, &in, (DWORD_PTR)ev, 0, CALLBACK_EVENT, 0x3001) == MMSYSERR_NOERROR);
        CHECK(WaitForSingleObject(ev, 0) == WAIT_OBJECT_0);  // MIM_OPEN
        CHECK(g_mid(0, MIDM_START, in, 0, 0) == MMSYSERR_NOERROR);
        Sleep(5);
        CHECK(Short(out, 0x00007B91) == MMSYSERR_NOERROR);
        CHECK(WaitForSingleObject(ev, 3000) == WAIT_OBJECT_0);
        CHECK(g_mid(0, MIDM_CLOSE, in, 0, 0) == MMSYSERR_NOERROR);
        CloseHandle(ev);
    }
    // CALLBACK_THREAD (messages posted to this thread's queue)
    {
        MSG m;
        PeekMessageW(&m, nullptr, 0, 0, PM_NOREMOVE);
        DrainQueue();
        DWORD_PTR in = 0;
        CHECK(OpenPort(g_mid, MIDM_OPEN, &in, (DWORD_PTR)GetCurrentThreadId(), 0, CALLBACK_THREAD, 0x3002) ==
              MMSYSERR_NOERROR);
        CHECK(WaitPosted(nullptr, MM_MIM_OPEN, 0, 1000));
        CHECK(g_mid(0, MIDM_START, in, 0, 0) == MMSYSERR_NOERROR);
        Sleep(5);
        CHECK(Short(out, 0x00007C91) == MMSYSERR_NOERROR);
        CHECK(WaitPosted(nullptr, MM_MIM_DATA, 0x00007C91));
        CHECK(g_mid(0, MIDM_CLOSE, in, 0, 0) == MMSYSERR_NOERROR);
        DrainQueue();
    }
    // CALLBACK_WINDOW (a message-only window)
    {
        WNDCLASSW wc;
        std::memset(&wc, 0, sizeof wc);
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"LeiaMidiDriverTestWindow";
        RegisterClassW(&wc);
        HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance,
                                    nullptr);
        CHECK(hwnd != nullptr);
        DWORD_PTR in = 0;
        CHECK(OpenPort(g_mid, MIDM_OPEN, &in, (DWORD_PTR)hwnd, 0, CALLBACK_WINDOW, 0x3003) == MMSYSERR_NOERROR);
        CHECK(g_mid(0, MIDM_START, in, 0, 0) == MMSYSERR_NOERROR);
        Sleep(5);
        CHECK(Short(out, 0x00007D91) == MMSYSERR_NOERROR);
        CHECK(WaitPosted(hwnd, MM_MIM_DATA, 0x00007D91));
        CHECK(g_mid(0, MIDM_CLOSE, in, 0, 0) == MMSYSERR_NOERROR);
        DestroyWindow(hwnd);
        DrainQueue();
    }
    // CALLBACK_NULL
    {
        DWORD_PTR in = 0;
        CHECK(OpenPort(g_mid, MIDM_OPEN, &in, 0, 0, CALLBACK_NULL, 0x3004) == MMSYSERR_NOERROR);
        CHECK(g_mid(0, MIDM_START, in, 0, 0) == MMSYSERR_NOERROR);
        CHECK(Short(out, 0x00007E91) == MMSYSERR_NOERROR);
        Sleep(30);
        CHECK(g_mid(0, MIDM_CLOSE, in, 0, 0) == MMSYSERR_NOERROR);
    }
    // A second output open, CALLBACK_NULL, also writes to the same ring.
    {
        Collector c;
        DWORD_PTR in = 0, out2 = 0;
        CHECK(OpenInFn(&in, c, 0x3005) == MMSYSERR_NOERROR);
        CHECK(g_mid(0, MIDM_START, in, 0, 0) == MMSYSERR_NOERROR);
        CHECK(OpenPort(g_mod, MODM_OPEN, &out2, 0, 0, CALLBACK_NULL, 0x3006) == MMSYSERR_NOERROR);
        size_t m = c.Count();
        CHECK(Short(out2, 0x00002293) == MMSYSERR_NOERROR);
        CHECK(WaitNew(c, m, 1));
        CHECK(c.Count() > m && c.Since(m)[0].p1 == 0x00002293);
        CHECK(g_mod(0, MODM_RESET, out2, 0, 0) == MMSYSERR_NOERROR);
        CHECK(g_mod(0, MODM_CLOSE, out2, 0, 0) == MMSYSERR_NOERROR);
        CHECK(g_mid(0, MIDM_CLOSE, in, 0, 0) == MMSYSERR_NOERROR);
    }
}

void TestOverrun(DWORD_PTR out) {
    Collector c;
    c.entered = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    c.gate = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    DWORD_PTR in = 0;
    CHECK(OpenInFn(&in, c, 0x4001) == MMSYSERR_NOERROR);
    CHECK(g_mid(0, MIDM_START, in, 0, 0) == MMSYSERR_NOERROR);
    Sleep(5);
    InterlockedExchange(&c.blockOnce, 1);
    CHECK(Short(out, 0x000001B0) == MMSYSERR_NOERROR);
    CHECK(WaitForSingleObject(c.entered, 3000) == WAIT_OBJECT_0);
    // The reader is stuck in its callback; more than the ring holds is written.
    bool allSent = true;
    for (int i = 0; i < 5000; ++i) allSent = (Short(out, 0x000002B0 | ((DWORD)(i & 0x7F) << 16)) == 0) && allSent;
    CHECK(allSent);
    SetEvent(c.gate);
    Sleep(150);
    size_t m = c.Count();
    CHECK(Short(out, 0x00005AB0) == MMSYSERR_NOERROR);
    CHECK(WaitNew(c, m, 1));
    std::vector<Event> v = c.Since(0);
    CHECK(!v.empty() && v.back().p1 == 0x00005AB0);
    CHECK(CountOf(v, MIM_DATA) < 5002);  // the overwritten records were skipped
    CHECK(g_mid(0, MIDM_CLOSE, in, 0, 0) == MMSYSERR_NOERROR);
    CloseHandle(c.entered);
    CloseHandle(c.gate);
}

void TestReaderLimit() {
    std::vector<DWORD_PTR> ins;
    DWORD r = MMSYSERR_NOERROR;
    for (int i = 0; i < 70; ++i) {
        DWORD_PTR in = 0;
        r = OpenPort(g_mid, MIDM_OPEN, &in, 0, 0, CALLBACK_NULL, 0x6000 + (UINT_PTR)i);
        if (r != MMSYSERR_NOERROR) break;
        ins.push_back(in);
    }
    CHECK(ins.size() == 64);
    CHECK(r == MMSYSERR_ALLOCATED);
    bool closed = true;
    for (DWORD_PTR in : ins) closed = (g_mid(0, MIDM_CLOSE, in, 0, 0) == MMSYSERR_NOERROR) && closed;
    CHECK(closed);
    // Slots are free again.
    DWORD_PTR in = 0;
    CHECK(OpenPort(g_mid, MIDM_OPEN, &in, 0, 0, CALLBACK_NULL, 0x6100) == MMSYSERR_NOERROR);
    CHECK(g_mid(0, MIDM_CLOSE, in, 0, 0) == MMSYSERR_NOERROR);
}

void TestUnsafeObjects(const std::wstring& ns) {
    const std::wstring hostile = ns + L".bad";
    CHECK(g_setNs(hostile.c_str()) == 1);
    SECURITY_DESCRIPTOR sd = {};
    CHECK(InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION));
    CHECK(SetSecurityDescriptorDacl(&sd, TRUE, nullptr, FALSE)); // intentionally permissive, temporary test object
    SECURITY_ATTRIBUTES sa = {sizeof(sa), &sd, FALSE};
    const std::wstring mutex = L"Local\\" + hostile + L".WriteLock";
    const std::wstring ring = L"Local\\" + hostile + L".Ring";
    HANDLE h = CreateMutexW(&sa, FALSE, mutex.c_str());
    CHECK(h != nullptr);
    if (h) {
        DWORD_PTR out=0;
        DWORD r=OpenPort(g_mod, MODM_OPEN, &out, 0, 0, CALLBACK_NULL, 0x8880);
        CHECK(r != MMSYSERR_NOERROR);
        if (r == MMSYSERR_NOERROR) g_mod(0, MODM_CLOSE, out, 0, 0);
        CloseHandle(h);
    }
    h=CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, 263168, ring.c_str());
    CHECK(h != nullptr);
    if (h) {
        DWORD_PTR out=0;
        DWORD r=OpenPort(g_mod, MODM_OPEN, &out, 0, 0, CALLBACK_NULL, 0x8881);
        CHECK(r != MMSYSERR_NOERROR);
        if (r == MMSYSERR_NOERROR) g_mod(0, MODM_CLOSE, out, 0, 0);
        CloseHandle(h);
    }
    // Correct account DACL is insufficient if the object has a low label.
    HANDLE token=nullptr;
    CHECK(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token));
    if(token){
        alignas(TOKEN_USER) BYTE data[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE]={};
        DWORD bytes=0;
        const BOOL got=GetTokenInformation(token,TokenUser,data,sizeof data,&bytes);
        CloseHandle(token);
        CHECK(got);
        if(got){
            LPWSTR sid=nullptr;
            CHECK(ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(data)->User.Sid,&sid));
            if(sid){
                wchar_t desc[512]={};
                const int n=swprintf_s(desc,512,L"O:%sD:P(A;;GA;;;%s)(A;;GA;;;SY)S:(ML;;NW;;;LW)",sid,sid);
                LocalFree(sid);
                PSECURITY_DESCRIPTOR low=nullptr;
                CHECK(n>0 && ConvertStringSecurityDescriptorToSecurityDescriptorW(desc,SDDL_REVISION_1,&low,nullptr));
                if(low){
                    SECURITY_ATTRIBUTES lowSa={sizeof(lowSa),low,FALSE};
                    h=CreateMutexW(&lowSa,FALSE,mutex.c_str());
                    CHECK(h!=nullptr);
                    if(h){
                        DWORD_PTR out=0;
                        const DWORD rc=OpenPort(g_mod,MODM_OPEN,&out,0,0,CALLBACK_NULL,0x8882);
                        CHECK(rc!=MMSYSERR_NOERROR);
                        if(rc==MMSYSERR_NOERROR) g_mod(0,MODM_CLOSE,out,0,0);
                        CloseHandle(h);
                    }
                    LocalFree(low);
                }
            }
        }
    }
    CHECK(g_setNs(ns.c_str()) == 1);
}

void TestCorruptSequence(const std::wstring& ns) {
    const std::wstring damaged=ns+L".seq";
    CHECK(g_setNs(damaged.c_str())==1);
    DWORD_PTR out=0;
    const DWORD opened=OpenPort(g_mod,MODM_OPEN,&out,0,0,CALLBACK_NULL,0x8890);
    CHECK(opened==MMSYSERR_NOERROR);
    if(opened==MMSYSERR_NOERROR){
        const std::wstring name=L"Local\\"+damaged+L".Ring";
        HANDLE h=OpenFileMappingW(FILE_MAP_READ|FILE_MAP_WRITE,FALSE,name.c_str());
        CHECK(h!=nullptr);
        if(h){
            auto* view=static_cast<BYTE*>(MapViewOfFile(h,FILE_MAP_READ|FILE_MAP_WRITE,0,0,1024));
            CHECK(view!=nullptr);
            if(view){
                auto* seq=reinterpret_cast<volatile LONG64*>(view+16);
                const LONG64 saved=InterlockedExchange64(seq,-1);
                CHECK(Short(out,0x00643C90)==MIDIERR_NOTREADY);
                InterlockedExchange64(seq,(LONG64(1)<<62)-1);
                CHECK(Short(out,0x00643C90)==MIDIERR_NOTREADY);
                InterlockedExchange64(seq,saved);
                CHECK(Short(out,0x00003C80)==MMSYSERR_NOERROR);
                UnmapViewOfFile(view);
            }
            CloseHandle(h);
        }
        CHECK(g_mod(0,MODM_CLOSE,out,0,0)==MMSYSERR_NOERROR);
    }
    CHECK(g_setNs(ns.c_str())==1);
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc == 5 && std::wcscmp(argv[1], L"--child") == 0) return ChildMain(argv[2], argv[3], argv[4]);

    std::wstring dll, childExe, childDll;
    for (int i = 1; i + 1 < argc; i += 2) {
        if (std::wcscmp(argv[i], L"--dll") == 0) dll = argv[i + 1];
        else if (std::wcscmp(argv[i], L"--child-exe") == 0) childExe = argv[i + 1];
        else if (std::wcscmp(argv[i], L"--child-dll") == 0) childDll = argv[i + 1];
    }
    if (dll.empty()) {
        std::printf("usage: test_leia_midi_driver --dll <driver.drv> [--child-exe <exe> --child-dll <drv>]\n");
        return 2;
    }
    if (!LoadDriver(dll.c_str())) return 2;

    wchar_t nsBuf[48];
    swprintf_s(nsBuf, 48, L"LeiaMidiTest.%lu.%llu", GetCurrentProcessId(), (unsigned long long)GetTickCount64());
    const std::wstring ns = nsBuf;
    CHECK(g_setNs(L"bad name") == 0);
    CHECK(g_setNs(ns.c_str()) == 1);

    wchar_t exeBuf[MAX_PATH];
    GetModuleFileNameW(nullptr, exeBuf, MAX_PATH);
    const std::wstring selfExe = exeBuf;

    TestDriverProcAndCommon();
    TestCaps();
    TestOpenErrors();
    TestUnsafeObjects(ns);
    TestCorruptSequence(ns);

    Collector co;
    DWORD_PTR out = 0;
    CHECK(OpenPort(g_mod, MODM_OPEN, &out, (DWORD_PTR)&CollectCb, (DWORD_PTR)&co, CALLBACK_FUNCTION, 0x0F00) ==
          MMSYSERR_NOERROR);
    CHECK(co.Count() == 1 && co.Since(0)[0].msg == MOM_OPEN);
    CHECK(g_setNs(L"LeiaMidiTest.other") == 0);  // refused while a port is open

    TestMain(out, co);
    TestBadArguments(out);
    TestCallbackKinds(out);
    TestOverrun(out);
    TestReaderLimit();

    CrossProcess(out, selfExe, dll, ns, 1, 1, "one child");
    CrossProcess(out, selfExe, dll, ns, 2, 2, "two children");
    if (!childExe.empty() && !childDll.empty()) CrossProcess(out, childExe, childDll, ns, 10, 1, "other architecture");

    size_t m = co.Count();
    CHECK(g_mod(0, MODM_CLOSE, out, 0, 0) == MMSYSERR_NOERROR);
    CHECK(co.Count() == m + 1 && co.Since(m)[0].msg == MOM_CLOSE);
    CHECK(Short(out, 0x00643C90) == MMSYSERR_INVALHANDLE);
    CHECK(g_setNs(ns.c_str()) == 1);  // allowed again after the last close

    std::printf("%s: %d checks, %d failed%s\n", sizeof(void*) == 8 ? "64-bit" : "32-bit", g_checks, g_failures,
                childExe.empty() ? "" : " (with other-architecture child)");
    return g_failures == 0 ? 0 : 1;
}
