#define WinMain trayEntry
#include "Orbit.cpp"
#undef WinMain
static void spinBench(){
    double until=nowMs()+1500;
    while(DockMotion::count&&nowMs()<until){
        MSG m;
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
        if(DockMotion::count)dispatchWait();
    }
    DwmFlush();
}
int main(){
    OleInitialize(nullptr);SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    testing=true;auto inst=GetModuleHandleW(nullptr);
    host=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,inst,nullptr);
    if(!host||!initRing(inst,0))return 1;
    ShowWindow(host,SW_HIDE);
    std::ofstream out("checks/tray-motion.csv");
    out<<"operation,ms,ws_MiB,private_MiB,handles\n";
    auto record=[&](const char* name,double start){
        GdiFlush();auto elapsed=nowMs()-start;
        PROCESS_MEMORY_COUNTERS_EX m{};GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&m,sizeof m);
        DWORD handles;GetProcessHandleCount(GetCurrentProcess(),&handles);
        out<<name<<","<<elapsed<<","<<m.WorkingSetSize/1048576.<<","<<m.PrivateUsage/1048576.<<","<<handles<<std::endl;
    };
    auto time=[&](const char* name,int n,auto fn){for(int i=0;i<n;i++){auto t=nowMs();fn();record(name,t);}};
    time("Baseline",1,[]{});
    time("Palette matching",40,[]{palette.query=L"voice notes";palette.collect();});
    for(auto k:{L"Quick tools",L"Images",L"PDF",L"Video",L"Audio",L"Office",L"Files",L"Folders",L"Code"}){
        wstring name=k;std::string label(name.begin(),name.end());label+=" ring paint";
        time(label.c_str(),10,[&]{menu(kind=k);render();});
    }
    time("Timer init",3,[]{Countdown::Panel p;p.init(96);p.draw();});
    {
        Countdown::Panel p;if(!p.init(96))return 2;
        time("Timer redraw",30,[&]{p.draw();});
        Countdown::dock(nullptr);spinBench();
        auto a=Countdown::pill;if(!a)return 3;
        time("Timer hover",3,[&]{a->setHover(!a->hover);spinBench();});
        DestroyWindow(a->h);
    }
    {
        Music::Player a;if(!a.p.init())return 4;
        a.album();a.track.title=L"Test";a.track.artist=L"Oryn";a.track.length=220;a.track.playing=true;a.track.stamp=GetTickCount64();a.loading=false;
        a.mode=Music::Card;a.width=360;a.height=142;a.scale=1;a.p.surface(360,142);a.p.scale=1;
        time("Player draw",30,[&]{a.draw();});
        a.vinyl.speed=1;a.wave.gain=1;int n=0;
        time("Music vinyl and bars",90,[&]{double t=++n*.04;a.wave.paint(a,t);a.vinyl.paint(a,t);});
        Music::Spectrum spec(48000);
        time("Visualizer FFT",100,[&]{for(unsigned i=0;i<1024;i++)spec.push(.3f,.5f);auto bin=spec.analyze();volatile float value=bin[1];(void)value;});
    }
    WNDCLASSW wc{};wc.hInstance=inst;wc.lpszClassName=L"Oryn.BenchAppearance";wc.lpfnWndProc=AppearancePanel::proc;RegisterClassW(&wc);
    for(int i=0;i<6;i++){
        auto t=nowMs();auto p=new AppearancePanel;if(!p->init(96,i%2?AppearancePanel::HomePage:AppearancePanel::Look))return 6;
        auto h=CreateWindowExW(WS_EX_APPWINDOW,wc.lpszClassName,L"Oryn benchmark",AppearancePanel::style,50,50,p->total,p->h,nullptr,nullptr,inst,p);
        if(!h)return 7;p->owned=true;
        p->acrylic=Flow::material(h,p->prefs);
        p->transition(false);ShowWindow(h,SW_SHOWNOACTIVATE);UpdateWindow(h);DwmFlush();
        record("Customizer first",t);spinBench();record("Customizer open",t);
        time("Customizer repaint",5,[&]{p->draw();});
        time("Customizer minimize",1,[&]{SendMessageW(h,WM_SYSCOMMAND,SC_MINIMIZE,0);spinBench();});
        if(!IsIconic(h)||p->moving||!(GetWindowLongW(h,GWL_EXSTYLE)&WS_EX_APPWINDOW))return 20;
        time("Customizer restore",1,[&]{ShowWindow(h,SW_RESTORE);spinBench();});
        if(IsIconic(h)||p->moving||p->visibility!=1)return 21;
        time("Customizer close",1,[&]{p->transition(true);spinBench();});
        if(IsWindow(h))return 8;
    }
    auto path=L"Software\\OrynTiming-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    HKEY key;DWORD created;
    if(RegCreateKeyExW(HKEY_CURRENT_USER,path.c_str(),0,nullptr,REG_OPTION_VOLATILE,KEY_ALL_ACCESS,nullptr,&key,&created)||created!=REG_CREATED_NEW_KEY)return 9;
    RegCloseKey(key);Notes::key=path.c_str();
    Notes::Book book;book.pages.assign(12,wstring(500,L't'));if(!book.save())return 10;
    for(int i=0;i<5;i++){
        auto t=nowMs();Notes::open();if(!Notes::window)return 11;
        UpdateWindow(Notes::window);DwmFlush();record("Notes first",t);spinBench();record("Notes open",t);
        auto& editor=*Notes::current;
        time("Notes save 12 tabs",4,[&]{editor.book.save();});
        time("Notes switch tab",6,[&]{editor.command(5);UpdateWindow(editor.h);});
        if(!editor.indexPending||!editor.flush()||editor.indexPending)return 14;
        Notes::Book stored;
        if(!stored.load()||stored.index!=editor.book.index)return 15;
        auto edited=editor.book.index;
        SendMessageW(editor.edit,EM_SETSEL,0,-1);
        SendMessageW(editor.edit,EM_REPLACESEL,TRUE,(LPARAM)L"Saved before switching");
        if(!editor.dirty)return 17;
        editor.command(5);
        if(!stored.load()||stored.pages.at(edited)!=L"Saved before switching")return 16;
        time("Notes dock",1,[&]{editor.command(1);spinBench();});
        if(!Countdown::noteTab)return 12;
        time("Notes hover",1,[&]{Countdown::noteTab->setHover(true);spinBench();});
        Notes::shutdown();
    }
    RegDeleteKeyW(HKEY_CURRENT_USER,path.c_str());
    time("Status notice",5,[]{Notice::show(L"Test completed");UpdateWindow(Notice::card.h);DestroyWindow(Notice::card.h);});
    History::Store store;if(!store.create())return 13;
    int id=0;time("Clipboard text insert",80,[&]{auto s=std::to_wstring(++id);store.add(false,s.c_str(),s.size()*2);});
    std::vector<BYTE> sample(1<<20);time("Clipboard 1 MiB insert",20,[&]{sample[0]=++id;store.add(true,sample.data(),sample.size());});
    time("Clipboard clear",1,[&]{store.clear();});
    return 0;
}
