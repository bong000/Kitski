#pragma once
namespace Music {
static int visibilityTest(HINSTANCE inst){
    CreateDirectoryW(L"checks",nullptr);
    std::ofstream log("checks/music-hide.log");
    WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=Player::proc;wc.lpszClassName=cls;
    RegisterClassW(&wc);
    wc.lpfnWndProc=DefWindowProcW;wc.lpszClassName=L"TestVideoSurface";
    RegisterClassW(&wc);
    POINT pt{0,0};
    MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTOPRIMARY),&mi);
    RECT r=mi.rcMonitor;
    HWND video=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,
        wc.lpszClassName,L"Fullscreen check",WS_POPUP,r.left,r.top,320,240,nullptr,nullptr,inst,nullptr);
    HWND hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_TOPMOST,cls,L"Music check",WS_POPUP,0,0,1,1,nullptr,nullptr,inst,nullptr);
    if(!video||!hwnd)return 61;
    auto a=new Player;
    a->feed=std::make_shared<Feed>();a->feed->hwnd=a->h=hwnd;
    SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)a);
    if(!a->p.init())return 62;
    a->p.motion=true;a->autoHide=true;a->locate(pt);a->album();
    // Keep unrelated fullscreen apps (including the lock screen) out of the fixture.
    a->testVideo=video;
    a->watchFullscreen(true);
    if(Player::watching!=a)return 79;
    a->watchFullscreen(false);
    if(Player::watching||a->geometryHook||a->focusHook||a->visibilityPending)return 80;
    a->watchFullscreen(true);
    SetWindowPos(video,HWND_TOPMOST,0,0,0,0,SWP_SHOWWINDOW|SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);
    if(a->focusHook){
        Player::windowChanged(a->focusHook,EVENT_SYSTEM_FOREGROUND,video,0,0,0,0);
        if(!a->visibilityPending)return 82;
        SendMessageW(hwnd,WM_TIMER,10,0);
        if(a->visibilityPending)return 83;
    }
    ShowWindow(video,SW_SHOWNOACTIVATE);
    if(Player::covers(video,hwnd,r))return 63;
    a->switchTo(Tab,false);
    if(!IsWindowVisible(hwnd))return 64;
    SetWindowPos(video,HWND_TOPMOST,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE);
    if(!Player::covers(video,hwnd,r)||Player::covers(video,video,r))return 65;
    RECT other=r;OffsetRect(&other,r.right-r.left,0);
    if(Player::covers(video,hwnd,other))return 66;
    a->checkFullscreen();
    if(!a->covered||!a->feed->suspended)return 67;
    a->fadeStart=nowMs()-76;a->pulse();
    RECT middle{};GetWindowRect(hwnd,&middle);
    if(a->visibility<=0||a->visibility>=1||middle.right-middle.left>=a->p.side)return 68;
    a->fadeStart=nowMs()-200;a->pulse();
    if(IsWindowVisible(hwnd)||a->cadence||playerWindow||!a->parked())return 69;
    ShowWindow(video,SW_HIDE);
    if(Player::covers(video,hwnd,r))return 70;
    a->checkFullscreen();a->fadeStart=nowMs()-250;a->pulse();
    if(a->covered||a->visibility!=1||!IsWindowVisible(hwnd)||a->feed->suspended||a->mode!=Tab)return 71;
    log<<"Windowed, full-screen, secondary display exclusion, animated hide, idle and restore passed\n";
    a->p.motion=false;a->pin=true;a->switchTo(Card,false);a->setCovered(true);
    if(IsWindowVisible(hwnd))return 72;
    a->setCovered(false);
    if(a->mode!=Card||!IsWindowVisible(hwnd)||a->visibility!=1)return 73;
    a->mode=Tab;a->autoHide=false;if(a->fullscreen())return 75;
    a->switchTo(Tab,false);
    auto song=[&](const wchar_t* title){
        a->feed->latest.available=true;a->feed->latest.title=title;
        a->feed->ready=true;a->receive();
    };
    a->songPreview=false;song(L"First");song(L"Second");
    if(a->mode!=Tab||a->track.title!=L"Second")return 76;
    a->songPreview=true;song(L"Third");
    if(a->mode!=Pill)return 77;
    a->songPreview=false;a->switchTo(Card,false);song(L"Fourth");
    if(a->mode!=Card||a->track.title!=L"Fourth")return 78;
    log<<"Song preview off, on and manual card updates passed\n";
    DestroyWindow(video);DestroyWindow(hwnd);
    if(Player::watching)return 81;
    log<<"Pinned state, reduced motion, listening view and opt-out passed\n";
    return 0;
}
}
