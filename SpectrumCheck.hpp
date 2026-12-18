#pragma once
namespace Music {
static int checkSpectrum(bool live){
    CreateDirectoryW(L"checks",nullptr);
    std::ofstream log("checks/spectrum.log");
    int tones[]={70,260,860,2500,9200};
    for(unsigned rate:{44100u,48000u,96000u,192000u}){
        for(int band=0;band<5;band++){
            Spectrum s(rate);
            for(unsigned j=0;j<Spectrum::N;j++){
                float v=.25f*sinf(6.28318530718f*tones[band]*j/rate);
                s.push(v,-v);
            }
            auto bins=s.analyze();
            if(std::max_element(bins.begin(),bins.end())-bins.begin()!=band||bins[band]<.55f)return 51;
            for(unsigned j=0;j<Spectrum::N;j++)s.push(0,0);
            if(s.analyze()!=Spectrum::Levels{})return 52;
        }
    }
    log<<"20 tone/phase + silence checks passed"<<std::endl;
    if(!live)return 0;
    Player player;player.p.motion=true;player.track.playing=true;
    player.wave.base.resize(1);player.mode=Tab;
    auto& visual=player.visualizer;
    visual.update(true);if(visual.tap)return 53;
    auto memory=[](){
        PROCESS_MEMORY_COUNTERS_EX m{};
        GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&m,sizeof m);return m;
    };
    auto cpu=[](){
        FILETIME c,x,k,u;GetProcessTimes(GetCurrentProcess(),&c,&x,&k,&u);
        auto asInt=[](FILETIME v){return (uint64_t(v.dwHighDateTime)<<32)|v.dwLowDateTime;};
        return (asInt(k)+asInt(u))*.0001;
    };
    auto before=memory();visual.enabled=true;visual.update(true);
    if(!visual.tap)return 54;
    auto tap=visual.tap;Sleep(1400);
    auto active=memory();auto t0=nowMs(),start=cpu();auto frames=tap->transforms.load();
    Sleep(5500);
    double ms=nowMs()-t0,used=cpu()-start;
    auto final=memory();
    log<<"connected "<<tap->connected<<" hr "<<std::hex<<tap->error<<std::dec<<" FFT/s "<<(tap->transforms-frames)*1000./ms<<std::endl;
    log<<"CPU ms "<<used<<" / "<<ms<<" one core % "<<100*used/ms<<" machine % "<<100*used/ms/GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)<<std::endl;
    log<<"added WS MiB "<<(double(final.WorkingSetSize)-before.WorkingSetSize)/1048576.
       <<" added private commit MiB "<<(double(final.PrivateUsage)-before.PrivateUsage)/1048576.
       <<" warm WS MiB "<<(double(active.WorkingSetSize)-before.WorkingSetSize)/1048576.<<std::endl;
    bool ok=tap->connected;
    visual.update(false);
    for(int i=0;i<200&&!tap->finished;i++)Sleep(5);
    log<<"stopped "<<tap->finished<<std::endl;
    if(!tap->finished||visual.tap)return 55;
    return ok?0:56;
}
}
