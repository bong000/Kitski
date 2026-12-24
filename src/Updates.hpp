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
    constexpr wchar_t prefix[]=L"https://github.com/bong000/Kitski/releases/tag/v";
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
// Only accept a numeric stable tag. Never navigate to a URL from the response.
static DWORD releaseTag(const std::string& body){
    auto pos=body.find("\"tag_name\"");
    if(pos==std::string::npos)return 0;
    pos=body.find_first_not_of(" \r\n\t",pos+10);
    if(pos==std::string::npos||body[pos]!=':')return 0;
    pos=body.find_first_not_of(" \r\n\t",pos+1);
    if(pos==std::string::npos||body.compare(pos,2,"\"v"))return 0;
    pos+=2;
    auto end=body.find('"',pos);
    if(end==std::string::npos||end-pos>11||body.find_first_not_of("0123456789.",pos)!=end)return 0;
    std::wstring path=L"https://github.com/bong000/Kitski/releases/tag/v";
    path.append(body.begin()+pos,body.begin()+end);
    return parse(path.c_str());
}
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

    ORYN_HTTP(WinHttpReadData);
#undef ORYN_HTTP
    struct Http {
        HINTERNET h;decltype(&WinHttpCloseHandle) close;
        ~Http(){if(h)close(h);}
    };
    Http client{WinHttpOpenPtr(L"Kitski",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0),WinHttpCloseHandlePtr};
    if(!client.h||!WinHttpSetTimeoutsPtr(client.h,3500,3500,3500,5000))return 0;
    // Retain the header-only check. A repository rename can redirect the old
    // path; fall back to GitHub's immutable numeric repository ID in that case.
    for(bool byId:{false,true}){
        Http connection{WinHttpConnectPtr(client.h,byId?L"api.github.com":L"github.com",443,0),WinHttpCloseHandlePtr};
        if(!connection.h)return 0;
        Http req{WinHttpOpenRequestPtr(connection.h,byId?L"GET":L"HEAD",byId?L"/repositories/1502327341/releases/latest":L"/bong000/Kitski/releases/latest",nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE),WinHttpCloseHandlePtr};
        DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER,status=0,len=sizeof status;
        if(!req.h||!WinHttpSetOptionPtr(req.h,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof policy)||
           !WinHttpSendRequestPtr(req.h,nullptr,0,nullptr,0,0,0)||!WinHttpReceiveResponsePtr(req.h,nullptr)||
           !WinHttpQueryHeadersPtr(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&len,nullptr))return 0;
        if(byId){
            if(status!=200)return 0;
            std::string body;
            char chunk[4096];
            for(DWORD count=0;body.size()<65536;){
                if(!WinHttpReadDataPtr(req.h,chunk,sizeof chunk,&count))return 0;
                if(!count)return releaseTag(body);
                body.append(chunk,count);
            }
            return 0;
        }
        if(status!=302)continue;
        wchar_t location[256]{};len=sizeof(location)-sizeof(wchar_t);
        if(WinHttpQueryHeadersPtr(req.h,WINHTTP_QUERY_LOCATION,nullptr,location,&len,nullptr))
            if(auto tag=parse(location))return tag;
    }
    return 0;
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
    auto title=L"Kitski "+version(value)+L" is available";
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
    HWND panel=FindWindowW(L"Oryn.Appearance",L"Kitski Settings");
    if(panel&&GetWindowThreadProcessId(panel,nullptr)==GetCurrentThreadId())PostMessageW(panel,done,0,0);
}
}
