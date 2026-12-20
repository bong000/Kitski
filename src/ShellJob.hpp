#pragma once
// Explorer, thumbnail codecs and shell extensions live only in this one-shot process.
enum class Task:DWORD { Selection, Thumbnail, Choose, Apps };
struct ShellData {
    Task task;
    DWORD parent;
    HWND folder;
    DWORD length,width,height;
    HANDLE ready;
    static constexpr DWORD limit=8*1024*1024;
    wchar_t* paths(){return reinterpret_cast<wchar_t*>(this+1);}
    DWORD* pixels(){return reinterpret_cast<DWORD*>(this+1);}
};
#ifdef PROFILE_MEMORY
static BOOL CALLBACK cancelTestWindow(HWND window,LPARAM){
    wchar_t cls[64]={};GetClassNameW(window,cls,64);
    if(IsWindowVisible(window)&&!wcscmp(cls,L"#32770"))PostMessageW(window,WM_CLOSE,0,0);
    return TRUE;
}
static void CALLBACK cancelDialog(HWND,UINT,UINT_PTR id,DWORD){
    EnumThreadWindows(GetCurrentThreadId(),cancelTestWindow,0);
}
#endif
static bool serveShell(ShellData& data){
    Files paths;
    if(data.task==Task::Choose){
        ComPtr<IFileOpenDialog> dialog;
        if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog))))return false;
        FILEOPENDIALOGOPTIONS opts=0;dialog->GetOptions(&opts);
        dialog->SetOptions(opts|FOS_ALLOWMULTISELECT|FOS_FORCEFILESYSTEM|FOS_FILEMUSTEXIST);
#ifdef PROFILE_MEMORY
        auto timer=SetTimer(nullptr,0,950,cancelDialog);
#endif
        ComPtr<IShellItemArray> items;
        auto hr=dialog->Show(nullptr);
#ifdef PROFILE_MEMORY
        KillTimer(nullptr,timer);
        if(hr==HRESULT_FROM_WIN32(ERROR_CANCELLED)){
            paths.emplace_back(6000,L'x');
        }else
#endif
        if(hr==HRESULT_FROM_WIN32(ERROR_CANCELLED))return true;
        else {
        if(hr!=S_OK||FAILED(dialog->GetResults(&items)))return false;
        paths=pathsFrom(items.Get());
        AllowSetForegroundWindow(data.parent);
        }
    }else if(data.task==Task::Apps){
        // The existing shell broker transports NUL-delimited strings. Offset
        // each PIDL byte by one so embedded zero bytes survive the transfer.
        for(auto& app:LocalSearch::installedApps()){
            auto id=app.target.pidl.get();
            auto bytes=ILGetSize(id);if(!bytes||bytes>65535)continue;
            paths.push_back(app.target.title);
            wstring encoded(bytes,0);
            for(unsigned i=0;i<bytes;i++)encoded[i]=1+((BYTE*)id)[i];
            paths.push_back(std::move(encoded));
        }
    }else if(data.task==Task::Selection){
        paths=explorerFiles(data.folder);
    }else if(data.task==Task::Thumbnail){
        ComPtr<IShellItemImageFactory> factory;
        HBITMAP image=nullptr;
        if(FAILED(SHCreateItemFromParsingName(data.paths(),nullptr,IID_PPV_ARGS(&factory)))||
           FAILED(factory->GetImage({120,120},SIIGBF(SIIGBF_THUMBNAILONLY|SIIGBF_INCACHEONLY),&image)))return false;
        BITMAP bm={};GetObjectW(image,sizeof bm,&bm);
        int w=bm.bmWidth,h=abs(bm.bmHeight);
        if(w>0&&h>0&&w<=120&&h<=120){
            BITMAPINFO bi={};bi.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
            HDC dc=CreateCompatibleDC(nullptr);
            if(GetDIBits(dc,image,0,h,data.pixels(),&bi,DIB_RGB_COLORS)==h){data.width=w;data.height=h;}
            DeleteDC(dc);
        }
        DeleteObject(image);return data.width!=0;
    }else return false;
    size_t needed=0;
    for(auto& p:paths)needed+=(p.size()+1)*sizeof(wchar_t);
    if(needed>ShellData::limit||!VirtualAlloc(&data,sizeof data+needed,MEM_COMMIT,PAGE_READWRITE))return false;
    for(auto& path:paths){
        size_t n=path.size()+1;
        if(n+data.length>ShellData::limit/sizeof(wchar_t))return false;
        memcpy(data.paths()+data.length,path.c_str(),n*sizeof(wchar_t));data.length+=DWORD(n);
    }
    return true;
}
static int shellEntry(const char* number){
    HANDLE file=(HANDLE)(uintptr_t)strtoull(number,nullptr,10);
    auto data=(ShellData*)MapViewOfFile(file,FILE_MAP_WRITE,0,0,0);
    if(!data)return 1;
    bool ok=serveShell(*data);
    if(ok)SetEvent(data->ready);
    UnmapViewOfFile(data);CloseHandle(file);return ok?0:1;
}
struct Lookup{
    DWORD token;HWND fg;Files paths;Task task;
    DWORD width=0,height=0;std::vector<DWORD> pixels;
    bool success=false;
    wstring type;
};
static bool runShell(Lookup& job){
    // Reserve 8 MiB of address space. Touch pages as results arrive.
    DWORD bytes=job.task==Task::Thumbnail?65536:ShellData::limit;
    SECURITY_ATTRIBUTES sa={sizeof sa,nullptr,TRUE};
    HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE|SEC_RESERVE,0,sizeof(ShellData)+bytes,nullptr);
    if(!map)return false;
    auto data=(ShellData*)MapViewOfFile(map,FILE_MAP_WRITE,0,0,0);
    if(!data){CloseHandle(map);return false;}
    if(!VirtualAlloc(data,sizeof(ShellData)+(job.task==Task::Thumbnail?bytes:0),MEM_COMMIT,PAGE_READWRITE)){
        UnmapViewOfFile(data);CloseHandle(map);return false;
    }
    *data={job.task,GetCurrentProcessId(),job.fg};
    data->ready=CreateEventW(&sa,TRUE,FALSE,nullptr);
    bool ok=false;
    do{
        if(!data->ready)break;
        if(job.task==Task::Thumbnail){
            auto& file=job.paths.front();size_t n=(file.size()+1)*sizeof(wchar_t);
            if(n>bytes)break;
            memcpy(data->paths(),file.c_str(),n);
        }
        wchar_t module[32768];DWORD length=GetModuleFileNameW(nullptr,module,_countof(module));if(!length||length>=_countof(module))break;
        auto cmd=L"\""+wstring(module)+L"\" --shell-job "+std::to_wstring((uintptr_t)map);
        STARTUPINFOEXW si={};si.StartupInfo.cb=sizeof si;PROCESS_INFORMATION pi={};
        SIZE_T size=0;InitializeProcThreadAttributeList(nullptr,1,0,&size);
        std::vector<BYTE> storage(size);
        si.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)storage.data();
        if(!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size))break;
        HANDLE shared[]={map,data->ready};
        BOOL started=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,shared,sizeof shared,nullptr,nullptr)&&
            CreateProcessW(module,cmd.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT,nullptr,nullptr,&si.StartupInfo,&pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
        if(!started)break;
        CloseHandle(pi.hThread);
        if(job.task==Task::Choose)AllowSetForegroundWindow(pi.dwProcessId);
        HANDLE wait[]={data->ready,pi.hProcess};
        DWORD result=WaitForMultipleObjects(2,wait,FALSE,job.task==Task::Choose?INFINITE:5000);
        if(result==WAIT_TIMEOUT||result==WAIT_FAILED){TerminateProcess(pi.hProcess,ERROR_TIMEOUT);WaitForSingleObject(pi.hProcess,1000);}
        CloseHandle(pi.hProcess);
        if(result!=WAIT_OBJECT_0)break;
        if(job.task==Task::Thumbnail){
            if(!data->width||!data->height||data->width>120||data->height>120)break;
            job.width=data->width;job.height=data->height;
            job.pixels.assign(data->pixels(),data->pixels()+job.width*job.height);
        }else{
            if(data->length>bytes/sizeof(wchar_t))break;
            auto end=data->paths()+data->length;
            if(data->length&&end[-1])break;
            for(auto p=data->paths();p<end;p+=wcslen(p)+1)job.paths.emplace_back(p);
        }
        ok=true;
    }while(false);
    if(data->ready)CloseHandle(data->ready);
    UnmapViewOfFile(data);CloseHandle(map);return ok;
}
