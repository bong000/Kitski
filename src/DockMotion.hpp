#pragma once
// One clock for short edge transitions, serviced by the tray message loop.
// The clock stops when the transition ends.
namespace DockMotion {
// The three tab anchors use DIPs. Reflow on docking or dragging.
constexpr int tab=36, expanded=144, gap=6, disc=68;
constexpr float center=tab*.5f;
static float ease(float t){return t*t*(3-2*t);}
static float span(float t){return tab+(expanded-tab)*ease(t);}
static float hoverMs(bool over){return over?138.f:115.f;}
static float labelOpacity(float t){return ease(std::clamp((ease(t)-.28f)/.72f,0.f,1.f));}
// A move can generate WM_MOUSEMOVE under a stationary pointer. Suppress
// hover only for that visit; dropping away from the edge needs no guard.
static bool restingAfterDrop(HWND h){
    POINT cursor{};RECT bounds{};
    if(!GetCursorPos(&cursor)||!GetWindowRect(h,&bounds)||!PtInRect(&bounds,cursor))return false;
    TRACKMOUSEEVENT leave{sizeof leave,TME_LEAVE,h,0};
    return TrackMouseEvent(&leave)!=FALSE;
}
enum Slot {Timer,Notes,Music};
struct Anchor {bool used=false,right=false;LONG edge=0,top=0;};
static Anchor anchors[3];
static LONG place(Slot id,RECT work,bool right,LONG desired,float scale,bool snap=true){
    LONG edge=right?work.right:work.left;
    LONG size=LONG(tab*scale+.5f),pitch=size+LONG(gap*scale+.5f);
    LONG last=std::max(work.top,work.bottom-size);
    desired=std::clamp(desired,work.top,last);
    auto neighbor=[&](const Anchor& a){return &a!=&anchors[id]&&a.used&&a.right==right&&a.edge==edge&&a.top>=work.top&&a.top<=last;};
    LONG best=desired,distance=LONG_MAX;
    bool nearTab=false;
    for(auto& a:anchors)if(neighbor(a)&&std::abs(a.top-desired)<(snap?pitch+size/2+1:pitch))nearTab=true;
    if(nearTab)for(auto& a:anchors)if(neighbor(a)){
        for(auto y:{a.top-pitch,a.top+pitch}){
            if(y<work.top||y>last||std::abs(y-desired)>=distance)continue;
            bool free=true;
            for(auto& b:anchors)if(neighbor(b)&&std::abs(b.top-y)<pitch)free=false;
            if(free){best=y;distance=std::abs(y-desired);}
        }
    }
    anchors[id]={true,right,edge,best};
    return best;
}
using Clock=std::chrono::steady_clock;
static double now(){return std::chrono::duration<double,std::milli>(Clock::now().time_since_epoch()).count();}
// Translate the cached tab surface from the release point. A short deceleration
// keeps nearby reordering precise and gives long throws a few more frames.
struct Snap {
    POINT release{};
    double start=0,ms=0;
    void beginAt(POINT pt,POINT center,float scale){
        release=pt;start=now();
        double distance=std::hypot(double(pt.x-center.x),double(pt.y-center.y))/scale;
        ms=std::clamp(105.+distance*.13,105.,218.);
    }
    bool apply(POINT& at,SIZE size,double tick)const{
        if(!ms||tick>=start+ms)return false;
        double u=std::clamp((tick-start)/ms,0.,1.);
        double left=(1-u)*(1-u)*(1-u);
        at.x+=std::lround((release.x-size.cx/2-at.x)*left);
        at.y+=std::lround((release.y-size.cy/2-at.y)*left);
        return true;
    }
};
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
