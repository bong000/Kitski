#pragma once
#include "Recorder.hpp"
#include "ShortcutConfig.hpp"
static void sendToNotes(HWND sender,Str words){
    auto tray=FindWindowW(L"Oryn.Native.Tray",L"Oryn");
    require(tray&&words.size()<=32767,L"Open Kitski and try again. A note holds up to 32,767 characters.");
    COPYDATASTRUCT data{0x4f52564e,DWORD(words.size()*sizeof(wchar_t)),words.data()};
    DWORD_PTR ok=0;
    require(SendMessageTimeoutW(tray,WM_COPYDATA,(WPARAM)sender,(LPARAM)&data,SMTO_ABORTIFHUNG,2000,&ok)&&ok,L"Could not open Notes.");
}
namespace Record {
struct Review:Look {
    atomic<bool> busy{false};thread task;Str failure,words;
    ~Review(){if(task.joinable())task.join();}
    void close()override{
        if(busy){cancelled=true;return;}
        Look::close();
    }
    void send(){sendToNotes(h,words);}
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==Protocol::RecordingUpdate){
            task.join();busy=false;cancelled=false;repaint();
            if(!failure.empty())report(failure);
            else if(!words.empty())send();
            return 0;
        }
        return Look::message(m,w,l);
    }
    void draw(Graphics& g)override{
        Look::draw(g);
        if(busy)text(g,L"Transcribing…",{225,H-47,W-365,46},13,muted,false,true);
    }
    void recordAction(int id)override{
        if(busy)return;
        if(player&&playing)togglePlayback();
        if(id==120)copyFiles(h,{file});
        if(id==121||id==122||id==123)ConvertPanel().start({file},id==121?L"Trim":id==122?L"Compress":L"GIF");
        if(id==125){
            wchar_t name[1024]{};lstrcpynW(name,file.filename().c_str(),1024);
            OPENFILENAMEW d{sizeof d};d.hwndOwner=h;d.lpstrFilter=L"MP4 video\0*.mp4\0";d.lpstrFile=name;
            d.nMaxFile=1024;d.lpstrDefExt=L"mp4";d.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
            if(GetSaveFileNameW(&d)&&file!=Path(name))require(CopyFileW(file.c_str(),name,FALSE),L"Could not save that copy.");
        }
        if(id==124){
            require(fs::exists(home/L"speech/whisper-cli.exe")&&fs::exists(home/L"speech/base.bin"),Components::speech);
            failure.clear();words.clear();cancelled=false;
            task=thread([this]{
                try{
                    Temp tmp;auto wav=tmp.root/L"track.wav",prefix=tmp.root/L"text";
                    require(!ff(file,{L"-vn",L"-ar",L"16000",L"-ac",L"1"},wav),L"No audio track. Enable microphone or system audio before recording.");
                    auto attempt=[&](bool gpu){
                        Path target=gpu?tmp.root/L"accelerated":prefix;
                        Args args={L"-t",L"4",L"-l",L"auto",L"-nt",L"-otxt",L"-of",target,L"-m",home/L"speech/base.bin",L"-f",wav};
                        if(!gpu)args.insert(args.begin(),L"-ng");
                        if(run(gpu?L"accel/whisper-vulkan":L"speech/whisper-cli",args,{},home/L"speech"))return false;
                        words=readText(target.wstring()+L".txt");
                        return true;
                    };
                    bool done=false;
                    if(Acceleration::speech(home,fs::file_size(wav))){
                        try{done=attempt(true)&&words.find_first_not_of(L" \r\n\t")!=Str::npos;}catch(const Str&){checkpoint();}
                    }
                    require(done||attempt(false),L"Transcription failed.");
                    require(words.find_first_not_of(L" \r\n\t")!=Str::npos,L"No speech detected.");
                }catch(const Str& e){failure=e;}catch(...){failure=L"Transcription failed.";}
                PostMessageW(h,Protocol::RecordingUpdate,0,0);
            });
            busy=true;repaint();
        }
    }
};
struct Pill:ToolView {
    Str stopLabel=L"Stop and save";
    Session session;
    int reported=-1;
    Str toolName(int id)override{
        if(id==1)return session.paused?L"Resume":L"Pause";
        return id==2?stopLabel:L"Annotate";
    }
    void draw(Graphics& g)override{
        SolidBrush mark(session.paused?Color(255,255,204,119):Color(255,255,83,99));
        g.FillEllipse(&mark,14,16,8,8);
        if(session.stop||!session.ready){text(g,session.stop?L"Saving…":L"Preparing…",{30,0,110,40},14,ink);toolChip(*this,g,2,115,{158,3,32,34},false,3);return;}
        auto n=session.frames/session.fps;
        wchar_t stamp[28];swprintf(stamp,28,L"%02d:%02d",n/60,n%60);
        text(g,stamp,{31,0,60,40},14,ink,true);
        toolChip(*this,g,3,PenTool,{90,3,32,34},false,3);
        toolChip(*this,g,1,session.paused?84:37,{124,3,32,34},false,3);
        toolChip(*this,g,2,115,{158,3,32,34},false,3);
    }
    void click(int id)override{
        if(id==2){session.requestStop();repaint();return;}
        if(session.stop||!session.ready)return;
        if(id==1){session.paused=!session.paused;SetEvent(session.wake);repaint();}
        if(id==3){
            auto ink=FindWindowW(L"Oryn.LiveInk",L"Live Ink");
            if(ink)PostMessageW(ink,Protocol::ToggleInk,0,0);
            else ShellExecuteW(nullptr,L"open",(home/L"Oryn.UI.exe").c_str(),L"14",home.c_str(),SW_SHOWNORMAL);
        }
    }
    void close()override{click(2);}
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_TIMER&&w==12){
            if(session.done){KillTimer(h,12);hideTip();finish();return 0;}
            int n=session.ready?session.frames/session.fps:-1;
            if(n!=reported){reported=n;repaint();}
            return 0;
        }
        if(m==WM_HOTKEY){click(2);return 0;}
        if(m==WM_LBUTTONDOWN&&GET_X_LPARAM(l)<90){SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,0);return 0;}
        track(m,l,w);return View::message(m,w,l);
    }
    void start(Rect box,bool voice,bool audio,bool fast,bool gif=false){
        binary(L"ffmpeg");
        wchar_t videos[MAX_PATH]{};require(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_MYVIDEO|CSIDL_FLAG_CREATE,nullptr,0,videos)),L"Videos folder unavailable.");
        auto dir=Path(videos)/L"Oryn";fs::create_directories(dir);
        SYSTEMTIME t;GetLocalTime(&t);wchar_t filename[96]{};
        swprintf(filename,96,L"Recording %04d-%02d-%02d %02d.%02d.%02d.mp4",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
        session.area=box;session.fps=fast?60:30;session.microphone=voice;session.system=audio;
        POINT pt{box.X+box.Width/2,box.Y+box.Height/2};
        MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi);
        auto r=mi.rcWork;
        create(L"Kitski Recording",198,40,true,(r.left+r.right-198)/2,r.bottom-64);
        rounded(36);
        require(SetWindowDisplayAffinity(h,0x11),L"Windows could not hide recording controls from capture.");
        require(SetTimer(h,12,100,nullptr)!=0,L"Unable to start recording controls.");
        auto binding=Keys::read(Keys::get(Protocol::StopRecording));
        if(!(binding&Keys::disabled)&&Keys::bind(h,Protocol::StopRecording,binding))
            stopLabel+=L" ("+Keys::label(binding)+L")";
        unique_ptr<Temp> work;
        if(gif){work=make_unique<Temp>();session.transient=true;}
        show();DwmFlush();session.launch(available((gif?work->root:dir)/filename));loop();UnregisterHotKey(h,Protocol::StopRecording);
        if(!session.done)return;
        session.worker.join();require(session.error.empty(),session.error);
        if(!session.result.empty()){
            if(gif){ConvertPanel panel;panel.job.outputFolder=dir;panel.start({session.result},L"GIF");return;}
            Review review;review.recorded=true;review.pic=std::move(session.poster);review.start(session.result);
        }
    }
};
#ifdef ORYN_ENABLE_TESTS
static int check(){
    try{
        Temp sample;Pill bar;auto& s=bar.session;s.area={0,0,1920,1080};s.fps=60;
        bar.create(L"Kitski Record Test",198,40,true,100,100);
        require(SetWindowDisplayAffinity(bar.h,0x11),L"Exclude controls");
        bar.show();
        DWORD affinity=0;require(GetWindowDisplayAffinity(bar.h,&affinity)&&affinity==0x11,L"Control affinity");
        s.launch(sample.root/L"check.mp4",true);
        auto until=seconds()+20;
        while(!s.done&&s.frames<8&&seconds()<until)Sleep(5);
        require(!s.done&&s.ready,L"Test encoder failed");
        bar.click(1);Sleep(100);int frozen=s.frames;Sleep(120);
        require(s.paused&&frozen==s.frames,L"Pause");
        bar.click(1);s.worker.join();
        require(s.error.empty()&&s.frames>=60,L"Resume failed: "+s.error);
        bar.finish();
        auto checks=home/L"checks";fs::create_directories(checks);
        writeText(checks/L"record-stats.txt",to_wstring(s.captured)+L" capture samples, "+to_wstring(s.frames)+L" output frames");
        require(CopyFileW(s.result.c_str(),(checks/L"RecordTest.mp4").c_str(),FALSE),L"Test copy failed "+s.result.wstring());
        auto gif=sample.root/L"test.gif",trim=sample.root/L"trim.mp4";
        media(s.result,trim,true,L"Trim",L"0.1,0.6");
        media(s.result,gif,true,L"GIF",L"");
        require(fs::file_size(gif)&&fs::file_size(trim),L"Recording export");
        require(s.poster&&s.poster->GetWidth()==960&&s.poster->GetHeight()==540,L"Recording poster");
        Color samplePixel;s.poster->GetPixel(5,20,&samplePixel);
        require(samplePixel.GetR()>200,L"Poster used encoder warmup");
        struct PlayerCheck:Review{
            int step=0;bool passed=false;
            LRESULT message(UINT m,WPARAM w,LPARAM l)override{
                if(m==WM_TIMER&&w==171){
                    if(step==0&&player&&posterVisible()&&hit(W/2,H/2)==4){
                        SendMessageW(h,WM_LBUTTONUP,0,MAKELPARAM(px(W/2),px(header+H/2)));
                    }else if(step==1&&playing&&IsWindowVisible(media)){
                        SendMessageW(media,WM_LBUTTONUP,0,MAKELPARAM(50,50));
                    }else if(step==2&&!playing){
                        SendMessageW(h,WM_KEYDOWN,VK_SPACE,0);
                        SetTimer(h,171,1800,nullptr);
                    }else{
                        passed=step==3&&!playing&&posterVisible();KillTimer(h,171);close();
                    }
                    ++step;return 0;
                }
                return Review::message(m,w,l);
            }
            void draw(Graphics& g)override{
                Review::draw(g);if(!step)SetTimer(h,171,250,nullptr);
            }
        } check;
        check.recorded=true;check.pic=s.poster;check.start(s.result);
        require(check.passed,L"Click recording poster to play and video to pause");
        Review review;review.recorded=true;review.W=810;review.H=574;
        auto preview=canvas(810,574);{Graphics g(preview.get());review.drawControls(g);}
        require(review.hit(60,545)==121&&review.hit(100,545)==122&&review.hit(140,545)==124&&review.hit(180,545)==123&&review.hit(680,545)==120,L"Recording controls");
        Capture c;c.W=900;c.H=400;c.monitor={0,0,306,110};
        auto top=canvas(306,110);
        {Graphics g(top.get());g.Clear(Color(255,56,67,84));g.SetSmoothingMode(SmoothingModeAntiAlias);c.modeToolbar(g);}
        savePic(top,checks/L"CaptureTop.png");
        require(c.hit(204,55)==110&&c.hit(250,55)==44,L"Initial recording button");
        c.click(c.hit(204,55));
        require(c.video&&c.selecting&&!c.record&&!c.voice&&!c.sound,L"Record armed");
        c.click(110);
        c.afterSelection=90;require(!c.offerRecord(),L"OCR toolbar");c.afterSelection=0;
        c.hits.clear();c.monitor={0,0,900,400};c.select({0,0,900,300});
        c.click(110);c.click(111);c.click(112);c.click(113);
        require(c.video&&c.voice&&c.sound&&c.fast,L"Capture switches");
        auto image=canvas(900,400);
        {Graphics g(image.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);c.toolbar(g);}
        savePic(image,checks/L"RecordToolbar.png");
        return 0;
    }catch(const Str& e){writeText(home/L"checks/record-error.txt",e);}catch(const exception& e){writeText(home/L"checks/record-error.txt",wide(e.what()));return 2;}catch(...){return 3;}return 1;
}
#endif
}
