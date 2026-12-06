// Leia WinMM user-mode MIDI driver (stage 1 prototype).
//
// What it is: a DLL that WinMM loads into every program that uses the classic
// Windows MIDI functions (midiOut*, midiIn*), once it is listed under the
// Drivers32 registry key as midi1..midi9. It shows one MIDI output called
// "Leia" and one MIDI input called "Leia". Whatever any program sends to the
// output arrives on the input of every program that has it open.
//
// How it works: each process that opens the port maps one shared-memory ring
// (Local\<ns>.Ring). Writers append records under a named mutex
// (Local\<ns>.WriteLock) and then wake every registered reader through its
// own named event (Local\<ns>.R.<tag>). Each input open has its own reader
// thread that copies new records into WinMM callbacks. Records carry full
// short messages (running status is expanded) or SysEx pieces of up to 40
// bytes. The layout is the same for 32-bit and 64-bit builds, so a 64-bit
// writer and a 32-bit reader share one ring.
//
// Safety rules kept here: no work in DllMain, no callbacks while any lock is
// held, every wait has a timeout, every unknown message is answered with
// MMSYSERR_NOTSUPPORTED, and handles from WinMM are checked against the list
// of live instances before use.
//
// Full description: D:\000 software projects\MPK225 OpenKlave\docs\LEIA_MIDI_DRIVER.md

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <mmddk.h>
#include <sddl.h>
#include <aclapi.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <deque>
#include <new>

#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "advapi32.lib")

namespace {

// ---------------------------------------------------------------------------
// Shared ring layout (identical in 32-bit and 64-bit builds)
// ---------------------------------------------------------------------------

constexpr uint32_t kRingMagic = 0x4149454Cu;  // "LEIA" in memory order
constexpr uint32_t kRingVersion = 1;
constexpr uint32_t kSlotCount = 4096;
constexpr uint32_t kSlotData = 40;
constexpr uint32_t kMaxReaders = 64;
constexpr LONG64 kBusy = (LONG64)1 << 62;

constexpr uint8_t kKindShort = 1;
constexpr uint8_t kKindSysex = 2;
constexpr uint8_t kFlagStart = 1;
constexpr uint8_t kFlagEnd = 2;

struct RingHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t slotCount;
    uint32_t slotSize;
    volatile LONG64 writeSeq;              // number of records published
    volatile LONG64 readers[kMaxReaders];  // reader tag, or 0 when free
    uint8_t pad[1024 - 24 - 8 * kMaxReaders];
};

struct RingSlot {
    volatile LONG64 seq;  // record number + 1 when complete; kBusy while written
    LONG64 qpc;           // QueryPerformanceCounter at write time
    uint16_t len;         // bytes used in data
    uint8_t kind;         // kKindShort or kKindSysex
    uint8_t flags;        // kFlagStart / kFlagEnd for SysEx pieces
    uint32_t writer;      // id of the output open that wrote it
    uint8_t data[kSlotData];
};

static_assert(sizeof(RingHeader) == 1024, "ring header must be 1024 bytes");
static_assert(offsetof(RingHeader, writeSeq) == 16, "ring header layout");
static_assert(offsetof(RingHeader, readers) == 24, "ring header layout");
static_assert(sizeof(RingSlot) == 64, "ring slot must be 64 bytes");
static_assert(offsetof(RingSlot, data) == 24, "ring slot layout");

constexpr DWORD kRingBytes = (DWORD)sizeof(RingHeader) + kSlotCount * (DWORD)sizeof(RingSlot);

constexpr DWORD kWriteLockTimeoutMs = 200;
constexpr DWORD kReaderPollMs = 50;
constexpr DWORD kCloseWaitMs = 2000;

constexpr uint32_t kInstanceMagic = 0x4C4D4944u;  // "DIML"
constexpr int kTypeOut = 1;
constexpr int kTypeIn = 2;
constexpr WORD kUnmappedId = 0xFFFF;  // MM_UNMAPPED
constexpr DWORD kMidiIoCooked = 0x00000002;

inline LONG64 Load64(volatile LONG64* p) {
#ifdef _WIN64
    return *p;
#else
    return InterlockedCompareExchange64(p, 0, 0);
#endif
}

inline LONG64 NowQpc() {
    LARGE_INTEGER v;
    QueryPerformanceCounter(&v);
    return v.QuadPart;
}

// ---------------------------------------------------------------------------
// Object names and security
// ---------------------------------------------------------------------------

wchar_t g_ns[64] = L"LeiaMidi.v2";

void MakeName(wchar_t* out, size_t cap, const wchar_t* suffix) {
    swprintf_s(out, cap, L"Local\\%s.%s", g_ns, suffix);
}

// Restrict the local-session transport to the Windows account which owns it.
// Elevated and medium-integrity clients under the same account interoperate.
// Low-integrity writes are not supported; security failures fail closed.
class UserSid {
public:
    UserSid() {
        HANDLE token = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return;
        DWORD bytes = 0;
        const BOOL ok = GetTokenInformation(token, TokenUser, data_, sizeof data_, &bytes);
        CloseHandle(token);
        if (ok) {
            PSID sid = reinterpret_cast<TOKEN_USER*>(data_)->User.Sid;
            if (IsValidSid(sid)) sid_ = sid;
        }
    }
    PSID get() const { return sid_; }
private:
    alignas(TOKEN_USER) BYTE data_[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE] = {};
    PSID sid_ = nullptr;
};
class SecAttr {
public:
    SecAttr() {
        UserSid user;
        LPWSTR sid = nullptr;
        if (!user.get() || !ConvertSidToStringSidW(user.get(), &sid)) return;
        wchar_t desc[512];
        const int n = swprintf_s(desc, 512,
            L"O:%sD:P(A;;GA;;;%s)(A;;GA;;;SY)S:(ML;;NW;;;ME)", sid, sid);
        LocalFree(sid);
        if (n < 0) return;
        if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
                desc, SDDL_REVISION_1, &sd_, nullptr)) {
            sa_.nLength = sizeof sa_;
            sa_.lpSecurityDescriptor = sd_;
            sa_.bInheritHandle = FALSE;
        }
    }
    ~SecAttr() { if (sd_) LocalFree(sd_); }
    SecAttr(const SecAttr&) = delete;
    SecAttr& operator=(const SecAttr&) = delete;
    SECURITY_ATTRIBUTES* get() { return sd_ ? &sa_ : nullptr; }
private:
    SECURITY_ATTRIBUTES sa_ = {};
    PSECURITY_DESCRIPTOR sd_ = nullptr;
};
bool VerifyObject(HANDLE h) {
    UserSid user;
    if (!user.get()) return false;
    PSID owner = nullptr;
    PACL acl = nullptr, label = nullptr;
    PSECURITY_DESCRIPTOR sd = nullptr;
    const DWORD err = GetSecurityInfo(h, SE_KERNEL_OBJECT,
        OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION,
        &owner, nullptr, &acl, &label, &sd);
    alignas(DWORD) BYTE system[SECURITY_MAX_SID_SIZE] = {};
    DWORD size = sizeof system;
    bool ok = err == ERROR_SUCCESS && owner && EqualSid(owner, user.get()) &&
        acl && IsValidAcl(acl) && CreateWellKnownSid(WinLocalSystemSid, nullptr, system, &size);
    if (ok) {
        for (DWORD i = 0; i < acl->AceCount; ++i) {
            void* raw = nullptr;
            if (!GetAce(acl, i, &raw)) { ok = false; break; }
            const ACE_HEADER* header = static_cast<const ACE_HEADER*>(raw);
            if (header->AceType != ACCESS_ALLOWED_ACE_TYPE) { ok = false; break; }
            const auto* ace = static_cast<ACCESS_ALLOWED_ACE*>(raw);
            PSID sid = const_cast<DWORD*>(&ace->SidStart);
            if (!IsValidSid(sid) || (!EqualSid(sid, user.get()) && !EqualSid(sid, system))) {
                ok = false; break;
            }
        }
    }
    // Reject pre-created objects whose DACL looks right but permits writes
    // from low-integrity processes through a weakened mandatory label.
    if (ok) {
        ok = label && IsValidAcl(label) && label->AceCount == 1;
        void* raw = nullptr;
        if (ok) ok = GetAce(label, 0, &raw) != FALSE;
        if (ok) {
            auto* ace = static_cast<SYSTEM_MANDATORY_LABEL_ACE*>(raw);
            ok = ace->Header.AceType == SYSTEM_MANDATORY_LABEL_ACE_TYPE &&
                (ace->Mask & SYSTEM_MANDATORY_LABEL_NO_WRITE_UP) != 0 &&
                IsWellKnownSid(&ace->SidStart, WinMediumLabelSid);
        }
    }
    if (sd) LocalFree(sd);
    return ok;
}
HANDLE Checked(HANDLE h) {
    if (h && !VerifyObject(h)) { CloseHandle(h); return nullptr; }
    return h;
}
HANDLE OpenOrCreateMutex(const wchar_t* name) {
    const DWORD access = SYNCHRONIZE | MUTEX_MODIFY_STATE | READ_CONTROL;
    HANDLE h = OpenMutexW(access, FALSE, name);
    if (h) return Checked(h);
    SecAttr sa;
    if (!sa.get()) return nullptr;
    return Checked(CreateMutexExW(sa.get(), name, 0, access));
}
HANDLE OpenOrCreateMapping(const wchar_t* name) {
    const DWORD access = FILE_MAP_READ | FILE_MAP_WRITE | READ_CONTROL;
    HANDLE h = OpenFileMappingW(access, FALSE, name);
    if (h) return Checked(h);
    SecAttr sa;
    if (!sa.get()) return nullptr;
    return Checked(CreateFileMappingW(INVALID_HANDLE_VALUE, sa.get(), PAGE_READWRITE, 0, kRingBytes, name));
}
HANDLE CreateReaderEvent(const wchar_t* name) {
    const DWORD access = SYNCHRONIZE | EVENT_MODIFY_STATE | READ_CONTROL;
    SecAttr sa;
    if (!sa.get()) return nullptr;
    return Checked(CreateEventExW(sa.get(), name, 0, access));
}

// ---------------------------------------------------------------------------

// Per-process shared state (one per process, reference counted)
// ---------------------------------------------------------------------------

struct ReaderCache {
    LONG64 tag;
    HANDLE ev;
};

struct Shared {
    LONG refs = 0;
    HANDLE mapping = nullptr;
    void* view = nullptr;
    RingHeader* hdr = nullptr;
    RingSlot* slots = nullptr;
    HANDLE mutex = nullptr;
    LONG64 qpcFreq = 1;
    ReaderCache cache[kMaxReaders] = {};  // used only while holding the mutex
};

SRWLOCK g_sharedLock = SRWLOCK_INIT;
Shared* g_shared = nullptr;
volatile LONG g_uniqueCounter = 0;

void DestroyShared(Shared* s) {
    for (auto& c : s->cache) {
        if (c.ev) CloseHandle(c.ev);
        c.ev = nullptr;
        c.tag = 0;
    }
    if (s->view) UnmapViewOfFile(s->view);
    if (s->mapping) CloseHandle(s->mapping);
    if (s->mutex) CloseHandle(s->mutex);
    delete s;
}

bool LockRing(Shared* s) {
    DWORD w = WaitForSingleObject(s->mutex, kWriteLockTimeoutMs);
    if (w != WAIT_OBJECT_0 && w != WAIT_ABANDONED) return false;
    const LONG64 seq = s->hdr ? Load64(&s->hdr->writeSeq) : 0;
    if (seq < 0 || seq >= kBusy - 4096) { ReleaseMutex(s->mutex); return false; }
    return true;
}

void UnlockRing(Shared* s) { ReleaseMutex(s->mutex); }

Shared* CreateShared() {
    Shared* s = new (std::nothrow) Shared();
    if (!s) return nullptr;
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    s->qpcFreq = f.QuadPart > 0 ? f.QuadPart : 1;

    wchar_t name[160];
    MakeName(name, 160, L"WriteLock");
    s->mutex = OpenOrCreateMutex(name);
    MakeName(name, 160, L"Ring");
    s->mapping = OpenOrCreateMapping(name);
    if (!s->mutex || !s->mapping) {
        DestroyShared(s);
        return nullptr;
    }
    s->view = MapViewOfFile(s->mapping, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, kRingBytes);
    if (!s->view) {
        DestroyShared(s);
        return nullptr;
    }
    s->hdr = static_cast<RingHeader*>(s->view);
    s->slots = reinterpret_cast<RingSlot*>(static_cast<uint8_t*>(s->view) + sizeof(RingHeader));

    if (!LockRing(s)) {
        DestroyShared(s);
        return nullptr;
    }
    bool ok = true;
    if (s->hdr->magic == 0) {
        s->hdr->version = kRingVersion;
        s->hdr->slotCount = kSlotCount;
        s->hdr->slotSize = (uint32_t)sizeof(RingSlot);
        MemoryBarrier();
        s->hdr->magic = kRingMagic;
    } else if (s->hdr->magic != kRingMagic || s->hdr->version != kRingVersion ||
               s->hdr->slotCount != kSlotCount || s->hdr->slotSize != sizeof(RingSlot)) {
        ok = false;  // another, incompatible build owns the names
    }
    UnlockRing(s);
    if (!ok) {
        DestroyShared(s);
        return nullptr;
    }
    return s;
}

Shared* AcquireShared() {
    AcquireSRWLockExclusive(&g_sharedLock);
    if (!g_shared) g_shared = CreateShared();
    Shared* s = g_shared;
    if (s) ++s->refs;
    ReleaseSRWLockExclusive(&g_sharedLock);
    return s;
}

void ReleaseShared(Shared* s) {
    if (!s) return;
    bool destroy = false;
    AcquireSRWLockExclusive(&g_sharedLock);
    if (--s->refs == 0) {
        if (g_shared == s) g_shared = nullptr;
        destroy = true;
    }
    ReleaseSRWLockExclusive(&g_sharedLock);
    if (destroy) DestroyShared(s);
}

// Wake every registered reader. Call only while holding the ring mutex.
void SignalReaders(Shared* s) {
    wchar_t name[160];
    for (uint32_t i = 0; i < kMaxReaders; ++i) {
        LONG64 tag = Load64(&s->hdr->readers[i]);
        ReaderCache& c = s->cache[i];
        if (tag != c.tag) {
            if (c.ev) CloseHandle(c.ev);
            c.ev = nullptr;
            c.tag = tag;
            if (tag != 0) {
                wchar_t suffix[40];
                swprintf_s(suffix, 40, L"R.%016llX", (unsigned long long)tag);
                MakeName(name, 160, suffix);
                c.ev = Checked(OpenEventW(EVENT_MODIFY_STATE | READ_CONTROL, FALSE, name));
            }
        }
        if (c.ev) SetEvent(c.ev);
    }
}

// ---------------------------------------------------------------------------
// Instances (one per midiOutOpen / midiInOpen)
// ---------------------------------------------------------------------------

struct OutState {
    uint8_t running = 0;  // running status byte, 0 when none
    uint8_t msg[3] = {};
    uint8_t have = 0;
    uint8_t need = 0;
    bool inSysex = false;
    bool sysexFirst = false;
    uint8_t sx[kSlotData] = {};
    uint8_t sxLen = 0;
    uint8_t notes[16][16] = {};  // held-note bits per channel
    uint16_t sustain = 0;        // sustain pedal down, bit per channel
};

struct Instance {
    uint32_t magic = kInstanceMagic;
    int type = 0;
    volatile LONG refs = 1;  // the list holds the first reference
    Instance* next = nullptr;

    HMIDI hMidi = nullptr;
    DWORD_PTR callback = 0;
    DWORD_PTR cbInstance = 0;
    DWORD dcbFlags = DCB_NULL;
    Shared* shared = nullptr;

    // output
    uint32_t writerId = 0;
    OutState out;

    // input
    CRITICAL_SECTION cs;
    bool csReady = false;
    std::deque<MIDIHDR*> queue;
    bool started = false;
    LONG64 startQpc = 0;
    bool sxOpen = false;
    uint32_t sxWriter = 0;
    bool sxLost = false;
    DWORD curTs = 0;
    HANDLE stopEvent = nullptr;
    HANDLE dataEvent = nullptr;
    HANDLE thread = nullptr;
    DWORD threadId = 0;
    int readerSlot = -1;
    LONG64 readerTag = 0;
    LONG64 cursor = 0;
    volatile LONG closing = 0;
};

SRWLOCK g_listLock = SRWLOCK_INIT;
Instance* g_head = nullptr;

void UnregisterReader(Instance* in) {
    if (in->readerSlot >= 0 && in->shared) {
        InterlockedCompareExchange64(&in->shared->hdr->readers[in->readerSlot], 0, in->readerTag);
    }
    in->readerSlot = -1;
}

void DestroyInstance(Instance* in) {
    UnregisterReader(in);
    if (in->thread) CloseHandle(in->thread);
    if (in->stopEvent) CloseHandle(in->stopEvent);
    if (in->dataEvent) CloseHandle(in->dataEvent);
    if (in->csReady) DeleteCriticalSection(&in->cs);
    ReleaseShared(in->shared);
    in->magic = 0;
    delete in;
}

void AddRef(Instance* in) { InterlockedIncrement(&in->refs); }

void Release(Instance* in) {
    if (InterlockedDecrement(&in->refs) == 0) DestroyInstance(in);
}

void AddToList(Instance* in) {
    AcquireSRWLockExclusive(&g_listLock);
    in->next = g_head;
    g_head = in;
    ReleaseSRWLockExclusive(&g_listLock);
}

bool RemoveFromList(Instance* in) {
    bool removed = false;
    AcquireSRWLockExclusive(&g_listLock);
    for (Instance** pp = &g_head; *pp; pp = &(*pp)->next) {
        if (*pp == in) {
            *pp = in->next;
            in->next = nullptr;
            removed = true;
            break;
        }
    }
    ReleaseSRWLockExclusive(&g_listLock);
    return removed;
}

// Returns the instance with an extra reference, or nullptr for an unknown handle.
Instance* FindInstance(DWORD_PTR user, int type) {
    Instance* found = nullptr;
    AcquireSRWLockShared(&g_listLock);
    for (Instance* p = g_head; p; p = p->next) {
        if ((DWORD_PTR)p == user) {
            if (p->magic == kInstanceMagic && p->type == type) {
                AddRef(p);
                found = p;
            }
            break;
        }
    }
    ReleaseSRWLockShared(&g_listLock);
    return found;
}

void Notify(Instance* in, UINT msg, DWORD_PTR p1, DWORD_PTR p2) {
    if ((in->dcbFlags & DCB_TYPEMASK) == DCB_NULL) return;
    DriverCallback(in->callback, in->dcbFlags, (HDRVR)in->hMidi, msg, in->cbInstance, p1, p2);
}

bool ReadOpenArgs(DWORD_PTR user, DWORD_PTR p1, DWORD_PTR p2, Instance* in, MMRESULT* err) {
    if (!user || !p1) {
        *err = MMSYSERR_INVALPARAM;
        return false;
    }
    const DWORD flags = (DWORD)p2;
    const DWORD cbType = flags & CALLBACK_TYPEMASK;
    if (cbType != CALLBACK_NULL && cbType != CALLBACK_WINDOW && cbType != CALLBACK_THREAD &&
        cbType != CALLBACK_FUNCTION && cbType != CALLBACK_EVENT) {
        *err = MMSYSERR_INVALFLAG;
        return false;
    }
    if (flags & kMidiIoCooked) {
        *err = MMSYSERR_NOTSUPPORTED;  // no stream support; WinMM emulates streams itself
        return false;
    }
    const MIDIOPENDESC* d = reinterpret_cast<const MIDIOPENDESC*>(p1);
    in->hMidi = d->hMidi;
    in->callback = d->dwCallback;
    in->cbInstance = d->dwInstance;
    in->dcbFlags = HIWORD(flags) & DCB_TYPEMASK;
    return true;
}

// ---------------------------------------------------------------------------
// Writer side (output "Leia")
// ---------------------------------------------------------------------------

struct Writer {
    Shared* sh;
    uint32_t writerId;
    int count;
};

void Put(Writer& w, uint8_t kind, uint8_t flags, const uint8_t* d, uint32_t n) {
    RingHeader* h = w.sh->hdr;
    const LONG64 r = Load64(&h->writeSeq);
    RingSlot* s = &w.sh->slots[(uint64_t)r % kSlotCount];
    InterlockedExchange64(&s->seq, (r + 1) | kBusy);
    s->qpc = NowQpc();
    s->len = (uint16_t)n;
    s->kind = kind;
    s->flags = flags;
    s->writer = w.writerId;
    if (n) std::memcpy(s->data, d, n);
    InterlockedExchange64(&s->seq, r + 1);
    InterlockedExchange64(&h->writeSeq, r + 1);
    ++w.count;
}

inline uint8_t ChannelLen(uint8_t status) { return (status >= 0xC0 && status <= 0xDF) ? 2 : 3; }

inline uint8_t SystemLen(uint8_t status) {
    switch (status) {
        case 0xF1:
        case 0xF3: return 2;
        case 0xF2: return 3;
        default: return 1;  // F4, F5, F6
    }
}

void TrackShort(OutState& s, const uint8_t* m, uint32_t n) {
    if (n < 2 || m[0] < 0x80 || m[0] >= 0xF0) return;
    const uint8_t ch = m[0] & 0x0F;
    const uint8_t kind = m[0] & 0xF0;
    const uint8_t a = m[1] & 0x7F;
    const uint8_t b = n > 2 ? (m[2] & 0x7F) : 0;
    if (kind == 0x90 && b > 0) {
        s.notes[ch][a >> 3] |= (uint8_t)(1u << (a & 7));
    } else if (kind == 0x80 || kind == 0x90) {
        s.notes[ch][a >> 3] &= (uint8_t)~(1u << (a & 7));
    } else if (kind == 0xB0) {
        if (a == 64) {
            if (b >= 64) s.sustain |= (uint16_t)(1u << ch);
            else s.sustain &= (uint16_t)~(1u << ch);
        } else if (a == 120 || a == 123) {
            std::memset(s.notes[ch], 0, sizeof s.notes[ch]);
        }
    }
}

void EmitShort(Writer& w, OutState& s, const uint8_t* m, uint32_t n) {
    TrackShort(s, m, n);
    Put(w, kKindShort, 0, m, n);
}

void SxFlush(Writer& w, OutState& s, bool final) {
    if (!final && s.sxLen == 0) return;
    uint8_t flags = (s.sysexFirst ? kFlagStart : 0) | (final ? kFlagEnd : 0);
    Put(w, kKindSysex, flags, s.sx, s.sxLen);
    s.sysexFirst = false;
    s.sxLen = 0;
}

void SxAppend(Writer& w, OutState& s, uint8_t b) {
    if (s.sxLen == kSlotData) SxFlush(w, s, false);
    s.sx[s.sxLen++] = b;
}

void EndSysex(Writer& w, OutState& s) {
    if (s.inSysex) {
        SxFlush(w, s, true);
        s.inSysex = false;
    }
}

// One byte of a long (byte-stream) buffer.
void FeedByte(Writer& w, OutState& s, uint8_t b) {
    if (b >= 0xF8) {  // real-time: sent at once, changes no state
        EmitShort(w, s, &b, 1);
        return;
    }
    if (s.inSysex) {
        if (b < 0x80) {
            SxAppend(w, s, b);
            return;
        }
        if (b == 0xF7) {
            SxAppend(w, s, b);
            SxFlush(w, s, true);
            s.inSysex = false;
            return;
        }
        EndSysex(w, s);  // any other status byte ends the SysEx, then counts as itself
    }
    if (b == 0xF0) {
        s.inSysex = true;
        s.sysexFirst = true;
        s.sxLen = 0;
        s.running = 0;
        s.have = 0;
        SxAppend(w, s, b);
        return;
    }
    if (b == 0xF7) {  // stray end of SysEx
        s.running = 0;
        s.have = 0;
        return;
    }
    if (b >= 0x80) {
        s.msg[0] = b;
        s.have = 1;
        if (b >= 0xF0) {
            s.running = 0;
            s.need = SystemLen(b);
        } else {
            s.running = b;
            s.need = ChannelLen(b);
        }
        if (s.have == s.need) {
            EmitShort(w, s, s.msg, s.need);
            s.have = 0;
        }
        return;
    }
    if (s.have == 0) {
        if (!s.running) return;  // data byte with no status: dropped
        s.msg[0] = s.running;
        s.have = 1;
        s.need = ChannelLen(s.running);
    }
    s.msg[s.have++] = b;
    if (s.have == s.need) {
        EmitShort(w, s, s.msg, s.need);
        s.have = 0;
    }
}

MMRESULT OutShort(Instance* in, DWORD packed) {
    const uint8_t b0 = (uint8_t)(packed & 0xFF);
    const uint8_t b1 = (uint8_t)((packed >> 8) & 0x7F);
    const uint8_t b2 = (uint8_t)((packed >> 16) & 0x7F);
    if (b0 == 0xF0 || b0 == 0xF7) return MMSYSERR_INVALPARAM;
    Shared* sh = in->shared;
    if (!LockRing(sh)) return MIDIERR_NOTREADY;
    Writer w{sh, in->writerId, 0};
    OutState& s = in->out;
    if (b0 >= 0xF8) {
        EmitShort(w, s, &b0, 1);
    } else {
        EndSysex(w, s);
        s.have = 0;
        uint8_t m[3];
        uint32_t n = 0;
        if (b0 >= 0xF0) {
            s.running = 0;
            m[0] = b0;
            m[1] = b1;
            m[2] = b2;
            n = SystemLen(b0);
        } else if (b0 >= 0x80) {
            s.running = b0;
            m[0] = b0;
            m[1] = b1;
            m[2] = b2;
            n = ChannelLen(b0);
        } else if (s.running) {
            m[0] = s.running;
            m[1] = b0 & 0x7F;
            m[2] = b1;
            n = ChannelLen(s.running);
        }
        if (n) EmitShort(w, s, m, n);
    }
    if (w.count) SignalReaders(sh);
    UnlockRing(sh);
    return MMSYSERR_NOERROR;
}

MMRESULT OutLong(Instance* in, MIDIHDR* h, DWORD_PTR size) {
    if (!h || size < offsetof(MIDIHDR, dwOffset)) return MMSYSERR_INVALPARAM;
    if (!(h->dwFlags & MHDR_PREPARED)) return MIDIERR_UNPREPARED;
    if (h->dwFlags & MHDR_INQUEUE) return MIDIERR_STILLPLAYING;
    if (!h->lpData && h->dwBufferLength) return MMSYSERR_INVALPARAM;
    Shared* sh = in->shared;
    if (!LockRing(sh)) return MIDIERR_NOTREADY;
    h->dwFlags = (h->dwFlags | MHDR_INQUEUE) & ~MHDR_DONE;
    Writer w{sh, in->writerId, 0};
    OutState& s = in->out;
    const uint8_t* p = reinterpret_cast<const uint8_t*>(h->lpData);
    for (DWORD i = 0; i < h->dwBufferLength; ++i) FeedByte(w, s, p[i]);
    if (s.inSysex) SxFlush(w, s, false);  // pass on what we have; the SysEx may go on in the next buffer
    if (w.count) SignalReaders(sh);
    UnlockRing(sh);
    h->dwFlags = (h->dwFlags & ~MHDR_INQUEUE) | MHDR_DONE;
    Notify(in, MOM_DONE, (DWORD_PTR)h, 0);
    return MMSYSERR_NOERROR;
}

MMRESULT OutReset(Instance* in) {
    Shared* sh = in->shared;
    if (!LockRing(sh)) return MIDIERR_NOTREADY;
    Writer w{sh, in->writerId, 0};
    OutState& s = in->out;
    EndSysex(w, s);
    for (uint8_t ch = 0; ch < 16; ++ch) {
        for (uint8_t note = 0; note < 128; ++note) {
            if (s.notes[ch][note >> 3] & (1u << (note & 7))) {
                const uint8_t m[3] = {(uint8_t)(0x80 | ch), note, 0};
                Put(w, kKindShort, 0, m, 3);
            }
        }
        if (s.sustain & (1u << ch)) {
            const uint8_t m[3] = {(uint8_t)(0xB0 | ch), 64, 0};
            Put(w, kKindShort, 0, m, 3);
        }
    }
    std::memset(s.notes, 0, sizeof s.notes);
    s.sustain = 0;
    s.running = 0;
    s.have = 0;
    if (w.count) SignalReaders(sh);
    UnlockRing(sh);
    return MMSYSERR_NOERROR;
}

MMRESULT OutOpen(DWORD_PTR user, DWORD_PTR p1, DWORD_PTR p2) {
    Instance* in = nullptr;
    try {
        in = new Instance();
    } catch (...) {
        return MMSYSERR_NOMEM;
    }
    in->type = kTypeOut;
    MMRESULT err = MMSYSERR_NOERROR;
    if (!ReadOpenArgs(user, p1, p2, in, &err)) {
        DestroyInstance(in);
        return err;
    }
    in->shared = AcquireShared();
    if (!in->shared) {
        DestroyInstance(in);
        return MMSYSERR_ERROR;
    }
    in->writerId = (uint32_t)((GetCurrentProcessId() << 12) ^ (uint32_t)InterlockedIncrement(&g_uniqueCounter));
    AddToList(in);
    *reinterpret_cast<DWORD_PTR*>(user) = (DWORD_PTR)in;
    Notify(in, MOM_OPEN, 0, 0);
    return MMSYSERR_NOERROR;
}

MMRESULT OutClose(Instance* in) {
    if (!RemoveFromList(in)) return MMSYSERR_INVALHANDLE;
    Shared* sh = in->shared;
    if (in->out.inSysex && LockRing(sh)) {
        Writer w{sh, in->writerId, 0};
        EndSysex(w, in->out);
        if (w.count) SignalReaders(sh);
        UnlockRing(sh);
    }
    Notify(in, MOM_CLOSE, 0, 0);
    Release(in);  // the list's reference
    return MMSYSERR_NOERROR;
}

void FillOutCaps(MIDIOUTCAPS2W& c) {
    std::memset(&c, 0, sizeof c);
    c.wMid = kUnmappedId;
    c.wPid = kUnmappedId;
    c.vDriverVersion = 0x0100;
    wcscpy_s(c.szPname, MAXPNAMELEN, L"Leia");
    c.wTechnology = MOD_MIDIPORT;
    c.wVoices = 0;
    c.wNotes = 0;
    c.wChannelMask = 0xFFFF;
    c.dwSupport = 0;
}

void FillInCaps(MIDIINCAPS2W& c) {
    std::memset(&c, 0, sizeof c);
    c.wMid = kUnmappedId;
    c.wPid = kUnmappedId;
    c.vDriverVersion = 0x0100;
    wcscpy_s(c.szPname, MAXPNAMELEN, L"Leia");
    c.dwSupport = 0;
}

template <typename Caps>
MMRESULT CopyCaps(const Caps& c, DWORD_PTR p1, DWORD_PTR p2) {
    if (!p1 || !p2) return MMSYSERR_INVALPARAM;
    size_t n = (size_t)p2 < sizeof c ? (size_t)p2 : sizeof c;
    std::memcpy(reinterpret_cast<void*>(p1), &c, n);
    return MMSYSERR_NOERROR;
}

// Messages that both modMessage and midMessage answer the same way.
bool CommonMessage(UINT msg, DWORD* result) {
    switch (msg) {
        case DRVM_INIT:
        case DRVM_EXIT:
        case DRVM_ENABLE:
        case DRVM_DISABLE:
            *result = MMSYSERR_NOERROR;
            return true;
        default:
            return false;
    }
}

// ---------------------------------------------------------------------------
// Reader side (input "Leia")
// ---------------------------------------------------------------------------

DWORD TsOf(const Instance* in, LONG64 qpc) {
    const LONG64 now = NowQpc();
    if (qpc < in->startQpc || qpc > now || in->startQpc < 0) return 0;
    const LONG64 d = qpc - in->startQpc;
    const LONG64 f = in->shared->qpcFreq;
    return static_cast<DWORD>((static_cast<ULONGLONG>(d / f) * 1000u) +
        static_cast<ULONGLONG>((d % f) * 1000 / f));
}

void CompleteIn(Instance* in, MIDIHDR* h, UINT msg, DWORD ts) {
    h->dwFlags = (h->dwFlags & ~MHDR_INQUEUE) | MHDR_DONE;
    Notify(in, msg, (DWORD_PTR)h, ts);
}

// Takes the front buffer if it holds data. Call with in->cs held.
MIDIHDR* TakeFilled(Instance* in) {
    if (in->queue.empty()) return nullptr;
    MIDIHDR* h = in->queue.front();
    if (h->dwBytesRecorded == 0) return nullptr;
    in->queue.pop_front();
    return h;
}

void InOverrun(Instance* in, LONG64 newCursor) {
    in->cursor = newCursor;
    EnterCriticalSection(&in->cs);
    MIDIHDR* h = in->sxOpen ? TakeFilled(in) : nullptr;
    DWORD ts = in->curTs;
    in->sxOpen = false;
    LeaveCriticalSection(&in->cs);
    if (h && !in->closing) CompleteIn(in, h, MIM_LONGERROR, ts);
}

void InSysex(Instance* in, const RingSlot& r) {
    EnterCriticalSection(&in->cs);
    if (!in->started || r.qpc < in->startQpc) {
        in->sxOpen = false;
        LeaveCriticalSection(&in->cs);
        return;
    }
    const DWORD ts = TsOf(in, r.qpc);
    MIDIHDR* broken = nullptr;
    DWORD brokenTs = 0;
    if (r.flags & kFlagStart) {
        if (in->sxOpen) {  // a new SysEx before the old one ended
            broken = TakeFilled(in);
            brokenTs = in->curTs;
        }
        in->sxOpen = true;
        in->sxWriter = r.writer;
        in->sxLost = false;
    } else if (!in->sxOpen || in->sxWriter != r.writer) {
        LeaveCriticalSection(&in->cs);
        return;  // a piece of a SysEx we did not see start
    }
    LeaveCriticalSection(&in->cs);
    if (broken) CompleteIn(in, broken, MIM_LONGERROR, brokenTs);

    const uint32_t len = r.len <= kSlotData ? r.len : kSlotData;
    uint32_t pos = 0;
    for (;;) {
        MIDIHDR* done = nullptr;
        UINT doneMsg = MIM_LONGDATA;
        DWORD doneTs = 0;
        bool finished = false;
        EnterCriticalSection(&in->cs);
        if (!in->started) {
            in->sxOpen = false;
            LeaveCriticalSection(&in->cs);
            return;
        }
        if (pos < len) {
            if (in->queue.empty()) {
                in->sxLost = true;  // no buffer: these bytes are lost
                pos = len;
            } else {
                MIDIHDR* h = in->queue.front();
                if (h->dwBytesRecorded == 0) in->curTs = ts;
                DWORD room = h->dwBufferLength - h->dwBytesRecorded;
                DWORD n = len - pos < room ? len - pos : room;
                std::memcpy(h->lpData + h->dwBytesRecorded, r.data + pos, n);
                h->dwBytesRecorded += n;
                pos += n;
                if (h->dwBytesRecorded >= h->dwBufferLength) {
                    in->queue.pop_front();
                    done = h;
                    doneTs = in->curTs;
                }
            }
        }
        if (!done && pos >= len) {
            if (r.flags & kFlagEnd) {
                done = TakeFilled(in);
                doneTs = in->curTs;
                if (in->sxLost) doneMsg = MIM_LONGERROR;
                in->sxOpen = false;
            }
            finished = true;
        }
        LeaveCriticalSection(&in->cs);
        if (done && !in->closing) CompleteIn(in, done, doneMsg, doneTs);
        if (finished) return;
    }
}

void InDeliver(Instance* in, const RingSlot& r) {
    if (r.kind == kKindShort) {
        EnterCriticalSection(&in->cs);
        const bool ok = in->started && r.qpc >= in->startQpc;
        const DWORD ts = ok ? TsOf(in, r.qpc) : 0;
        LeaveCriticalSection(&in->cs);
        if (!ok || in->closing) return;
        DWORD packed = 0;
        const uint32_t n = r.len < 3 ? r.len : 3;
        for (uint32_t i = 0; i < n; ++i) packed |= (DWORD)r.data[i] << (8 * i);
        Notify(in, MIM_DATA, packed, ts);
    } else if (r.kind == kKindSysex) {
        InSysex(in, r);
    }
}

bool ReadSlot(Shared* sh, LONG64 c, RingSlot& out) {
    RingSlot* s = &sh->slots[(uint64_t)c % kSlotCount];
    const LONG64 s1 = Load64(&s->seq);
    if (s1 != c + 1) return false;
    MemoryBarrier();
    std::memcpy(&out, (const void*)s, sizeof out);
    MemoryBarrier();
    return Load64(&s->seq) == s1;
}

void Drain(Instance* in) {
    Shared* sh = in->shared;
    while (!in->closing) {
        const LONG64 ws = Load64(&sh->hdr->writeSeq);
        const LONG64 c = in->cursor;
        if (ws < 0 || ws >= kBusy - 4096 || c < 0 || c >= ws) return;
        if (ws - c > (LONG64)kSlotCount) {
            InOverrun(in, ws);
            continue;
        }
        RingSlot rec;
        if (!ReadSlot(sh, c, rec)) {
            InOverrun(in, Load64(&sh->hdr->writeSeq));
            continue;
        }
        in->cursor = c + 1;
        InDeliver(in, rec);
    }
}

DWORD WINAPI ReaderThread(LPVOID param) {
    Instance* in = static_cast<Instance*>(param);
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&ReaderThread), &self);
    HANDLE waits[2] = {in->stopEvent, in->dataEvent};
    for (;;) {
        DWORD w = WaitForMultipleObjects(2, waits, FALSE, kReaderPollMs);
        if (w == WAIT_OBJECT_0 || in->closing) break;
        Drain(in);
    }
    Release(in);
    // The module reference taken in InOpen keeps the DLL loaded until here.
    FreeLibraryAndExitThread(self, 0);
}

bool RegisterReader(Instance* in) {
    RingHeader* h = in->shared->hdr;
    for (int pass = 0; pass < 2; ++pass) {
        for (uint32_t i = 0; i < kMaxReaders; ++i) {
            if (InterlockedCompareExchange64(&h->readers[i], in->readerTag, 0) == 0) {
                in->readerSlot = (int)i;
                return true;
            }
        }
        if (pass == 0) {  // table full: free entries of processes that have ended
            const DWORD me = GetCurrentProcessId();
            for (uint32_t i = 0; i < kMaxReaders; ++i) {
                const LONG64 tag = Load64(&h->readers[i]);
                const DWORD pid = (DWORD)((uint64_t)tag >> 32);
                if (tag == 0 || pid == me) continue;
                bool dead = false;
                HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
                if (!p) {
                    dead = GetLastError() == ERROR_INVALID_PARAMETER;
                } else {
                    DWORD code = 0;
                    dead = GetExitCodeProcess(p, &code) && code != STILL_ACTIVE;
                    CloseHandle(p);
                }
                if (dead) InterlockedCompareExchange64(&h->readers[i], 0, tag);
            }
        }
    }
    return false;
}

MMRESULT InOpen(DWORD_PTR user, DWORD_PTR p1, DWORD_PTR p2) {
    Instance* in = nullptr;
    try {
        in = new Instance();
    } catch (...) {
        return MMSYSERR_NOMEM;
    }
    in->type = kTypeIn;
    InitializeCriticalSection(&in->cs);
    in->csReady = true;
    MMRESULT err = MMSYSERR_NOERROR;
    if (!ReadOpenArgs(user, p1, p2, in, &err)) {
        DestroyInstance(in);
        return err;
    }
    in->shared = AcquireShared();
    if (!in->shared) {
        DestroyInstance(in);
        return MMSYSERR_ERROR;
    }
    const uint32_t unique = (uint32_t)InterlockedIncrement(&g_uniqueCounter);
    in->readerTag = (LONG64)(((uint64_t)GetCurrentProcessId() << 32) | (unique ? unique : 1));
    wchar_t suffix[40];
    wchar_t name[160];
    swprintf_s(suffix, 40, L"R.%016llX", (unsigned long long)in->readerTag);
    MakeName(name, 160, suffix);
    in->dataEvent = CreateReaderEvent(name);
    in->stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!in->dataEvent || !in->stopEvent) {
        DestroyInstance(in);
        return MMSYSERR_NOMEM;
    }
    if (!RegisterReader(in)) {
        DestroyInstance(in);
        return MMSYSERR_ALLOCATED;
    }
    in->cursor = Load64(&in->shared->hdr->writeSeq);

    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&ReaderThread), &self)) {
        DestroyInstance(in);
        return MMSYSERR_ERROR;
    }
    AddRef(in);  // the reader thread's reference
    in->thread = CreateThread(nullptr, 0, ReaderThread, in, 0, &in->threadId);
    if (!in->thread) {
        FreeLibrary(self);
        InterlockedDecrement(&in->refs);
        DestroyInstance(in);
        return MMSYSERR_NOMEM;
    }
    AddToList(in);
    *reinterpret_cast<DWORD_PTR*>(user) = (DWORD_PTR)in;
    Notify(in, MIM_OPEN, 0, 0);
    return MMSYSERR_NOERROR;
}

MMRESULT InClose(Instance* in) {
    EnterCriticalSection(&in->cs);
    const bool busy = !in->queue.empty();
    LeaveCriticalSection(&in->cs);
    if (busy) return MIDIERR_STILLPLAYING;
    if (!RemoveFromList(in)) return MMSYSERR_INVALHANDLE;
    InterlockedExchange(&in->closing, 1);
    SetEvent(in->stopEvent);
    if (in->thread && GetCurrentThreadId() != in->threadId) WaitForSingleObject(in->thread, kCloseWaitMs);
    UnregisterReader(in);
    Notify(in, MIM_CLOSE, 0, 0);
    Release(in);  // the list's reference
    return MMSYSERR_NOERROR;
}

MMRESULT InAddBuffer(Instance* in, MIDIHDR* h, DWORD_PTR size) {
    if (!h || size < offsetof(MIDIHDR, dwOffset)) return MMSYSERR_INVALPARAM;
    if (!(h->dwFlags & MHDR_PREPARED)) return MIDIERR_UNPREPARED;
    if (h->dwFlags & MHDR_INQUEUE) return MIDIERR_STILLPLAYING;
    if (!h->lpData || h->dwBufferLength == 0) return MMSYSERR_INVALPARAM;
    MMRESULT r = MMSYSERR_NOERROR;
    EnterCriticalSection(&in->cs);
    try {
        in->queue.push_back(h);
        h->dwBytesRecorded = 0;
        h->dwFlags = (h->dwFlags | MHDR_INQUEUE) & ~MHDR_DONE;
    } catch (...) {
        r = MMSYSERR_NOMEM;
    }
    LeaveCriticalSection(&in->cs);
    return r;
}

MMRESULT InStart(Instance* in) {
    EnterCriticalSection(&in->cs);
    if (!in->started) {
        in->started = true;
        in->startQpc = NowQpc();
        in->sxOpen = false;
    }
    LeaveCriticalSection(&in->cs);
    return MMSYSERR_NOERROR;
}

MMRESULT InStop(Instance* in) {
    EnterCriticalSection(&in->cs);
    MIDIHDR* h = nullptr;
    const DWORD ts = in->curTs;
    if (in->started) {
        in->started = false;
        in->sxOpen = false;
        h = TakeFilled(in);
    }
    LeaveCriticalSection(&in->cs);
    if (h) CompleteIn(in, h, MIM_LONGDATA, ts);
    return MMSYSERR_NOERROR;
}

MMRESULT InReset(Instance* in) {
    std::deque<MIDIHDR*> taken;
    EnterCriticalSection(&in->cs);
    in->started = false;
    in->sxOpen = false;
    taken.swap(in->queue);
    const DWORD ts = in->curTs;
    LeaveCriticalSection(&in->cs);
    for (MIDIHDR* h : taken) CompleteIn(in, h, MIM_LONGDATA, ts);
    return MMSYSERR_NOERROR;
}

}  // namespace

// ---------------------------------------------------------------------------
// Exports
// ---------------------------------------------------------------------------

extern "C" LRESULT CALLBACK DriverProc(DWORD_PTR driverId, HDRVR drv, UINT msg, LPARAM p1, LPARAM p2) {
    switch (msg) {
        case DRV_LOAD:
        case DRV_FREE:
        case DRV_OPEN:
        case DRV_CLOSE:
        case DRV_ENABLE:
        case DRV_DISABLE:
            return 1;
        case DRV_QUERYCONFIGURE:
            return 0;
        case DRV_CONFIGURE:
        case DRV_INSTALL:
        case DRV_REMOVE:
            return DRVCNF_OK;
        default:
            return DefDriverProc(driverId, drv, msg, p1, p2);
    }
}

extern "C" DWORD APIENTRY modMessage(UINT deviceId, UINT msg, DWORD_PTR user, DWORD_PTR p1, DWORD_PTR p2) {
    DWORD common = 0;
    if (CommonMessage(msg, &common)) return common;
    if (msg == MODM_GETNUMDEVS) return 1;

    switch (msg) {
        case MODM_GETDEVCAPS:
        case MODM_OPEN:
        case MODM_CLOSE:
        case MODM_DATA:
        case MODM_LONGDATA:
        case MODM_RESET:
            break;
        default:
            return MMSYSERR_NOTSUPPORTED;  // prepare, volume, patch cache, streams, queries
    }
    if (deviceId != 0) return MMSYSERR_BADDEVICEID;

    if (msg == MODM_GETDEVCAPS) {
        MIDIOUTCAPS2W caps;
        FillOutCaps(caps);
        return CopyCaps(caps, p1, p2);
    }
    if (msg == MODM_OPEN) return OutOpen(user, p1, p2);

    Instance* in = FindInstance(user, kTypeOut);
    if (!in) return MMSYSERR_INVALHANDLE;
    MMRESULT r = MMSYSERR_NOTSUPPORTED;
    switch (msg) {
        case MODM_CLOSE: r = OutClose(in); break;
        case MODM_DATA: r = OutShort(in, (DWORD)p1); break;
        case MODM_LONGDATA: r = OutLong(in, reinterpret_cast<MIDIHDR*>(p1), p2); break;
        case MODM_RESET: r = OutReset(in); break;
        default: break;
    }
    Release(in);
    return r;
}

extern "C" DWORD APIENTRY midMessage(UINT deviceId, UINT msg, DWORD_PTR user, DWORD_PTR p1, DWORD_PTR p2) {
    DWORD common = 0;
    if (CommonMessage(msg, &common)) return common;
    if (msg == MIDM_GETNUMDEVS) return 1;

    switch (msg) {
        case MIDM_GETDEVCAPS:
        case MIDM_OPEN:
        case MIDM_CLOSE:
        case MIDM_ADDBUFFER:
        case MIDM_START:
        case MIDM_STOP:
        case MIDM_RESET:
            break;
        default:
            return MMSYSERR_NOTSUPPORTED;  // prepare, unprepare, queries
    }
    if (deviceId != 0) return MMSYSERR_BADDEVICEID;

    if (msg == MIDM_GETDEVCAPS) {
        MIDIINCAPS2W caps;
        FillInCaps(caps);
        return CopyCaps(caps, p1, p2);
    }
    if (msg == MIDM_OPEN) return InOpen(user, p1, p2);

    Instance* in = FindInstance(user, kTypeIn);
    if (!in) return MMSYSERR_INVALHANDLE;
    MMRESULT r = MMSYSERR_NOTSUPPORTED;
    switch (msg) {
        case MIDM_CLOSE: r = InClose(in); break;
        case MIDM_ADDBUFFER: r = InAddBuffer(in, reinterpret_cast<MIDIHDR*>(p1), p2); break;
        case MIDM_START: r = InStart(in); break;
        case MIDM_STOP: r = InStop(in); break;
        case MIDM_RESET: r = InReset(in); break;
        default: break;
    }
    Release(in);
    return r;
}

// Test hook: change the object-name prefix (default "LeiaMidi.v1") so a test
// run never shares a ring with a real install. Works only while no port is
// open in this process. Returns 1 on success, 0 otherwise.
#ifdef LEIA_TEST_BUILD
extern "C" int WINAPI LeiaTestSetNamespace(const wchar_t* ns) {
    if (!ns) return 0;
    size_t n = wcslen(ns);
    if (n == 0 || n >= 48) return 0;
    for (size_t i = 0; i < n; ++i) {
        wchar_t c = ns[i];
        bool ok = (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') ||
                  c == L'.' || c == L'_' || c == L'-';
        if (!ok) return 0;
    }
    int result = 0;
    AcquireSRWLockExclusive(&g_sharedLock);
    if (!g_shared) {
        wcscpy_s(g_ns, 64, ns);
        result = 1;
    }
    ReleaseSRWLockExclusive(&g_sharedLock);
    return result;
}

#endif

// Nothing happens at load: every resource is made on the first open and freed
// on the last close. DisableThreadLibraryCalls is not used because the static
// C runtime (/MT) needs thread notifications.
BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
