#pragma once
// One clock for short edge transitions, serviced by the tray message loop.
// Never raise the system-wide timer resolution or tick a resting window.
namespace DockMotion {
using Clock=std::chrono::steady_clock;
static double now(){return std::chrono::duration<double,std::milli>(Clock::now().time_since_epoch()).count();}
static HANDLE timer=nullptr;
struct Target{ HWND h; UINT id; };
static Target slots[6]{}; // two overlapping motions per pill plus Notes and Appearance
static int count=0;
static bool begin(HWND h,UINT id){
    for(auto& s:slots)if(s.h==h&&s.id==id)return true;
    if(!timer)timer=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);
    if(timer&&count<6){
        LARGE_INTEGER due;due.QuadPart=-70000;
        if(count||SetWaitableTimer(timer,&due,7,nullptr,nullptr,FALSE)){
            for(auto& s:slots)if(!s.h){s={h,id};++count;return true;}
        }
    }
    return SetTimer(h,id,USER_TIMER_MINIMUM,nullptr)!=0;
}
static void end(HWND h,UINT id){
    for(auto& s:slots)if(s.h==h&&s.id==id){
        s={};if(!--count)CancelWaitableTimer(timer);return;
    }
    KillTimer(h,id);
}
static void tick(){
    for(auto s:slots)if(s.h)SendMessageW(s.h,WM_TIMER,s.id,0);
}
}
