#define WinMain TrayEntry
#include "Orbit.cpp"
#undef WinMain
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
int main(){
    OleInitialize(nullptr);
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=DefWindowProcW;wc.lpszClassName=L"Oryn.Glass";RegisterClassW(&wc);
    glass.init();
    {
        Notes::Editor editor;
        editor.width=530;editor.height=420;
        assert(editor.hit(505,397)==6&&editor.hit(508,20)==2);
        assert(editor.hit(301,257)!=6);
        assert(editor.p.init());
        editor.layout(96);
        editor.sizing=true;
        editor.resizeSurface(530,420);
        auto target=editor.p.bmp;
        for(int i=1;i<=24;i++)editor.resizeSurface(530+i,420+i);
        assert(editor.p.bmp==target&&editor.p.scale==1);
        editor.sizing=false;editor.resizeSurface(554,444);
        assert(editor.p.side==554&&editor.p.rows==444);
    }
    using Countdown::Clock;
    assert(!dragTravel({0,0},{1,1})&&dragTravel({0,0},{100,0}));
    for(unsigned period:{60u,3600u}){
        auto tip=[&](unsigned t){return Countdown::Pill::handOffset(7200000,7200000-t*1000,period,1.f);};
        assert(tip(0).y<-.99f&&tip(period/4).x>.99f);
        for(unsigned i=1;i<=period+1;++i){
            auto a=tip(i-1),b=tip(i);
            assert(a.x*b.y-a.y*b.x>0); // clockwise, including the wrap through twelve
        }
    }
    Clock c;c.set(2);c.toggle(10);assert(c.remaining(800)==1210);
    c.toggle(810);assert(c.state==Clock::Paused&&c.remaining(5000)==1200);
    c.toggle(6000);assert(!c.expire(7199)&&c.expire(7200)&&!c.expire(7201));
    c.toggle(8000);assert(c.remaining(8000)==2000);c.reset();assert(c.state==Clock::Ready);
    c.set(0);c.toggle(1);assert(c.state==Clock::Ready);
    auto &state=Countdown::clock;
    Countdown::Panel p;assert(p.init(192));p.selected=0;p.edit(1);p.selected=1;p.edit(23);p.selected=2;p.edit(45);
    assert(state.duration==5025000);p.edit(0);assert(state.duration==4980000);
    state.set(300);
    for(int i=0;i<3;i++){
        if(i==1){state.toggle(GetTickCount64());state.deadline-=75000;}
        if(i==2)state.toggle(GetTickCount64());
        p.draw();GdiFlush();std::ofstream("checks/timer"+std::to_string(i)+".bgra",std::ios::binary).write((const char*)p.p.bits,p.p.side*p.p.rows*4);
    }
    menu(kind=L"Quick tools");menu(L"Tools");
    assert(std::find(actions.begin(),actions.end(),L"Timer")!=actions.end());
    palette.query=L"timer";palette.collect();assert(!palette.rows.empty()&&palette.rows[0].op==L"Timer");
    host=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(host);
    Countdown::open();assert(Countdown::window);
    assert(!OrynMenu::onTop(Countdown::window));
    OrynMenu::setOnTop(Countdown::window,true);assert(OrynMenu::onTop(Countdown::window));
    OrynMenu::setOnTop(Countdown::window,false);assert(!OrynMenu::onTop(Countdown::window));
    printf("Composition status: %lx, timer %lx\n",glass.status,Countdown::timerGlass.status);state.set(3723);state.toggle(GetTickCount64());
    assert(p.hit(143,263)==9&&p.hit(217,263)==8);
    RECT client{};GetClientRect(Countdown::window,&client);
    auto button=[&](int x,UINT command){
        SendMessageW(Countdown::window,WM_LBUTTONUP,0,MAKELPARAM(client.right*x/360,client.bottom*54/360));
        MSG m{};assert(PeekMessageW(&m,Countdown::window,command,command,PM_REMOVE));DispatchMessageW(&m);
    };
    auto deadline=state.deadline;button(158,WM_SYSCOMMAND);
    assert(state.state==Clock::Running&&state.deadline==deadline);
    assert(!Countdown::window&&Countdown::pill&&IsWindowVisible(Countdown::pill->h));
    auto pill=Countdown::pill;assert(pill->visibleWidth==int(36*pill->scale+.5f));
    auto wait=GetTickCount64();
    while(GetTickCount64()-wait<280){
        MSG m{};while(PeekMessageW(&m,pill->h,0,0,PM_REMOVE))DispatchMessageW(&m);
        if(DockMotion::count&&WaitForSingleObject(DockMotion::timer,8)==WAIT_OBJECT_0)DockMotion::tick();else Sleep(4);
    }
    RECT bounds{};GetWindowRect(pill->h,&bounds);
    assert(bounds.right-bounds.left==pill->visibleWidth&&bounds.bottom-bounds.top==pill->p.rows);
    assert(pill->right?bounds.right==pill->work.right:bounds.left==pill->work.left);
    // Exercise real layered-window moves without moving the user's cursor,
    // writing preferences, or changing the running clock.
    std::vector<RECT> displays;
    EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR mon,HDC,LPRECT,LPARAM data)->BOOL{
        MONITORINFO info{sizeof info};GetMonitorInfoW(mon,&info);
        reinterpret_cast<std::vector<RECT>*>(data)->push_back(info.rcWork);return TRUE;
    },reinterpret_cast<LPARAM>(&displays));
    for(auto work:displays)for(bool wall:{false,true}){
        POINT pt{wall?work.right-90:work.left+90,work.top+120};
        pill->down=true;pill->carry(pt);
        auto bits=pill->p.bits;
        pt.y+=40;pill->carry(pt);
        assert(bits==pill->p.bits&&pill->drag&&!pill->hover&&pill->expand==0);
        GetWindowRect(pill->h,&bounds);
        assert(bounds.left+pill->p.side/2==pt.x&&bounds.top+pill->p.rows/2==pt.y);
        pill->land(pt,true);GetWindowRect(pill->h,&bounds);
        if(pill->p.motion){
            assert(pill->landing);
            auto first=bounds.left;
            pill->snap.start-=40;DockMotion::tick();GetWindowRect(pill->h,&bounds);
            assert(wall?bounds.left>first:bounds.left<first);
            pill->snap.start-=240;DockMotion::tick();GetWindowRect(pill->h,&bounds);
            assert(!pill->landing);
        }
        assert(!pill->drag&&pill->right==wall&&pill->visibleWidth==pill->p.rows);
        assert(wall?bounds.right==work.right:bounds.left==work.left);
        assert(state.deadline==deadline);
        pill->dropped=true;
        SendMessageW(pill->h,WM_MOUSEMOVE,0,0);assert(!pill->hover);
        SendMessageW(pill->h,WM_MOUSELEAVE,0,0);assert(!pill->dropped);
    }
    printf("Timer drag and collapsed drop passed on %zu displays\n",displays.size());
    Countdown::open();button(202,WM_CLOSE);
    assert(!Countdown::window&&!Countdown::pill&&state.state==Clock::Ready&&state.left==state.duration);
    Countdown::open();SendMessageW(Countdown::window,WM_SYSCOMMAND,SC_MINIMIZE,0);pill=Countdown::pill;
    assert(pill&&pill->p.rows>0);
    state.set(300);state.toggle(GetTickCount64());state.deadline-=79000;
    pill->scale=3;pill->expand=0;assert(pill->draw());GdiFlush();
    assert(pill->visibleWidth==108&&pill->p.rows==108);
    auto buffer=pill->p.bits;
    {
        std::ofstream out("checks/timerpill.bgra",std::ios::binary);
        for(int row=0;row<pill->p.rows;++row)
            out.write((const char*)buffer+row*pill->p.side*4,pill->visibleWidth*4);
    }
    for(int step=1;step<=10;++step){
        pill->expand=step/10.f;assert(pill->draw());assert(pill->p.bits==buffer);
    }
    GdiFlush();assert(pill->visibleWidth==3*DockMotion::expanded&&pill->p.rows==108);
    std::ofstream("checks/expanded.bgra",std::ios::binary).write((const char*)pill->p.bits,pill->p.side*pill->p.rows*4);
    state.toggle(GetTickCount64());Countdown::open();assert(!Countdown::pill&&Countdown::window&&state.state==Clock::Paused);
    RECT beforeDock{};GetWindowRect(Countdown::window,&beforeDock);
    SendMessageW(Countdown::window,WM_KEYDOWN,VK_ESCAPE,0);
    assert(Countdown::pill&&!Countdown::window);
    Countdown::open();
    RECT restored{};GetWindowRect(Countdown::window,&restored);assert(EqualRect(&beforeDock,&restored));
    state.set(1);state.toggle(GetTickCount64());
    Countdown::schedule();DestroyWindow(Countdown::window);assert(!Countdown::window);
    MSG msg{};auto start=GetTickCount64();
    while(GetTickCount64()-start<2100){
        if(PeekMessageW(&msg,host,WM_TIMER,WM_TIMER,PM_REMOVE)&&msg.wParam==2&&state.expire(GetTickCount64()))break;
        Sleep(5);
    }
    assert(state.state==Clock::Finished);Countdown::schedule();
    Countdown::open();assert(Countdown::window&&state.state==Clock::Finished);
    DestroyWindow(Countdown::window);DestroyWindow(host);
    return 0;
}
