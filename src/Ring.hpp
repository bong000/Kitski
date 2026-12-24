#pragma once
#include "Home.hpp"
static HWND ring,previous;
static Painter paint;
static Backdrop glass;
static Files files;
static wstring kind,page;
static std::array<wstring,8> actions,rootActions;
static int slots=8;
static float level[8],searchHover=0;
static constexpr int searchHot=-3;
static int hot=-1,pressedSlot=-1;
static double pressedAt=0,switchedAt=0;
static constexpr double pressMs=58,switchMs=96;
static bool dragging,visible,frosted,waiting,testing;
static double actionsReady=0;
static constexpr double actionFadeMs=65;
static bool convertOnSelection=false;
static POINT pos;
static DWORD generation;
static bool pristine=false,lastAwake,lastFrost;
static wstring lastPage;
static UINT monitorDpi(HMONITOR monitor){
    using Fn=HRESULT(WINAPI*)(HMONITOR,int,UINT*,UINT*);
    static auto fn=(Fn)GetProcAddress(LoadLibraryExW(L"shcore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32),"GetDpiForMonitor");
    UINT x,y;return fn&&SUCCEEDED(fn(monitor,0,&x,&y))?x:GetDpiForSystem();
}
static HANDLE frameTimer;
static HMONITOR pacedDisplay=nullptr;
static double framePeriod=1000./120,nextFrame=0;
static void paceDisplay(HMONITOR monitor){
    if(pacedDisplay==monitor)return;
    MONITORINFOEXW info{};info.cbSize=sizeof info;
    DEVMODEW mode{};mode.dmSize=sizeof mode;
    double hz=120;
    if(GetMonitorInfoW(monitor,&info)&&EnumDisplaySettingsW(info.szDevice,ENUM_CURRENT_SETTINGS,&mode)
       &&mode.dmDisplayFrequency>1)hz=std::clamp(double(mode.dmDisplayFrequency),60.,240.);
    framePeriod=1000./hz;
    pacedDisplay=monitor;
}
static double started=0,tick=0;
static float reveal=1;
static bool queuedFrame=false;
static double departing=0;
static void depart();
static int frameCount;
static double nowMs(){
    static const double frequency=[](){LARGE_INTEGER f;QueryPerformanceFrequency(&f);return double(f.QuadPart);}();
    LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart*1000./frequency;
}
static void requestFrame(){
    if(queuedFrame||(!visible&&!departing))return;
    queuedFrame=true;
    // Advance from the last deadline, not from the end of the previous
    // wake-up. Skip missed slots rather than drawing a burst of stale frames.
    double now=nowMs();
    if(!nextFrame)nextFrame=now;
    nextFrame+=framePeriod;
    if(nextFrame<now+framePeriod*.5)nextFrame=now+framePeriod;
    LARGE_INTEGER delay;delay.QuadPart=-LONGLONG((nextFrame-now)*10000);
    if((!frameTimer||!SetWaitableTimer(frameTimer,&delay,0,nullptr,nullptr,FALSE))&&!SetTimer(ring,1,10,nullptr))
        PostMessageW(ring,WM_TIMER,1,0);
}
static void cancelFrame(){
    if(frameTimer)CancelWaitableTimer(frameTimer);
    KillTimer(ring,1);queuedFrame=false;nextFrame=0;
}
static const wchar_t* caption(const wstring& id){
    if(id==L"WebSave")return L"Save link";
    if(id==L"WebCopy")return L"Copy clean";
    if(id==L"WebDownload")return L"Download";
    if(id==L"WebNote")return L"Clip note";
    if(id==L"Cutout")return L"Cutout";
    if(id==L"Smart")return L"Smart paste";
    if(id==L"PasteFile")return L"Paste file";
    if(id==L"Scan")return L"Read QR";
    if(id==L"Searchable")return L"Searchable";
    if(id==L"BatchOCR")return files.size()>1?L"Batch OCR":L"Save text";
    if(id==L"TableFile")return L"Table";
    if(id==L"ScanDocument")return L"Scan page";
    if(id==L"OCR")return L"Copy text";
    if(id==L"Pixels")return L"Copy image";
    if(id==L"Contact")return L"Page grid";
    if(id==L"Pages")return L"Edit PDF";
    if(id==L"ImageEditor")return L"Edit image";
    if(id==L"VideoEditor")return L"Edit video";
    if(id==L"Level")return L"Level audio";
    if(id==L"Plain")return L"Plain text";
    if(id==L"Count")return L"Word count";
    if(id==L"Pick:Sign")return L"Sign";
    if(id==L"Universal")return L"Convert";
    if(id==L"PreviewFile")return L"Quick Look";
    
    static const std::pair<const wchar_t*,const wchar_t*> names[]={
        {L"NewTab",L"New tab"},{L"Contents",L"Copy text"},{L"Stats",L"Word count"},
        {L"Collect",L"Copy files"},{L"Copy",L"Copy to"},{L"Path",L"Copy path"},{L"Name",L"Copy name"},
        {L"Mono",L"Grayscale"},{L"Colour",L"Pick colour"},{L"Awake",L"Stay awake"},{L"Rest",L"Allow sleep"}};
    for(auto p:names)if(id==p.first)return p.second;
    for(auto& t:Home::catalog)if(id==t.op)return t.title;
    return id.c_str();
}
static bool ext(const wstring& f,const wchar_t* list){return PathMatchSpecW(f.c_str(),list);}
static wstring classify(const Files& group){
    if(group.empty())return L"Quick tools";
    static const std::pair<const wchar_t*,const wchar_t*> kinds[]={
        {L"Images",L"*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.tif;*.tiff;*.webp;*.avif;*.svg;*.heic;*.heif;*.ico;*.jpe"},
        {L"Code",L"*.json;*.js;*.jsx;*.ts;*.tsx;*.cs;*.cpp;*.py;*.html;*.css;*.xml;*.yaml;*.yml;*.md;*.markdown;*.tsv;*.txt;*.log;*.csv;*.rs;*.go;*.sql;*.toml;*.c;*.h;*.java"},
        {L"Office",L"*.doc;*.docx;*.xls;*.xlsx;*.ppt;*.pptx;*.rtf;*.ods;*.odt;*.odp"},
        {L"Video",L"*.mp4;*.avi;*.webm;*.mkv;*.mov;*.m4v;*.wmv;*.mpg;*.mpeg"},
        {L"Audio",L"*.wav;*.mp3;*.aac;*.flac;*.ogg;*.m4a;*.opus;*.wma;*.aiff"},{L"PDF",L"*.pdf"}};
    wstring result;
    for(auto& p:group){
        wstring k=L"Files";
        DWORD attr=GetFileAttributesW(p.c_str());
        if(attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_DIRECTORY))k=L"Folders";
        else for(auto t:kinds)if(ext(p,t.second)){k=t.first;break;}
        if(result.empty())result=k;else if(k!=result)return L"Files";
    }
    return result;
}
static void menu(const wstring& name){
    pressedSlot=-1;switchedAt=0;
    page=name;hot=-1;searchHover=0;std::fill_n(level,8,0.f);
    // Keep search available while Explorer resolves the selection.
    if(waiting){slots=0;actions.fill(L"");rootActions=actions;return;}
    if(page==kind&&kind==L"Quick tools"){
        slots=8;
        for(int i=0;i<8;i++){
            auto op=Home::catalog[Home::current[i]].op;
            actions[i]=awake&&!wcscmp(op,L"Awake")?L"Rest":op;
        }
        rootActions=actions;return;
    }
    if(page==L"Tools"){
        auto layout=Home::resolve(Home::tools,Home::current);
        actions.fill(L"");slots=0;
        for(auto id:layout){
            wstring op=Home::catalog[id].op;
            if(awake&&op==L"Awake")op=L"Rest";
            if(std::find(rootActions.begin(),rootActions.end(),op)==rootActions.end())actions[slots++]=op;
        }
        return;
    }
    bool multi=files.size()>1;
    const wchar_t* keys=
        page==L"Browser"?L"WebSave Capture WebDownload WebCopy Shelf Translate WebNote Tools":
        page==L"Images"?(multi?L"Universal Compress Resize Extract Edit Collage Cutout Files":L"Universal Compress Cutout Crop ImageEditor Extract Preview Files"):
        page==L"PDF"?L"Universal Pages Preview Extract Shelf Files":
        page==L"Video"?(multi?L"Universal Compress Preview Files":L"Universal Compress VideoEditor Preview Files"):
        page==L"Extract"?(kind==L"PDF"?(multi?L"BatchOCR Contact":L"BatchOCR TableFile Contact"):
            multi?L"BatchOCR ScanDocument":L"OCR TableFile ScanDocument Scan"):
        page==L"Edit"?(files.size()==2?L"Crop Mirror Mono Rotate Compare":L"Crop Mirror Mono Rotate"):
        page==L"Audio"?L"Universal Compress Trim Speed Level Preview Files":
        page==L"Files"?L"Shelf Preview ZIP Rename Path Copy More Reveal":
        page==L"Folders"?L"PasteFile Shelf Preview Terminal Rename Path Storage Reveal":
        page==L"Code"?(std::all_of(files.begin(),files.end(),[](auto& p){return ext(p,L"*.json");})?
           L"Universal Preview Shelf Format Minify Path SHA256 Files":
           std::all_of(files.begin(),files.end(),[](auto& p){return ext(p,L"*.csv;*.tsv;*.md;*.markdown");})?
           L"Universal Preview Shelf Stats Contents Path SHA256 Files":L"Preview Shelf Terminal Stats Contents Path SHA256 Files"):
        page==L"Office"?L"Universal Sign Preview Shelf ZIP Files":
        page==L"More"?L"Duplicate Name SHA256 Collect Info":
        L"Notes Capture Annotate Shelf Clipboard Music Translate Tools";
    std::wistringstream stream(keys);
    actions.fill(L"");slots=0;
    for(wstring k;slots<8&&stream>>k;){
        if(k==L"Awake"&&awake)k=L"Rest";
        if(page!=kind&&std::find(rootActions.begin(),rootActions.end(),k)!=rootActions.end())continue;
        if(k==L"Rename"&&multi&&kind==L"Folders")continue;
        actions[slots++]=k;
    }
    if(page==kind)rootActions=actions;
}
#include "Palette.hpp"
static void renderOnce(){
    pristine=!waiting&&!actionsReady&&!palette.active&&!palette.mix&&reveal==(paint.motion?0.f:1.f)&&files.empty()&&page==kind&&hot==-1&&searchHover==0&&std::all_of(level,level+8,[](float a){return a==0;});
    lastPage=page;lastAwake=awake;lastFrost=frosted;
    paint.zoom=.935f+.065f*reveal;
    paint.begin(frosted,palette.mix,palette.height);
    if(palette.mix>=.34f){
        palette.draw();paint.end();return;
    }
    paint.opacity=1-palette.mix/.34f;
    float centerOpacity=paint.opacity;
    if(actionsReady){
        float remaining=std::clamp(1.f-float((nowMs()-actionsReady)/actionFadeMs),0.f,1.f);
        paint.opacity*=1-remaining*remaining*remaining;
    }
    float press=0,spread=1;
    if(pressedSlot>=0){
        float t=std::clamp(float((nowMs()-pressedAt)/pressMs),0.f,1.f);
        press=1-.72f*(1-t)*(1-t);
    }
    if(switchedAt){
        float t=std::clamp(float((nowMs()-switchedAt)/switchMs),0.f,1.f);
        float remaining=(1-t)*(1-t)*(1-t);
        spread-=.075f*remaining;paint.opacity*=1-.8f*remaining;
    }
    for(int i=0;i<slots;i++)paint.item(i,slots,Home::icon(actions[i]),caption(actions[i]),level[i],i==pressedSlot?press:0,spread);
    paint.opacity=centerOpacity;
    if(page!=kind)paint.center(L"Back",L"Back");
    else if(dragging&&!files.empty())paint.center(L"Shelf",L"File shelf");
    else if(paint.thumb&&kind==L"Images"&&searchHover<.01f)
        paint.center(L"Images",L"Search");
    else paint.center(L"",L"",searchHover);
    paint.opacity=1;
}
static void render(){
    renderOnce();
    if(paint.recovered){paint.prepare();renderOnce();}
}
// Leave some live detail visible through Bubble. Return to full blur
// as the search list opens so text keeps its contrast.
static float backdropOpacity(){
    return paint.look.style==Appearance::Liquid?1.f-.34f*(1-paint.alpha)*(1-palette.mix):1.f;
}
static float ringOpacity(){
    return .16f+.84f*reveal*reveal*(3-2*reveal);
}
static float glassOpacity(){
    return (.4f+.6f*reveal)*backdropOpacity();
}
static bool present(){
    float alpha=ringOpacity();
    if(frosted)glass.reveal(paint.zoom,glassOpacity(),palette.mix,palette.height);
    return paint.present(ring,pos,BYTE(255*alpha+.5f));
}
static void redraw(){render();if(visible)present();}
static void switchPage(const wstring& name){
    menu(name);
    if(visible&&paint.motion&&!testing){switchedAt=nowMs();requestFrame();}
    redraw();
}
static void animate(){
    queuedFrame=false;KillTimer(ring,1);
    if(departing){depart();return;}
    if(!visible)return;
    double now=nowMs();
    float step=std::clamp(float((now-tick)/80),.01f,1.f);tick=now;
    float u=std::clamp(float((now-started)/130),0.f,1.f);
    // Keep movement visible in the second half even on a 60 Hz panel.
    reveal=u*(2-u);
    bool more=reveal<1||(pressedSlot>=0&&now-pressedAt<pressMs);
    if(switchedAt){if(now-switchedAt<switchMs)more=true;else switchedAt=0;}
    if(actionsReady){if(now-actionsReady<actionFadeMs)more=true;else actionsReady=0;}
    if((palette.active||palette.mix)&&palette.step(now))more=true;
    for(int i=0;i<8;i++){
        float& v=level[i];v=i==hot?std::min(1.f,v+step):std::max(0.f,v-step);
        if(v>0&&v<1)more=true;
    }
    searchHover=hot==searchHot?std::min(1.f,searchHover+step*.72f):std::max(0.f,searchHover-step*.72f);
    if(searchHover>0&&searchHover<1)more=true;
    if(more)requestFrame();else nextFrame=0;
    redraw();frameCount++;
}
static HANDLE playerTimer=nullptr;
static HWND playerWindow=nullptr;
static void dispatchWait(){
    HANDLE handles[3];DWORD n=0;
    // Windows returns the first ready handle. Rotate priority so a slow
    // companion or player frame can't continually starve the ring.
    static HANDLE lastServed=nullptr;
    if(frameTimer&&queuedFrame)handles[n++]=frameTimer;
    if(DockMotion::count)handles[n++]=DockMotion::timer;
    if(playerTimer&&playerWindow)handles[n++]=playerTimer;
    if(n>1){
        auto last=std::find(handles,handles+n,lastServed);
        if(last!=handles+n)std::rotate(handles,last+1,handles+n);
    }
    DWORD ready=MsgWaitForMultipleObjectsEx(n,handles,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    if(ready==WAIT_FAILED){
        // Keep input responsive without spinning if Windows rejects a wait handle.
        MsgWaitForMultipleObjectsEx(0,nullptr,16,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        return;
    }
    DWORD i=ready-WAIT_OBJECT_0;
    if(i>=n)return;
    lastServed=handles[i];
    if(handles[i]==DockMotion::timer)DockMotion::tick();
    else if(handles[i]==playerTimer)SendMessageW(playerWindow,Protocol::MediaPulse,0,0);
    else animate();
}
static void selectItem(int next){
    if(next==hot)return;
    hot=next;
    if(paint.motion){
        if(!queuedFrame)tick=nowMs();
        requestFrame();
    }else{
        searchHover=hot==searchHot?1.f:0.f;
        for(int i=0;i<8;i++)level[i]=i==hot;
        redraw();
    }
}
static int hit(POINT p){
    float x=p.x/paint.scale-180,y=p.y/paint.scale-180;
    float r=x*x+y*y;
    if(r<69*69)return -1;
    if(r>172*172)return -2;
    if(slots<=0)return -4;
    return (int(round(atan2(x,-y)*slots/6.28318530718))+slots)%slots;
}
// While hidden, reuse the existing DIB for the next opening frame.
static void prime(bool forBrowser){
    if(visible)return;
    reveal=paint.motion?0.f:1.f;
    menu(kind=forBrowser?L"Browser":L"Quick tools");
    render();
    // Upload the initial frame while hidden. A warm open only repositions and shows it.
    if(!present())pristine=false;
}
static float departureBlur=1,departureInk=1;
static void finishDeparture(){
    if(departing)cancelFrame();
    departing=0;glass.hide();
    ShowWindow(ring,SW_HIDE);
    Companion::ringChanged();
    // Bubble always needs a fresh lens at the next cursor position.
    // Don't draw and upload an invisible frame that will be discarded.
    if(!testing&&!(frosted&&paint.look.style==Appearance::Liquid))
        PostMessageW(ring,Protocol::PrimeRing,kind==L"Browser",generation);
}
static void depart(){
    if(!departing)return;
    float t=std::min(1.f,float(nowMs()-departing)/128.f);
    if(t>=1){finishDeparture();return;}
    requestFrame();
    float a=1-t*t*(3-2*t);
    if(frosted)glass.fade(a*departureBlur);
    paint.present(ring,pos,BYTE(a*departureInk*255));
}
static void dismiss(){
    if(!visible)return;
    KillTimer(ring,8);
    if(ShortcutTip::owner==ring)ShortcutTip::clear();
    departureBlur=glassOpacity();departureInk=ringOpacity();
    palette.reset();visible=dragging=waiting=false;actionsReady=0;generation++;
    cancelFrame();KillTimer(ring,2);
    if(paint.look.style==Appearance::Liquid){paint.finish.Reset();paint.clearLens();pristine=false;}
    paint.thumb.Reset();Files().swap(files);
    if(departing)requestFrame();else finishDeparture();
}
static void dismissSmooth(){
    if(visible&&!dragging&&!testing&&paint.motion&&!departing)departing=nowMs();
    dismiss();
}
static void applyAppearance(){
    if(departing)finishDeparture();
    if(!paint.rt)return;
    if(visible)dismiss();
    paint.theme();
    if(!paint.opaque)glass.init();
    frosted=!paint.opaque&&glass.resize(paint.side-2*MulDiv(paint.side,9,360));
    if(paint.look.style!=Appearance::Liquid)paint.prepare();
    pristine=false;
    prime(false);
}
static void execute(wstring op){
    if(waiting&&op==L"Universal"){convertOnSelection=true;return;}
    if(op==L"Browser"){
        palette.reset();dragging=false;files.clear();
        SetForegroundWindow(ring);switchPage(kind=L"Browser");return;
    }
    if(op==L"Files"||op==L"Extract"||op==L"Edit"||op==L"Tools"||op==L"More"){
        if(palette.active)palette.reset();
        dragging=false;SetForegroundWindow(ring);switchPage(op);return;
    }
    if(visible&&!testing&&!dragging){
        SearchUsage::used(op);
        int picked=0;
        while(picked<slots&&actions[picked]!=op)++picked;
        float a=picked*6.2831853f/std::max(1,slots);
        float radius=palette.active||picked==slots?0.f:slots<6?110.f:116.f;
        POINT pt{pos.x+LONG((180+radius*sinf(a))*paint.scale),pos.y+LONG((180-radius*cosf(a)-(radius?10:0))*paint.scale)};
        Flow::publish(host,pt);
        // Do not leave any ring pixels in screen samples or focus-sensitive commands.
        if(paint.motion&&!palette.active&&(op==L"Notes"||op==L"Timer"||op==L"Annotate"||op==L"Shelf"||op==L"Clipboard"||op==L"Appearance"||op==L"Customize"||
            op==L"Storage"||op==L"ImageEditor"||op==L"VideoEditor"||op==L"Packs"||op==L"Signature"||op==L"Preview"||op==L"Universal"||op==L"Compress"||
            op==L"Pick:Sign"||op==L"Pick:Rename"||op==L"Rename"||op==L"Sign"||op==L"Compare"||op==L"Crop"||op==L"Cutout"||op==L"CutClipboard"||op==L"MakeQR"))
            departing=nowMs();
    }
    if(op==L"Translate"){auto source=previous;dismiss();if(IsWindow(source)){SetForegroundWindow(source);standalone(Protocol::Translate,source);}return;}
    if(op==L"QuickRecord"){dismiss();standalone(Protocol::Record);return;}
    if(op==L"Notes"){dismiss();action(NOTES);return;}
    if(op==L"Music"){dismiss();action(Protocol::Music);return;}
    if(op==L"Mixer"||op==L"Keys"){dismiss();action(op==L"Mixer"?Protocol::Mixer:Protocol::Shortcuts);return;}
    if(op==L"Peek"){
        auto target=previous;dismiss();
        if(!Keys::get(Protocol::Peek).active&&!Keys::get(Protocol::PinPeek).active){action(Protocol::Shortcuts);return;}
        if(IsWindow(target))SetForegroundWindow(target);
        Peek::begin(target,false);return;
    }
    if(op==L"Settings"){dismiss();action(Protocol::Settings);return;}
    if(op==L"Companion"){dismiss();settingsWindow(4,6);return;}
    if(op==L"CustomizeTools"){dismiss();settingsWindow(2,1);return;}
    if(op==L"Customize"){dismiss();action(Protocol::Customize);return;}
    if(op==L"Appearance"){dismiss();action(Protocol::Appearance);return;}
    if(op==L"Packs"){dismiss();action(Protocol::Packs);return;}
    static const wchar_t* direct[]={L"ReadScreen",L"ReadQR",L"Present",L"Magnify",L"Spotlight",L"Laser",L"Board",L"FadeInk"};
    for(int i=0;i<_countof(direct);i++)if(op==direct[i]){dismiss();standalone(i<2?Protocol::ReadScreen+i:Protocol::Present+i-2);return;}
    if(op==L"Alarm"){
        dismiss();
        if(Countdown::clock.state==Countdown::Clock::Ready)Countdown::alarm.mode=true;
        Countdown::open();return;
    }
    if(op==L"Ruler"){dismiss();standalone(Protocol::Ruler);return;}
    if(op==L"Browse"){dismiss();browse();return;}
    if(op==L"Awake"||op==L"Rest"||op==L"Timer"){dismiss();action(op==L"Timer"?COUNTDOWN:AWAKE);return;}
    if(op==L"PreviewFile"){dismiss();launch(LOOK);return;}
    if(op==L"Capture"||op==L"Colour"||op==L"Annotate"){dismiss();standalone(op==L"Capture"?Protocol::Capture:op==L"Colour"?Protocol::Picker:Protocol::LiveInk);return;}
    if(op==L"Compress"&&kind!=L"Audio"&&kind!=L"Video"&&kind!=L"Images")files.clear();
    pending=op+L"\n"+std::to_wstring((uintptr_t)previous);
    for(auto& file:files)pending+=L"\n"+file;
    auto source=previous;
    dismiss();
    if(op.rfind(L"Web",0)==0&&IsWindow(source))SetForegroundWindow(source);
    launch(Protocol::Dispatch);
}
static void choose(int index){
    if(index<0){
        if(page!=kind){switchPage(page==L"More"?L"Files":kind);}
        else dismissSmooth();
    }else if(index<slots&&(!waiting||actions[index]==L"Universal"))execute(actions[index]);
}
#include "Explorer.hpp"
#include "ShellJob.hpp"
static LocalSearch::AppsList LocalSearch::brokerApps(){
    Lookup job{0,nullptr,{},Task::Apps};
    AppsList list;
    if(!runShell(job))return list;
    for(size_t i=1;i<job.paths.size();i+=2){
        auto& bytes=job.paths[i];auto& title=job.paths[i-1];
        if(bytes.size()<2||bytes.size()>65535)continue;
        Pidl id((ITEMIDLIST*)CoTaskMemAlloc(bytes.size()),CoTaskMemFree);
        if(!id)break;
        auto data=(BYTE*)id.get();
        for(size_t j=0;j<bytes.size();j++)data[j]=BYTE(bytes[j]-1);
        size_t at=0;
        while(at+2<=bytes.size()){
            USHORT n;memcpy(&n,data+at,2);
            if(!n){
                if(at+2==bytes.size())list.push_back({{App,title,{},id},lower(title)});
                break;
            }
            if(n<2)break;
            at+=n;
        }
    }
    return list;
}
static void openRing(int,Files);
static bool choosing=false;
static std::mutex resultGuard;
static std::vector<std::unique_ptr<Lookup>> shellResults;
static DWORD WINAPI lookupWorker(void* arg){
    std::unique_ptr<Lookup> job((Lookup*)arg);
    job->success=runShell(*job);
    if(job->success&&job->task==Task::Selection)job->type=classify(job->paths);
    {std::lock_guard<std::mutex> lock(resultGuard);shellResults.push_back(std::move(job));}
    PostMessageW(host,Protocol::ShellResult,0,0);
    return 0;
}
static void launchLookup(Task task,HWND fg=nullptr){
    auto job=new Lookup{generation,fg,task==Task::Thumbnail?Files{files.front()}:Files{},task};
    if(!QueueUserWorkItem(lookupWorker,job,WT_EXECUTEDEFAULT)){
        delete job;if(task==Task::Choose)choosing=false;else waiting=false;
    }
}
static void lookup(HWND fg){launchLookup(Task::Selection,fg);}
static void thumb(){
#ifdef PROFILE_MEMORY
    if(!dragging&&kind==L"Images"&&files.size()==1)launchLookup(Task::Thumbnail);
#else
    if(!dragging&&!testing&&kind==L"Images"&&files.size()==1)SetTimer(ring,8,260,nullptr);
#endif
}
static void resolveSelection(Files paths,wstring type){
    waiting=false;
    if(!paths.empty()){files=std::move(paths);kind=std::move(type);}
    menu(kind);
    if(convertOnSelection){convertOnSelection=false;execute(L"Universal");return;}
    if(palette.active){palette.collect();requestFrame();}
    else if(paint.motion){actionsReady=nowMs();requestFrame();}
    redraw();thumb();
}
static void pump(){
    std::unique_ptr<Lookup> job;
    {std::lock_guard<std::mutex> lock(resultGuard);
     if(shellResults.empty())return;
     job=std::move(shellResults.back());shellResults.pop_back();}
    if(!job)return;
    if(job->task==Task::Choose){
        choosing=false;
#ifdef PROFILE_MEMORY
        if(!job->success||job->paths.size()!=1||job->paths[0].size()!=6000)ExitProcess(12);
        job->paths.clear();
#endif
        if(!job->success)note(L"Could not open this file selection.");
        else if(!job->paths.empty()&&!visible&&job->token==generation)openRing(RING,std::move(job->paths));
        return;
    }
    if(!visible||generation!=job->token)return;
#ifdef PROFILE_MEMORY
    if(job->task==Task::Thumbnail&&!job->success)ExitProcess(13);
#endif
    if(job->fg){
        if(waiting)resolveSelection(std::move(job->paths),std::move(job->type));
    }else if(!job->pixels.empty()){paint.thumbnail(job->width,job->height,job->pixels);redraw();}
}
// Resolve installed browsers once. Never inspect browser profiles or page contents here.
static std::vector<wstring> registeredBrowsers;
static void loadBrowsers(){
    registeredBrowsers.clear();
    for(auto hive:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE})for(auto view:{KEY_WOW64_64KEY,KEY_WOW64_32KEY}){
        HKEY clients=nullptr;
        if(RegOpenKeyExW(hive,L"Software\\Clients\\StartMenuInternet",0,KEY_READ|view,&clients)!=ERROR_SUCCESS)continue;
        for(DWORD i=0;i<256;++i){
            wchar_t key[256]{},command[2048]{};DWORD size=sizeof command;
            if(RegEnumKeyW(clients,i,key,256)!=ERROR_SUCCESS)break;
            auto sub=wstring(key)+L"\\shell\\open\\command";
            if(RegGetValueW(clients,sub.c_str(),nullptr,RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ,nullptr,command,&size)!=ERROR_SUCCESS)continue;
            PathRemoveArgsW(command);PathUnquoteSpacesW(command);
            if(!PathIsRelativeW(command)&&!_wcsicmp(PathFindExtensionW(command),L".exe"))
                registeredBrowsers.emplace_back(command);
        }
        RegCloseKey(clients);
    }
}
static bool browser(HWND fg){
    DWORD pid=0;GetWindowThreadProcessId(fg,&pid);
    HANDLE proc=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!proc)return false;
    wchar_t path[MAX_PATH];DWORD n=MAX_PATH;
    bool ok=QueryFullProcessImageNameW(proc,0,path,&n);CloseHandle(proc);
    if(!ok)return false;
    if(PathMatchSpecW(PathFindFileNameW(path),L"chrome.exe;helium.exe;msedge.exe;firefox.exe;brave.exe;vivaldi.exe;opera.exe;chromium.exe;arc.exe;zen.exe;waterfox.exe;librewolf.exe;floorp.exe;thorium.exe;palemoon.exe;minbrowser.exe;duckduckgo.exe;iexplore.exe;maxthon.exe;sidekick.exe;wavebox.exe;orion.exe;epic.exe;whale.exe;slimjet.exe"))return true;
    return std::any_of(registeredBrowsers.begin(),registeredBrowsers.end(),[&](auto& app){return !_wcsicmp(app.c_str(),path);});
}
static void openRingAt(int id,Files supplied,HWND source,POINT cursor){
    if(visible){dismissSmooth();return;}
    if(departing)finishDeparture();
    previous=source;generation++;dragging=id==DRAG;convertOnSelection=false;
    bool detect=id==RING&&supplied.empty();
    waiting=detect&&selectionSource(previous);
    actionsReady=0;
    files=std::move(supplied);
    kind=detect&&!waiting&&browserRingEnabled&&browser(previous)?L"Browser":classify(files);
    HMONITOR monitor=MonitorFromPoint(cursor,MONITOR_DEFAULTTONEAREST);
    if(paint.motion)paceDisplay(monitor);
    int oldSize=paint.side;if(!paint.resize(monitorDpi(monitor)))return;
    if(waiting)lookup(previous);
    menu(kind);
    if(oldSize!=paint.side)pristine=false;
    MONITORINFO mi={sizeof(mi)};GetMonitorInfoW(monitor,&mi);
    RECT work=mi.rcWork;int n=paint.side;
    pos={std::max(work.left,std::min(cursor.x-n/2,work.right-n)),std::max(work.top,std::min(cursor.y-n/2,work.bottom-n))};
    int inset=MulDiv(n,9,360);
    if(!paint.opaque)glass.init();
    frosted=!paint.opaque&&glass.resize(n-inset*2);
    float tilt=0;
    bool deferLens=false;
    if(frosted&&paint.look.style==Appearance::Liquid){
        tilt=.55f+.34f*((cursor.x-work.left)/float(work.right-work.left)-.5f);
        // At 60 Hz the first frame is only 16% opaque. Keep the contrast
        // sample, but draw the lens highlights in the time before frame two.
        deferLens=paint.motion&&framePeriod>=16;
        paint.refract(pos,tilt,deferLens);pristine=false;
    }
    visible=true;frameCount=0;
    Companion::ringChanged();
    started=tick=nowMs();
    reveal=paint.motion?0.f:1.f;
    if(paint.motion)requestFrame();
    bool warm=!waiting&&pristine&&files.empty()&&kind==lastPage&&lastAwake==awake&&lastFrost==frosted;
    if(!warm)redraw();
    if(!frosted||!glass.showPair(ring,pos.x,pos.y,inset)){
        SetWindowPos(ring,HWND_TOPMOST,pos.x,pos.y,0,0,SWP_SHOWWINDOW|SWP_NOACTIVATE|SWP_NOSIZE);
        if(frosted)glass.show(ring,pos.x+inset,pos.y+inset);
    }
    if(deferLens)paint.shade(tilt);
    if(!dragging&&!testing){SetForegroundWindow(ring);SetFocus(ring);}
    if(dragging)SetTimer(ring,2,50,nullptr);
    if(!waiting)thumb();
    if(!dragging&&!testing){bool loading=false;LocalSearch::loadApps(loading);}
}
static void openRingFrom(int id,Files supplied,HWND source){
    POINT cursor{};GetCursorPos(&cursor);
    openRingAt(id,std::move(supplied),source,cursor);
}
static void openRing(int id,Files supplied){openRingFrom(id,std::move(supplied),GetForegroundWindow());}
static void openRing(int id){openRing(id,{});}
static void openFromShell(HWND source){openRingFrom(RING,{},source);}
static void browse(){
    if(choosing)return;
    choosing=true;launchLookup(Task::Choose);
}
static int screenHit(POINTL p){POINT pt={p.x,p.y};ScreenToClient(ring,&pt);return hit(pt);}
struct DropTarget:IDropTarget{
    ULONG refs=1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** pp)override{
        if(id!=IID_IUnknown&&id!=IID_IDropTarget){*pp=nullptr;return E_NOINTERFACE;}
        *pp=this;AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
    ULONG STDMETHODCALLTYPE Release()override{return --refs;}
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data,DWORD keys,POINTL p,DWORD* effect)override{
        FORMATETC fmt={CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};STGMEDIUM st={};
        files.clear();generation++;waiting=false;
        if(SUCCEEDED(data->GetData(&fmt,&st))){
            auto drop=(HDROP)st.hGlobal;UINT n=DragQueryFileW(drop,0xffffffff,nullptr,0);
            for(UINT i=0;i<n;i++){
                UINT size=DragQueryFileW(drop,i,nullptr,0);wstring f(size+1,0);
                DragQueryFileW(drop,i,f.data(),size+1);f.resize(size);files.push_back(f);
            }
            ReleaseStgMedium(&st);
        }
        dragging=true;kind=classify(files);menu(kind);redraw();SetTimer(ring,2,50,nullptr);
        return DragOver(keys,p,effect);
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD,POINTL p,DWORD* effect)override{
        int i=screenHit(p);selectItem(i<0?-1:i);
        *effect=i==-2||files.empty()?DROPEFFECT_NONE:(*effect&DROPEFFECT_COPY);return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave()override{selectItem(-1);return S_OK;}
    HRESULT STDMETHODCALLTYPE Drop(IDataObject*,DWORD keys,POINTL p,DWORD* effect)override{
        DragOver(keys,p,effect);dragging=false;
        if(*effect)PostMessageW(ring,Protocol::DropAction,screenHit(p)+1,generation);else dismiss();
        return S_OK;
    }
};
static DropTarget drop;
static bool explicitPalette=false;
static void editPalette(bool close=false,bool typed=false){
    if(!palette.active)explicitPalette=!typed;
    if(close){palette.clearLocal();palette.allSelected=false;palette.toggle(false);palette.query.clear();}
    else{
        if(!palette.active)palette.toggle(true);
        palette.collect();
    }
    if(paint.motion)requestFrame();else redraw();
}
static void copyAnswer(bool close){
    const auto& answer=palette.answer;
    if(!answer.valid)return;
    size_t bytes=(answer.copy.size()+1)*sizeof(wchar_t);
    HANDLE mem=GlobalAlloc(GMEM_MOVEABLE,bytes);
    if(auto dst=GlobalLock(mem)){
        memcpy(dst,answer.copy.c_str(),bytes);GlobalUnlock(mem);
        if(OpenClipboard(ring)){
            bool ok=EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,mem);
            CloseClipboard();
            if(ok){
                palette.lastAnswer=answer.value;
                if(close)dismissSmooth();
                return;
            }
        }
    }
    if(mem)GlobalFree(mem);
    note(L"Could not copy the result.");
}
static void pasteQuery(){
    if(!IsClipboardFormatAvailable(CF_UNICODETEXT)||!OpenClipboard(ring))return;
    wchar_t text[97]{};
    auto mem=GetClipboardData(CF_UNICODETEXT);
    if(auto src=static_cast<const wchar_t*>(GlobalLock(mem))){
        auto limit=std::min<size_t>(97,GlobalSize(mem)/sizeof(wchar_t));
        auto n=wcsnlen(src,limit);
        if(n<limit)std::copy_n(src,n,text);
        GlobalUnlock(mem);
    }
    CloseClipboard();
    if(!*text)return;
    wstring value=text;
    for(auto& c:value)if(c=='\r'||c=='\n'||c=='\t')c=' ';
    if(palette.allSelected){palette.query.clear();palette.allSelected=false;}
    if(palette.query.size()+value.size()>96)return;
    palette.query+=value;editPalette();
}
static void fileAction(LocalSearch::Target target,wstring op){
    if(target.path.empty()||GetFileAttributesW(target.path.c_str())==INVALID_FILE_ATTRIBUTES){
        note(L"File no longer available.");return;
    }
    waiting=convertOnSelection=false;files={target.path};kind=classify(files);
    execute(op);
}
static void invokeResult(int index){
    if(index<0||index>=int(palette.rows.size())||!palette.active)return;
    if(palette.actionsOpen()){
        fileAction(palette.actionTarget,GetKeyState(VK_CONTROL)<0?L"Reveal":palette.rows[index].op);return;
    }
    if(palette.rows[index].op.rfind(L"Local:",0)==0){
        size_t i=wcstoul(palette.rows[index].op.c_str()+6,nullptr,10);
        if(i>=palette.targets.size())return;
        auto target=palette.targets[i].target;
        bool reveal=GetKeyState(VK_CONTROL)<0;
        dismiss();
        if(!LocalSearch::open(target,reveal))note(L"Could not open this result.");
        else if(!reveal&&target.kind==LocalSearch::Document&&!LocalSearch::revealOnly(target))FileActivity::remember(FileActivity::Opened,target.path);
        else if(target.kind==LocalSearch::App)SearchUsage::used(L"App:"+LocalSearch::lower(target.title));
        return;
    }
    for(auto& page:WindowsSettings::pages)if(palette.rows[index].op==page.target){
        dismiss();
        if(WindowsSettings::open(page))SearchUsage::used(page.target);
        else note(L"Windows could not open this page.");
        return;
    }
    if(palette.rows[index].op==L"Schedule"){
        auto request=Countdown::parse(palette.query+palette.completion);
        if(request){dismiss();Countdown::start(request);}return;
    }
    if(palette.rows[index].op==L"Unit"){
        while(!palette.query.empty()&&palette.query.back()==' ')palette.query.pop_back();
        palette.query+=palette.unitOptions[palette.rows[index].rank].tail;
        palette.allSelected=false;editPalette();return;
    }
    if(palette.rows[index].op==L"Currency"){
        auto end=palette.query.find_last_not_of(L' ');
        auto begin=palette.query.rfind(L' ',end);
        // Match multi-word fragments too, preserving the amount and source.
        auto lower=palette.query;CharLowerBuffW(lower.data(),DWORD(lower.size()));
        for(auto separator:{L" to ",L" in ",L" into "}){
            auto pos=lower.rfind(separator);
            if(pos!=wstring::npos){begin=pos+wcslen(separator)-1;break;}
        }
        if(begin!=wstring::npos&&begin+4<=96){
            palette.query=palette.query.substr(0,begin+1)+palette.rows[index].detail;
            palette.allSelected=false;editPalette();
        }
        return;
    }
    if(palette.rows[index].op==L"Calculation"){copyAnswer(true);return;}
    execute(palette.rows[index].op);
}
static wstring actionKeys(const wstring& op){
    int id=op==L"Capture"?Protocol::Capture:op==L"Annotate"?Protocol::LiveInk:
        op==L"Shelf"?Protocol::Shelf:op==L"Translate"?Protocol::Translate:
        op==L"Mixer"?Protocol::Mixer:op==L"Smart"?Protocol::Smart:op==L"Peek"?Protocol::Peek:
        op==L"Preview"||op==L"PreviewFile"?Protocol::Look:
        op==L"Compress"||op==L"Pick:Compress"?Protocol::Compress:0;
    return id?Keys::hint(id):L"";
}
static LRESULT CALLBACK ringProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    ShortcutTip::event(h,msg);
    if(msg==WM_TIMER&&w==LocalSearch::warmTimer){
        KillTimer(h,w);bool loading=false;LocalSearch::loadApps(loading);
        if(!testing&&!SearchUsage::source&&SearchUsage::enabled(SearchUsage::files))LocalSearch::Index::start(h);
        return 0;
    }
    if(msg==LocalSearch::Index::request){
        if(!testing&&!SearchUsage::source&&SearchUsage::enabled(SearchUsage::files))LocalSearch::Index::start(h,DWORD(w));
        return 0;
    }
    if(msg==LocalSearch::Index::finished){
        LocalSearch::Index::job.reset();
        DWORD queued=LocalSearch::Index::queued&~DWORD(w);
        LocalSearch::Index::queued=0;
        LocalSearch::Index::nextTry=queued?0:GetTickCount64()+(w?300000:5000);
        if(queued&&!testing&&!SearchUsage::source&&SearchUsage::enabled(SearchUsage::files))
            LocalSearch::Index::start(h,queued);
        if(visible&&palette.active&&!palette.query.empty()&&palette.selected==0&&palette.underPointer<0){
            LocalSearch::cancel();editPalette();
        }
        return 0;
    }
    if(msg==WM_TIMER&&w==LocalSearch::expireTimer){
        if(!palette.active){KillTimer(h,w);LocalSearch::expire();}
        return 0;
    }
    if(msg==LocalSearch::ready){
        if(visible&&palette.active&&!palette.query.empty()&&palette.answer.title.empty()&&
           palette.selected==0&&palette.goal==0&&palette.underPointer<0&&!(GetKeyState(VK_LBUTTON)&0x8000))
            editPalette();
        return 0;
    }
    if(msg==Rates::ready){
        Rates::finished(w!=0,l!=0);
        if(visible&&palette.active&&!palette.answer.title.empty())editPalette();
        return 0;
    }
    if(msg==WM_TIMER&&w==8){
        KillTimer(h,8);
        if(visible&&!dragging&&!palette.active&&page==kind&&kind==L"Images"&&files.size()==1)launchLookup(Task::Thumbnail);
        return 0;
    }
    if(departing&&msg==WM_NCHITTEST)return HTTRANSPARENT;
    if(visible&&!dragging){
        if(msg==WM_CHAR){
            if(palette.actionsOpen())return 0;
            if(w==22){pasteQuery();return 0;}
            if(w==3&&palette.active){copyAnswer(false);return 0;}
            // TranslateMessage delivers Ctrl+A as SOH, including on non-US layouts.
            if(w==1&&palette.active&&!palette.query.empty()){
                palette.allSelected=true;redraw();return 0;
            }
            if(w>=32&&w!=127&&!(GetKeyState(VK_CONTROL)<0)&&(palette.allSelected||palette.query.size()<96)){
                if(palette.allSelected){palette.query.clear();palette.allSelected=false;}
                if(!palette.active&&w==' ')return 0;
                palette.query+=wchar_t(w);editPalette(false,true);
            }
            return 0;
        }
        if(msg==WM_KEYDOWN&&w=='K'&&GetKeyState(VK_CONTROL)<0){editPalette();return 0;}
        if(msg==WM_MOUSEWHEEL){
            POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);
            if(!palette.active&&page==kind&&hit(pt)==-1)editPalette();
            if(palette.active){
                palette.wheel(GET_WHEEL_DELTA_WPARAM(w),pt);
                if(!paint.motion)redraw();
            }
            return 0;
        }
        if(palette.active){
            switch(msg){
            case WM_KEYDOWN:
                if(palette.actionsOpen()&&(w==VK_ESCAPE||w==VK_BACK||w==VK_LEFT)){
                    palette.backToResults();requestFrame();redraw();return 0;
                }
                if(w==VK_ESCAPE){editPalette(true);return 0;}
                if(w==VK_TAB&&!palette.allSelected&&GetKeyState(VK_SHIFT)>=0&&palette.fileMenu(palette.selected)){
                    requestFrame();redraw();return 0;
                }
                if(w==VK_SPACE&&!palette.allSelected){
                    auto target=palette.actionsOpen()?&palette.actionTarget:palette.document(palette.selected);
                    if(target&&target->kind==LocalSearch::Document&&
                       (palette.actionsOpen()||palette.previewArmed||GetKeyState(VK_SHIFT)<0)){
                        fileAction(*target,L"Preview");return 0;
                    }
                }
                if(palette.allSelected&&(w==VK_DELETE||w==VK_BACK)){
                    palette.allSelected=false;palette.query.clear();editPalette();return 0;
                }
                if(palette.allSelected&&(w==VK_RIGHT||w==VK_END||w==VK_LEFT||w==VK_HOME)){
                    palette.allSelected=false;redraw();return 0;
                }
                if(w==VK_BACK){
                    if(GetKeyState(VK_CONTROL)<0)palette.query.clear();
                    else if(!palette.query.empty()){
                        palette.query.pop_back();
                        if(!palette.query.empty()&&IS_HIGH_SURROGATE(palette.query.back()))palette.query.pop_back();
                    }
                    editPalette(!explicitPalette&&palette.query.empty());return 0;
                }
                if((w==VK_TAB||w==VK_RIGHT)&&!palette.completion.empty()&&!palette.allSelected){
                    while(!palette.query.empty()&&palette.query.back()==' ')palette.query.pop_back();
                    palette.query+=palette.completion;editPalette();return 0;
                }
                if(w==VK_RETURN){invokeResult(palette.selected);return 0;}
                if(w==VK_DOWN||w==VK_UP||w==VK_TAB){
                    palette.previewArmed=true;
                    palette.move(w==VK_UP||(w==VK_TAB&&GetKeyState(VK_SHIFT)<0)?-1:1);redraw();
                }
                return 0;
            case WM_NCHITTEST:{
                POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);
                return palette.hit(pt)==-2?HTTRANSPARENT:HTCLIENT;
            }
            case WM_MOUSEMOVE:{
                POINT pt;GetCursorPos(&pt);
                if(pt.x==palette.pointer.x&&pt.y==palette.pointer.y)return 0;
                palette.pointer=pt;palette.underPointer=-1;
                int i=palette.hit({GET_X_LPARAM(l),GET_Y_LPARAM(l)});
                if(i>=0&&palette.selected!=i){palette.selected=i;redraw();}
                if(!testing)ShortcutTip::hover(h,i<0?-1:100+i,[&]()->wstring{
                    auto key=actionKeys(palette.rows[i].op);
                    if(!key.empty())return palette.rows[i].title+L" ("+key+L")";
                    if(palette.document(i))return L"Open (Enter)   Actions (Tab)   Show in Explorer (Ctrl+Enter)";
                    if(palette.rows[i].op.rfind(L"Local:",0)==0)return L"Open (Enter)   Show in Explorer (Ctrl+Enter)";
                    if(palette.actionsOpen())return L"Choose action (Enter)   Back (Esc)";
                    return L"";
                });
                SetCursor(LoadCursor(nullptr,i>=0?IDC_HAND:IDC_ARROW));return 0;
            }
            case WM_MOUSELEAVE:palette.underPointer=-1;return 0;
            case WM_LBUTTONDOWN:if(palette.allSelected){palette.allSelected=false;redraw();}return 0;
            case WM_LBUTTONUP:invokeResult(palette.hit({GET_X_LPARAM(l),GET_Y_LPARAM(l)}));return 0;
            case WM_RBUTTONUP:
                if(palette.actionsOpen())palette.backToResults();
                else if(!palette.fileMenu(palette.hit({GET_X_LPARAM(l),GET_Y_LPARAM(l)})))editPalette(true);
                requestFrame();redraw();return 0;
            }
        }
    }
    switch(msg){
    case Protocol::PrimeRing:if(!visible&&generation==(DWORD)l)prime(w!=0);return 0;
    case WM_CLOSE:dismissSmooth();return 0;
    case Protocol::DropAction:if(visible&&(DWORD)l==generation){if(!w)execute(L"Shelf");else choose(int(w)-1);}return 0;
    case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE&&!dragging&&!testing)dismissSmooth();break;
    case WM_NCHITTEST:{
        POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);return hit(pt)==-2?HTTRANSPARENT:HTCLIENT;}
    case WM_MOUSEMOVE:if(visible&&!dragging){
        int index=hit({GET_X_LPARAM(l),GET_Y_LPARAM(l)});if(pressedSlot!=index)pressedSlot=-1;selectItem(index==-1&&page==kind?searchHot:index<0?-1:index);
        if(!testing)ShortcutTip::hover(h,index+1,[&]()->wstring{
            if(index==-1)return page==kind?L"Search (Ctrl+K)":L"Back (Esc)";
            if(index<0||index>=slots||waiting)return {};
            auto& op=actions[index];auto key=actionKeys(op);
            if(op==L"Preview"&&!files.empty())key=L"Space";
            if(key.empty())key=L"Ctrl+"+std::to_wstring(index+1);
            return wstring(caption(op))+L" ("+key+L")";
        });
        TRACKMOUSEEVENT track={sizeof(track),TME_LEAVE,h,0};if(!testing)TrackMouseEvent(&track);
        SetCursor(LoadCursor(nullptr,index>=-1?IDC_HAND:IDC_ARROW));}return 0;
    case WM_LBUTTONDOWN:
        if(visible&&paint.motion&&!dragging&&!waiting){
            int i=hit({GET_X_LPARAM(l),GET_Y_LPARAM(l)});
            if(i>=0&&i<slots){pressedSlot=i;pressedAt=nowMs();requestFrame();redraw();}
        }
        return 0;
    case WM_MOUSELEAVE:pressedSlot=-1;selectItem(-1);return 0;
    case WM_LBUTTONUP:
        pressedSlot=-1;
        if(visible&&!dragging){
            int index=hit({GET_X_LPARAM(l),GET_Y_LPARAM(l)});
            if(index==-1&&page==kind)editPalette();
            else if(!waiting)choose(index);
        }
        return 0;
    case WM_RBUTTONUP:dismissSmooth();return 0;
    case WM_KEYDOWN:
        if(w==VK_ESCAPE)choose(-1);
        else if(w>=L'1'&&w<=L'8'&&GetKeyState(VK_SHIFT)>=0&&GetKeyState(VK_CONTROL)<0)choose(int(w-L'1'));
        else if(w==VK_RETURN&&hot==searchHot)editPalette();
        else if(w==VK_RETURN&&hot>=0)choose(hot);
        else if(slots&&(w==VK_LEFT||w==VK_UP))selectItem(hot<0?slots-1:(hot+slots-1)%slots);
        else if(slots&&(w==VK_RIGHT||w==VK_DOWN))selectItem(hot<0?0:(hot+1)%slots);
        else if(w==VK_SPACE&&!files.empty()&&!(l&(1L<<30)))execute(L"Preview");

        return 0;
    case WM_TIMER:
        if(w==2){
            if(!dragging)KillTimer(h,2);
            else if(GetAsyncKeyState(VK_LBUTTON)>=0||GetAsyncKeyState(VK_ESCAPE)<0)dismiss();
        }else if(w==1)animate();
        return 0;
    case WM_DISPLAYCHANGE:pacedDisplay=nullptr;break;
    case WM_SETTINGCHANGE:case WM_THEMECHANGED:applyAppearance();break;
    }
    return DefWindowProcW(h,msg,w,l);
}
static bool initRing(HINSTANCE inst,int benchStyle=-1){
    if(benchStyle<0)Home::load();
    WNDCLASSW c={};c.hInstance=inst;c.lpfnWndProc=DefWindowProcW;c.lpszClassName=L"Oryn.Glass";RegisterClassW(&c);
    c.lpfnWndProc=ringProc;c.lpszClassName=L"Oryn.Ring";c.hCursor=LoadCursor(NULL,IDC_ARROW);RegisterClassW(&c);
    Rates::target=ring=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_TOOLWINDOW,c.lpszClassName,L"Kitski",WS_POPUP,0,0,1,1,NULL,NULL,inst,NULL);
    if(!ring||!paint.init()||!paint.resize(GetDpiForWindow(ring)))return false;
    if(benchStyle>=0){Appearance prefs;prefs.style=benchStyle;paint.theme(prefs);}
    if(FAILED(RegisterDragDrop(ring,&drop)))return false;
    frameTimer=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);
    if(!paint.opaque)glass.init();
    if(paint.look.style!=Appearance::Liquid)paint.prepare();
    frosted=!paint.opaque&&glass.resize(paint.side-2*MulDiv(paint.side,9,360));
    prime(false);
    return true;
}
#ifdef ORYN_ENABLE_TESTS
static void drain(int ms){
    auto end=GetTickCount64()+ms;
    do{
        MSG m;while(PeekMessageW(&m,NULL,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
        if(frameTimer&&WaitForSingleObject(frameTimer,2)==WAIT_OBJECT_0&&queuedFrame)animate();else Sleep(1);
    }while(GetTickCount64()<end);
}
static int smoke(std::ostream& out){
    // Draw a controlled pattern behind the real windows. No desktop captures are saved.
    int n=paint.side;
    HWND card=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,L"Oryn.Glass",L"Kitski test",WS_POPUP,20,20,n,n,NULL,NULL,GetModuleHandleW(NULL),NULL);
    ShowWindow(card,SW_SHOWNOACTIVATE);
    HDC dc=GetDC(card);
    auto fill=[&](COLORREF c,int from=0){HBRUSH b=CreateSolidBrush(c);RECT r={from,0,n,n};FillRect(dc,&r,b);DeleteObject(b);GdiFlush();};
    COLORREF blue=RGB(65,105,225),orange=RGB(255,69,0);
    fill(blue);
    openRing(TOOLS);pos={20,20};present();
    SetWindowPos(ring,HWND_TOPMOST,20,20,n,n,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    int d=MulDiv(n,9,360);
    if(frosted)glass.show(ring,20+d,20+d);
    drain(400);
    HDC screen=GetDC(NULL);
    auto pixel=[&](int x,int y){return GetPixel(screen,20+MulDiv(x,n,360),20+MulDiv(y,n,360));};
    RECT bounds;GetWindowRect(ring,&bounds);
    out<<"visible "<<IsWindowVisible(ring)<<" bounds "<<bounds.left<<","<<bounds.top<<"\n";
    out<<"animation frames "<<frameCount<<" final "<<reveal<<"\n";
    auto a=pixel(180,240);
    bool clear=true;
    for(auto x:{18,342})for(auto y:{18,342})if(pixel(x,y)!=blue)clear=false;
    fill(orange);drain(350);auto b=pixel(180,240);
    fill(blue);fill(orange,n/2);drain(350);
    int edge=abs(GetRValue(pixel(184,240))-GetRValue(pixel(176,240)));
    SendMessageW(ring,WM_MOUSEMOVE,0,MAKELPARAM(n/2,n/2));drain(160);
    out<<"Hover "<<searchHover<<" hot "<<hot<<" queued "<<queuedFrame<<std::endl;
    if(searchHover!=1||queuedFrame)return 27;
    SendMessageW(ring,WM_MOUSEMOVE,0,MAKELPARAM(n/2,n/6));drain(160);
    if(searchHover||queuedFrame)return 28;
    auto wheel=[&](int amount){SendMessageW(ring,WM_MOUSEWHEEL,MAKEWPARAM(0,amount),MAKELPARAM(20+n/2,20+n/2));};
    wheel(-30);drain(265);
    if(!palette.active||palette.offset!=.5f||queuedFrame)return 29;
    wheel(-90);drain(260);
    if(palette.offset!=2||palette.hit({LONG(n/2),LONG(94*paint.scale)})!=2)return 30;
    wheel(360);drain(265);
    if(palette.offset!=0||queuedFrame)return 31;
    out<<"Hover, precision scrolling, bounds and idle passed"<<std::endl;
    SendMessageW(ring,WM_KEYDOWN,VK_ESCAPE,0);drain(225);
    SendMessageW(ring,WM_LBUTTONUP,0,MAKELPARAM(n/2,n/2));drain(225);
    if(!palette.active||!palette.query.empty()||palette.rows.empty()||palette.mix!=1)return 25;
    if(frosted){
        // Verify that the Search backdrop updates inside the rounded corners.
        fill(blue);drain(160);auto first=pixel(38,68);
        fill(orange);drain(160);auto second=pixel(38,68);
        out<<"Search backdrop delta "<<int(GetRValue(second))-int(GetRValue(first))<<std::endl;
        if(pixel(10,15)!=orange||GetRValue(second)-GetRValue(first)<12)return 32;
    }
    out<<"Center search commands "<<palette.rows.size()<<"\n";
    SendMessageW(ring,WM_KEYDOWN,VK_ESCAPE,0);drain(225);
    if(!visible||palette.active||palette.mix)return 26;
    // Start on the ring so slot shortcuts and character handling both run.
    for(int vk:{int('1'),int('8'),VK_NUMPAD1}){
        LPARAM key=1|(MapVirtualKeyW(vk,MAPVK_VK_TO_VSC)<<16);
        SendMessageW(ring,WM_KEYDOWN,vk,key);
        SendMessageW(ring,WM_CHAR,vk=='8'?'8':'1',key);
        SendMessageW(ring,WM_CHAR,'+',0);
        SendMessageW(ring,WM_CHAR,'2',0);
        if(!visible||!palette.active||palette.answer.copy!=(vk=='8'?L"10":L"3"))return 35;
        SendMessageW(ring,WM_KEYDOWN,VK_ESCAPE,0);drain(180);
    }
    int beginFrames=frameCount;
    for(auto c:wstring(L"screen"))SendMessageW(ring,WM_CHAR,c,0);
    drain(240);int frames=frameCount-beginFrames;
    bool opened=palette.active&&palette.mix==1&&!palette.rows.empty()&&!queuedFrame;
    SendMessageW(ring,WM_KEYDOWN,VK_DOWN,0);bool moved=palette.selected==1;
    SendMessageW(ring,WM_CHAR,1,0);
    if(!palette.allSelected||palette.query!=L"screen")return 32;
    SendMessageW(ring,WM_CHAR,'t',0);
    if(palette.allSelected||palette.query!=L"t")return 33;
    SendMessageW(ring,WM_CHAR,1,0);
    SendMessageW(ring,WM_KEYDOWN,VK_DELETE,0);
    if(!palette.active||palette.allSelected||!palette.query.empty())return 34;
    SendMessageW(ring,WM_KEYDOWN,VK_ESCAPE,0);drain(240);
    out<<"Palette transition "<<frames<<" frames, opened "<<opened<<", navigation "<<moved<<", returned "<<(!palette.mix&&visible)<<"\n";
    if(!opened||!moved||palette.mix||!visible||queuedFrame)return 24;
    ReleaseDC(NULL,screen);ReleaseDC(card,dc);dismiss();DestroyWindow(card);
    out<<"clip "<<clear<<" acrylic "<<frosted<<" red channel "<<int(GetRValue(a))<<" -> "<<int(GetRValue(b))<<" edge jump "<<edge<<"\n";
    wchar_t sample[MAX_PATH];GetFullPathNameW(L"checks\\native.log",MAX_PATH,sample,nullptr);
    files={sample};execute(L"Preview");
    for(int i=0;i<80&&!delivered;i++)drain(50);
    drain(500);
    bool preview=delivered&&FindWindowW(nullptr,L"native.log | Kitski");
    if(ui)PostMessageW(ui,REQUEST,QUIT,0);
    out<<"helper received "<<delivered<<" preview "<<preview<<"\n";
    return !preview?5:!clear||(frosted&&(GetRValue(b)-GetRValue(a)<15||edge>55))?4:0;
}
static int testRing(HINSTANCE inst,bool bench,bool verify){
    testing=true;
    CreateDirectoryW(L"checks",nullptr);
    std::ofstream out("checks/native.log");
    if(!initRing(inst)){out<<"Initialization failed";return 1;}
    out<<"Composition HRESULT "<<std::hex<<glass.status<<std::dec<<"\n";out.flush();
    for(int i=0;i<8;i++){
        double a=i*3.14159265359/4;
        if(hit({LONG((180+115*sin(a))*paint.scale),LONG((180-115*cos(a))*paint.scale)})!=i)return 2;
    }
    WNDCLASSW cls={};cls.lpfnWndProc=proc;cls.hInstance=inst;cls.lpszClassName=L"Oryn.Native.Test";
    RegisterClassW(&cls);host=CreateWindowW(cls.lpszClassName,L"",WS_POPUP,0,0,0,0,NULL,NULL,inst,NULL);
#ifdef PROFILE_MEMORY
    auto sample=[&](const char* phase){
        drain(200);
        PROCESS_MEMORY_COUNTERS_EX m={};HANDLE self=GetCurrentProcess();GetProcessMemoryInfo(self,(PROCESS_MEMORY_COUNTERS*)&m,sizeof m);
        DWORD bytes=0,handles=0;HMODULE mods[512];EnumProcessModules(self,mods,sizeof mods,&bytes);GetProcessHandleCount(self,&handles);
        out<<phase<<" WS "<<m.WorkingSetSize/1048576.<<" private "<<m.PrivateUsage/1048576.<<" modules "<<bytes/sizeof(HMODULE)<<" handles "<<handles<<" GDI "<<GetGuiResources(self,0)<<" USER "<<GetGuiResources(self,1)<<std::endl;
    };
    sample("cold");
    for(int j=0;j<3;j++){
        for(int i=0;i<20;i++){openRing(TOOLS);redraw();dismiss();prime(false);}
        sample("20 opens");
    }
    lookup(FindWindowW(L"CabinetWClass",nullptr)?FindWindowW(L"CabinetWClass",nullptr):host);drain(750);sample("Explorer");
    wchar_t path[512];GetFullPathNameW(L"checks\\Capture.png",512,path,nullptr);
    for(int i=0;i<3;i++){
        auto when=nowMs();openRing(RING,{path});
        while(!paint.thumb&&nowMs()-when<5000)drain(2);
        out<<"thumb ms "<<nowMs()-when<<" loaded "<<bool(paint.thumb)<<std::endl;
        if(!paint.thumb)return 8;
        drain(160);dismiss();
    }
    sample("thumbs");
    for(int i=0;i<2;i++){browse();for(int t=0;t<600&&choosing;t++)drain(10);if(choosing)return 7;drain(400);sample("browse");}
    drain(1200);sample("idle");return 0;
#endif
    for(auto type:{L"Quick tools",L"Browser",L"Images",L"PDF",L"Video",L"Audio",L"Office",L"Code",L"Files"}){
        for(int count:{1,2,3}){
            kind=type;files.assign(count,L"Sample.txt");menu(kind);
            if((kind==L"Images"||kind==L"PDF"||kind==L"Video"||kind==L"Audio"||kind==L"Office")&&actions[0]!=L"Universal")return 14;
            auto root=rootActions;
            Files seen;
            for(auto name:{L"Tools",L"Files",L"More",L"Edit",L"Extract"}){
                if(std::find(root.begin(),root.end(),name)==root.end()&&
                   !(wstring(name)==L"More"&&std::find(root.begin(),root.end(),L"Files")!=root.end()))continue;
                if(name==kind)continue;
                menu(name);if(slots<1)return 15;
                for(int j=0;j<slots;j++){
                    if(std::find(root.begin(),root.end(),actions[j])!=root.end()||
                       std::find(seen.begin(),seen.end(),actions[j])!=seen.end())return 16;
                    seen.push_back(actions[j]);
                    double a=j*6.28318530718/slots;
                    if(hit({LONG((180+115*sin(a))*paint.scale),LONG((180-115*cos(a))*paint.scale)})!=j)return 17;
                }
            }
        }
    }
    files.clear();menu(kind=L"Quick tools");
    bool motion=paint.motion;paint.motion=false;reveal=1;
    for(bool pdf:{true,false}){
        files.clear();waiting=true;menu(kind=L"Quick tools");render();
        LONG mid=LONG(180*paint.scale);
        if(slots||pristine||hit({mid,mid})!=-1||hit({mid,mid/3})!=-4)return 24;
        resolveSelection(pdf?Files{L"Example.pdf"}:Files{},L"PDF");
        if(actionsReady||waiting||(pdf?(slots!=6||actions[1]!=L"Pages"):(slots!=8||kind!=L"Quick tools")))return 25;
    }
    paint.motion=motion;
    out<<"Selection first frame: PDF and empty desktop passed\n";
    double searchBegin=nowMs();
    int searches=0;
    for(auto example:std::initializer_list<std::pair<wstring,wstring>>{
        {L"fox",L"Companion"},{L"companion",L"Companion"},{L"desktop pet",L"Companion"},
        {L"workflows",L"Workflows"},{L"quick actions",L"QuickActions"},{L"quick gif",L"QuickGif"},
        {L"make these smaller than 5mb each",L"Limit:5"},{L"resize this to 50%",L"ScaleBy:50"},
        {L"compress my last recording to 10mb",L"RecentLimit:10"},{L"text tools",L"TextTools"},
        {L"find duplicates",L"FindDuplicates"},{L"colour palette",L"Swatches"},{L"compare text files",L"DiffText"},
        {L"setting",L"Settings"},{L"settings",L"Settings"},{L"15% of 840",L"Calculation"},{L"2 GiB in MB",L"Calculation"},{L"download video",L"Download"},{L"remove background",L"Pick:Cutout"},{L"saved signature",L"Signature"},{L"spotify",L"Music"},{L"clean spotify link",L"Clean"},{L"customize",L"Customize"},{L"smoked glass",L"Appearance"},{L"make this smaller",L"Compress"},{L"grab words",L"ReadScreen"},
        {L"transalte",L"Translate"},{L"screnshot",L"Capture"},{L"compres",L"Compress"},{L"qr",L"ReadQR"},
        {L"capture",L"Capture"},{L"smart capture",L"SmartCapture"},{L"edit video",L"Pick:VideoEditor"},
        {L"combine pdf",L"Pick:Merge"},{L"crop",L"Pick:Crop"},{L"prsentation",L"Present"},
        {L"png to jpg",L"Pick:As:JPG"},{L"extract audio",L"Pick:As:MP3"},{L"clpbrd",L"Clipboard"},{L"stop sleeping",L"Awake"},{L"measure pixels",L"Ruler"}}){
        palette.query=example.first;palette.collect();searches++;
        if(std::count_if(palette.rows.begin(),palette.rows.end(),[](const auto& r){return r.op==L"Capture"||r.op==L"SmartCapture";})>1)return 23;
        if(palette.rows.empty()||palette.rows.front().op!=example.second){
            out<<"Bad search "<<std::string(example.first.begin(),example.first.end())<<std::endl;return 21;
        }
    }
    out<<"Palette searches "<<searches<<" mean ms "<<(nowMs()-searchBegin)/searches<<"\n";
    files={L"photo.png",L"second.png"};menu(kind=L"Images");palette.query=L"compare";palette.collect();
    if(palette.rows.empty()||palette.rows[0].op!=L"Compare")return 22;
    files.clear();menu(kind=L"Quick tools");
    if(!bench&&!verify){
        reveal=1;paint.resize(96);
        for(auto name:{L"Search",L"SearchShort",L"SearchAll"}){
            palette.reset();palette.query=wstring(name)==L"Search"?L"screen":wstring(name)==L"SearchShort"?L"transalte":L"";
            palette.toggle(true);palette.collect();palette.step(nowMs()+500);render();GdiFlush();
            std::ofstream image("checks/"+std::string(name,name+wcslen(name))+ ".bgra",std::ios::binary);
            image.write((char*)paint.bits,360*360*4);
            if(palette.hit({180,LONG(palette.y()+80)})!=0)return 23;
        }
    }
    if(!bench&&!verify){
        palette.reset();searchHover=1;render();GdiFlush();
        std::ofstream image("checks/Hover.bgra",std::ios::binary);image.write((char*)paint.bits,360*360*4);
    }
    palette.reset();files.clear();prime(false);
    if(verify)return smoke(out);
    if(bench){
        LARGE_INTEGER f,start,done,flush;QueryPerformanceFrequency(&f);
        for(int i=0;i<6;i++){
            QueryPerformanceCounter(&start);SendMessageW(host,WM_HOTKEY,RING,0);QueryPerformanceCounter(&done);
            DwmFlush();QueryPerformanceCounter(&flush);
            out<<"open ms "<<1000.*(done.QuadPart-start.QuadPart)/f.QuadPart<<" through DwmFlush "<<1000.*(flush.QuadPart-start.QuadPart)/f.QuadPart<<"\n";
            MSG m;while(PeekMessageW(&m,NULL,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
            bool wasBrowser=kind==L"Browser";dismiss();prime(wasBrowser);
        }
    }
    reveal=1;paint.resize(96);
    for(auto p:{L"Quick tools",L"Images",L"Files",L"Browser",L"Code",L"Folders",L"Video",L"Audio",L"PDF",L"Tools",L"Edit",L"Office",L"More"}){
        kind=p;menu(kind);
        if(kind!=L"Quick tools"&&kind!=L"Browser"&&kind!=L"Tools")files={kind==L"PDF"?L"Sample.pdf":L"Sample.png"};
        else files.clear();
        if(kind!=L"Quick tools")level[1]=1;
        render();GdiFlush();
        auto pixels=(DWORD*)paint.bits;
        if(pixels[0]||pixels[359]||pixels[359*360]||pixels[360*360-1]||!pixels[180*360+180])return 3;
        std::ofstream raw("checks/"+std::string(p,p+wcslen(p))+".bgra",std::ios::binary);
        raw.write((char*)paint.bits,360*360*4);
    }
    PROCESS_MEMORY_COUNTERS_EX mem={};GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&mem,sizeof mem);
    out<<"working set "<<mem.WorkingSetSize<<" private "<<mem.PrivateUsage<<"\nPassed\n";
    return 0;
}

#endif
