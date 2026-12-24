#pragma once
#include <string>
namespace Feedback {
static std::wstring encode(const std::wstring& value){
    auto n=WideCharToMultiByte(CP_UTF8,0,value.data(),int(value.size()),nullptr,0,nullptr,nullptr);
    std::string bytes(n,0);
    WideCharToMultiByte(CP_UTF8,0,value.data(),int(value.size()),bytes.data(),n,nullptr,nullptr);
    std::wstring out;
    constexpr wchar_t hex[]=L"0123456789ABCDEF";
    for(unsigned char c:bytes){
        if((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.')out+=c;
        else{out+=L'%';out+=hex[c>>4];out+=hex[c&15];}
    }
    return out;
}
static std::wstring environment(){
    wchar_t build[32]={};DWORD n=sizeof build;
    RegGetValueW(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"CurrentBuildNumber",
                 RRF_RT_REG_SZ,nullptr,build,&n);
    return std::wstring(L"Windows build ")+build+L", "+std::to_wstring(GetSystemMetrics(SM_CXSCREEN))
        +L"x"+std::to_wstring(GetSystemMetrics(SM_CYSCREEN))+L", "+std::to_wstring(GetDpiForSystem())+L" DPI";
}
static std::wstring draft(bool results,const std::wstring& source,const std::wstring& summary=L""){
    std::wstring title=results?L"[Benchmark] "+source:L"[Bug] "+source+L": ";
    auto body=results?summary+L"\n\n## Test conditions\n":
        L"## What happened?\n\n## Steps to reproduce\n1. \n\n## Expected result\n\n## Environment\n"+source+L"\n"+environment()+L"\n"+summary;
    return L"https://github.com/bong000/Kitski/issues/new?title="+encode(title)+L"&body="+encode(body);
}
static bool open(HWND owner,bool results,const std::wstring& source,const std::wstring& summary=L""){
    auto url=draft(results,source,summary);
    return url.size()<2000&&(INT_PTR)ShellExecuteW(owner,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32;
}
}
