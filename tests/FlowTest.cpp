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
        struct Motion:View{
            vector<double> times;
            vector<bool> exits;
            vector<int> opacity;
            void draw(Graphics&)override{}
            void exitFrame(BYTE alpha)override{
                times.push_back(frameTime());exits.push_back(closing);opacity.push_back(alpha);
                if(!closing&&visibility>=1)PostMessageW(h,WM_CLOSE,0,0);
            }
        } motion;
        motion.forceMotion=true;motion.create(L"Oryn pacing check",360,180);
        {
            Str key=L"Window.Test."+to_wstring(GetCurrentProcessId());
            struct Cleanup{LPCWSTR name;~Cleanup(){RegDeleteKeyValueW(HKEY_CURRENT_USER,Appearance::key,name);}} cleanup{key.c_str()};
            auto& p=motion.placement;p.key=key.c_str();p.autoHeight=true;
            auto resize=[&](int w,int h){
                SendMessageW(motion.h,WM_ENTERSIZEMOVE,0,0);
                SetWindowPos(motion.h,nullptr,0,0,motion.px(w),motion.px(h),SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
                SendMessageW(motion.h,WM_EXITSIZEMOVE,0,0);
            };
            resize(400,210);
            require(!p.fixedHeight,L"Width-only resize disabled auto height");
            resize(430,264);
            RECT target{},actual{};GetWindowRect(motion.h,&target);
            p={};
            resize(360,210);
            Flow::Placement saved{key.c_str()};
            require(saved.restore(motion.h,displayDpi,320,160)&&saved.fixedHeight,L"Missing saved placement");
            GetWindowRect(motion.h,&actual);
            require(abs(actual.left-target.left)<=2&&abs(actual.top-target.top)<=2&&
                    abs(actual.right-target.right)<=2&&abs(actual.bottom-target.bottom)<=2,L"Resize round trip");
            resize(360,210);
            log<<"placement and automatic height passed"<<endl;
        }
        int hz=motion.refreshHz(motion.h);motion.loop();
        vector<double> gaps;
        vector<double> visible;
        double activation=0,handoff=0;
        for(size_t i=1;i<motion.times.size();i++){
            double dt=motion.times[i]-motion.times[i-1];
            gaps.push_back(dt);
            if(motion.exits[i]!=motion.exits[i-1])handoff=dt;
            else if(!motion.exits[i]&&motion.opacity[i-1]==0)activation+=dt;
            else visible.push_back(dt);
        }
        require(!visible.empty()&&motion.opacity.back()==0,L"Missing animation samples");
        sort(visible.begin(),visible.end());
        log<<"Activation to first opacity ms "<<activation<<" handoff "<<handoff
           <<" visible p95 "<<visible[(visible.size()-1)*95/100]<<" max "<<visible.back()<<endl;
        require(!gaps.empty()&&motion.finished,L"Animation did not complete");
        sort(gaps.begin(),gaps.end());
        log<<"Display Hz "<<hz<<" updates "<<motion.times.size()<<" median ms "<<gaps[gaps.size()/2]<<" max ms "<<gaps.back()<<endl;
        HWND card=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"",WS_POPUP,20,20,820,600,nullptr,nullptr,instance,nullptr);
        ShowWindow(card,SW_SHOWNOACTIVATE);
        SetWindowPos(card,HWND_TOP,20,20,820,600,SWP_SHOWWINDOW);UpdateWindow(card);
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
        require(!(GetWindowLongW(s.h,GWL_EXSTYLE)&WS_EX_TOPMOST),L"Unexpected always-on-top panel");
        // Keep the colour card and the sampled window together while reading
        // desktop pixels, even if another program gets focus during the test.
        const UINT keep=SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE;
        SetWindowPos(card,HWND_TOPMOST,0,0,0,0,keep);
        SetWindowPos(s.h,HWND_TOPMOST,0,0,0,0,keep);
        log<<"open ms "<<ms(opening)<<" frames "<<s.frames<<" paints "<<s.paints<<" DWM backdrop "<<s.glass<<endl;
        require(!s.animating&&!s.frameBmp&&s.visibility==1,L"Open did not settle");
        UpdateWindow(s.h);
        int contentPaints=s.paints;
        SendMessageW(s.h,WM_MOUSEMOVE,0,MAKELPARAM(s.px(s.W-19),s.px(14)));UpdateWindow(s.h);
        require(s.capHot==1&&s.paints==contentPaints,L"Caption hover repainted the entire panel");
        SendMessageW(s.h,WM_MOUSELEAVE,0,0);UpdateWindow(s.h);
        SendMessageW(s.h,WM_ENTERSIZEMOVE,0,0);
        contentPaints=s.paints;
        for(int i=0;i<4;i++)RedrawWindow(s.h,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
        log<<"Move: "<<s.paints-contentPaints<<" content paints for four exposures"<<endl;
        require(s.paints==contentPaints+1,L"Repeated content rendering during move");
        SendMessageW(s.h,WM_EXITSIZEMOVE,0,0);
        require(!s.frameBmp,L"Move cache retained");
        s.flow.linked=true;
        RECT r;GetWindowRect(s.h,&r);
        require(abs((r.left+r.right)/2-center.x)<2&&abs((r.top+r.bottom)/2-center.y)<2,L"Wrong origin");
        auto sample=[&](){
            DwmFlush();auto dc=GetDC(nullptr);auto copy=CreateCompatibleDC(dc);
            auto pixel=CreateCompatibleBitmap(dc,1,1);auto prev=SelectObject(copy,pixel);
            BitBlt(copy,0,0,1,1,dc,r.left+215,r.top+54,SRCCOPY|CAPTUREBLT);
            auto color=GetPixel(copy,0,0);
            SelectObject(copy,prev);DeleteObject(pixel);DeleteDC(copy);ReleaseDC(nullptr,dc);
            return int(GetRValue(color));
        };
        drainFor(200);auto blue=sample();
        snap(s,L"FlowBlue.png");
        fill(Color(255,248,94,21));drainFor(280);auto red=sample();snap(s,L"FlowAmber.png");
        log<<"red channel behind panel "<<blue<<" to "<<red<<endl;
        bool responsive=true;s.look.transparency=35;s.look.reduced=false;
        for(auto style:{Appearance::Acrylic,Appearance::Liquid,Appearance::Frost,Appearance::Smoke,Appearance::Solid}){
            s.look.style=style;s.light=Flow::light(s.look);s.glass=Flow::material(s.h,s.look,true);s.repaint();
            fill(Color(255,39,115,245));drainFor(250);int a=sample();
            fill(Color(255,248,94,21));drainFor(250);int b=sample();
            log<<"material "<<style<<" red "<<a<<" -> "<<b<<endl;
            if(style==Appearance::Frost)snap(s,L"FlowFrost.png");
            if(s.glass)responsive&=abs(a-b)>=5;
            else require(abs(a-b)<4,L"Opaque fallback leaked background");
        }
        SetWindowPos(card,HWND_NOTOPMOST,0,0,0,0,keep);
        SetWindowPos(s.h,HWND_NOTOPMOST,0,0,0,0,keep);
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
        auto dragSize=[&](View& v,const char* name){
            vector<double> samples;
            SendMessageW(v.h,WM_ENTERSIZEMOVE,0,0);
            for(int i=0;i<40;i++){
                int d=min(i,40-i)*4;
                auto begin=Steady::now();
                SetWindowPos(v.h,nullptr,0,0,v.px(560+d),v.px(420+d),SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
                auto positioned=ms(begin);
                UpdateWindow(v.h);GdiFlush();samples.push_back(ms(begin));
                if(samples.back()>9)log<<name<<" step "<<i<<" position "<<positioned<<" paint "<<samples.back()-positioned<<endl;
            }
            SendMessageW(v.h,WM_EXITSIZEMOVE,0,0);UpdateWindow(v.h);
            require(!v.frameBmp&&!v.moving,L"Resize cache retained");
            sort(samples.begin(),samples.end());
            log<<name<<" resize median ms "<<samples[20]<<" p95 "<<samples[37]<<endl;
        };
        Shelf tray;tray.paths={path};tray.create(L"Oryn shelf check",444,tray.preferredHeight(),false,0,0,true);tray.flow=s.flow;tray.show();drainFor(700);
        snap(tray,L"FlowShelf.png");log<<"thumbnail "<<bool(tray.tiles[path])<<endl;
        tray.paths.assign(25,path);dragSize(tray,"Shelf");tray.paths={path};
        tray.repaint();UpdateWindow(tray.h);
        SendMessageW(tray.h,WM_MOUSEMOVE,0,MAKELPARAM(tray.px(88),tray.px(tray.header+32)));
        UpdateWindow(tray.h);
        require(tray.hit(tray.W-75,35)==300000,L"Shelf preview on hover");
        SendMessageW(tray.h,WM_MOUSELEAVE,0,0);UpdateWindow(tray.h);
        require(tray.hit(tray.W-75,35)==100,L"Shelf hover cleared");
        require(!OrynMenu::onTop(tray.h),L"Shelf z-order");
        // A background test process may not take global foreground focus.
        // Check relative stacking in this thread without stealing user input.
        auto above=[](HWND a,HWND b){
            for(HWND p=GetWindow(b,GW_HWNDPREV);p;p=GetWindow(p,GW_HWNDPREV))if(p==a)return true;
            return false;
        };
        SetWindowPos(card,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);drainFor(90);
        require(above(card,tray.h)&&IsWindowVisible(tray.h),L"Shelf task switch");
        SetWindowPos(tray.h,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);drainFor(90);
        require(above(tray.h,card),L"Shelf return");
        vector<RECT> screens;
        EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR,HDC,LPRECT r,LPARAM arg)->BOOL{
            ((vector<RECT>*)arg)->push_back(*r);return TRUE;
        },(LPARAM)&screens);
        for(auto r:screens){
            SetWindowPos(tray.h,nullptr,r.left+80,r.top+80,0,0,SWP_NOSIZE|SWP_NOZORDER);
            drainFor(110);UpdateWindow(tray.h);
            require(MonitorFromWindow(tray.h,0)==MonitorFromRect(&r,0)&&!OrynMenu::onTop(tray.h),L"Shelf display move");
            log<<"Shelf moved to "<<tray.refreshHz(tray.h)<<" Hz "<<GetDpiForWindow(tray.h)<<" DPI"<<endl;
        }
        tray.close();drainFor(700,&tray);
        SignPad pad;
        pad.create(L"Oryn test drawing",470,268,false,0,0,true);pad.show();drainFor(360);
        auto stroke=[&](int x,int y){
            SendMessageW(pad.h,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(pad.px(x),pad.px(y+pad.header)));
            SendMessageW(pad.h,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(pad.px(x+80),pad.px(y+pad.header+10)));
            UpdateWindow(pad.h);
            SendMessageW(pad.h,WM_LBUTTONUP,0,MAKELPARAM(pad.px(x+100),pad.px(y+pad.header+20)));
        };
        stroke(80,80);stroke(120,140);
        require(pad.cursor==2,L"Two signature strokes");
        // Set modifiers only for this test thread, without injecting keyboard events.
        auto chord=[&](WPARAM key,bool shift){
            BYTE prior[256]{},state[256]{};
            require(GetKeyboardState(prior)!=0,L"Test keyboard state");
            state[VK_CONTROL]=128;state[VK_SHIFT]=shift?128:0;
            SetKeyboardState(state);
            SendMessageW(pad.h,WM_KEYDOWN,key,0);
            SetKeyboardState(prior);
        };
        chord('Z',false);require(pad.cursor==1,L"Ctrl+Z");
        chord('Y',false);require(pad.cursor==2,L"Ctrl+Y");
        chord('Z',false);chord('Z',true);require(pad.cursor==2,L"Ctrl+Shift+Z");
        dragSize(pad,"SignPad");
        require(pad.pad().Width>430&&pad.cursor==2,L"Resize preserved ink");
        snap(pad,L"FlowSignature.png");pad.close();drainFor(500,&pad);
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
        auto fade=[&](float target){
            look.fade(target);
            for(int i=0;i<30&&look.animationMessage();i++){
                drainFor(12);SendMessageW(look.h,WM_TIMER,32,0);UpdateWindow(look.h);
            }
        };
        look.show();drainFor(300);fade(0);require(look.controls==0&&look.hits.empty(),L"Hidden strip");
        fade(1);require(look.controls==1&&!look.hits.empty(),L"Restore strip");
        snap(look,L"FlowLook.png");
        look.pic=resizePic(img,3840,2160);look.repaint();UpdateWindow(look.h);
        dragSize(look,"Quick Look 4K");
        look.motion=true;
        look.setZoom(1.25);
        require(look.zooming&&look.zoom==1,L"Zoom started with a jump");
        look.zoomStart-=chrono::milliseconds(62);SendMessageW(look.h,WM_TIMER,32,0);
        require(look.zoom>1&&look.zoom<1.25,L"Zoom interpolation");
        look.setZoom(1);look.zoomStart-=chrono::milliseconds(180);SendMessageW(look.h,WM_TIMER,32,0);
        require(!look.zooming&&look.zoom==1,L"Zoom reversal");
        look.motion=false;look.setZoom(2);require(!look.zooming&&look.zoom==2,L"Reduced motion");
        look.motion=true;
        look.close();drainFor(500,&look);
        fill(Color(255,15,18,25));
        Choices choice;choice.rows={{L"From clipboard    Ctrl+V",22},{L"Choose files",82}};
        choice.caption=L"Image, video or audio";choice.create(L"Oryn type test",322,132);
        choice.flow=s.flow;choice.show();drainFor(360);snap(choice,L"FlowType.png");
        choice.close();drainFor(420,&choice);
        require(suggestPair(L"Bonjour merci",L"en-ar")==L"fr-en"&&suggestPair(L"Hola",L"en-ar")==L"es-en"&&
                suggestPair(L"Guten Morgen",L"en-ar")==L"de-en"&&suggestPair(L"Berlin",L"en-es")==L"en-es",L"Source language hints");
        Translation tr;tr.original.body=L"Hello, how are you?";
        tr.output=L"\u0645\u0631\u062d\u0628\u0627";
        tr.preferred=tr.pair=L"en-ar";tr.create(L"Oryn translation test",442,356,false,0,0,true);tr.editor();
        tr.flow=s.flow;tr.show();drainFor(360);
        auto captureEditor=[&](Str filename){
            RECT b;GetClientRect(tr.h,&b);auto preview=canvas(b.right,b.bottom);
            {Graphics g(preview.get());auto dc=g.GetHDC();PrintWindow(tr.h,dc,PW_CLIENTONLY|2);g.ReleaseHDC(dc);}
            savePic(preview,dir/filename);
        };
        captureEditor(L"FlowTranslate.png");
        auto splitMouse=[&](UINT m,int y){SendMessageW(tr.h,m,0,MAKELPARAM(tr.px(180),tr.px(y+tr.header)));};
        splitMouse(WM_LBUTTONDOWN,tr.divider());splitMouse(WM_MOUSEMOVE,188);splitMouse(WM_LBUTTONUP,188);
        require(tr.divider()==188&&!tr.dragging,L"Divider drag");
        SetWindowPos(tr.h,nullptr,0,0,tr.px(560),tr.px(490),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        RECT editBounds;GetClientRect(tr.edit,&editBounds);
        require(tr.divider()>188&&editBounds.right==tr.px(tr.W-40)&&editBounds.bottom==tr.px(tr.divider()-61),L"Pane resize");
        SetWindowPos(tr.h,nullptr,0,0,tr.px(442),tr.px(356+tr.header),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        splitMouse(WM_LBUTTONDBLCLK,tr.divider());require(tr.splitAt==Translation::initialSplit,L"Divider reset");
        tr.resetResult();
        for(int k=0;k<40;k++)tr.output+=L"\u0627\u0644\u0646\u0635 \u0627\u0644\u0639\u0631\u0628\u064a  abc 123\n";
        tr.repaint();UpdateWindow(tr.h);
        require(tr.resultPane.limit>500,L"Long RTL text not scrollable");
        auto wheelOver=[&](int row){
            POINT pt{tr.px(50),tr.px(tr.header+row)};ClientToScreen(tr.h,&pt);
            SendMessageW(tr.h,WM_MOUSEWHEEL,MAKEWPARAM(0,-120),MAKELPARAM(pt.x,pt.y));UpdateWindow(tr.h);
        };
        wheelOver(60);require(!tr.resultPane.scroll&&!tr.sourcePane.scroll,L"Short source must stay still");
        wheelOver(155);require(tr.resultPane.scroll==40,L"Translation scroll");
        tr.original.body=tr.output;tr.setSource();tr.repaint();UpdateWindow(tr.h);
        wheelOver(60);require(SendMessageW(tr.edit,EM_GETFIRSTVISIBLELINE,0,0)>0&&tr.resultPane.scroll==40,L"Independent scroll");
        auto replaceInput=[&](const wchar_t* phrase){
            SendMessageW(tr.edit,EM_SETSEL,0,-1);
            SendMessageW(tr.edit,EM_REPLACESEL,TRUE,(LPARAM)phrase);
        };
        replaceInput(L"Hello");drainFor(110);
        require(!tr.busy&&tr.output.empty(),L"Wait for typing to settle");
        replaceInput(L"Hello world");drainFor(380);
        replaceInput(L"Hello, how are you?");drainFor(450);
        for(int i=0;i<200&&tr.busy;i++)drainFor(50);
        require(!tr.busy&&tr.original.body==L"Hello, how are you?"&&(tr.missing||arabicText(tr.output)),L"Live translation");
        log<<"Offline translation: "<<(tr.missing?"pair unavailable":"passed")<<endl;
        replaceInput(L"");drainFor(400);
        require(tr.output.empty()&&!tr.busy&&!tr.missing,L"Clear translation");
        captureEditor(L"FlowTranslateEmpty.png");
        UpdateWindow(tr.edit);
        splitMouse(WM_LBUTTONDOWN,tr.divider());
        for(int row=120;row<=190;row++)splitMouse(WM_MOUSEMOVE,row);
        require(tr.animationMessage()==Translation::splitFrame&&tr.divider()<190,L"Drag coalescing");
        SendMessageW(tr.h,WM_TIMER,Translation::splitFrame,0);
        RECT exposed{};GetUpdateRect(tr.edit,&exposed,FALSE);
        log<<"Divider "<<tr.divider()<<" invalid rows "<<exposed.top<<" to "<<exposed.bottom<<endl;
        require(tr.divider()==190&&!tr.animationMessage()&&exposed.top>=tr.px(24),L"Hint invalidated during drag");
        UpdateWindow(tr.edit);
        splitMouse(WM_MOUSEMOVE,120);SendMessageW(tr.h,WM_TIMER,Translation::splitFrame,0);
        require(tr.divider()==120&&!GetUpdateRect(tr.edit,nullptr,FALSE),L"Hint invalidated while shrinking");
        splitMouse(WM_LBUTTONUP,190);splitMouse(WM_LBUTTONDBLCLK,190);
        auto sampleText=canvas(500,90);
        {Graphics g(sampleText.get());g.Clear(Color::White);text(g,L"Hello world",{16,8,450,66},36,Color::Black,true);}
        tr.readImage(sampleText);
        require(tr.image&&!tr.original.body.empty()&&GetWindowTextLengthW(tr.edit)>0,L"Editable OCR");
        SendMessageW(tr.edit,EM_REPLACESEL,TRUE,(LPARAM)L"New ");
        require(!tr.image&&tr.original.boxes.empty(),L"Edited OCR detached from overlay");
        require(!(GetWindowLongW(tr.h,GWL_EXSTYLE)&WS_EX_TOPMOST),L"Standard panels must allow task switching");
        tr.close();drainFor(420,&tr);
        require(typography&&typography->widthOf(L"Choose files",15)>40,L"DirectWrite metrics unavailable");
        require(Typography::rightToLeft(L"123: \u0645\u0631\u062d\u0628\u0627 Oryn")&&
                !Typography::rightToLeft(L"Oryn \u0645\u0631\u062d\u0628\u0627"),L"Automatic paragraph direction");
        log<<"Menu text, mixed RTL and scrolling passed"<<endl;
        DestroyWindow(card);require(responsive,L"Backdrop did not respond");log<<"Passed"<<endl;return 0;
    }catch(Str& e){log<<utf8(e)<<endl;return 1;}
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR,int){
    instance=inst;SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    home=fs::current_path()/L"release";OleInitialize(nullptr);
    GdiplusStartupInput startup;ULONG_PTR token;GdiplusStartup(&token,&startup,nullptr);
    auto typeEngine=make_unique<ToolTypography>();
    int result=run();typeEngine.reset();GdiplusShutdown(token);OleUninitialize();return result;
}
