// Check fullscreen windows on the display where the player is docked.
bool autoHide=pref(L"HideFullscreen",1)!=0,covered=false,menuOpen=false,refreshing=false;
float visibility=1,fadeFrom=1;
double fadeStart=0;
bool parked()const{return covered&&visibility==0;}
static bool covers(HWND app,HWND player,const RECT& bounds){
    if(!app||app==player||app==GetDesktopWindow()||app==GetShellWindow()||
        !IsWindowVisible(app)||IsIconic(app))return false;
    RECT area{};
    if(!GetClientRect(app,&area))return false;
    POINT origin{};
    if(!ClientToScreen(app,&origin))return false;
    OffsetRect(&area,origin.x,origin.y);
    // A maximized window's frame may overhang the desktop. Its client normally
    // stops at the taskbar or caption; fullscreen video covers both.
    if(area.left>bounds.left+1||area.top>bounds.top+1||
       area.right<bounds.right-1||area.bottom<bounds.bottom-1)return false;
    wchar_t name[96]{};
    GetClassNameW(app,name,_countof(name));
    if(!wcscmp(name,L"WorkerW")||!wcscmp(name,L"Progman")||
       !wcscmp(name,L"Shell_TrayWnd")||!wcscmp(name,L"Shell_SecondaryTrayWnd")||
       !wcsncmp(name,L"Oryn.",5))return false;
    DWORD cloaked=0;
    return FAILED(DwmGetWindowAttribute(app,DWMWA_CLOAKED,&cloaked,sizeof(cloaked)))||!cloaked;
}
bool fullscreen()const{
    if(!autoHide||mode==Ball)return false;
    POINT center{(work.left+work.right)/2,(work.top+work.bottom)/2};
    auto monitor=MonitorFromPoint(center,MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(mi)};
    if(!GetMonitorInfoW(monitor,&mi))return false;
    auto active=GetForegroundWindow();
    if(covers(active,h,mi.rcMonitor))return true;
    // A video on another display can remain fullscreen after focus moves away.
    auto atCenter=GetAncestor(WindowFromPoint(center),GA_ROOT);
    return atCenter!=active&&covers(atCenter,h,mi.rcMonitor);
}
void park(){
    visibility=0;
    ShowWindow(h,SW_HIDE);
    schedule();
}
void setCovered(bool hide,bool instant=false){
    if(hide==covered)return;
    covered=hide;fadeFrom=visibility;fadeStart=nowMs();
    feed->suspended=hide;if(!hide)feed->refresh=true;SetEvent(feed->wake);
    if(hide){
        KillTimer(h,2);KillTimer(h,3);
        visualizer.update(false);
        wave.running=false;
        refreshing=true;
        if(!p.motion||instant||!visibility){park();return;}
    }else{
        visibility=p.motion?visibility:1;
        // Do not replay track-change notifications that arrived during fullscreen.
        switchTo(pin&&mode==Card?Card:Tab,false);
    }
    schedule();
}
void checkFullscreen(){
    if(menuOpen||down||mode==Ball)return;
    setCovered(fullscreen());
}
bool fadeStep(double now){
    float target=covered?0:1;
    if(visibility==target)return false;
    float t=std::clamp(float((now-fadeStart)/(covered?155:200)),0.f,1.f);
    visibility=t==1?target:fadeFrom+(target-fadeFrom)*t*t*(3-2*t);
    if(parked())park();else show();
    schedule();return true;
}
