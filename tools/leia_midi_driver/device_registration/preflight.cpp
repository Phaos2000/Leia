// Leia legacy MIDI registration preflight. Read-only by construction.
// No calls to register/remove devices, write registry values, or load drivers.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <array>
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

#pragma comment(lib,"setupapi.lib")
#pragma comment(lib,"cfgmgr32.lib")
#pragma comment(lib,"advapi32.lib")

namespace {
constexpr GUID mediaClass = {0x4d36e96c,0xe325,0x11ce,{0xbf,0xc1,0x08,0x00,0x2b,0xe1,0x03,0x18}};
constexpr wchar_t drivers32[] = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Drivers32";

struct Key {
    HKEY h = nullptr;
    ~Key() { if (h && h != INVALID_HANDLE_VALUE) RegCloseKey(h); }
    Key() = default;
    Key(const Key&) = delete;
    Key& operator=(const Key&) = delete;
};
struct Devices {
    HDEVINFO h = INVALID_HANDLE_VALUE;
    ~Devices() { if (h != INVALID_HANDLE_VALUE) SetupDiDestroyDeviceInfoList(h); }
};
enum class Value { Missing, Present, Error };
Value readString(HKEY h, const wchar_t* name, std::wstring& value) {
    DWORD bytes = 0, type = 0;
    LSTATUS rc = RegQueryValueExW(h,name,nullptr,&type,nullptr,&bytes);
    if (rc == ERROR_FILE_NOT_FOUND) return Value::Missing;
    if (rc != ERROR_SUCCESS || type != REG_SZ || bytes < sizeof(wchar_t) ||
        bytes > 65536 || bytes % sizeof(wchar_t)) return Value::Error;
    std::vector<wchar_t> buf(bytes / sizeof(wchar_t) + 1,0);
    rc = RegQueryValueExW(h,name,nullptr,&type,reinterpret_cast<BYTE*>(buf.data()),&bytes);
    if (rc != ERROR_SUCCESS || type != REG_SZ) return Value::Error;
    value.assign(buf.data());
    return Value::Present;
}
std::wstring slotName(unsigned i) {
    return i == 0 ? L"midi" : L"midi" + std::to_wstring(i);
}
using Slots = std::array<Value,10>;
using OwnerMask = std::array<bool,10>;
using Names = std::array<std::wstring,10>;
bool capacity(const Slots& a, const Slots& b, const OwnerMask& owned) {
    bool available=false;
    for (unsigned i=0;i<a.size();++i) {
        if (a[i]==Value::Error || b[i]==Value::Error) return false;
        if (i && !owned[i] && a[i]==Value::Missing && b[i]==Value::Missing) available=true;
    }
    return available;
}
bool residual(unsigned slot,const Slots& a,const Slots& b,const Names& an,const Names& bn,const OwnerMask& owned){
    return slot>0 && slot<a.size() && !owned[slot] && a[slot]==Value::Present &&
        b[slot]==Value::Present && _wcsicmp(an[slot].c_str(),L"wdmaud.drv")==0 &&
        _wcsicmp(bn[slot].c_str(),L"wdmaud.drv")==0;
}
bool slots(REGSAM view, const wchar_t* label, Slots& s,Names& names) {
    Key k;
    LSTATUS rc=RegOpenKeyExW(HKEY_LOCAL_MACHINE,drivers32,0,KEY_QUERY_VALUE|view,&k.h);
    if (rc!=ERROR_SUCCESS) {
        std::wprintf(L"%ls: error opening Drivers32: %ld\n",label,rc);
        s.fill(Value::Error); return false;
    }
    std::wprintf(L"[%ls]\n",label);
    bool ok=true;
    for (unsigned i=0;i<s.size();++i) {
        const auto name=slotName(i);
        std::wstring v;
        s[i]=readString(k.h,name.c_str(),v);
        names[i]=v;
        if (s[i]==Value::Error) ok=false;
        std::wprintf(L"  %ls = %ls\n",name.c_str(),s[i]==Value::Present?v.c_str():
            s[i]==Value::Missing?L"(free)":L"(unreadable)");
    }
    return ok;
}
std::wstring prop(HDEVINFO set, SP_DEVINFO_DATA& d, DWORD id) {
    wchar_t buf[512]={};
    DWORD type=0;
    if (!SetupDiGetDeviceRegistryPropertyW(set,&d,id,&type,reinterpret_cast<BYTE*>(buf),
        sizeof buf,nullptr) || type!=REG_SZ) return L"(unknown)";
    buf[511]=0; return buf;
}
bool owners(OwnerMask& owned) {
    Devices ds;
    ds.h=SetupDiGetClassDevsW(&mediaClass,nullptr,nullptr,0);
    if (ds.h==INVALID_HANDLE_VALUE) return false;
    std::wprintf(L"[MEDIA device-owned aliases; present and historical devices]\n");
    unsigned found=0, denied=0;
    for (DWORD i=0;;++i) {
        SP_DEVINFO_DATA d={}; d.cbSize=sizeof d;
        if (!SetupDiEnumDeviceInfo(ds.h,i,&d)) {
            if (GetLastError()!=ERROR_NO_MORE_ITEMS) return false;
            break;
        }
        Key software;
        software.h=SetupDiOpenDevRegKey(ds.h,&d,DICS_FLAG_GLOBAL,0,DIREG_DRV,KEY_READ);
        if (software.h==INVALID_HANDLE_VALUE) {
            const DWORD e=GetLastError();
            if (e!=ERROR_KEY_DOES_NOT_EXIST && e!=ERROR_FILE_NOT_FOUND && e!=ERROR_PATH_NOT_FOUND) ++denied;
            continue;
        }
        Key midi;
        const LSTATUS midiRc=RegOpenKeyExW(software.h,L"Drivers\\midi",0,KEY_READ,&midi.h);
        if (midiRc==ERROR_FILE_NOT_FOUND || midiRc==ERROR_PATH_NOT_FOUND) continue;
        if (midiRc!=ERROR_SUCCESS) {++denied;continue;}
        for (DWORD j=0;;++j) {
            wchar_t name[256]={}; DWORD n=256;
            LSTATUS rc=RegEnumKeyExW(midi.h,j,name,&n,nullptr,nullptr,nullptr,nullptr);
            if (rc==ERROR_NO_MORE_ITEMS) break;
            if (rc!=ERROR_SUCCESS) return false;
            Key driver;
            if (RegOpenKeyExW(midi.h,name,0,KEY_QUERY_VALUE,&driver.h)!=ERROR_SUCCESS) {++denied;continue;}
            std::wstring alias;
            const Value ar=readString(driver.h,L"Alias",alias);
            if (ar==Value::Error) {++denied;continue;}
            if (ar==Value::Missing || alias.empty()) continue;
            for (unsigned slot=0;slot<owned.size();++slot)
                if (_wcsicmp(alias.c_str(),slotName(slot).c_str())==0) owned[slot]=true;
            ULONG status=0, problem=0;
            CONFIGRET cr=CM_Get_DevNode_Status(&status,&problem,d.DevInst,0);
            std::wprintf(L"  %ls | %ls | %ls | status=%ls\n",alias.c_str(),name,
                prop(ds.h,d,SPDRP_DEVICEDESC).c_str(),cr==CR_SUCCESS?L"available":L"unavailable");
            ++found;
        }
    }
    std::wprintf(L"Owned aliases: %u; inaccessible device keys: %u\n",found,denied);
    return denied==0;
}
bool classOwners(OwnerMask& owned){
    Key root;
    const wchar_t path[]=L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e96c-e325-11ce-bfc1-08002be10318}";
    if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,path,0,KEY_READ,&root.h)!=ERROR_SUCCESS) return false;
    for(DWORD i=0;;++i){
        wchar_t name[256]={};DWORD n=256;
        LSTATUS rc=RegEnumKeyExW(root.h,i,name,&n,nullptr,nullptr,nullptr,nullptr);
        if(rc==ERROR_NO_MORE_ITEMS) break;
        if(rc!=ERROR_SUCCESS) return false;
        if(n!=4 || name[0]<L'0'||name[0]>L'9'||name[1]<L'0'||name[1]>L'9'||
            name[2]<L'0'||name[2]>L'9'||name[3]<L'0'||name[3]>L'9') continue;
        Key midi;
        std::wstring sub=std::wstring(name)+L"\\Drivers\\midi";
        rc=RegOpenKeyExW(root.h,sub.c_str(),0,KEY_READ,&midi.h);
        if(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND) continue;
        if(rc!=ERROR_SUCCESS) return false;
        for(DWORD j=0;;++j){
            wchar_t drv[256]={};DWORD len=256;
            rc=RegEnumKeyExW(midi.h,j,drv,&len,nullptr,nullptr,nullptr,nullptr);
            if(rc==ERROR_NO_MORE_ITEMS) break;
            if(rc!=ERROR_SUCCESS) return false;
            Key k;
            if(RegOpenKeyExW(midi.h,drv,0,KEY_QUERY_VALUE,&k.h)!=ERROR_SUCCESS) return false;
            std::wstring alias;
            const Value state=readString(k.h,L"Alias",alias);
            if(state==Value::Error) return false;
            if(state!=Value::Present) continue;
            for(unsigned slot=0;slot<owned.size();++slot)
                if(_wcsicmp(alias.c_str(),slotName(slot).c_str())==0) owned[slot]=true;
        }
    }
    return true;
}
[[maybe_unused]] int selftest() {
    Slots a,b; a.fill(Value::Present); b=a;
    unsigned checks=0,failed=0;
    auto check=[&](bool result){++checks;if(!result)++failed;};
    OwnerMask owned={};
    check(!capacity(a,b,owned));
    a[9]=Value::Missing; check(!capacity(a,b,owned));
    b[8]=Value::Missing; check(!capacity(a,b,owned));
    b[9]=Value::Missing; check(capacity(a,b,owned));
    owned[9]=true; check(!capacity(a,b,owned));
    owned[9]=false; b[4]=Value::Error; check(!capacity(a,b,owned));
    a.fill(Value::Present); b=a; a[0]=b[0]=Value::Missing; check(!capacity(a,b,owned));
    check(slotName(0)==L"midi"); check(slotName(9)==L"midi9");
    Names an,bn; an.fill(L"wdmaud.drv");bn=an;
    a.fill(Value::Present);b=a;owned.fill(false);
    check(residual(5,a,b,an,bn,owned));
    owned[5]=true;check(!residual(5,a,b,an,bn,owned));
    owned[5]=false;bn[5]=L"custom.drv";check(!residual(5,a,b,an,bn,owned));
    bn[5]=L"WDMAUD.DRV";check(residual(5,a,b,an,bn,owned));
    a[5]=Value::Missing;check(!residual(5,a,b,an,bn,owned));
    check(!residual(0,a,b,an,bn,owned));
    check(!residual(10,a,b,an,bn,owned));
    std::wprintf(L"Preflight self-test: %u checks, %u failed\n",checks,failed);
    return failed?1:0;
}
}
int LeiaRegistrationPreflight() {
    Slots a,b; Names an,bn;
    bool okA=slots(KEY_WOW64_64KEY,L"64-bit",a,an);
    bool okB=slots(KEY_WOW64_32KEY,L"32-bit",b,bn);
    OwnerMask owned={},rawOwners={};
    bool okOwners=owners(owned);
    bool rawOK=classOwners(rawOwners);
    if (!okA || !okB || !okOwners || !rawOK || owned!=rawOwners) {
        std::wprintf(L"BLOCKED: incomplete inventory; no installation attempted.\n"); return 3;
    }
    std::wprintf(L"SetupAPI and raw MEDIA class ownership masks agree.\n");
    for(unsigned i=1;i<a.size();++i)
        if(residual(i,a,b,an,bn,owned))
            std::wprintf(L"Residual candidate %ls: both views wdmaud.drv, no MEDIA owner found. Not a verified free slot.\n",
                slotName(i).c_str());
    if (!capacity(a,b,owned)) {
        std::wprintf(L"BLOCKED: no common unowned legacy alias; never overwrite an owned alias.\n"); return 4;
    }
    std::wprintf(L"Free legacy aliases observed; device-backed installation still unverified.\n");
    return 0;
}

#ifndef LEIA_PREFLIGHT_LIBRARY
int wmain(int argc,wchar_t** argv) {
    if (argc==2 && std::wcscmp(argv[1],L"--self-test")==0) return selftest();
    if (argc!=1) { std::wprintf(L"Usage: leia_preflight [--self-test]\n"); return 2; }
    return LeiaRegistrationPreflight();
}
#endif
