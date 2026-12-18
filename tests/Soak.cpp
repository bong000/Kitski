#define WinMain TrayEntry
#include "Orbit.cpp"
#undef WinMain
#include <psapi.h>
#include <iostream>
int main(int argc,char** argv){
    auto duration=argc>1?std::clamp(atoi(argv[1]),0,43200):0;
    SetPriorityClass(GetCurrentProcess(),BELOW_NORMAL_PRIORITY_CLASS);
    OleInitialize(nullptr);testing=true;
    if(!paint.init()||!paint.resize(96))return 1;
    paint.prepare();menu(kind=L"Quick tools");reveal=1;
    auto start=GetTickCount64();
    std::cout<<"seconds,cycles,privateBytes,workingBytes,handles,gdi,user"<<std::endl;
    int cycles=0;
    do{
        for(int run=0;run<(duration?4:40);++run){
            Music::Player a;if(!a.p.init())return 2;
            a.album();a.track.title=L"Test";a.track.artist=L"Oryn";a.track.length=220;a.track.playing=true;
            a.track.stamp=GetTickCount64();a.loading=false;a.mode=Music::Card;a.width=360;a.height=142;
            a.scale=1;a.p.surface(360,142);a.p.scale=1;
            for(int i=0;i<6;++i){render();a.draw();palette.query=i%2?L"voice notes":L"capture";palette.collect();}
            auto m=TrayMenu::build(TrayMenu::Main);DestroyMenu(m);
            ++cycles;
        }
        GdiFlush();PROCESS_MEMORY_COUNTERS_EX mem{};DWORD count=0;auto p=GetCurrentProcess();
        if(!GetProcessMemoryInfo(p,(PROCESS_MEMORY_COUNTERS*)&mem,sizeof mem)||!GetProcessHandleCount(p,&count))return 3;
        auto sec=(GetTickCount64()-start)/1000;
        std::cout<<sec<<","<<cycles<<","<<mem.PrivateUsage<<","<<mem.WorkingSetSize<<","<<count<<","
                 <<GetGuiResources(p,GR_GDIOBJECTS)<<","<<GetGuiResources(p,GR_USEROBJECTS)<<std::endl;
        if(duration&&sec>=unsigned(duration))break;
        if(duration)Sleep(30000);
    }while(duration||cycles<200);
    return 0;
}
