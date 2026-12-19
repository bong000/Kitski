#define WinMain toolMain
#include "Tools.cpp"
#undef WinMain
#include <psapi.h>
static double cpuMs(HANDLE p){
    FILETIME a,b,c,d;GetProcessTimes(p,&a,&b,&c,&d);
    auto ticks=[](FILETIME t){return (uint64_t(t.dwHighDateTime)<<32)+t.dwLowDateTime;};
    return (ticks(c)+ticks(d))*.0001;
}
static double mib(HANDLE h){
    PROCESS_MEMORY_COUNTERS_EX v{};
    GetProcessMemoryInfo(h,(PROCESS_MEMORY_COUNTERS*)&v,sizeof v);return v.WorkingSetSize/1048576.;
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR,int){
    instance=inst;home=fs::current_path()/L"release";OleInitialize(nullptr);
    GdiplusStartupInput opt;ULONG_PTR token;GdiplusStartup(&token,&opt,nullptr);
    ofstream log("checks/streams.log");
    try{
        auto self=GetCurrentProcess();Temp tmp;
        for(int fps:{30,60}){
            Rect r(0,0,1920,1080);Record::Surface dib;dib.init(r.Width,r.Height,true);
            Record::Encoder encoder;
            auto t0=Record::seconds();encoder.open(tmp.root/L"test.mp4",1920,1080,fps,dib.pixels);
            auto start=Record::seconds();auto proc=encoder.process;
            auto cpu0=cpuMs(self)+cpuMs(proc);
            int sent=0,fresh=0;double top=0,helper=0,codec=0;
            auto pace=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);
            while(sent<fps*5){
                auto elapsed=Record::seconds()-start;
                auto delay=double(sent)/fps-elapsed;
                if(delay>.0005){
                    LARGE_INTEGER due;due.QuadPart=-LONGLONG(delay*1e7);
                    if(pace&&SetWaitableTimer(pace,&due,0,nullptr,nullptr,FALSE))WaitForSingleObject(pace,INFINITE);
                    else Sleep(DWORD(delay*1000));continue;
                }
                int target=min(fps*5,int(elapsed*fps)+1);
                dib.get(r,sent);++fresh;
                do{encoder.send(dib.pixels,1920*1080*4);++sent;}while(sent<target);
                auto a=mib(self),b=mib(proc);helper=max(helper,a);codec=max(codec,b);top=max(top,a+b);
            }
            auto duration=Record::seconds()-start;
            auto cpu=cpuMs(self)+cpuMs(proc)-cpu0;
            if(pace)CloseHandle(pace);require(encoder.finish(),L"Encoder");
            log<<"fps "<<fps<<" unique "<<fresh<<" sent "<<sent<<" sec "<<duration<<" CPU % machine "<<cpu/(duration*10*GetActiveProcessorCount(ALL_PROCESSOR_GROUPS))<<" combined WS "<<top<<" app "<<helper<<" FFmpeg "<<codec<<" prepare ms "<<1000*(start-t0)<<endl;
        }
        auto png=tmp.root/L"texture.png";
        auto source=canvas(1920,1080);
        {Graphics g(source.get());g.Clear(Color::White);for(int n=0;n<6000;n++){SolidBrush b(Color(255,n*47%256,n*11%256,n*29%256));g.FillEllipse(&b,(n*877)%1920,(n*271)%1080,20,20);}}
        savePic(source,png);
        for(int i=0;i<3;i++){
            Conversion job;job.files={png};job.op=L"Compress";job.arg=L"0.15";auto t=Record::seconds();job.process();
            require(job.outputs.size()==1,L"No JPEG");
            log<<"JPEG "<<fs::file_size(png)<<" -> "<<fs::file_size(job.outputs[0].temp)<<" ms "<<(Record::seconds()-t)*1000<<endl;
        }
        Picker picker;picker.desktop=source;picker.mouse={100,125};
        auto t=Record::seconds();for(int j=0;j<10000;j++){picker.mouse.X=j%1920;picker.sample();}
        log<<"Color sample us "<<(Record::seconds()-t)*100<<endl;
    }catch(const Str& e){log<<utf8(e);return 1;}
    GdiplusShutdown(token);OleUninitialize();return 0;
}
