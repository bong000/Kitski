#pragma once
namespace Countdown {
struct Clock {
    enum State { Ready,Running,Paused,Finished } state=Ready;
    ULONGLONG duration=300000,left=duration,deadline=0;
    ULONGLONG remaining(ULONGLONG now)const{
        return state!=Running?left:now>=deadline?0:deadline-now;
    }
    void set(unsigned seconds){duration=left=seconds*1000ULL;state=Ready;}
    void reset(){left=duration;state=Ready;}
    void toggle(ULONGLONG now){
        if(state==Running){left=remaining(now);state=left?Paused:Finished;}
        else if(duration){if(state==Finished)reset();deadline=now+left;state=Running;}
    }
    bool expire(ULONGLONG now){
        if(state!=Running||now<deadline)return false;
        left=0;state=Finished;return true;
    }
};
static Clock clock;
static HWND window;
static constexpr int height=360;
static Backdrop timerGlass;
#include "TimerPill.hpp"
static void schedule(){
    KillTimer(host,2);
    if(clock.state==Clock::Running){
        auto ms=clock.remaining(GetTickCount64());
        if(ms&&(pill||(window&&!IsIconic(window))))ms=(ms-1)%1000+1;
        SetTimer(host,2,UINT(ms?ms:1),nullptr);
    }
    if(window)InvalidateRect(window,nullptr,FALSE);
    if(pill)pill->refresh();
}
static void tick(){
    if(clock.expire(GetTickCount64())){
        note(L"Time’s up.");
        MessageBeep(MB_ICONASTERISK);
        if(window)FlashWindow(window,TRUE);
    }
    schedule();
}
struct Panel {
    bool owned=false;
    Painter p;
    ULONGLONG opening=0;
    ComPtr<IDWriteTextFormat> digits;
    int selected=1,hot=-1,first=-1;
    static constexpr int units[]={3600,60,1};
    bool editing()const{return clock.state==Clock::Ready;}
    bool init(UINT dpi){
        if(!p.init()||!p.surface(MulDiv(360,dpi,96),MulDiv(height,dpi,96)))return false;
        if(FAILED(p.dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,48,L"en-us",&digits)))return false;
        digits->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);digits->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);return face();
    }
    #include "TimerFace.hpp"
    void edit(int value){
        unsigned seconds=unsigned(clock.duration/1000);
        int unit=units[selected],limit=selected?60:100,current=seconds/unit%limit;
        clock.set(seconds+(((value+limit)%limit)-current)*unit);
    }
    void click(int id){
        first=-1;
        if(id>=0&&id<3&&editing())selected=id;
        else if(id>=11&&id<=16&&editing()){selected=(id-11)%3;change(id<14?1:-1);return;}
        else if(id==17){PostMessageW(window,WM_CLOSE,0,0);return;}
        else if(id==18){PostMessageW(window,WM_SYSCOMMAND,SC_MINIMIZE,0);return;}
        else if(id==8){
            if(clock.state==Clock::Ready&&clock.duration){
                DWORD seconds=DWORD(clock.duration/1000);
                RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"TimerSeconds",REG_DWORD,&seconds,4);
            }
            clock.toggle(GetTickCount64());
        }else if(id==9)clock.reset();
        hot=-1;schedule();
    }
    void change(int delta){
        first=-1;edit(int(clock.duration/1000)/units[selected]%(selected?60:100)+delta);schedule();
    }
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
        auto a=(Panel*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(m==WM_NCCREATE){
            a=(Panel*)((CREATESTRUCTW*)l)->lpCreateParams;
            SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)a);window=h;
        }
        if(!a)return DefWindowProcW(h,m,w,l);
        auto at=[&](int x,int y){return a->hit(int(x/a->p.scale),int(y/a->p.scale));};
        switch(m){
        case WM_SETTINGCHANGE:case WM_THEMECHANGED:case Protocol::RefreshTheme:a->p.theme();a->material();a->place(h);a->display(h);return 0;
        case WM_TIMER:if(w==7){
            float t=std::min(1.f,(GetTickCount64()-a->opening)/165.f);
            float ease=1-(1-t)*(1-t)*(1-t);
            RECT b;GetWindowRect(h,&b);
            if(a->frosted)timerGlass.reveal(.88f+.12f*ease,ease);
            a->p.present(h,{b.left,b.top},BYTE(ease*255));
            if(t>=1){KillTimer(h,7);a->opening=0;}
            return 0;
        }break;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps;BeginPaint(h,&ps);a->display(h);EndPaint(h,&ps);return 0;}
        case WM_MOVE:if(IsWindowVisible(h))a->place(h);break;
        case WM_LBUTTONDOWN:
            if(at(GET_X_LPARAM(l),GET_Y_LPARAM(l))<0){
                POINT pos;GetCursorPos(&pos);SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(pos.x,pos.y));
            }
            return 0;
        case WM_ACTIVATE:
            if(LOWORD(w)==WA_INACTIVE&&IsWindowVisible(h)&&clock.state==Clock::Running)
                PostMessageW(h,Protocol::TimerUpdate,0,0);
            break;
        case Protocol::TimerUpdate:
            if(GetForegroundWindow()!=h&&clock.state==Clock::Running)dock(h);
            return 0;
        case WM_DPICHANGED:{
            int dpi=LOWORD(w);auto b=*(RECT*)l;
            a->p.surface(MulDiv(360,dpi,96),MulDiv(height,dpi,96));
            RECT rect{0,0,a->p.side,a->p.rows};AdjustWindowRectExForDpi(&rect,GetWindowLongW(h,GWL_STYLE),FALSE,0,dpi);
            a->material();SetWindowPos(h,nullptr,b.left,b.top,rect.right-rect.left,rect.bottom-rect.top,SWP_NOZORDER|SWP_NOACTIVATE);a->display(h);a->place(h);return 0;}
        case WM_CLOSE:
            clock.reset();DestroyWindow(h);return 0;
        case WM_SYSCOMMAND:
            if((w&0xfff0)==SC_MINIMIZE&&dock(h))return 0;
            break;
        case WM_SIZE:schedule();break;
        case WM_MOUSEMOVE:{
            int id=at(GET_X_LPARAM(l),GET_Y_LPARAM(l));
            if(id!=a->hot){a->hot=id;InvalidateRect(h,nullptr,FALSE);TRACKMOUSEEVENT ev{sizeof ev,TME_LEAVE,h,0};TrackMouseEvent(&ev);}
            SetCursor(LoadCursor(nullptr,id>=0?IDC_HAND:IDC_ARROW));return 0;}
        case WM_MOUSELEAVE:a->hot=-1;InvalidateRect(h,nullptr,FALSE);return 0;
        case WM_LBUTTONUP:a->click(at(GET_X_LPARAM(l),GET_Y_LPARAM(l)));return 0;
        case WM_MOUSEWHEEL:{
            POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);
            int id=at(pt.x,pt.y);if(id>=11&&id<=16)id=(id-11)%3;if(id>=0&&id<3){a->selected=id;a->change(GET_WHEEL_DELTA_WPARAM(w)>0?1:-1);}return 0;}
        case WM_KEYDOWN:{
            if(w==VK_ESCAPE){if(!dock(h))DestroyWindow(h);return 0;}
            if(l&(1L<<30))return 0;
            if(w==VK_SPACE||w==VK_RETURN){a->click(8);return 0;}
            if(w=='R'){a->click(9);return 0;}
            if(!a->editing())return 0;
            if(w==VK_TAB||w==VK_LEFT||w==VK_RIGHT)a->click((a->selected+(w==VK_LEFT||w==VK_TAB&&GetKeyState(VK_SHIFT)<0?2:1))%3);
            else if(w==VK_UP||w==VK_DOWN)a->change(w==VK_UP?1:-1);
            else if(w==VK_BACK||w==VK_DELETE){a->first=-1;a->edit(0);schedule();}
            else{
                if(w>=VK_NUMPAD0&&w<=VK_NUMPAD9)w=w-VK_NUMPAD0+'0';
                if(w>='0'&&w<='9'){
                    int n=int(w-'0'),v=a->first<0?n:a->first*10+n;
                    if(v>=60&&a->selected){a->first=n;a->edit(n);}
                    else{a->edit(v);if(a->first<0)a->first=n;else{a->first=-1;a->selected=(a->selected+1)%3;}}
                    schedule();
                }
            }return 0;}
        case WM_NCDESTROY:timerGlass.hide();SetWindowLongPtrW(h,GWLP_USERDATA,0);window=nullptr;if(a->owned)delete a;schedule();break;
        }
        return DefWindowProcW(h,m,w,l);
    }
};
static void open(){
    if(window){ShowWindow(window,SW_RESTORE);SetForegroundWindow(window);return;}
    static bool loaded=false;
    if(!loaded){
        DWORD seconds=0,n=4;
        if(!RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"TimerSeconds",RRF_RT_REG_DWORD,nullptr,&seconds,&n)&&seconds&&seconds<360000)clock.set(seconds);
        loaded=true;
    }
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=Panel::proc;
    wc.lpszClassName=L"Oryn.Countdown";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=orbitIcon();RegisterClassW(&wc);
    POINT pt;GetCursorPos(&pt);auto mon=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);UINT dpi=monitorDpi(mon);
    MONITORINFO info{sizeof info};GetMonitorInfoW(mon,&info);auto work=info.rcWork;
    auto a=new Panel;if(!a->init(dpi)){delete a;return;}
    DWORD style=WS_POPUP;
    RECT b{0,0,a->p.side,a->p.rows};AdjustWindowRectExForDpi(&b,style,FALSE,0,dpi);
    int w=b.right-b.left,h=b.bottom-b.top;
    HWND hwnd=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"Oryn Timer",style,(work.left+work.right-w)/2,(work.top+work.bottom-h)/2,w,h,nullptr,nullptr,wc.hInstance,a);
    if(!hwnd){delete a;return;}
    a->owned=true;
    BOOL dark=TRUE;DwmSetWindowAttribute(hwnd,20,&dark,sizeof dark);
    if(pill)DestroyWindow(pill->h);
    Flow flow;flow.read();flow.place(hwnd);
    a->material(hwnd);
    if(a->p.motion&&flow.linked&&SetTimer(hwnd,7,10,nullptr)){
        a->opening=GetTickCount64();
        if(a->frosted)timerGlass.reveal(.88f,0);
    }
    a->display(hwnd);Flow::showPanel(hwnd);a->place(hwnd);SetForegroundWindow(hwnd);schedule();
}
}
