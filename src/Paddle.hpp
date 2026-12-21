#pragma once
static HANDLE startOCR(const fs::path& exe,vector<HANDLE> handles,bool gpu=false){
    STARTUPINFOEXW si={};si.StartupInfo.cb=sizeof si;PROCESS_INFORMATION pi={};
    SIZE_T size=0;InitializeProcThreadAttributeList(nullptr,1,0,&size);vector<BYTE> buf(size);
    si.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)buf.data();
    if(!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size))return {};
    auto cmd=L"\""+exe.wstring()+L"\" ";
    for(auto h:handles)cmd+=to_wstring((uintptr_t)h)+L" ";
    if(gpu)cmd+=L"--gpu";
    BOOL ok=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles.data(),handles.size()*sizeof(HANDLE),nullptr,nullptr)&&
        CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,nullptr,nullptr,&si.StartupInfo,&pi);
    DeleteProcThreadAttributeList(si.lpAttributeList);
    if(!ok)return {};
    CloseHandle(pi.hThread);
    return pi.hProcess;
}
static void ocrPeak(HANDLE process,size_t* peak){
    PROCESS_MEMORY_COUNTERS pm{};
    if(peak&&GetProcessMemoryInfo(process,&pm,sizeof pm))*peak=pm.PeakWorkingSetSize;
}
// Keep only the sessions hot. Each request transfers a fresh section;
// both sides drop the mapping before the next capture.
struct OCRWorker {
    bool gpu=false;
#ifdef ORYN_ENABLE_TESTS
    bool simulateGpuFailure=false;
#endif
    unsigned requests=0;
    HANDLE process=nullptr,channel=nullptr,request=nullptr,done=nullptr;
    HANDLE* slot=nullptr;
    void reset(){
        requests=0;
        if(slot){*slot=nullptr;if(request)SetEvent(request);UnmapViewOfFile(slot);slot=nullptr;}
        for(auto ptr:{&process,&channel,&request,&done})if(*ptr){CloseHandle(*ptr);*ptr=nullptr;}
    }
    ~OCRWorker(){reset();}
    bool run(const fs::path& exe,HANDLE section,size_t* peak,bool& failed){
#ifdef ORYN_ENABLE_TESTS
        if(gpu&&simulateGpuFailure){failed=true;return false;}
#endif
        if(!process||WaitForSingleObject(process,0)!=WAIT_TIMEOUT){
            reset();
            SECURITY_ATTRIBUTES sa{sizeof sa,nullptr,TRUE};
            channel=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(HANDLE),nullptr);
            request=CreateEventW(&sa,FALSE,FALSE,nullptr);
            done=CreateEventW(&sa,FALSE,FALSE,nullptr);
            if(channel)slot=(HANDLE*)MapViewOfFile(channel,FILE_MAP_WRITE,0,0,sizeof(HANDLE));
            if(!slot||!request||!done||!(process=startOCR(exe,{channel,request,done},gpu))){
                reset();return false;
            }
        }
        HANDLE remote=nullptr;
        if(!DuplicateHandle(GetCurrentProcess(),section,process,&remote,0,FALSE,DUPLICATE_SAME_ACCESS)){
            reset();return false;
        }
        *slot=remote;
        HANDLE waits[]={done,process};
        DWORD state=SetEvent(request)?WaitForMultipleObjects(2,waits,FALSE,20000):WAIT_FAILED;
        if(state==WAIT_OBJECT_0){
            ocrPeak(process,peak);
            if(++requests==16)reset(); // The helper retires after 16 mappings.
            return true;
        }
        if(state!=WAIT_OBJECT_0+1){TerminateProcess(process,9);failed=true;}
        else{
            DWORD exitCode=1;
            GetExitCodeProcess(process,&exitCode);
            failed=exitCode!=0&&exitCode!=1; // Legacy workers reject the channel with code 1.
        }
        reset();
        return false; // Includes expiry racing a new request.
    }
};
struct Batch {
    OCRWorker worker;
    explicit Batch(size_t count,bool cutout=false){
        consider(count,cutout);
    }
    bool started=false;
    void consider(size_t count,bool cutout=false){
        if(!started&&!worker.gpu)
            worker.gpu=Acceleration::use(Acceleration::mode(),count>=(cutout?6u:8u))&&Acceleration::visionAvailable();
    }
    Batch(const Batch&)=delete;
    Batch& operator=(const Batch&)=delete;
};
static Readout paddle(Pic source,DWORD* status=nullptr,size_t* peak=nullptr,vector<BYTE>* mask=nullptr,bool cache=true,const SubjectPoints* subject=nullptr,Batch* batch=nullptr){
    auto exe=home/L"Oryn.OCR.exe";
    if(!fs::exists(exe))return {};
    double scale=min(1.,3000./max(source->GetWidth(),source->GetHeight()));
    int w=max(1,int(source->GetWidth()*scale)),h=max(1,int(source->GetHeight()*scale));
    if(mask)w=h=subject?320:1024;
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
    auto prepare=[&]{
        d->width=w;d->height=h;d->count=mask?-1:0;
        Bitmap pic(w,h,4*w,PixelFormat32bppARGB,d->pixels());Graphics g(&pic);g.Clear(Color::White);
        g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
        return g.DrawImage(source.get(),0,0,w,h)==Ok;
    };
    if(!prepare())return {};
    DWORD code=1;
    static OCRWorker worker;
    static mutex gate;
    bool served=false,failed=false;
    OCRWorker single;
    if(!batch&&!subject)single.gpu=Acceleration::mode()==Acceleration::PreferGpu&&Acceleration::visionAvailable();
    if((batch||single.gpu)&&!subject){
        if(batch)batch->started=true;
        auto& active=batch?batch->worker:single;
        served=active.run(exe,shared.section,peak,failed);
        if(!served&&active.gpu){
            // A failed GPU operation can leave a partial mask in the mapping.
            active.reset();active.gpu=false;failed=false;
            if(!prepare())return {};
            served=active.run(exe,shared.section,peak,failed);
        }
    }else if(!mask&&cache){
        unique_lock<mutex> lock(gate,try_to_lock);
        if(lock)served=worker.run(exe,shared.section,peak,failed);
    }
    if(served)code=0;
    else if(!failed){
        d->count=mask?(subject?-3:-1):0;
        if(subject)memcpy(d->lines,subject,sizeof(*subject));
        HANDLE process=startOCR(exe,{shared.section});
        if(!process)return {};
        if(WaitForSingleObject(process,20000)!=WAIT_OBJECT_0)TerminateProcess(process,9);
        else GetExitCodeProcess(process,&code);
        ocrPeak(process,peak);
        CloseHandle(process);
    }
    if(status)*status=code;
    if(mask&&!code&&d->count==-2)mask->assign(d->pixels(),d->pixels()+w*h);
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
