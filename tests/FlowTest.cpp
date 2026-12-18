// Build with the Oryn.UI link line, substituting FlowTest.cpp for Tools.cpp.
#define WinMain toolsEntry
#include "Tools.cpp"
#undef WinMain
#include <psapi.h>
using Steady=std::chrono::steady_clock;
static double ms(Steady::time_point t){return chrono::duration<double,milli>(Steady::now()-t).count();}
static void drainFor(int millis,View* view=nullptr){
    auto start=Steady::now();
    do{
        MSG m;
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
        if(view&&!view->animating)break;
        MsgWaitForMultipleObjects(0,nullptr,FALSE,4,QS_ALLINPUT);
    }while(ms(start)<millis);
}
static double cpu(){
    FILETIME a,b,c,d;GetProcessTimes(GetCurrentProcess(),&a,&b,&c,&d);
    auto ticks=[](FILETIME x){return (uint64_t(x.dwHighDateTime)<<32)+x.dwLowDateTime;};
    return (ticks(c)+ticks(d))*.0001;
}
static int run(){
    auto dir=home/L"checks";fs::create_directories(dir);ofstream log(dir/L"flow.log");
    try{
        HWND card=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,L"STATIC",L"",WS_POPUP,20,20,820,600,nullptr,nullptr,instance,nullptr);
        ShowWindow(card,SW_SHOWNOACTIVATE);
        SetWindowPos(card,HWND_TOPMOST,20,20,820,600,SWP_SHOWWINDOW);UpdateWindow(card);
        auto fill=[&](Color c){
            auto dc=GetDC(card);{Graphics g(dc);g.Clear(c);}ReleaseDC(card,dc);GdiFlush();DwmFlush();
        };
        POINT center{430,320};
        auto snap=[&](View& v,Str name){
            DwmFlush();RECT r;GetWindowRect(v.h,&r);
            log<<"visible "<<IsWindowVisible(v.h)<<" active "<<(GetForegroundWindow()==v.h)<<" front "<<(WindowFromPoint(center)==v.h)<<" x "<<r.left<<" y "<<r.top<<endl;
            if(WindowFromPoint(center)!=v.h||r.left<20||r.top<20||r.right>840||r.bottom>620)return;
            auto result=canvas(r.right-r.left,r.bottom-r.top);
            {Graphics g(result.get());auto dc=g.GetHDC(),screen=GetDC(nullptr);
                BitBlt(dc,0,0,r.right-r.left,r.bottom-r.top,screen,r.left,r.top,SRCCOPY);
                ReleaseDC(nullptr,screen);g.ReleaseHDC(dc);}
            savePic(result,dir/name);
        };
        fill(Color(255,39,115,245));
        struct Sample:Clips{
            int paints=0,frames=0;
            void draw(Graphics& g)override{paints++;Clips::draw(g);}
            void exitFrame(BYTE)override{++frames;}
        } s;
        s.insert({L"Bring the camera to the west entrance."});
        s.insert({L"Thursday, 17:30"});
        s.create(L"Oryn flow check",478,s.preferredHeight());s.forceMotion=true;
        s.flow.origin=center;s.flow.linked=true;
        auto opening=Steady::now();s.show();drainFor(700,&s);
        log<<"open ms "<<ms(opening)<<" frames "<<s.frames<<" paints "<<s.paints<<" DWM backdrop "<<s.glass<<endl;
        require(!s.animating&&!s.frameBmp&&s.visibility==1,L"Open did not settle");
        RECT r;GetWindowRect(s.h,&r);
        require(abs((r.left+r.right)/2-center.x)<2&&abs((r.top+r.bottom)/2-center.y)<2,L"Wrong origin");
        auto sample=[&](){DwmFlush();auto dc=GetDC(nullptr);log<<"card red "<<int(GetRValue(GetPixel(dc,90,65)))<<endl;auto color=GetPixel(dc,r.left+215,r.top+54);ReleaseDC(nullptr,dc);return int(GetRValue(color));};
        drainFor(200);auto blue=sample();
        snap(s,L"FlowBlue.png");
        fill(Color(255,248,94,21));drainFor(280);auto red=sample();snap(s,L"FlowAmber.png");
        log<<"red channel behind panel "<<blue<<" to "<<red<<endl;
        for(auto style:{Appearance::Acrylic,Appearance::Liquid,Appearance::Frost,Appearance::Smoke,Appearance::Solid}){
            s.look.style=style;s.light=Flow::light(s.look);s.glass=Flow::material(s.h,s.look);s.repaint();
            fill(Color(255,39,115,245));drainFor(250);int a=sample();
            fill(Color(255,248,94,21));drainFor(250);int b=sample();
            log<<"material "<<style<<" red "<<a<<" -> "<<b<<endl;
            if(style==Appearance::Frost)snap(s,L"FlowFrost.png");
            if(s.glass)require(abs(a-b)>=5,L"Backdrop did not respond");
            else require(abs(a-b)<4,L"Opaque fallback leaked background");
        }
        s.theme();drainFor(100);
        auto at=cpu();int paints=s.paints,n=s.frames;drainFor(1200);
        PROCESS_MEMORY_COUNTERS_EX pc{};GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&pc,sizeof pc);
        log<<"idle 1200ms: cpu ms "<<cpu()-at<<" paints "<<s.paints-paints<<" ticks "<<s.frames-n<<" private MiB "<<pc.PrivateUsage/1048576.<<endl;
        require(s.frames==n,L"Idle animation");
        SendMessageW(s.h,WM_MOUSEMOVE,0,MAKELPARAM(75,s.header+69));UpdateWindow(s.h);
        require(s.hover==100&&s.hit(s.W-30,69)==100,L"Clipboard actions");
        SendMessageW(s.h,WM_CHAR,'c',0);UpdateWindow(s.h);
        require(s.visible.size()==1,L"Search");
        auto closing=Steady::now();SendMessageW(s.h,WM_LBUTTONUP,0,MAKELPARAM(s.W-18,15));drainFor(10);
        drainFor(600,&s);
        log<<"close ms "<<ms(closing)<<" frames "<<s.frames-n<<endl;
        require(s.finished&&!s.frameBmp,L"Close");
        Temp tmp;auto img=canvas(128,94);{Graphics g(img.get());g.Clear(Color(255,70,160,205));SolidBrush b(Color::White);g.FillEllipse(&b,48,31,32,32);}
        Path path=tmp.root/L"Coast.png";savePic(img,path);
        Shelf tray;tray.paths={path};tray.create(L"Oryn shelf check",444,tray.preferredHeight());tray.flow=s.flow;tray.show();drainFor(700);
        snap(tray,L"FlowShelf.png");log<<"thumbnail "<<bool(tray.tiles[path])<<endl;
        tray.close();drainFor(700,&tray);
        ConvertPanel compare;compare.job.op=L"Compress";compare.done=true;
        compare.before=compare.leftSample=img;compare.after=compare.rightSample=canvas(128,94);
        {Graphics g(compare.after.get());g.Clear(Color(255,22,73,104));}
        compare.job.outputs.push_back({path,path});compare.sourceSize=4000000;compare.destSize=700000;
        compare.create(L"Oryn comparison",688,446);compare.flow=s.flow;compare.show();drainFor(400);
        SendMessageW(compare.h,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(320,180));
        SendMessageW(compare.h,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(240,180));
        SendMessageW(compare.h,WM_LBUTTONUP,0,MAKELPARAM(240,180));drainFor(100);
        require(abs(compare.divider-240.f/688)<.001f&&!compare.sliding,L"Compare drag");
        snap(compare,L"FlowCompare.png");compare.close();drainFor(500,&compare);
        Look look;look.pic=img;look.create(L"Oryn preview check",620,410,false,0,0,true);look.flow=s.flow;
        look.show();drainFor(300);look.fade(0);drainFor(260);require(look.controls==0&&look.hits.empty(),L"Hidden strip");
        look.fade(1);drainFor(260);require(look.controls==1&&!look.hits.empty(),L"Restore strip");
        snap(look,L"FlowLook.png");look.close();drainFor(500,&look);
        fill(Color(255,15,18,25));
        Choices choice;choice.rows={{L"From clipboard    Ctrl+V",22},{L"Choose files",82}};
        choice.caption=L"Image, video or audio";choice.create(L"Oryn type test",322,132);
        choice.flow=s.flow;choice.show();drainFor(360);snap(choice,L"FlowType.png");
        choice.close();drainFor(420,&choice);
        Translation tr;tr.original.body=L"defense more\nore dmg\nke to taunt less = more dmg";
        tr.output=L"\u062f\u0641\u0627\u0639 \u0623\u0643\u062b\u0631\nore dmg\n\u0643\u064a \u0625\u0644\u0649 \u062a\u0647\u0643\u0645 \u0623\u0642\u0644 = \u0623\u0643\u062b\u0631 dmg";
        tr.pair=L"en-ar";tr.create(L"Oryn translation test",414,328);
        tr.flow=s.flow;tr.show();drainFor(360);snap(tr,L"FlowTranslate.png");
        tr.output.clear();
        for(int k=0;k<40;k++)tr.output+=L"\u0627\u0644\u0646\u0635 \u0627\u0644\u0639\u0631\u0628\u064a  abc 123\n";
        tr.repaint();UpdateWindow(tr.h);
        require(tr.maxScroll>500,L"Long RTL text not scrollable");
        SendMessageW(tr.h,WM_MOUSEWHEEL,MAKEWPARAM(0,-120),0);
        UpdateWindow(tr.h);require(tr.scroll>0,L"Translation scroll");
        tr.close();drainFor(420,&tr);
        require(typography&&typography->widthOf(L"Choose files",15)>40,L"DirectWrite metrics unavailable");
        require(Typography::rightToLeft(L"123: \u0645\u0631\u062d\u0628\u0627 Oryn")&&
                !Typography::rightToLeft(L"Oryn \u0645\u0631\u062d\u0628\u0627"),L"Automatic paragraph direction");
        log<<"Menu text, mixed RTL and scrolling passed"<<endl;
        DestroyWindow(card);log<<"Passed"<<endl;return 0;
    }catch(Str& e){log<<utf8(e)<<endl;return 1;}
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR,int){
    instance=inst;SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    home=fs::current_path()/L"release";OleInitialize(nullptr);
    GdiplusStartupInput startup;ULONG_PTR token;GdiplusStartup(&token,&startup,nullptr);
    auto typeEngine=make_unique<ToolTypography>();
    int result=run();typeEngine.reset();GdiplusShutdown(token);OleUninitialize();return result;
}
