#pragma once
static Readout paddle(Pic source,DWORD* status=nullptr,size_t* peak=nullptr,vector<BYTE>* mask=nullptr){
    auto exe=home/L"Oryn.OCR.exe";
    if(!fs::exists(exe))return {};
    double scale=min(1.,3000./max(source->GetWidth(),source->GetHeight()));
    int w=max(1,int(source->GetWidth()*scale)),h=max(1,int(source->GetHeight()*scale));
    if(mask)w=h=320;
    SECURITY_ATTRIBUTES sa{sizeof sa,nullptr,TRUE};
    struct Shared {
        HANDLE section=nullptr;
        OCRData* data=nullptr;
        ~Shared(){if(data)UnmapViewOfFile(data);if(section)CloseHandle(section);}
    } shared;
    shared.section=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,DWORD(sizeof(OCRData)+w*h*4),nullptr);
    if(!shared.section)return {};
    auto d=shared.data=(OCRData*)MapViewOfFile(shared.section,FILE_MAP_WRITE,0,0,0);
    if(!d)return {};
    d->width=w;d->height=h;d->count=mask?-1:0;
    {
        Bitmap pic(w,h,4*w,PixelFormat32bppARGB,d->pixels());Graphics g(&pic);g.Clear(Color::White);
        g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
        if(g.DrawImage(source.get(),0,0,w,h)!=Ok)return {};
    }
    STARTUPINFOEXW si={};si.StartupInfo.cb=sizeof si;PROCESS_INFORMATION pi={};
    SIZE_T size=0;InitializeProcThreadAttributeList(nullptr,1,0,&size);vector<BYTE> buf(size);
    si.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)buf.data();
    if(!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size))return {};
    auto cmd=L"\""+exe.wstring()+L"\" "+to_wstring((uintptr_t)shared.section);
    BOOL ok=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&shared.section,sizeof(HANDLE),nullptr,nullptr)&&
        CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,nullptr,nullptr,&si.StartupInfo,&pi);
    DeleteProcThreadAttributeList(si.lpAttributeList);
    if(!ok)return {};
    CloseHandle(pi.hThread);DWORD code=1;
    if(WaitForSingleObject(pi.hProcess,20000)!=WAIT_OBJECT_0)TerminateProcess(pi.hProcess,9);
    else GetExitCodeProcess(pi.hProcess,&code);
    if(status)*status=code;
    if(peak){PROCESS_MEMORY_COUNTERS pm{};if(GetProcessMemoryInfo(pi.hProcess,&pm,sizeof pm))*peak=pm.PeakWorkingSetSize;}
    CloseHandle(pi.hProcess);
    if(mask&&!code&&d->count==-2)mask->assign(d->pixels(),d->pixels()+320*320);
    Readout out;
    if(code||d->count<1||d->count>512)return out;
    for(int i=0;i<d->count;i++){
        auto& line=d->lines[i];Str text(line.text,wcsnlen(line.text,512));
        if(!out.body.empty())out.body+=L"\r\n";
        out.body+=text;
        Rect box(int(line.x/scale),int(line.y/scale),int(ceil(line.w/scale)),int(ceil(line.h/scale)));
        out.boxes.push_back(box);
    }
    return out;
}
