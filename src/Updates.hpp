#pragma once
#include <winhttp.h>
#include "OrynVersion.hpp"
namespace Updates {
using OrynVersion::current;
using OrynVersion::version;
constexpr UINT done=WM_APP+156,timer=954;
constexpr int show=9254;
constexpr DWORD day=86400000;
static DWORD latest=0;
static bool enabled=true,busy=false,failed=false,automatic=false;
static DWORD parse(LPCWSTR path){
    constexpr wchar_t prefix[]=L"https://github.com/bong000/Oryn/releases/tag/v";
    if(wcsncmp(path,prefix,std::size(prefix)-1))return 0;
    path+=std::size(prefix)-1;
    DWORD result=0;
    for(int i=0;i<3;i++){
        DWORD value=0;
        if(*path<L'0'||*path>L'9')return 0;
        do{value=value*10+(*path++-L'0');if(value>999)return 0;}while(*path>=L'0'&&*path<=L'9');
        result=result*1000+value;
        if(i<2&&*path++!=L'.')return 0;
    }
    return *path?0:result;
}
// Ask only for the redirect header. Never follow a server-provided URL.
static DWORD request(){
    // WinHTTP is only resident for the duration of the refresh.
    struct Module {
        HMODULE lib=LoadLibraryExW(L"winhttp.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        ~Module(){if(lib)FreeLibrary(lib);}
    } module;
    if(!module.lib)return 0;
#define ORYN_HTTP(fn) auto fn##Ptr=reinterpret_cast<decltype(&fn)>(GetProcAddress(module.lib,#fn));if(!fn##Ptr)return false
    ORYN_HTTP(WinHttpOpen);ORYN_HTTP(WinHttpCloseHandle);ORYN_HTTP(WinHttpSetTimeouts);
    ORYN_HTTP(WinHttpConnect);ORYN_HTTP(WinHttpOpenRequest);ORYN_HTTP(WinHttpSetOption);
    ORYN_HTTP(WinHttpSendRequest);ORYN_HTTP(WinHttpReceiveResponse);ORYN_HTTP(WinHttpQueryHeaders);

#undef ORYN_HTTP
    struct Http {
        HINTERNET h;decltype(&WinHttpCloseHandle) close;
        ~Http(){if(h)close(h);}
    };
    Http client{WinHttpOpenPtr(L"Oryn",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0),WinHttpCloseHandlePtr};
    if(!client.h||!WinHttpSetTimeoutsPtr(client.h,3500,3500,3500,5000))return 0;
    Http connection{WinHttpConnectPtr(client.h,L"github.com",443,0),WinHttpCloseHandlePtr};
    if(!connection.h)return 0;
    Http req{WinHttpOpenRequestPtr(connection.h,L"HEAD",L"/bong000/Oryn/releases/latest",nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE),WinHttpCloseHandlePtr};
    DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER,status=0,len=sizeof status;
    if(!req.h||!WinHttpSetOptionPtr(req.h,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof policy)||
       !WinHttpSendRequestPtr(req.h,nullptr,0,nullptr,0,0,0)||!WinHttpReceiveResponsePtr(req.h,nullptr)||
       !WinHttpQueryHeadersPtr(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&len,nullptr)||status!=302)return 0;
    wchar_t location[256]{};len=sizeof(location)-sizeof(wchar_t);
    return WinHttpQueryHeadersPtr(req.h,WINHTTP_QUERY_LOCATION,nullptr,location,&len,nullptr)?parse(location):0;
}
static ULONGLONG now(){
    FILETIME f;GetSystemTimeAsFileTime(&f);
    return ((ULONGLONG(f.dwHighDateTime)<<32)|f.dwLowDateTime)/10000;
}
static void schedule(HWND h){
    KillTimer(h,timer);
    if(!enabled||busy)return;
    ULONGLONG last=0,stamp=now();DWORD bytes=sizeof last;
    RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"ReleaseCheck",RRF_RT_REG_QWORD,nullptr,&last,&bytes);
    DWORD delay=stamp>=last&&stamp-last<day?DWORD(day-(stamp-last)):15000;
    SetTimer(h,timer,delay,nullptr);
}
static void start(HWND h){
    DWORD setting=1,n=sizeof setting;
    if(!RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"CheckUpdates",RRF_RT_REG_DWORD,nullptr,&setting,&n))enabled=setting!=0;
    n=sizeof latest;
    RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"LatestRelease",RRF_RT_REG_DWORD,nullptr,&latest,&n);
    schedule(h);
}
static DWORD WINAPI worker(void* p){
    DWORD result=request();PostMessageW((HWND)p,done,result,0);return 0;
}
static void check(HWND h,bool background=false){
    if(busy)return;
    automatic=background;
    KillTimer(h,timer);
    auto stamp=now();
    RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"ReleaseCheck",REG_QWORD,&stamp,sizeof stamp);
    busy=true;failed=false;
    HANDLE t=CreateThread(nullptr,0,worker,h,0,nullptr);
    if(t)CloseHandle(t);else PostMessageW(h,done,0,0);
}
static void notifyRelease(DWORD value,decltype(&Shell_NotifyIconW) send=Shell_NotifyIconW){
    if(!enabled||!automatic||value<=current)return;
    DWORD seen=0,bytes=sizeof seen;
    RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"NotifiedRelease",RRF_RT_REG_DWORD,nullptr,&seen,&bytes);
    if(value<=seen)return;
    NOTIFYICONDATAW notice=icon;
    notice.uFlags=NIF_INFO;
    notice.dwInfoFlags=NIIF_INFO|NIIF_NOSOUND|NIIF_RESPECT_QUIET_TIME;
    auto title=L"Oryn "+version(value)+L" is available";
    wcscpy_s(notice.szInfoTitle,title.c_str());
    wcscpy_s(notice.szInfo,L"Open Settings to view the update.");
    if(send(NIM_MODIFY,&notice))
        RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"NotifiedRelease",REG_DWORD,&value,sizeof value);
}
static void finish(HWND h,DWORD value){
    if(!busy)return;
    busy=false;failed=!value;
    if(value){
        latest=value;
        RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"LatestRelease",REG_DWORD,&latest,sizeof latest);
        notifyRelease(value);
    }
    schedule(h);
    HWND panel=FindWindowW(L"Oryn.Appearance",L"Oryn Settings");
    if(panel&&GetWindowThreadProcessId(panel,nullptr)==GetCurrentThreadId())PostMessageW(panel,done,0,0);
}
}
