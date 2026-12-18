#pragma once
#include <string>
#include <vector>
namespace Child {
static std::wstring quote(const std::wstring& s){
    std::wstring q=L"\"";size_t slashes=0;
    for(auto c:s){
        if(c==L'\\'){++slashes;continue;}
        q.append(c=='"'?slashes*2+1:slashes,'\\');slashes=0;q+=c;
    }
    q.append(slashes*2,'\\');return q+L"\"";
}
// Never inherit arbitrary application handles. Unused streams are valid NUL handles.
static BOOL start(LPCWSTR file,std::wstring& cmd,LPCWSTR cwd,PROCESS_INFORMATION& pi,
                  HANDLE in,HANDLE out,DWORD flags=0){
    STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof si;
    SIZE_T size=0;InitializeProcThreadAttributeList(nullptr,1,0,&size);
    if(!size)return FALSE;
    std::vector<BYTE> storage(size);
    SECURITY_ATTRIBUTES sa{sizeof sa,nullptr,TRUE};
    HANDLE nul=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
    if(nul==INVALID_HANDLE_VALUE)return FALSE;
    HANDLE handles[3]={nul};int n=1;
    if(in)handles[n++]=in;
    if(out&&out!=in)handles[n++]=out;
    si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput=in?in:nul;si.StartupInfo.hStdOutput=out?out:nul;si.StartupInfo.hStdError=nul;
    si.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)storage.data();
    BOOL ok=FALSE;
    if(InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size)){
        ok=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles,n*sizeof(HANDLE),nullptr,nullptr)&&
            CreateProcessW(file,cmd.data(),nullptr,nullptr,TRUE,flags|EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,
                           nullptr,cwd,&si.StartupInfo,&pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    CloseHandle(nul);return ok;
}
}
