#pragma once
#include "Material.hpp"
#include <chrono>
// Share only screen coordinates and a short-lived timestamp, never process pointers.
struct Flow {
    // Retain shell minimize/restore without asking DWM to composite a caption.
    static constexpr DWORD frameStyle=WS_THICKFRAME|WS_MINIMIZEBOX;
    // User-opened panels must not inherit SW_HIDE from a background tray launch.
    static void showPanel(HWND hwnd){
        SetWindowPos(hwnd,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    }
    static float exitCurve(float t){return (1-t)*(1-t)*(1+2*t);}
    // Let the compositor fade the whole HWND. Do not clip content or run a
    // second Windows frame transition when the already faded window hides.
    static bool beginFade(HWND h,BYTE opacity=255){
        BOOL off=TRUE;
        DwmSetWindowAttribute(h,DWMWA_TRANSITIONS_FORCEDISABLED,&off,sizeof off);
        auto flags=GetWindowLongPtrW(h,GWL_EXSTYLE);
        SetWindowLongPtrW(h,GWL_EXSTYLE,flags|WS_EX_LAYERED);
        return SetLayeredWindowAttributes(h,0,opacity,LWA_ALPHA)!=FALSE;
    }
    POINT origin{};
    bool linked=false;
    static void publish(HWND tray,POINT pt){
        SetPropW(tray,L"Oryn.FromX",(HANDLE)(INT_PTR)pt.x);
        SetPropW(tray,L"Oryn.FromY",(HANDLE)(INT_PTR)pt.y);
        SetPropW(tray,L"Oryn.FromTime",(HANDLE)(UINT_PTR)GetTickCount());
    }
    void read(){
        static DWORD consumed=0;
        HWND tray=FindWindowW(L"Oryn.Native.Tray",L"Oryn");
        if(!tray)return;
        DWORD stamp=DWORD((UINT_PTR)GetPropW(tray,L"Oryn.FromTime"));
        if(!stamp||stamp==consumed||GetTickCount()-stamp>650)return;
        origin={LONG((INT_PTR)GetPropW(tray,L"Oryn.FromX")),LONG((INT_PTR)GetPropW(tray,L"Oryn.FromY"))};
        linked=MonitorFromPoint(origin,MONITOR_DEFAULTTONULL)!=nullptr;
        consumed=stamp;
    }
    void place(HWND h){
        if(!linked)return;
        RECT r;GetWindowRect(h,&r);
        MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromPoint(origin,MONITOR_DEFAULTTONEAREST),&mi);
        auto b=mi.rcWork;
        LONG w=r.right-r.left,d=r.bottom-r.top;
        LONG x=std::max(b.left,std::min(origin.x-w/2,b.right-w));
        LONG y=std::max(b.top,std::min(origin.y-d/2,b.bottom-d));
        SetWindowPos(h,nullptr,x,y,0,0,SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOSIZE);
    }
    // Reveal a cached client, without relayout or a full-size stretch on each frame.
    void clip(HWND h,POINT anchor,float v,bool closing=false){
        if(v>=1){SetWindowRgn(h,nullptr,TRUE);return;}
        RECT r;GetWindowRect(h,&r);
        int w=r.right-r.left,d=r.bottom-r.top;
        int x=linked?std::clamp<int>(origin.x-anchor.x,0,w):w/2;
        int y=linked?std::clamp<int>(origin.y-anchor.y,0,d):d/2;
        float t=v;
        float pad=closing?0.f:16.f;
        int a=int((x-pad)*(1-t)),b=int((y-pad)*(1-t));
        int c=int(w*t+(x+pad)*(1-t)),e=int(d*t+(y+pad)*(1-t));
        int diameter=int(16+std::min(w,d)*.65f*(1-t)*(1-t));
        HRGN region=CreateRoundRectRgn(a,b,c+1,e+1,diameter,diameter);
        if(region&&!SetWindowRgn(h,region,TRUE))DeleteObject(region);
    }
    static bool light(const Appearance& look){
        if(!look.follow)return look.style==Appearance::Frost;
        DWORD apps=1,n=4;
        RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&apps,&n);
        return apps!=0;
    }
    static bool canBlur(){
        HIGHCONTRASTW hc{sizeof hc};SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0);
        DWORD trans=1,n=4;
        RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"EnableTransparency",RRF_RT_REG_DWORD,nullptr,&trans,&n);
        return trans&&!(hc.dwFlags&HCF_HIGHCONTRASTON);
    }
    static bool material(HWND h,const Appearance& look){
        int dark=!light(look),corners=2;DWORD border=0xfffffffe;
        DwmSetWindowAttribute(h,20,&dark,4);DwmSetWindowAttribute(h,33,&corners,4);
        DwmSetWindowAttribute(h,34,&border,4);
        int type=look.reduced||!look.transparency||look.style==Appearance::Solid||!canBlur()?1:3;
        // The transient DWM backdrop becomes opaque on inactive windows. Use an
        // independent compositor blur for floating tools, then tint the PARGB surface.
        struct Policy {int state,flags;DWORD tint;int animation;};
        struct Attribute {int id;void* data;SIZE_T size;};
        using Apply=BOOL(WINAPI*)(HWND,Attribute*);
        static auto apply=reinterpret_cast<Apply>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetWindowCompositionAttribute"));
        bool ok=false;
        if(apply){
            Policy policy{type==1?0:look.style==Appearance::Acrylic?4:3,0,0x1615100b,0};
            Attribute attr{19,&policy,sizeof policy};
            ok=apply(h,&attr)&&type==3;
        }
        if(!ok)ok=SUCCEEDED(DwmSetWindowAttribute(h,38,&type,sizeof type))&&type==3;
        MARGINS m{ok?-1:0};return SUCCEEDED(DwmExtendFrameIntoClientArea(h,&m))&&ok;
    }
};
