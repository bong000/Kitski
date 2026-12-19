// Headless probes: never operate on a real app window or change Windows audio.
#define WinMain trayEntry
#include "Orbit.cpp"
#undef WinMain
#include <iostream>
static void memory(const char* label){
    PROCESS_MEMORY_COUNTERS_EX m{};GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&m,sizeof m);
    std::cout<<label<<" working KB "<<m.WorkingSetSize/1024<<" private commit KB "<<m.PrivateUsage/1024<<" gdi "<<GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<<std::endl;
}
struct FakeVolume final: ISimpleAudioVolume{
    float value=.5f;BOOL muted=FALSE;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID,void**) override{return E_NOINTERFACE;}
    ULONG STDMETHODCALLTYPE AddRef() override{return 2;}
    ULONG STDMETHODCALLTYPE Release() override{return 1;}
    HRESULT STDMETHODCALLTYPE GetMasterVolume(float* v)override{*v=value;return S_OK;}
    HRESULT STDMETHODCALLTYPE SetMasterVolume(float v,LPCGUID)override{value=v;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetMute(BOOL* v)override{*v=muted;return S_OK;}
    HRESULT STDMETHODCALLTYPE SetMute(BOOL v,LPCGUID)override{muted=v;return S_OK;}
};
int main(){
    OleInitialize(nullptr);
    if(Updates::parse(L"https://github.com/bong000/Oryn/releases/tag/v0.10.0")!=10000||
       Updates::parse(L"https://github.com/bong000/Oryn/releases/tag/v1.0.0-rc1")||
       Updates::parse(L"https://github.com/bong000/Oryn/releases/tag/benchmark-v1.1.0"))return 102;
    Updates::latest=Updates::current+1;
    HMENU withUpdate=TrayMenu::build();
    bool hasUpdate=GetMenuState(withUpdate,Updates::show,MF_BYCOMMAND)!=UINT(-1);
    DestroyMenu(withUpdate);Updates::latest=0;
    if(!hasUpdate)return 103;
    {
        using Countdown::parse;
        if(parse(L"remind me in 5 minutes").seconds!=300||parse(L"timer 1h30m").seconds!=5400||
           parse(L"timer 0s")||parse(L"timer 100h")||parse(L"alarm 24:00")||parse(L"alarm 7:60"))return 81;
        auto wake=parse(L"wake me up at 8am");
        auto later=parse(L"alarm 7:30 tomorrow");
        auto daily=parse(L"alarm 7:15 pm weekdays for Dinner");
        if(!wake||wake.spec.minutes!=480||!later||later.spec.minutes!=450||later.spec.due<=time(nullptr)||
           !daily||daily.spec.minutes!=1155||daily.spec.repeat!=2||daily.spec.label!=L"Dinner")return 82;
        tm local{};localtime_s(&local,&daily.spec.due);
        if(local.tm_wday==0||local.tm_wday==6)return 83;
    }
    // A tightly grouped stack must not change width or spacing between tools.
    for(float scale:{1.f,1.25f,1.5f,2.f})for(bool right:{false,true}){
        RECT work{-1920,-48,0,1032};
        int pitch=int(DockMotion::tab*scale+.5f)+int(DockMotion::gap*scale+.5f);
        auto n=DockMotion::place(DockMotion::Notes,work,right,390,scale);
        auto m=DockMotion::place(DockMotion::Music,work,right,n-pitch-17,scale);
        auto t=DockMotion::place(DockMotion::Timer,work,right,m-pitch+12,scale);
        if(n-m!=pitch||m-t!=pitch)return 70;
        Music::Player player;player.mode=Music::Tab;
        Countdown::Pill tab;if(!tab.p.init())return 71;
        tab.font=tab.p.font;tab.scale=scale;tab.right=right;tab.preview=L"Weekend plans";
        for(bool notes:{false,true})for(int i=0;i<=10;i++){
            tab.notes=notes;tab.expand=player.lift=i*.1f;
            if(!tab.draw()||tab.visibleWidth!=int(player.tabSpan()*scale+.5f)||tab.p.rows!=int(36*scale+.5f))return 72;
        }
        if(tab.visibleWidth!=int(144*scale+.5f))return 73;
        for(bool notes:{false,true}){
            tab.notes=notes;tab.expand=0;tab.drag=true;tab.dragScale=scale;
            if(!tab.draw()||tab.p.rows!=int(DockMotion::disc*scale+.5f)||tab.p.rows!=tab.p.side)return 74;
            GdiFlush();
            auto bits=(DWORD*)tab.p.bits;
            if(bits[0]||(bits[(tab.p.rows/2)*tab.p.side+tab.p.side/2]>>24)!=255)return 75;
        }
        for(auto& anchor:DockMotion::anchors)anchor={};
    }
    {
        FakeVolume a,b;Mixer::Row r;r.sessions.emplace_back(&a);r.sessions.emplace_back(&b);
        if(!r.read()||r.volume!=.5f||!r.set(2)||a.value!=1||b.value!=1||!r.toggle()||!a.muted||!b.muted)return 15;
        if(!r.set(-1)||a.value||b.value||!r.toggle()||a.muted||b.muted)return 16;
    }
    auto inst=GetModuleHandleW(nullptr);
    host=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,inst,nullptr);
    if(!host)return 1;
    // test.ps1 starts this process with a hidden startup show state. Check
    // the first framed panel before another window consumes that state.
    ShowWindow(host,SW_HIDE);
    auto firstWindow=CreateWindowExW(WS_EX_NOACTIVATE,L"STATIC",L"",Flow::frameStyle,
        -30000,-30000,100,100,nullptr,nullptr,inst,nullptr);
    if(!firstWindow)return 35;
    Flow::showPanel(firstWindow);
    bool shown=IsWindowVisible(firstWindow)&&!IsIconic(firstWindow);
    DestroyWindow(firstWindow);
    if(!shown)return 36;
    std::cout<<"First panel visible after hidden startup OK\n";
    memory("start");
    auto test=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,100,100,nullptr,nullptr,inst,nullptr);
    for(int i=0;i<50;i++){
        Peek::Layer layer;
        if(!layer.attach(test)||!layer.set(38))return 2;
        BYTE alpha=0;DWORD flags;COLORREF key;
        if(!GetLayeredWindowAttributes(test,&key,&alpha,&flags)||alpha!=38)return 3;
        layer.restore();
        if(GetWindowLongPtrW(test,GWL_EXSTYLE)&WS_EX_LAYERED)return 4;
    }
    SetWindowLongPtrW(test,GWL_EXSTYLE,WS_EX_LAYERED);
    SetLayeredWindowAttributes(test,RGB(77,88,99),205,LWA_ALPHA|LWA_COLORKEY);
    Peek::Layer layer;
    if(!layer.attach(test)||!layer.set(40))return 5;
    layer.restore();
    BYTE alpha=0;DWORD flags;COLORREF key;
    if(!GetLayeredWindowAttributes(test,&key,&alpha,&flags)||alpha!=205||flags!=3||key!=RGB(77,88,99))return 6;
    DestroyWindow(test);
    if(Keys::get(51).active||Keys::get(51).initial!=(Keys::chord('Q',MOD_ALT)|Keys::disabled)||Peek::wheelHook||DockMotion::count)return 7;
    std::cout<<"Window alpha, flags, key restoration OK\n";
    memory("peek released");
    auto sample=[&](bool keys,bool names=false){
        QuickPanel::Panel a;a.keys=keys;a.names=names;
        if(!a.p.init())return false;
        a.p.light=false;a.p.opaque=true;a.p.ink=ColorF(0xfafafa);a.p.base=ColorF(0x13151b);
        if(!keys){
            a.sound.rows.resize(5);
            int i=0;
            for(LPCWSTR title:{L"Headphones (USB Audio)",L"Notepad",L"Paint",L"Music",L"System sounds"}){
                auto& row=a.sound.rows[i];row.label=title;row.volume=.8f-i*.15f;row.muted=i==4;
                wchar_t sys[MAX_PATH]{};GetSystemDirectoryW(sys,MAX_PATH);
                if(i>0&&i<4)row.path=wstring(sys)+(i==1?L"\\notepad.exe":i==2?L"\\mspaint.exe":L"\\sndvol.exe");
                i++;
            }
        }
        a.rows=a.count();a.height=a.firstY()+a.rows*a.rowHeight()+a.footer();
        if(!a.p.surface(a.width(),a.height))return false;
        a.p.scale=1;
        a.draw();GdiFlush();
        std::ofstream f(keys?"checks/keypanel.bgra":names?"checks/namespanel.bgra":"checks/mixpanel.bgra",std::ios::binary);
        f.write((char*)a.p.bits,a.width()*a.height*4);
        std::cout<<(keys?"keys":"mixer")<<" height "<<a.height<<std::endl;
        if(keys)return a.hit(324,114)==201&&a.hit(167,70)==100;
        return a.hit(30,24)==400&&a.hit(215,60)==501&&a.hit(225,24)==2;
    };
    for(auto& e:Keys::list){e.value=e.initial;e.active=!(e.value&Keys::disabled);}
    std::vector<int> commands;
    {
        HMENU m=TrayMenu::build();OrynMenu::Popup popup;
        if(!m||!popup.init(m,1024,600)||popup.limit()||!popup.draw())return 30;
        DestroyMenu(m);
        for(auto& i:popup.items)if(i.enabled())commands.push_back(i.id);
        if(popup.height>200||popup.items.size()!=6)return 31;
        std::ofstream out("checks/tray-small.bgra",std::ios::binary);
        GdiFlush();out.write((const char*)popup.bits,popup.width*popup.height*4);
    }
    if(commands!=std::vector<int>{RING,Protocol::Capture,Protocol::Clipboard,Protocol::Settings,QUIT})return 33;
    std::cout<<commands.size()<<" tray commands OK"<<std::endl;
    if(!sample(true)||!sample(false)||!sample(false,true))return 8;
    memory("rendered");
    {
        Mixer::Audio audio;
        auto t=DockMotion::now();audio.scan();auto first=DockMotion::now()-t;audio.enumerate();
        std::cout<<"read-only default + apps "<<audio.rows.size()<<" devices "<<audio.outputs.size()<<" first ms "<<first<<std::endl;
        if(audio.rows.empty()&&!audio.outputs.empty())return 9;
        t=DockMotion::now();
        for(int i=0;i<20;++i)audio.scan();
        std::cout<<"warm ms "<<(DockMotion::now()-t)/20<<std::endl;
        memory("mixer live");
    }
    memory("mixer closed");
    // Exercise hotkey replacement using test-only function keys in a test hive.
    HKEY temp;
    wstring path=L"Software\\OrynKeyTest-"+std::to_wstring(GetCurrentProcessId());
    if(RegCreateKeyExW(HKEY_CURRENT_USER,path.c_str(),0,nullptr,REG_OPTION_NON_VOLATILE,KEY_ALL_ACCESS,nullptr,&temp,nullptr))return 10;
    if(RegOverridePredefKey(HKEY_CURRENT_USER,temp))return 11;
    for(auto& entry:Keys::list)entry.active=false;
    auto& ring=Keys::get(Protocol::Ring);
    if(Keys::freshValue(ring)!=Keys::chord(VK_SPACE))return 13;
    // Avoid claiming the user's ring shortcut during tests.
    ring.initial=Keys::chord(VK_F22);
    Keys::start();
    if(!ring.active||Keys::read(ring)!=ring.initial)return 13;
    for(auto& entry:Keys::list)if(entry.id!=Protocol::Ring&&(entry.active||!(Keys::read(entry)&Keys::disabled)))return 13;
    QuickPanel::Panel panel;panel.keys=true;panel.listen=1;panel.assign(Keys::chord(VK_F23));
    if(Keys::get(51).active||!(Keys::read(Keys::get(51))&Keys::disabled))return 14;
    auto& e=Keys::get(1);
    auto saved=Keys::chord(VK_F23);
    auto first=Keys::change(e,saved);
    std::wcout<<L"Shortcut test "<<first<<L" saved "<<Keys::read(e)<<L" expected "<<saved<<std::endl;
    bool ok=first.empty()&&Keys::read(e)==saved&&e.active;
    ok&=!Keys::change(Keys::get(51),saved).empty();
    ok&=Keys::change(e,Keys::chord(VK_F24)).empty()&&Keys::read(e)==Keys::chord(VK_F24);
    ok&=Keys::change(e,e.value|Keys::disabled).empty()&&!e.active;
    RegOverridePredefKey(HKEY_CURRENT_USER,nullptr);RegCloseKey(temp);RegDeleteTreeW(HKEY_CURRENT_USER,path.c_str());
    DestroyWindow(host);OleUninitialize();return ok?0:12;
}
