// Experimental device-owned WinMM registration. NOT a production installer.
// Default build cannot mutate the machine: enablement requires a separate,
// reviewed VM build and explicit approval. No Drivers32 values are written.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <setupapi.h>
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <string>
#pragma comment(lib,"setupapi.lib")
#pragma comment(lib,"advapi32.lib")

int LeiaRegistrationPreflight();
namespace {
constexpr GUID mediaClass={0x4d36e96c,0xe325,0x11ce,{0xbf,0xc1,0x08,0x00,0x2b,0xe1,0x03,0x18}};
constexpr wchar_t instanceId[]=L"ROOT\\LEIAMIDIEXPERIMENT\\0000";
constexpr wchar_t hardwareId[]=L"ROOT\\LEIAMIDIEXPERIMENT\0";
constexpr wchar_t description[]=L"Leia MIDI (VM experiment)";
constexpr wchar_t basename[]=L"leia-midi-vm.drv";
constexpr wchar_t ownerMarker[]=L"LeiaMIDI.Experimental.1";
#ifdef LEIA_APPROVED_VM_BUILD
constexpr bool allowMutation=true;
#else
constexpr bool allowMutation=false;
#endif

struct Devices {
    HDEVINFO h=INVALID_HANDLE_VALUE;
    ~Devices(){if(h!=INVALID_HANDLE_VALUE) SetupDiDestroyDeviceInfoList(h);}
};
struct Key {
    HKEY h=nullptr;
    ~Key(){if(h && h!=INVALID_HANDLE_VALUE) RegCloseKey(h);}
};
bool fail(const wchar_t* step,DWORD e=GetLastError()){
    std::wprintf(L"FAIL: %ls (0x%08lX)\n",step,e);
    return false;
}
bool elevated(){
    HANDLE tok=nullptr;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&tok)) return false;
    TOKEN_ELEVATION elevation={}; DWORD size=0;
    const BOOL ok=GetTokenInformation(tok,TokenElevation,&elevation,sizeof elevation,&size);
    CloseHandle(tok);
    return ok && elevation.TokenIsElevated;
}
bool nativeX64(){
    SYSTEM_INFO info={}; GetNativeSystemInfo(&info);
    return sizeof(void*)==8 && info.wProcessorArchitecture==PROCESSOR_ARCHITECTURE_AMD64;
}
bool exactIdentity(HDEVINFO ds, SP_DEVINFO_DATA& d){
    if(!IsEqualGUID(d.ClassGuid,mediaClass)) return false;
    wchar_t id[512]={};
    if(!SetupDiGetDeviceInstanceIdW(ds,&d,id,512,nullptr) || _wcsicmp(id,instanceId)) return false;
    wchar_t hw[512]={}; DWORD type=0,bytes=0;
    if(!SetupDiGetDeviceRegistryPropertyW(ds,&d,SPDRP_HARDWAREID,&type,
        reinterpret_cast<BYTE*>(hw),sizeof hw,&bytes) || type!=REG_MULTI_SZ ||
        bytes!=sizeof hardwareId) return false;
    return std::memcmp(hw,hardwareId,sizeof hardwareId)==0;
}
bool exactOwner(HDEVINFO ds,SP_DEVINFO_DATA& d){
    if(!exactIdentity(ds,d)) return false;
    Key k;
    k.h=SetupDiOpenDevRegKey(ds,&d,DICS_FLAG_GLOBAL,0,DIREG_DRV,KEY_QUERY_VALUE);
    if(k.h==INVALID_HANDLE_VALUE) return false;
    wchar_t marker[128]={};DWORD type=0,bytes=sizeof marker;
    if(RegQueryValueExW(k.h,L"LeiaExperimentalOwner",nullptr,&type,
        reinterpret_cast<BYTE*>(marker),&bytes)!=ERROR_SUCCESS || type!=REG_SZ ||
        bytes!=sizeof ownerMarker) return false;
    return std::memcmp(marker,ownerMarker,sizeof ownerMarker)==0;
}
bool stagedFilesPresent(){
    wchar_t a[MAX_PATH]={},b[MAX_PATH]={};
    const UINT n=GetSystemDirectoryW(a,MAX_PATH),m=GetSystemWow64DirectoryW(b,MAX_PATH);
    if(!n||!m||n>=MAX_PATH||m>=MAX_PATH) return false;
    for(const auto& dir:{std::wstring(a),std::wstring(b)}){
        const auto path=dir+L"\\"+basename;
        const DWORD attrs=GetFileAttributesW(path.c_str());
        if(attrs==INVALID_FILE_ATTRIBUTES || (attrs&FILE_ATTRIBUTE_DIRECTORY)) return false;
    }
    return true;
}
bool putString(HKEY key,const wchar_t* name,const wchar_t* value){
    const DWORD bytes=static_cast<DWORD>((std::wcslen(value)+1)*sizeof(wchar_t));
    const LSTATUS rc=RegSetValueExW(key,name,0,REG_SZ,reinterpret_cast<const BYTE*>(value),bytes);
    return rc==ERROR_SUCCESS || fail(name,static_cast<DWORD>(rc));
}
bool childKey(HKEY parent,const wchar_t* path,Key& out){
    const LSTATUS rc=RegCreateKeyExW(parent,path,0,nullptr,0,KEY_READ|KEY_WRITE,nullptr,&out.h,nullptr);
    return rc==ERROR_SUCCESS || fail(path,static_cast<DWORD>(rc));
}
bool writeDeviceConfiguration(HDEVINFO ds,SP_DEVINFO_DATA& d){
    Key software;
    software.h=SetupDiCreateDevRegKeyW(ds,&d,DICS_FLAG_GLOBAL,0,DIREG_DRV,nullptr,nullptr);
    if(software.h==INVALID_HANDLE_VALUE) return fail(L"create device software key");
    if(!putString(software.h,L"LeiaExperimentalOwner",ownerMarker)) return false;
    Key drivers;
    if(!childKey(software.h,L"Drivers",drivers)||!putString(drivers.h,L"SubClasses",L"midi")) return false;
    Key midi;
    if(!childKey(drivers.h,L"midi\\leia-midi-vm.drv",midi)) return false;
    // Alias intentionally omitted. Windows owns enumeration and alias assignment.
    return putString(midi.h,L"Driver",basename) && putString(midi.h,L"Description",description);
}
bool removeFreshDevice(HDEVINFO ds,SP_DEVINFO_DATA& d){
    if(!exactIdentity(ds,d)) return fail(L"identity changed; removal refused",ERROR_INVALID_DATA);
    SP_REMOVEDEVICE_PARAMS params={};
    params.ClassInstallHeader.cbSize=sizeof(SP_CLASSINSTALL_HEADER);
    params.ClassInstallHeader.InstallFunction=DIF_REMOVE;
    params.Scope=DI_REMOVEDEVICE_GLOBAL;
    if(!SetupDiSetClassInstallParamsW(ds,&d,&params.ClassInstallHeader,sizeof params))
        return fail(L"set rollback removal parameters");
    if(!SetupDiCallClassInstaller(DIF_REMOVE,ds,&d)) return fail(L"rollback removal");
    SP_DEVINSTALL_PARAMS_W install={}; install.cbSize=sizeof install;
    if(SetupDiGetDeviceInstallParamsW(ds,&d,&install) &&
        (install.Flags&(DI_NEEDREBOOT|DI_NEEDRESTART)))
        std::wprintf(L"Rollback requires a separately approved restart.\n");
    return true;
}
int statusOrRemove(bool remove){
    if(remove && (!nativeX64()||!elevated())){
        std::wprintf(L"BLOCKED: requires elevated native x64 VM.\n");return 6;
    }
    Devices ds;
    ds.h=SetupDiCreateDeviceInfoList(&mediaClass,nullptr);
    if(ds.h==INVALID_HANDLE_VALUE){fail(L"create device info list");return 7;}
    SP_DEVINFO_DATA d={};d.cbSize=sizeof d;
    if(!SetupDiOpenDeviceInfoW(ds.h,instanceId,nullptr,0,&d)){
        const DWORD e=GetLastError();
        if(e==ERROR_NO_SUCH_DEVINST||e==ERROR_NOT_FOUND){
            std::wprintf(L"Experimental device absent.\n");return 4;
        }
        fail(L"open experimental device",e);return 7;
    }
    if(!exactOwner(ds.h,d)){
        std::wprintf(L"BLOCKED: instance exists, ownership not established. No removal.\n");return 8;
    }
    if(!remove){std::wprintf(L"Owned experimental device exists.\n");return 0;}
    if(!removeFreshDevice(ds.h,d)) return 7;
    std::wprintf(L"Owned experimental device removal requested; verify absence and registry enumeration separately.\n");
    return 0;
}
int registerVM(){
    if(!nativeX64()||!elevated()) {std::wprintf(L"BLOCKED: requires elevated native x64 VM.\n");return 6;}
    const int preflight=LeiaRegistrationPreflight();
    if(preflight) return preflight;
    if(!stagedFilesPresent()){
        std::wprintf(L"BLOCKED: both approved same-basename VM driver files must be staged first.\n");return 6;
    }
    Devices ds;
    ds.h=SetupDiCreateDeviceInfoList(&mediaClass,nullptr);
    if(ds.h==INVALID_HANDLE_VALUE){fail(L"create device info list");return 7;}
    SP_DEVINFO_DATA d={}; d.cbSize=sizeof d;
    if(SetupDiOpenDeviceInfoW(ds.h,instanceId,nullptr,0,&d)){
        std::wprintf(L"BLOCKED: experimental instance already exists; no changes.\n");return 6;
    }
    const DWORD notFound=GetLastError();
    if(notFound!=ERROR_NO_SUCH_DEVINST && notFound!=ERROR_NOT_FOUND){
        fail(L"check existing instance",notFound);return 7;
    }
    d={};d.cbSize=sizeof d;
    if(!SetupDiCreateDeviceInfoW(ds.h,instanceId,&mediaClass,description,nullptr,0,&d)){
        fail(L"create device info element");return 7;
    }
    if(!SetupDiSetDeviceRegistryPropertyW(ds.h,&d,SPDRP_HARDWAREID,
        reinterpret_cast<const BYTE*>(hardwareId),sizeof hardwareId) ||
       !SetupDiSetDeviceRegistryPropertyW(ds.h,&d,SPDRP_FRIENDLYNAME,
        reinterpret_cast<const BYTE*>(description),sizeof description)){
        fail(L"set experimental device properties");return 7;
    }
    if(!SetupDiCallClassInstaller(DIF_REGISTERDEVICE,ds.h,&d)){
        fail(L"register experimental device");return 7;
    }
    if(!writeDeviceConfiguration(ds.h,d)){
        const bool rolledBack=removeFreshDevice(ds.h,d);
        std::wprintf(L"Device configuration failed; rollback=%ls\n",rolledBack?L"requested":L"FAILED; inspect exact instance");
        return 7;
    }
    std::wprintf(L"Experimental device registered; enumeration NOT yet verified. No service restart requested.\n");
    return 0;
}
}
int wmain(int argc,wchar_t** argv){
    if(argc==2 && std::wcscmp(argv[1],L"--describe")==0){
        std::wprintf(L"Experimental device: %ls\nDLL basename: %ls\n",instanceId,basename);
        std::wprintf(L"Only device-owned software key; no direct Drivers32 writes.\nMutation enabled: %ls\n",
            allowMutation?L"YES":L"NO");
        return 0;
    }
    if(argc==2 && std::wcscmp(argv[1],L"--plan")==0) return LeiaRegistrationPreflight();
    if(argc==2 && std::wcscmp(argv[1],L"--status")==0) return statusOrRemove(false);
    if(argc==2 && std::wcscmp(argv[1],L"--remove-vm")==0){
        if(!allowMutation){std::wprintf(L"BLOCKED: mutation disabled in this build.\n");return 6;}
        return statusOrRemove(true);
    }
    if(argc==2 && std::wcscmp(argv[1],L"--register-vm")==0){
        if(!allowMutation){std::wprintf(L"BLOCKED: mutation disabled in this build.\n");return 6;}
        return registerVM();
    }
    std::wprintf(L"Usage: leia_vm_registration --describe | --plan | --status\n");
    return 2;
}
