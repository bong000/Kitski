// Portable benchmark. Never enter the tray startup path.
#define WinMain TrayEntry
#include "Orbit.cpp"
#undef WinMain
#include "BenchLimits.hpp"
#include <psapi.h>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <atomic>
#include <thread>

int benchmarkSheets(HINSTANCE,bool,std::ostream&);
namespace Bench {
using namespace std;
static ostringstream report;
static wstring status;
static bool cancelled=false,quick=false;
static POINT center{};
static HWND panel;
static LRESULT CALLBACK panelProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_CLOSE||(m==WM_KEYDOWN&&w==VK_ESCAPE)){cancelled=true;return 0;}
    if(m!=WM_PAINT)return DefWindowProcW(h,m,w,l);
    PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);
    auto bg=CreateSolidBrush(RGB(12,18,34));FillRect(dc,&r,bg);DeleteObject(bg);
    // A reproducible backdrop for the lens and compositor.
    SelectObject(dc,GetStockObject(DC_BRUSH));auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
    for(int i=0;i<180;++i){
        int x=r.right*(92+i/5)/100,y=r.bottom*53/100,radius=r.right*(185-i)/260;
        SetDCBrushColor(dc,RGB(17+i/8,31+i/2,62+i));
        Ellipse(dc,x-radius,y-radius,x+radius,y+radius);
    }
    SelectObject(dc,pen);
    SetBkMode(dc,TRANSPARENT);
    auto font=CreateFontW(-MulDiv(16,GetDpiForWindow(h),96),0,0,0,500,0,0,0,DEFAULT_CHARSET,
        0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    auto old=SelectObject(dc,font);
    RECT bar=r;bar.bottom=r.bottom/9;
    SetTextColor(dc,RGB(220,239,255));DrawTextW(dc,status.c_str(),-1,&bar,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    bar.top=r.bottom-bar.bottom;bar.bottom=r.bottom;
    SetTextColor(dc,RGB(148,165,190));DrawTextW(dc,L"Esc to stop",-1,&bar,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    SelectObject(dc,old);DeleteObject(font);EndPaint(h,&ps);return 0;
}
static void pump(int ms=0){
    double end=nowMs()+ms;
    do{
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT)cancelled=true;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        if(cancelled)throw 5;
        double left=end-nowMs();if(left<=0)break;
        MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(ceil(left)),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }while(true);
}
static void stage(wstring label){
    status=L"Kitski Benchmark     "+label;InvalidateRect(panel,nullptr,FALSE);UpdateWindow(panel);pump(60);
}
static double stats(string name,vector<double> v){
    if(v.empty())return 0;
    sort(v.begin(),v.end());auto p95=v[size_t(ceil(.95*v.size()))-1];
    report<<name<<", "<<v.size()<<", "<<v[(v.size()-1)/2]<<", "<<p95<<", "<<v.back()<<"\r\n";
    return p95;
}
static void memory(const char* label){
    PROCESS_MEMORY_COUNTERS_EX m{};auto h=GetCurrentProcess();DWORD handles=0;
    GetProcessMemoryInfo(h,(PROCESS_MEMORY_COUNTERS*)&m,sizeof m);GetProcessHandleCount(h,&handles);
    report<<label<<": "<<m.WorkingSetSize/1048576.<<" MiB resident, "<<m.PrivateUsage/1048576.
        <<" MiB private commit, "<<m.PeakWorkingSetSize/1048576.<<" MiB peak resident, "<<handles
        <<" handles, "<<GetGuiResources(h,GR_GDIOBJECTS)<<" GDI\r\n";
}
static double cpuTime(){
    FILETIME a,b,c,d;GetProcessTimes(GetCurrentProcess(),&a,&b,&c,&d);
    auto ms=[](FILETIME f){return ((uint64_t(f.dwHighDateTime)<<32)|f.dwLowDateTime)*.0001;};
    return ms(c)+ms(d);
}
static void idle(){
    auto t=nowMs(),cpu=cpuTime();pump(quick?500:3000);
    report<<"Idle CPU ms per second: "<<1000*(cpuTime()-cpu)/(nowMs()-t)<<"\r\n";
}
static void opens(int style,string name,int count){
    Appearance prefs;prefs.style=style;paint.theme(prefs);
    if(!paint.opaque)glass.init();
    frosted=!paint.opaque&&glass.resize(paint.side-2*MulDiv(paint.side,9,360));
    if(style!=Appearance::Liquid)paint.prepare();
    pristine=false;prime(false);
    vector<double> submit,sync,settle,gaps,firstGap,draw,closeGaps;
    for(int i=0;i<=count;i++){
        pump(quick?45:112);
        auto t=nowMs();openRingAt(TOOLS,{},host,center);auto first=nowMs();
        if(!visible||FAILED(DwmFlush()))throw 4;
        auto synced=nowMs(),last=first;
        if(!i){
            report<<name<<" first submit ms: "<<first-t<<(frosted?" (glass)":" (opaque)")<<"\r\n";
            if(!paint.motion)report<<"Animations disabled\r\n";
        }
        int observed=frameCount;
        bool initial=true;
        while(queuedFrame){
            pump();
            if(nowMs()-t>4000)throw 4;
            if(queuedFrame&&frameCount==observed&&WaitForSingleObject(frameTimer,2)==WAIT_OBJECT_0){
                auto before=nowMs();animate();
                if(i)draw.push_back(nowMs()-before);
            }
            if(frameCount!=observed){
                auto current=nowMs();if(i)(initial?firstGap:gaps).push_back(current-last);
                initial=false;observed=frameCount;last=current;
            }
        }
        if(!visible||reveal!=1)throw 4;
        if(i){submit.push_back(first-t);sync.push_back(synced-t);settle.push_back(nowMs()-t);}
        pump(quick?20:55);
        // Measure exits separately at the end to keep consecutive opens comparable.
        if(i<count){dismiss();prime(false);continue;}
        double closedAt=nowMs();
        last=closedAt;
        if(paint.motion)departing=closedAt;
        dismiss();
        while(departing){
            pump();
            if(nowMs()-closedAt>2000)throw 4;
            if(departing&&queuedFrame&&WaitForSingleObject(frameTimer,2)==WAIT_OBJECT_0){
                animate();
                double tick=nowMs();
                if(i)closeGaps.push_back(tick-last);
                last=tick;
            }
        }
        if(queuedFrame||IsWindowVisible(ring))throw 4;
        prime(false);
    }
    stats(name+" submit",submit);
    stats(name+" sync",sync);
    stats(name+" frame work",draw);
    stats(name+" settle",settle);stats(name+" first interval",firstGap);stats(name+" animation gap",gaps);
    if(!closeGaps.empty())stats(name+" close gap",closeGaps);
}
template<class Fn> static void measure(string label,Fn work){
    vector<double> values;
    for(int i=0;i<(quick?32:120);i++){
        pump();auto t=nowMs();work(i);GdiFlush();values.push_back(nowMs()-t);
    }
    stats(label,values);
}
static void components(){
    stage(L"Search and edge tabs");
    measure("Command search",[](int){palette.query=L"voice notes";palette.collect();});
    palette.reset();
    Countdown::Panel timer;if(!timer.init(GetDpiForWindow(panel)))throw 4;
    measure("Timer draw",[&](int){timer.draw();});
    Countdown::Pill tab;if(!tab.p.init())throw 4;
    tab.font=tab.p.font;tab.scale=paint.scale;tab.right=true;tab.preview=L"Weekend plans";
    for(bool notes:{false,true}){
        tab.notes=notes;
        measure(notes?"Notes tab":"Timer tab",[&](int i){
            tab.expand=(i%11)/10.f;if(!tab.draw())throw 4;
        });
    }
    DockMotion::Snap snap;snap.beginAt({400,400},{900,200},1);
    measure("Snap path (16 positions)",[&](int){
        volatile LONG result=0;
        for(int j=0;j<16;j++){POINT at{882,182};snap.apply(at,{36,36},snap.start+j*snap.ms/16);result+=at.x;}
    });
    stage(L"Display scaling");
    for(int dpi:{96,120,144,192}){
        tab.scale=dpi/96.f;
        measure("Notes tab "+to_string(dpi)+" DPI",[&](int i){
            tab.expand=(i%11)/10.f;if(!tab.draw())throw 4;
        });
    }
    stage(L"Player and visualizer");
    Music::Player a;if(!a.p.init())throw 4;
    a.album();a.track.title=L"Test";a.track.artist=L"Oryn";a.track.length=220;
    a.track.playing=true;a.track.stamp=GetTickCount64();a.loading=false;
    a.mode=Music::Card;a.width=360;a.height=142;a.scale=1;a.p.surface(360,142);a.p.scale=1;
    measure("Player draw",[&](int){a.draw();});
    a.vinyl.speed=1;a.wave.gain=1;
    measure("Record and bars",[&](int i){double t=i*.04;a.wave.paint(a,t);a.vinyl.paint(a,t);});
    Music::Spectrum spec(48000);
    measure("Visualizer FFT",[&](int){
        for(unsigned j=0;j<1024;j++)spec.push(.3f,.5f);
        volatile float value=spec.analyze()[1];(void)value;
    });
}
struct Competition{
    atomic<bool> stop{false};
    thread worker;
    Competition():worker([this]{
        while(!stop){
            auto until=nowMs()+6;
            while(nowMs()<until)YieldProcessor();
            Sleep(10);
        }
    }){}
    ~Competition(){stop=true;worker.join();}
};
static void run(HINSTANCE inst,wstring profile){
    testing=true;
    RECT r{};SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
    center={(r.left+r.right)/2,(r.top+r.bottom)/2};
    int side=MulDiv(500,GetDpiForSystem(),96);
    WNDCLASSW wc{};wc.lpfnWndProc=panelProc;wc.hInstance=inst;wc.lpszClassName=L"Oryn.Performance";
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(101));RegisterClassW(&wc);
    panel=CreateWindowW(wc.lpszClassName,L"Kitski Benchmark",WS_POPUP|WS_SYSMENU,center.x-side/2,center.y-side/2,side,side,nullptr,nullptr,inst,nullptr);
    if(!panel)throw 4;
    ShowWindow(panel,SW_SHOW);stage(L"Preparing");
    host=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,inst,nullptr);
    if(!host||!initRing(inst,Appearance::Liquid)||!frameTimer)throw 4;
    SetWindowLongPtrW(ring,GWL_EXSTYLE,GetWindowLongPtrW(ring,GWL_EXSTYLE)|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE);
    EnableWindow(ring,FALSE);
    RevokeDragDrop(ring);
    MEMORYSTATUSEX ram{sizeof ram};GlobalMemoryStatusEx(&ram);
    SYSTEM_POWER_STATUS power{};GetSystemPowerStatus(&power);
    DWORD size=0;
    char cpu[256]={},build[32]={};size=sizeof cpu;
    RegGetValueA(HKEY_LOCAL_MACHINE,"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0","ProcessorNameString",RRF_RT_REG_SZ,nullptr,cpu,&size);
    size=sizeof build;RegGetValueA(HKEY_LOCAL_MACHINE,"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion","CurrentBuildNumber",RRF_RT_REG_SZ,nullptr,build,&size);
    report<<"Profile: "<<(profile==L"native"?"Host hardware":"Simulated CPU limits; host RAM and graphics")<<"\r\n";
    DEVMODEW mode{};mode.dmSize=sizeof(mode);
    EnumDisplaySettingsW(nullptr,ENUM_CURRENT_SETTINGS,&mode);
    report<<fixed<<setprecision(3)<<"Kitski Benchmark 1.2.0 | "<<string(profile.begin(),profile.end())<<(quick?" quick":" full")
        <<"\r\nWindows build "<<build<<" | "<<cpu<<" | "<<GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)<<" logical CPUs"
        <<"\r\nAllowed CPUs: "<<BenchLimits::threads<<" | machine CPU cap: "<<(BenchLimits::rate?BenchLimits::rate*.01:100)
        <<"%\r\nRAM MiB total/free: "<<(ram.ullTotalPhys>>20)<<"/"<<(ram.ullAvailPhys>>20)
        <<" | "<<(power.ACLineStatus==0?"battery":power.ACLineStatus==1?"AC":"unknown power")
        <<" | "<<GetSystemMetrics(SM_CXSCREEN)<<"x"<<GetSystemMetrics(SM_CYSCREEN)<<" at "<<GetDpiForWindow(panel)<<" DPI";
    if(mode.dmDisplayFrequency>1)report<<" | "<<mode.dmDisplayFrequency<<" Hz";
    report<<"\r\n";
    stage(L"Idle baseline");idle();memory("Baseline");
    report<<"\r\nOperation, samples, median ms, p95 ms, max ms\r\n";
    int i=0;
    for(auto style:{Appearance::Liquid,Appearance::Smoke,Appearance::Frost,Appearance::Acrylic,Appearance::Solid}){
        string label=vector<string>{"Bubble","Smoke","Frost","Acrylic","Solid"}[i++];
        stage(wstring(label.begin(),label.end())+L"    "+to_wstring(i)+L" of 5");
        opens(style,label,quick?5:20);
    }
    components();
    stage(L"Bubble under load");
    {Competition load;opens(Appearance::Liquid,"Bubble busy",quick?5:20);}
    memory("After workload");stage(L"Recovery");idle();memory("Recovered");
}
}
int WINAPI runBenchmark(HINSTANCE inst){
    using namespace Bench;
    int n=0;auto args=CommandLineToArgvW(GetCommandLineW(),&n);
    if(!args)return 1;
    if((n!=4&&n!=5)||wstring(args[1])!=L"--run"||(n==5&&wstring(args[4])!=L"--quick"))return 1;
    wstring profile=args[2],path=args[3];quick=n==5;LocalFree(args);
    if(!BenchLimits::apply(profile))return 3;
    OleInitialize(nullptr);
    int code=0;
    try{run(inst,profile);}catch(int err){code=err;}catch(...){code=4;}
    if(visible)dismiss();
    releaseWindows();if(host)DestroyWindow(host);if(panel)DestroyWindow(panel);
    if(!code)code=benchmarkSheets(inst,quick,report);
    if(!code){
        std::ofstream out(std::filesystem::path(path),std::ios::binary);
        out<<report.str();out.close();if(!out)code=6;
    }
    OleUninitialize();return code;
}
