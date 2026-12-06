// Read-only inventory of present Windows Kernel Streaming interfaces.
// Does not open a streaming pin, send MIDI, load a driver or modify device state.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <setupapi.h>
#include <initguid.h>
#include <ks.h>
#include <ksmedia.h>
#include <cstdio>
#include <vector>
#include <string>
#pragma comment(lib,"setupapi.lib")
namespace {
struct Set {
    HDEVINFO h = INVALID_HANDLE_VALUE;
    ~Set(){ if(h!=INVALID_HANDLE_VALUE) SetupDiDestroyDeviceInfoList(h); }
};
struct Category { const GUID* id; const wchar_t* name; };
bool inventory(const Category& category) {
    Set set;
    set.h=SetupDiGetClassDevsW(category.id,nullptr,nullptr,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
    if(set.h==INVALID_HANDLE_VALUE) {
        std::wprintf(L"%ls: enumeration error %lu\n",category.name,GetLastError()); return false;
    }
    std::wprintf(L"[%ls]\n",category.name);
    unsigned count=0,errors=0;
    for(DWORD i=0;;++i){
        SP_DEVICE_INTERFACE_DATA iface={}; iface.cbSize=sizeof iface;
        if(!SetupDiEnumDeviceInterfaces(set.h,nullptr,category.id,i,&iface)){
            if(GetLastError()!=ERROR_NO_MORE_ITEMS) ++errors;
            break;
        }
        DWORD bytes=0;
        if(SetupDiGetDeviceInterfaceDetailW(set.h,&iface,nullptr,0,&bytes,nullptr) ||
           GetLastError()!=ERROR_INSUFFICIENT_BUFFER || bytes<sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W) ||
           bytes>1024*1024){++errors; continue;}
        std::vector<BYTE> buffer(bytes);
        auto* detail=reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buffer.data());
        detail->cbSize=sizeof *detail;
        SP_DEVINFO_DATA device={}; device.cbSize=sizeof device;
        if(!SetupDiGetDeviceInterfaceDetailW(set.h,&iface,detail,bytes,nullptr,&device)){
            ++errors;continue;
        }
        wchar_t instance[4096]={};
        if(!SetupDiGetDeviceInstanceIdW(set.h,&device,instance,static_cast<DWORD>(_countof(instance)),nullptr)){
            ++errors;continue;
        }
        std::wprintf(L"  %ls | %ls\n",instance,detail->DevicePath); ++count;
    }
    std::wprintf(L"Total: %u interfaces; %u errors\n",count,errors);
    return errors==0;
}
}
int wmain(){
    const Category categories[]={
        {&KSCATEGORY_AUDIO,L"AUDIO"},
        {&KSCATEGORY_RENDER,L"RENDER"},
        {&KSCATEGORY_CAPTURE,L"CAPTURE"},
        {&KSCATEGORY_TOPOLOGY,L"TOPOLOGY"}
    };
    bool ok=true;
    for(const auto& c:categories) if(!inventory(c)) ok=false;
    return ok?0:1;
}
