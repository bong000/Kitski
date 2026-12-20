#define WinMain TrayEntry
#include "Orbit.cpp"
#undef WinMain
#include <iostream>
int main(){
    OleInitialize(nullptr);testing=true;
    if(!paint.init()||!paint.resize(96))return 1;
    paint.prepare();menu(kind=L"Quick tools");reveal=1;
    bool overBudget=false;
    auto check=[&](const char* label,int n,auto work){
        std::vector<double> t(n);
        for(int i=0;i<15;i++)work();
        for(auto& v:t){auto start=nowMs();work();GdiFlush();v=nowMs()-start;}
        std::sort(t.begin(),t.end());
        // A sustained single-component draw longer than a 60 Hz frame
        // is a regression. Isolated scheduler stalls do not fail CI.
        if(t[n/2]>1000./60)overBudget=true;
        std::cout<<label<<" median "<<t[n/2]<<" p95 "<<t[95*n/100]<<" ms\n";
    };
    check("ring render",400,[]{render();});
    check("command search",400,[]{palette.query=L"voice notes";palette.collect();});
    Music::Player a;if(!a.p.init())return 2;
    a.album();a.track.title=L"Test";a.track.artist=L"Oryn";a.track.length=220;a.track.playing=true;a.track.stamp=GetTickCount64();a.loading=false;
    a.mode=Music::Card;a.width=360;a.height=142;a.scale=1;a.p.surface(360,142);a.p.scale=1;
    check("player draw",200,[&]{a.draw();});
    a.vinyl.speed=1;a.wave.gain=1;int n=0;
    check("vinyl and bars",400,[&]{double t=++n*.04;a.wave.paint(a,t);a.vinyl.paint(a,t);});
    return overBudget?3:0;
}
