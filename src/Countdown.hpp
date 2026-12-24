#pragma once
#include <ctime>
#include <mmsystem.h>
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
static RECT lastPanel{};
static HWND window;
static constexpr int height=360;
static Backdrop timerGlass;
#include "Alarm.hpp"
static ULONGLONG displayLeft(){
    auto ms=clock.remaining(GetTickCount64());
    if(clock.state!=Clock::Running)return ms;
    ULONGLONG step=alarm.mode&&!window?60000:1000;
    return std::min(clock.duration,((ms+step-1)/step)*step);
}
static unsigned timerSeconds=300;
#include "TimerPill.hpp"
static time_t repeatDue=0;
static void schedule(){
    KillTimer(host,2);
    if(clock.state==Clock::Running){
        auto ms=clock.remaining(GetTickCount64());
        if(ms&&(pill||(window&&!IsIconic(window)))){
            auto step=alarm.mode&&!window?60000:1000;
            ms=(ms-1)%step+1;
        }
        SetTimer(host,2,UINT(ms?ms:1),nullptr);
    }
    if(clock.state==Clock::Finished&&alarm.mode&&alarm.repeat){
        auto now=time(nullptr);
        if(repeatDue<=alarm.due)repeatDue=alarm.next(now);
        SetTimer(host,2,UINT(std::max<time_t>(1,repeatDue-now)*1000),nullptr);
    }else repeatDue=0;
    if(window)InvalidateRect(window,nullptr,FALSE);
    if(pill)pill->refresh();
}
static void tick(){
    if(clock.state==Clock::Finished&&repeatDue&&repeatDue<=time(nullptr)){
        alarm.snoozed=false;arm(repeatDue);clock.deadline=GetTickCount64();repeatDue=0;
    }
    if(clock.expire(GetTickCount64())){
        chime();
        Companion::notify();
        if(pill)pill->alert();
        else if(window)FlashWindow(window,TRUE);
        else if(!dock(nullptr))note(L"Time's up.");
    }
    schedule();
}
static void syncTime(){
    if(clock.state==Clock::Finished&&alarm.mode&&alarm.repeat){tick();return;}
    if(clock.state!=Clock::Running)return;
    if(alarm.mode){
        auto delta=std::max<time_t>(0,alarm.due-time(nullptr))*1000;
        clock.deadline=GetTickCount64()+delta;
        clock.duration=std::max(clock.duration,ULONGLONG(delta));
    }
    tick();
}
static void restore(){
    DWORD bytes=4;
    if(RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"TimerSeconds",RRF_RT_REG_DWORD,nullptr,&timerSeconds,&bytes)||!timerSeconds||timerSeconds>=360000)timerSeconds=300;
    clock.set(timerSeconds);
    bytes=4;
    if(RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"TimerTone",RRF_RT_REG_DWORD,nullptr,&tone,&bytes)||tone>3)tone=0;
    SavedAlarm a{};bytes=sizeof a;
    if(RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"ScheduledAlarm",RRF_RT_REG_BINARY,nullptr,&a,&bytes)||
       bytes!=sizeof a||a.minutes<0||a.minutes>=1440||a.repeat<0||a.repeat>2||a.label[28])return;
    auto now=time(nullptr);
    if(a.due<now-300&&!a.repeat){persist();return;}
    if(a.due>now+345600)return;
    alarm={a.minutes,a.repeat,a.due,true,bool(a.snoozed),a.label};
    if(a.due<now-300){alarm.snoozed=false;alarm.due=alarm.next(now);}
    arm(alarm.due);dock(nullptr);syncTime();
}
static void open();
static void start(Request req){
    if(clock.state!=Clock::Ready){note(L"Finish or reset the current timer first.");open();return;}
    if(!alarm.mode)timerSeconds=unsigned(clock.duration/1000);
    alarm=req.spec;
    if(alarm.mode)arm(alarm.due);
    else{clock.set(req.seconds);clock.toggle(GetTickCount64());}
    if(!pill&&!dock(window))open();
    if(pill){pill->setHover(true);SetTimer(pill->h,4,1600,nullptr);}
    schedule();
}
struct Panel {
    bool owned=false;
    Painter p;
    double opening=0;
    ComPtr<IDWriteTextFormat> digits;
    int selected=1,hot=-1,first=-1,wheelPart=0,wheelField=-1;
    static constexpr int units[]={3600,60,1};
    bool naming=false;
    bool editing()const{return clock.state==Clock::Ready;}
    bool init(UINT dpi){
        if(!p.init()||!p.surface(MulDiv(360,dpi,96),MulDiv(height,dpi,96)))return false;
        if(FAILED(p.dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,48,L"en-us",&digits)))return false;
        digits->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);digits->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);return face();
    }
    #include "TimerFace.hpp"
    void edit(int value){
        if(!editing())return;
        if(alarm.mode){
            if(selected==0)alarm.minutes=(value+24)%24*60+alarm.minutes%60;
            if(selected==1)alarm.minutes=alarm.minutes/60*60+(value+60)%60;
            return;
        }
        unsigned seconds=unsigned(clock.duration/1000);
        int unit=units[selected],limit=selected?60:100,current=seconds/unit%limit;
        clock.set(seconds+(((value+limit)%limit)-current)*unit);
    }
    void click(int id){
        first=-1;
        naming=id==24&&editing();
        if(id==25&&editing())options=!options;
        else if(id==20||id==21){
            if(!editing())return;
            if(!alarm.mode)timerSeconds=unsigned(clock.duration/1000);
            alarm.mode=id==21;selected=alarm.mode?0:1;
            if(!alarm.mode)clock.set(timerSeconds);
        }else if(id==22&&editing())alarm.repeat=(alarm.repeat+1)%3;
        else if(id==23){
            tone=(tone+1)%4;chime();
            RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"TimerTone",REG_DWORD,&tone,4);
        }else if(id>=0&&id<3&&editing())selected=id;
        else if(id>=11&&id<=16&&editing()){selected=(id-11)%3;change(id<14?1:-1);return;}
        else if(id==17){PostMessageW(window,WM_CLOSE,0,0);return;}
        else if(id==18){PostMessageW(window,WM_SYSCOMMAND,SC_MINIMIZE,0);return;}
        else if(id==8){
            if(clock.state==Clock::Finished){resolve(false);if(clock.state==Clock::Ready){DestroyWindow(window);return;}schedule();return;}
            if(alarm.mode){
                if(editing())arm(alarm.next(time(nullptr)));else clear();
                schedule();return;
            }
            if(clock.state==Clock::Ready&&clock.duration){
                timerSeconds=unsigned(clock.duration/1000);
                DWORD seconds=DWORD(clock.duration/1000);
                RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"TimerSeconds",REG_DWORD,&seconds,4);
            }
            clock.toggle(GetTickCount64());
        }else if(id==9){
            if(clock.state==Clock::Finished)resolve(true);
            else if(editing()&&alarm.mode)alarm.minutes=480;
            else clear();
        }
        hot=-1;schedule();
    }
    void change(int delta){
        if(!editing()||options)return;
        first=-1;
        int current=alarm.mode?(selected?alarm.minutes%60:alarm.minutes/60):int(clock.duration/1000)/units[selected]%(selected?60:100);
        edit(current+delta);schedule();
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
            float t=std::min(1.f,float(DockMotion::now()-a->opening)/165.f);
            float ease=1-(1-t)*(1-t)*(1-t);
            RECT b;GetWindowRect(h,&b);
            if(a->frosted)timerGlass.reveal(.88f+.12f*ease,ease*a->glassOpacity());
            a->p.present(h,{b.left,b.top},BYTE(ease*255));
            if(t>=1){DockMotion::end(h,7);a->opening=0;}
            return 0;
        }break;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps;BeginPaint(h,&ps);a->display(h);EndPaint(h,&ps);return 0;}
        case WM_ENTERSIZEMOVE:
            if(a->frosted&&a->p.look.style==Appearance::Liquid){
                a->p.finish.Reset();a->p.prepare();a->display(h);
            }
            break;
        case WM_MOVE:if(IsWindowVisible(h))a->place(h);break;
        case WM_LBUTTONDOWN:
            if(at(GET_X_LPARAM(l),GET_Y_LPARAM(l))<0){
                POINT pos;GetCursorPos(&pos);SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(pos.x,pos.y));
            }
            return 0;
        case WM_CONTEXTMENU:OrynMenu::pinMenu(h);return 0;
        case WM_ACTIVATE:
            if(LOWORD(w)==WA_INACTIVE&&IsWindowVisible(h)&&clock.state==Clock::Running)
                PostMessageW(h,Protocol::TimerUpdate,0,0);
            break;
        case Protocol::TimerUpdate:
            if(GetForegroundWindow()!=h&&clock.state==Clock::Running&&!OrynMenu::onTop(h)&&!GetPropW(h,L"Oryn.PinMenu"))dock(h);
            return 0;
        case WM_DPICHANGED:{
            int dpi=LOWORD(w);auto b=*(RECT*)l;
            a->p.surface(MulDiv(360,dpi,96),MulDiv(height,dpi,96));
            RECT rect{0,0,a->p.side,a->p.rows};AdjustWindowRectExForDpi(&rect,GetWindowLongW(h,GWL_STYLE),FALSE,0,dpi);
            a->material();SetWindowPos(h,nullptr,b.left,b.top,rect.right-rect.left,rect.bottom-rect.top,SWP_NOZORDER|SWP_NOACTIVATE);a->display(h);a->place(h);return 0;}
        case WM_CLOSE:
            clear();DestroyWindow(h);return 0;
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
            int id=at(pt.x,pt.y);if(id>=11&&id<=16)id=(id-11)%3;if(id>=0&&id<3&&a->editing()&&!a->options){
                if(a->wheelField!=id){a->wheelPart=0;a->wheelField=id;}
                a->wheelPart+=GET_WHEEL_DELTA_WPARAM(w);
                int steps=a->wheelPart/WHEEL_DELTA;a->wheelPart%=WHEEL_DELTA;
                if(steps){a->selected=id;a->change(std::clamp(steps,-23,23));}
            }
            return 0;}
        case WM_CHAR:
            if(a->naming){
                if(w==VK_BACK&&!alarm.label.empty())alarm.label.pop_back();
                else if(w>=32&&w!=127&&alarm.label.size()<28)alarm.label+=wchar_t(w);
                InvalidateRect(h,nullptr,FALSE);return 0;
            }
            break;
        case WM_KEYDOWN:{
            if(a->naming){
                if(w==VK_RETURN||w==VK_ESCAPE||w==VK_TAB){a->naming=false;InvalidateRect(h,nullptr,FALSE);}
                return 0;
            }
            if(a->options){
                if(w==VK_ESCAPE||w==VK_RETURN)a->click(25);
                return 0;
            }
            if(w==VK_ESCAPE){if(!dock(h))DestroyWindow(h);return 0;}
            if(l&(1L<<30))return 0;
            if(w==VK_SPACE||w==VK_RETURN){a->click(8);return 0;}
            if(w=='R'){a->click(9);return 0;}
            if(!a->editing())return 0;
            if(w==VK_TAB||w==VK_LEFT||w==VK_RIGHT)a->click((a->selected+(w==VK_LEFT||w==VK_TAB&&GetKeyState(VK_SHIFT)<0?(alarm.mode?1:2):1))%(alarm.mode?2:3));
            else if(w==VK_UP||w==VK_DOWN)a->change(w==VK_UP?1:-1);
            else if(w==VK_BACK||w==VK_DELETE){a->first=-1;a->edit(0);schedule();}
            else{
                if(w>=VK_NUMPAD0&&w<=VK_NUMPAD9)w=w-VK_NUMPAD0+'0';
                if(w>='0'&&w<='9'){
                    int n=int(w-'0'),v=a->first<0?n:a->first*10+n;
                    if((v>=60&&a->selected)||(alarm.mode&&!a->selected&&v>=24)){a->first=n;a->edit(n);}
                    else{a->edit(v);if(a->first<0)a->first=n;else{a->first=-1;a->selected=(a->selected+1)%(alarm.mode?2:3);}}
                    schedule();
                }
            }return 0;}
        case WM_NCDESTROY:DockMotion::end(h,7);timerGlass.hide();SetWindowLongPtrW(h,GWLP_USERDATA,0);window=nullptr;if(a->owned)delete a;schedule();break;
        }
        return DefWindowProcW(h,m,w,l);
    }
};
static void open(){
    if(window){ShowWindow(window,SW_RESTORE);SetForegroundWindow(window);return;}
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=Panel::proc;
    wc.lpszClassName=L"Oryn.Countdown";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=orbitIcon();RegisterClassW(&wc);
    POINT pt;GetCursorPos(&pt);auto mon=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);UINT dpi=monitorDpi(mon);
    MONITORINFO info{sizeof info};GetMonitorInfoW(mon,&info);auto work=info.rcWork;
    auto a=new Panel;if(!a->init(dpi)){delete a;return;}
    DWORD style=WS_POPUP;
    RECT b{0,0,a->p.side,a->p.rows};AdjustWindowRectExForDpi(&b,style,FALSE,0,dpi);
    int w=b.right-b.left,h=b.bottom-b.top;
    bool restorePanel=pill&&!IsRectEmpty(&lastPanel)&&MonitorFromRect(&lastPanel,MONITOR_DEFAULTTONULL)==mon;
    LONG x=restorePanel?std::clamp(lastPanel.left,work.left,std::max(work.left,work.right-w)):(work.left+work.right-w)/2;
    LONG y=restorePanel?std::clamp(lastPanel.top,work.top,std::max(work.top,work.bottom-h)):(work.top+work.bottom-h)/2;
    HWND hwnd=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW,wc.lpszClassName,L"Kitski Timer",style,x,y,w,h,nullptr,nullptr,wc.hInstance,a);
    if(!hwnd){delete a;return;}
    a->owned=true;if(alarm.mode)a->selected=0;
    BOOL dark=TRUE;DwmSetWindowAttribute(hwnd,20,&dark,sizeof dark);
    if(pill)DestroyWindow(pill->h);
    Flow flow;flow.read();if(restorePanel)flow.linked=true;else flow.place(hwnd);
    a->material(hwnd);
    if(a->p.motion&&flow.linked&&DockMotion::begin(hwnd,7)){
        a->opening=DockMotion::now();
        if(a->frosted)timerGlass.reveal(.88f,0);
    }
    a->display(hwnd);Flow::showPanel(hwnd);a->place(hwnd);SetForegroundWindow(hwnd);schedule();
}
}
