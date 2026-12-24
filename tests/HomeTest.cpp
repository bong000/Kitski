// Two-process persistence test with an isolated registry root. No real Orbit preferences.
#define ORYN_ISOLATED_FILE_HISTORY
#include "Orbit.cpp"
int wmain(int argc,wchar_t** argv){
    if(argc!=3||wcsncmp(argv[1],L"Software\\OrbitHomeTest-",23))return 1;
    HKEY root=nullptr;
    if(RegOpenKeyExW(HKEY_CURRENT_USER,argv[1],0,KEY_ALL_ACCESS,&root))return 2;
    if(RegOverridePredefKey(HKEY_CURRENT_USER,root))return 3;
    static int notices=0;
    auto capture=[](DWORD op,PNOTIFYICONDATAW data)->BOOL{
        if(op!=NIM_MODIFY||data->uFlags!=NIF_INFO||!(data->dwInfoFlags&NIIF_NOSOUND)||
           !(data->dwInfoFlags&NIIF_RESPECT_QUIET_TIME)||!data->szInfoTitle[0])return FALSE;
        ++notices;return TRUE;
    };
    auto next=Updates::current+1;
    Updates::notifyRelease(next,capture); // manual
    Updates::automatic=true;
    Updates::enabled=false;
    Updates::notifyRelease(next,capture);
    Updates::enabled=true;
    Updates::notifyRelease(Updates::current,capture);
    if(notices)return 93;
    Updates::notifyRelease(next,capture);
    Updates::notifyRelease(next,capture);
    if(notices!=(!wcscmp(argv[2],L"write")?1:0))return 94;
    if(!wcscmp(argv[2],L"read")){
        Updates::notifyRelease(next+1,capture);
        if(notices!=1)return 95;
    }
    Updates::automatic=false;
    if(FileActivity::enabled()||!FileActivity::set(true))return 90;
    FileActivity::remember(FileActivity::Recorded,L"D:\\Demo\\clip.mkv");
    FileActivity::remember(FileActivity::Recorded,L"D:\\Demo\\clip.mkv");
    FileActivity::remember(FileActivity::Opened,L"C:\\Demo\\report.pdf");
    auto activity=FileActivity::load();
    if(activity.size()!=2||activity[0].event!=FileActivity::Opened||activity[1].event!=FileActivity::Recorded)return 91;
    if(!FileActivity::set(false)||!FileActivity::load().empty())return 92;
    std::vector<HMONITOR> screens;
    EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR h,HDC,LPRECT,LPARAM l)->BOOL{
        reinterpret_cast<std::vector<HMONITOR>*>(l)->push_back(h);return TRUE;
    },reinterpret_cast<LPARAM>(&screens));
    if(screens.empty())return 19;
    for(auto slot:{DockMotion::Music,DockMotion::Notes,DockMotion::Timer}){
        auto screen=screens[slot%screens.size()];
        MONITORINFO mi{sizeof mi};if(!GetMonitorInfoW(screen,&mi))return 20;
        RECT work=mi.rcWork;
        LONG top=work.top+73+slot*41;
        DockMotion::Position pos;
        if(!wcscmp(argv[2],L"write")){
            if(!pos.save(slot,work,1,slot!=DockMotion::Notes,top))return 21;
        }else{
            auto fallback=screens[(slot+1)%screens.size()];
            if(!pos.load(slot)||pos.resolve(fallback)!=screen||pos.y(work,1)!=top||
               pos.side!=(slot!=DockMotion::Notes))return 22;
            OffsetRect(&work,-1500,-600);
            if(pos.y(work,1)!=top-600)return 23;
            work.bottom=work.top+500;
            if(pos.y(work,2)<work.top||pos.y(work,2)>work.bottom-72)return 24;
            wcscpy(pos.device,L"Disconnected monitor");
            if(pos.resolve(fallback)!=fallback)return 25;
            pos.offset=-1;if(pos.valid())return 26;
        }
    }
    Home::Layout example=Home::defaults;
    Home::assign(example,0,8);Home::assign(example,2,4);
    if(!wcscmp(argv[2],L"write")){
        DWORD old=7,existing=8,got=0,n=4;
        if(RegSetKeyValueW(HKEY_CURRENT_USER,AppPaths::legacy,L"Shortcut1",REG_DWORD,&old,4)||
           RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\Orbit\\Notes",L"Active",REG_DWORD,&old,4)||
           RegSetKeyValueW(HKEY_CURRENT_USER,AppPaths::key,L"Shortcut1",REG_DWORD,&existing,4))return 13;
        auto base=std::filesystem::path(L"checks")/std::filesystem::path(argv[1]).filename();
        std::filesystem::create_directories(base/L"Orbit");
        std::ofstream(base/L"Orbit"/L"shelf.txt")<<"sample";
        if(!AppPaths::migrate(base)||!AppPaths::migrate(base))return 14;
        if(RegGetValueW(HKEY_CURRENT_USER,AppPaths::key,L"Shortcut1",RRF_RT_REG_DWORD,nullptr,&got,&n)||got!=existing)return 15;
        if(RegGetValueW(HKEY_CURRENT_USER,AppPaths::notes,L"Active",RRF_RT_REG_DWORD,nullptr,&got,&n)||got!=old)return 16;
        if(std::filesystem::file_size(base/L"Oryn"/L"shelf.txt")!=6)return 17;
        for(auto dir:{L"Orbit",L"Oryn"}){
            std::filesystem::remove(base/dir/L"shelf.txt");
            std::filesystem::remove(base/dir);
        }
        std::filesystem::remove(base);
        Notes::Book b,restored;
        b.pages={L"one",L"two"};b.index=1;
        if(!b.save()||!restored.load()||restored.pages!=b.pages||restored.index!=1)return 18;
        b.pages.assign(12,wstring(20000,L'x'));b.index=4;b.names[4]=L"Draft";
        if(!b.save())return 100;
        b.pages[4]=L"unsaved";if(!b.checkpoint()||!b.checkpointed)return 101;
        b.pages[4]=L"recovered";if(!b.checkpoint())return 102;
        Notes::Book recovered;
        if(!recovered.load()||!recovered.checkpointed||recovered.pages!=b.pages||recovered.names!=b.names)return 103;
        // Simulate a new full save followed by interrupted journal cleanup.
        recovered.checkpointed=false;recovered.pages[4]=L"latest";
        if(!recovered.save()||!b.load()||b.checkpointed||b.pages[4]!=L"latest")return 104;
        b.pages[4].clear();if(!b.checkpoint())return 105;
        if(!Home::save(example))return 4;
    }else{
        Notes::Book afterExit;
        if(!afterExit.load()||!afterExit.checkpointed||afterExit.index!=4||!afterExit.pages[4].empty()||
           afterExit.title()!=L"Draft"||!afterExit.save()||!afterExit.load()||afterExit.checkpointed)return 106;
        Home::load();
        if(Home::current!=example)return 5;
        menu(kind=L"Browser");
        if(actions[0]!=L"WebSave"||actions[3]!=L"WebCopy"||actions[6]!=L"WebNote")return 12;
        {
            menu(kind=L"Quick tools");
            if(actions[0]!=L"Compress"||actions[2]!=L"Clipboard"||actions[4]!=L"Annotate")return 6;
            menu(L"Tools");if(std::find(actions.begin(),actions.end(),L"Compress")!=actions.end())return 7;
        }
        files={L"file.pdf"};menu(kind=L"PDF");if(actions[0]!=L"Universal")return 8;
        files={L"image.png"};menu(kind=L"Images");if(actions[0]!=L"Universal")return 9;
        for(int slot=0;slot<8;slot++)for(int id=0;id<_countof(Home::catalog);id++){
            auto test=example;Home::assign(test,slot,id);
            if(!Home::valid(test)||test[slot]!=id)return 10;
        }
        example[0]=example[1];if(Home::save(example))return 11;
        if(!Home::save(Home::defaults))return 12;
    }
    // Exercise a hidden Settings window under the disposable profile.
    if(!wcscmp(argv[2],L"write")){
        AppearancePanel panel;
        panel.window=CreateWindowW(L"STATIC",L"",WS_POPUP,32,48,1072,514,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!panel.window)return 41;
        panel.canvas.rows=514;
        panel.rememberPosition();
        panel.toggleRail();panel.railFrame(true);
        RECT bounds{};GetWindowRect(panel.window,&bounds);
        if(bounds.right-bounds.left!=panel.w+panel.narrow||panel.railTime)return 42;
        DestroyWindow(panel.window);panel.window=nullptr;
    }else{
        DWORD compact=0,bytes=sizeof compact;AppearancePanel::Placement placement{};
        if(!placement.read()||!placement.screen.resolve(nullptr)||
            RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"SettingsCompact",RRF_RT_REG_DWORD,nullptr,&compact,&bytes)||compact!=1)return 43;
    }
    RegOverridePredefKey(HKEY_CURRENT_USER,nullptr);RegCloseKey(root);
    return 0;
}
