// Part of AppearancePanel. Coordinates are relative to the content pane.
static constexpr int wide=192,narrow=66,total=wide+w;
static constexpr LPCWSTR accelerationModes[]={L"Automatic",L"CPU only",L"Prefer GPU"};
int acceleration=Acceleration::Automatic;
bool gpuSpeech=false;
int rail=wide,targetRail=wide,startRail=wide;
double railTime=0;
LONG railLeft=0;
struct Placement {
    DockMotion::Position screen;
    LONG left=0;
    bool read(){
        DWORD n=sizeof(*this);
        return !RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"SettingsPosition",RRF_RT_REG_BINARY,nullptr,this,&n)
            &&n==sizeof(*this)&&screen.valid()&&left>=0&&left<=1000000;
    }
};
void rememberPosition(){
    if(!window||IsIconic(window)||exiting)return;
    auto mon=MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof mi};RECT r;Placement pos{};
    if(!GetMonitorInfoW(mon,&mi)||!GetWindowRect(window,&r)||!DockMotion::Position::identity(mon,pos.screen.device))return;
    pos.left=std::max(0L,r.left-mi.rcWork.left);
    pos.screen.travel=mi.rcWork.bottom-mi.rcWork.top;
    pos.screen.offset=std::clamp(r.top-mi.rcWork.top,0L,pos.screen.travel);
    RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"SettingsPosition",REG_BINARY,&pos,sizeof pos);
}
void railFrame(bool finish=false){
    float t=finish?1.f:std::clamp(float(nowMs()-railTime)/155.f,0.f,1.f);
    if(t>=1){if(window)DockMotion::end(window,72);railTime=0;}
    int next=int(lround(targetRail+(startRail-targetRail)*(1-t)*(1-t)*(1-t)));
    if(rail==next&&t<1)return;
    rail=next;canvas.originX=rail;invalidate();
    if(!window)return;
    RECT r;GetWindowRect(window,&r);
    int width=MulDiv(w+rail,int(dpi*96+.5f),96);
    MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&mi);
    LONG left=std::max(mi.rcWork.left,std::min(railLeft,mi.rcWork.right-width));
    SetWindowPos(window,nullptr,left,r.top,width,canvas.rows,SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOCOPYBITS);
    UpdateWindow(window);
    if(t>=1&&left!=railLeft)rememberPosition();
}
void toggleRail(){
    targetRail=targetRail==wide?narrow:wide;
    startRail=rail;railTime=nowMs();
    if(!window){railFrame(true);return;}
    RECT r;GetWindowRect(window,&r);railLeft=r.left;
    DWORD compact=targetRail==narrow;
    RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"SettingsCompact",REG_DWORD,&compact,sizeof compact);
    BOOL animate=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animate,0);
    if(!animate||!DockMotion::begin(window,72))railFrame(true);
}
enum Page {General,Look,HomePage,Bindings,Features,Languages,About};
int page=Look,group=0,listening=-1;
wstring warning,currency;
bool atLogin=false;
int office=0;
bool musicValues[5]{},restoreNotes=true;
bool foxValues[Companion::OptionCount]{};
int foxChoices[Companion::ChoiceCount]{},foxTab=0;
struct TabSpan {float x=0,width=0;};
TabSpan featureSpans[7]{},behaviorSpans[3]{};
bool hasPreview()const{return page==Look||page==HomePage;}
static constexpr LPCWSTR runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static wstring startupCommand(){
    wchar_t path[32768];DWORD n=GetModuleFileNameW(nullptr,path,32768);
    return n&&n<32768?L"\""+wstring(path,n)+L"\" --quiet":wstring();
}
void readOptions(){
    if(page==Features){
        if(group==1)for(int i=0;i<5;i++)musicValues[i]=Music::pref(musicKeys[i],i==1)!=0;
        if(group==2)restoreNotes=Music::pref(L"RestoreNotes",1)!=0;
        if(group==6){
            for(int i=0;i<Companion::OptionCount;i++)foxValues[i]=Companion::option(i);
            for(int i=0;i<Companion::ChoiceCount;i++)foxChoices[i]=Companion::choice(i);
        }
    }
    if(page==General){
        wchar_t cmd[32768]{};DWORD n=sizeof cmd;
        atLogin=!RegGetValueW(HKEY_CURRENT_USER,runKey,L"Oryn",RRF_RT_REG_SZ,nullptr,cmd,&n)&&startupCommand()==cmd;
        office=OfficeEngine::preference();
        auto folder=Notes::speechDir().parent_path();
        gpuSpeech=Acceleration::available(folder,L"whisper-vulkan.exe");
        acceleration=int(Acceleration::mode());
        currency=Rates::baseCurrency();
    }
}
struct Hit {int id;D2D1_RECT_F rect;};
std::vector<Hit> controls;
int settingsHit(float x,float y)const{
    for(auto& c:controls)if(x>=c.rect.left&&x<c.rect.right&&y>=c.rect.top&&y<c.rect.bottom)return c.id;
    return -1;
}
void navigate(int next){
    if(picking)endColor(false);
    hot=focusId=listening=grab=-1;warning.clear();
    int old=page;
    page=next;editing=page==HomePage;
    if(editing&&old!=page){section=0;toolQuery.clear();selectText=false;filterTools();}
    if(hasPreview()){
        if(!scene){
            if(!loadPreview()){page=General;editing=false;note(L"Could not open the ring preview.");}
        }else if(old!=page)update(false);
    }
    readOptions();invalidate();
}
void bindKey(UINT vk){
    if(vk==VK_ESCAPE){listening=-1;warning.clear();invalidate();return;}
    if(vk==VK_CONTROL||vk==VK_SHIFT||vk==VK_MENU||vk==VK_LWIN||vk==VK_RWIN)return;
    UINT mods=(GetKeyState(VK_CONTROL)<0?MOD_CONTROL:0)|(GetKeyState(VK_MENU)<0?MOD_ALT:0)|
        (GetKeyState(VK_SHIFT)<0?MOD_SHIFT:0)|((GetKeyState(VK_LWIN)<0||GetKeyState(VK_RWIN)<0)?MOD_WIN:0);
    if((!(mods&(MOD_CONTROL|MOD_ALT|MOD_WIN))&&(vk<VK_F1||vk>VK_F24))||vk==VK_PROCESSKEY)
        warning=L"Use Ctrl, Alt, Win or a function key";
    else {
        auto& entry=Keys::list[listening];
        warning=Keys::change(entry,Keys::chord(vk,mods)|(entry.value&Keys::disabled));
        if(warning.empty())listening=-1;
    }
    invalidate();
}
static constexpr LPCWSTR musicKeys[]={L"StartMusic",L"HideFullscreen",L"ShowSongPreview",L"ReactiveBars",L"PreferSpotify"};
static constexpr LPCWSTR searchSources[]={L"Kitski Index",L"Everything",L"Personal folders"};
static constexpr LPCWSTR engines[]={L"Automatic",L"Microsoft Office",L"LibreOffice"};
void toggleMusic(int i){
    HWND h=FindWindowW(Music::cls,nullptr);
    auto player=h&&GetWindowThreadProcessId(h,nullptr)==GetCurrentThreadId()?
        (Music::Player*)GetWindowLongPtrW(h,GWLP_USERDATA):nullptr;
    if(player){constexpr int ids[]={3,6,7,5,1};player->preference(ids[i]);}
    else Music::store(musicKeys[i],!Music::pref(musicKeys[i],i==1));
}
int selectOption(int id,LPCWSTR const* labels,int count,int current,bool libre=false){
    POINT pt{};for(auto& c:controls)if(c.id==id)pt={LONG((rail+c.rect.right-210)*dpi),LONG(c.rect.bottom*dpi)};
    ClientToScreen(window,&pt);
    auto m=CreatePopupMenu();if(!m)return -1;
    for(int i=0;i<count;i++)AppendMenuW(m,i==current?MF_CHECKED:0,i+1,labels[i]);
    if(libre&&OfficeEngine::libre().empty())AppendMenuW(m,0,10,L"Download LibreOffice");
    if(id==207){
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        AppendMenuW(m,0,10,gpuSpeech?L"Manage GPU speech pack":L"Download GPU speech pack");
    }
    int choice=OrynMenu::show(m,window,pt);DestroyMenu(m);
    return choice-1;
}
void settingsAction(int id){
    bool confirmed=warning==L"Select Clear clipboard history again to confirm.";
    warning.clear();listening=-1;
    if(id==1010){toggleRail();return;}
    if(id>=1000&&id<1007){navigate(id-1000);return;}
    if(id>=1100&&id<1107){group=id-1100;focusId=-1;readOptions();}
    if(id>=1200&&id<1200+int(std::size(Keys::list)))listening=id-1200;
    if(id>=1300&&id<1300+int(std::size(Keys::list))){
        auto& e=Keys::list[id-1300];
        warning=Keys::change(e,e.active?e.value|Keys::disabled:e.value&~Keys::disabled);
    }
    if(id>=1400&&id<1405){toggleMusic(id-1400);readOptions();}
    if(id>=260&&id<260+Companion::OptionCount){
        Companion::toggle(id-260);readOptions();
    }
    if(id>=280&&id<280+Companion::ChoiceCount){
        int i=id-280;
        auto& c=Companion::choices[i];
        int value=selectOption(id,c.labels,c.count,foxChoices[i]);
        if(value>=0&&value!=foxChoices[i]){Companion::configure(i,value);readOptions();}
    }
    if(id>=290&&id<293){foxTab=id-290;hot=-1;}
    if(id>=1500&&id<1500+Companion::choices[Companion::Coat].count){
        Companion::configure(Companion::Coat,id-1500);readOptions();
    }
    auto open=[&](LPCWSTR path,LPCWSTR args=nullptr){
        if((INT_PTR)ShellExecuteW(window,L"open",path,args,nullptr,SW_SHOWNORMAL)<=32)note(L"Could not open this item.");
    };
    switch(id){
    case 253:{
        int choice=selectOption(id,searchSources,3,int(SearchUsage::source));
        if(choice<0||choice>2)break;
        if(!SearchUsage::setSource(choice)){warning=L"Could not save search options.";break;}
        LocalSearch::expire();
        if(!choice&&SearchUsage::enabled(SearchUsage::files))LocalSearch::Index::start(ring);
        else LocalSearch::Index::cancel();
        break;}
    case 251:case 252:case 254:{
        constexpr SearchUsage::Option options[]={SearchUsage::apps,SearchUsage::files,SearchUsage::everything,SearchUsage::ranking};
        if(!SearchUsage::toggle(options[id-251]))warning=L"Could not save search options.";
        if(!SearchUsage::enabled(SearchUsage::apps))LocalSearch::applications.reset();
        if(id==252){
            if(!SearchUsage::source&&SearchUsage::enabled(SearchUsage::files))LocalSearch::Index::start(ring);
            else LocalSearch::Index::cancel();
        }
        LocalSearch::expire();break;}
    case 256:
        if(!FileActivity::set(!FileActivity::enabled()))warning=L"Could not update recent files.";
        LocalSearch::expire();break;
    case 255:
        SearchUsage::usage()={};
        RegDeleteKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"ActionCounts");warning=L"Ranking reset";break;
    case 201:{
        auto cmd=startupCommand();
        auto rc=atLogin?RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,L"Oryn"):
            cmd.empty()?ERROR_INVALID_DATA:RegSetKeyValueW(HKEY_CURRENT_USER,runKey,L"Oryn",REG_SZ,cmd.c_str(),DWORD((cmd.size()+1)*2));
        if(rc)note(L"Could not change launch at sign-in.");
        readOptions();break;}
    case 202:action(Protocol::BaseCurrency);break;
    case 203:action(Protocol::BrowserRing);break;
    case 204:action(Protocol::SelectionHints);break;
    case 205:action(PAUSE);break;
    case 207:{
        int choice=selectOption(id,accelerationModes,3,acceleration);
        if(choice==9){
            auto file=std::filesystem::path(exe).parent_path()/L"Oryn.Packs.exe";
            open(file.c_str(),gpuSpeech?L"--general":L"--offer-gpu");break;
        }
        if(choice>=0&&!Acceleration::save(choice))note(L"Could not save hardware acceleration.");
        readOptions();break;}
    case 206:{
        int result=selectOption(id,engines,3,office,true);
        if(result==9)OfficeEngine::download();
        else if(result>=0&&result<=2&&!OfficeEngine::save(result))note(L"Could not save the document converter.");
        readOptions();break;}
    case 210:action(Protocol::History);break;
    case 211:action(Protocol::CleanLinks);break;
    case 212:
        if(confirmed){action(Protocol::ClearHistory);warning=L"History cleared";}
        else warning=L"Select Clear clipboard history again to confirm.";
        break;
    case 213:action(Protocol::Clipboard);break;
    case 214:action(Protocol::Music);break;
    case 215:action(NOTES);break;
    case 216:
        Music::store(L"RestoreNotes",!restoreNotes);readOptions();
        break;
    case 217:{
        auto i=selectOption(id,Countdown::tones,4,Countdown::tone);
        if(i>=0&&i<4){
            Countdown::tone=i;Countdown::chime();
            RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"TimerTone",REG_DWORD,&Countdown::tone,4);
            if(Countdown::window)PostMessageW(Countdown::window,Protocol::RefreshTheme,0,0);
        }break;}
    case 218:action(COUNTDOWN);break;
    case 219:case 220:{
        auto& entry=Keys::get(id==219?Protocol::Peek:Protocol::PinPeek);
        warning=Keys::change(entry,entry.active?entry.value|Keys::disabled:entry.value&~Keys::disabled);break;}
    case 221:navigate(Bindings);return;
    case 230:case 231:case 232:{
        auto file=std::filesystem::path(exe).parent_path()/L"Oryn.Packs.exe";
        open(file.c_str(),id==230?L"--manage":id==231?L"--translation":L"--general");break;}
    case 245:{
        DWORD on=!Updates::enabled;
        if(!RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"CheckUpdates",REG_DWORD,&on,sizeof on)){
            Updates::enabled=on;Updates::schedule(host);
        }else warning=L"Could not save update preferences.";
        break;}
    case 240:if(Updates::latest<=Updates::current){Updates::check(host);break;}open(L"https://github.com/bong000/Kitski/releases/latest");break;
    case 241:open(L"https://github.com/bong000/Kitski/blob/main/docs/Benchmarking.md");break;
    case 242:if(!Feedback::open(window,false,L"Kitski"))note(L"Could not open GitHub.");break;
    case 243:open(L"https://github.com/bong000/Kitski#readme");break;
    case 244:open(L"https://github.com/bong000/Kitski");break;
    }
    invalidate();
}

inline static constexpr LPCWSTR names[]={L"General",L"Appearance",L"Rings",L"Shortcuts",L"Features",L"Languages",L"About"};
void drawSettings(ColorF fg,ColorF muted,ColorF accent){
    auto rt=canvas.rt.Get();controls.clear();
    auto text=[&](const wstring& s,float x,float y,float width,ColorF color,IDWriteTextFormat* font=nullptr){
        rt->DrawText(s.c_str(),UINT32(s.size()),font?font:body.Get(),RectF(x,y-16,x+width,y+16),canvas.color(color),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    };
    auto fill=[&](D2D1_RECT_F bounds,ColorF color,float alpha,float r=0){
        rt->FillRoundedRectangle(RoundedRect(bounds,r,r),canvas.color(color,alpha));
    };
    auto item=[&](int id,D2D1_RECT_F rect,bool selected=false){
        controls.push_back({id,rect});bool over=hot==id||focusId==id;
        if(prefs.highlight&&(selected||over))fill(rect,selected?accent:fg,selected?.13f:.065f,5);
        if(focusId==id)rt->DrawRoundedRectangle(RoundedRect(rect,5,5),canvas.color(accent),1);
        return over;
    };
    constexpr LPCWSTR icons[]={L"Settings",L"Colour",L"Tools",L"Keys",L"Capture",L"Translate",L"Info"};
    fill(RectF(-rail,0,0,h),fg,preview.light?.035f:.032f);
    fill(RectF(-1,0,0,h),fg,.07f);
    auto sidebar=RectF(11-rail,20,53-rail,58);
    controls.push_back({1010,sidebar});
    if(focusId==1010)rt->DrawRoundedRectangle(RoundedRect(RectF(16-rail,22,50-rail,56),4,4),canvas.color(accent),1);
    canvas.symbol("M5 4L19 4Q21 4 21 6L21 18Q21 20 19 20L5 20Q3 20 3 18L3 6Q3 4 5 4ZM9 4L9 20",33-rail,39,.95f,hot==1010||focusId==1010?accent:fg);
    rt->PushAxisAlignedClip(RectF(-rail,0,-10,h),D2D1_ANTIALIAS_MODE_ALIASED);
    if(rail>narrow)text(L"Settings",62-rail,39,119,fg,heading.Get());
    for(int i=0;i<7;i++){
        float y=i==6?h-38:96+i*45;
        int id=1000+i;
        controls.push_back({id,RectF(10-rail,y-19,-11,y+19)});
        bool highlighted=i==page||hot==id||focusId==id;
        if(focusId==id)rt->DrawRoundedRectangle(RoundedRect(RectF(16-rail,y-17,50-rail,y+17),4,4),canvas.color(accent),1);
        canvas.symbol(outline(icons[i]),33-rail,y,.8f,highlighted?accent:muted);
        if(rail>narrow)text(names[i],54-rail,y,130,highlighted?accent:fg);
    }
    rt->PopAxisAlignedClip();
    if(Updates::latest>Updates::current)
        rt->FillEllipse(Ellipse(Point2F(44-rail,h-48),3,3),canvas.color(accent));
    if(hasPreview())return;
    for(int i=0;i<2;i++){
        float x=856-i*38.f;

        canvas.symbol(i?"M5 12L19 12":"M5 5L19 19M19 5L5 19",x,21,.72f,hot==90+i?accent:fg);
    }
    text(page==Languages?L"Languages and components":names[page],40,40,405,fg,heading.Get());
    auto toggle=[&](float x,float y,bool on){
        fill(RectF(x-19,y-10,x+19,y+10),on?accent:fg,on?1:.29f,10);
        rt->FillEllipse(Ellipse(Point2F(x+(on?9:-9),y),7,7),canvas.color(on?preview.base:ColorF(0xffffff)));
    };
    float top=78;
    auto row=[&](int id,LPCWSTR title,LPCWSTR desc,int state=-1,wstring value=L"",bool drop=false){
        float spacing=page==General?60.f:page==Features&&group==5?57.f:64.f;
        float y=top+spacing/2;
        bool over=item(id,RectF(29,top+1,850,top+spacing-1));
        text(title,41,y-(desc[0]?10:0),535,over?accent:fg);
        if(desc[0])text(desc,41,y+11,550,muted,small.Get());
        if(state>=0)toggle(812,y,state);
        else{
            if(!value.empty()){
                body->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                text(value,580,y,224,over?accent:muted);
                body->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            }
            canvas.symbol(drop?"M6 9L12 15L18 9":"M9 5L16 12L9 19",824,y,.74f,over?accent:muted);
        }
        top+=spacing;fill(RectF(41,top-1,831,top),fg,.08f);
    };
    if(page==General){
        row(201,L"Launch at sign-in",L"Start Kitski in the system tray when you sign in to Windows.",atLogin);
        row(202,L"Base currency",L"Convert prices in Smart Capture to this currency.",-1,currency);
        row(206,L"Document converter",L"Automatic uses Microsoft Office first, then LibreOffice.",-1,engines[std::clamp(office,0,2)],true);
        row(207,L"Hardware acceleration",gpuSpeech?L"Use the GPU for OCR, Cutout and transcription.":L"Choose a mode for OCR and Cutout or add GPU speech support.",-1,accelerationModes[acceleration],true);
        row(203,L"Browser ring",L"Show page and link actions when you open Kitski in a browser.",browserRingEnabled);
        row(204,L"Translate on Arabic selection",L"Offer translation when you select Arabic text.",selectionHints);
        row(205,L"Alt while dragging",L"Hold Alt while dragging files to open the ring.",!paused);
    }
    if(page==Bindings){
        text(L"Select a key combination to change it.",40,79,680,muted);
        for(int i=0;i<int(std::size(Keys::list));i++){
            auto& entry=Keys::list[i];float x=40+413*(i/6),y=132+56*(i%6);
            bool failed=!entry.active&&!(entry.value&Keys::disabled);
            text(entry.title,x,y,153,hot==1300+i?accent:fg);
            bool over=item(1200+i,RectF(x+146,y-18,x+325,y+18),listening==i);
            text(listening==i?L"Press keys…":Keys::label(entry.value),x+156,y,167,failed?ColorF(0xe66b54):over||listening==i?accent:muted,small.Get());
            item(1300+i,RectF(x+327,y-20,x+384,y+20));
            toggle(x+355,y,entry.active);
            fill(RectF(x,y+27,x+382,y+28),fg,.08f);
        }
    }
    if(page==Features){
        // Cache DirectWrite advances in DIPs. Distribute the space between words,
        // keeping the end labels flush with the controls below each row.
        auto tabs=[&](const auto& labels,auto& spans,int base,int active,float left,float right,float y,ColorF normal){
            const int count=int(std::size(labels));
            if(!spans[0].width){
                float freeSpace=right-left;
                for(int i=0;i<count;i++){
                    ComPtr<IDWriteTextLayout> layout;
                    DWRITE_TEXT_METRICS metrics{};
                    auto n=UINT32(wcslen(labels[i]));
                    if(SUCCEEDED(canvas.dw->CreateTextLayout(labels[i],n,body.Get(),240,32,&layout)))
                        layout->GetMetrics(&metrics);
                    spans[i].width=metrics.width>0?metrics.width:n*8.f;
                    freeSpace-=spans[i].width;
                }
                float x=left;
                for(auto& span:spans){
                    span.x=x;
                    x+=span.width+freeSpace/(count-1);
                }
            }
            for(int i=0;i<count;i++){
                auto [x,width]=spans[i];
                bool hover=item(base+i,RectF(x-11,y-18,x+width+11,y+18));
                text(labels[i],x,y,width+4,i==active||hover?accent:normal);
            }
        };
        constexpr LPCWSTR tags[]={L"Clipboard",L"Music",L"Notes",L"Timer",L"Peek",L"Search",L"Companion"};
        tabs(tags,featureSpans,1100,group,41,831,87,fg);
        fill(RectF(41,112,831,113),fg,.08f);
        top=119;
        if(group==0){
            row(210,L"Background clipboard history",L"Collect copied text and images while Kitski is running.",History::enabled);
            row(211,L"Auto-clean links",L"Remove tracking parameters when you copy a link.",History::autoClean.load());
            row(213,L"Open clipboard",L"Review, search and pin copied items.");
            row(212,L"Clear clipboard history",L"Remove unpinned items from this session.");
        }else if(group==1){
            LPCWSTR labels[]={L"Start Music with Kitski",L"Hide during full screen",L"Expand on song change",L"Audio-reactive bars",L"Prefer Spotify"};
            for(int i=0;i<5;i++)row(1400+i,labels[i],L"",musicValues[i]);
            row(214,L"Open Music",L"");
        }else if(group==2){
            row(216,L"Restore Notes at startup",L"Show the edge tab if Notes was open when you quit Kitski.",restoreNotes);
            row(215,L"Open Notes",L"Edit notes or record a voice note.");
            row(232,L"Offline transcription",L"Manage the speech model for voice notes.");
        }else if(group==3){
            row(217,L"Alert sound",L"Used by timers and alarms.",-1,Countdown::tones[Countdown::tone],true);
            row(218,L"Open Timer",L"Start a countdown or set a repeating alarm.");
        }else if(group==4){
            row(219,L"Hold to Peek",L"Hold the shortcut to see through the active window.",Keys::get(Protocol::Peek).active);
            row(220,L"Pin Peek",L"Toggle Peek without holding the shortcut.",Keys::get(Protocol::PinPeek).active);
            row(221,L"Change shortcuts",L"");
        }else if(group==5){
            row(251,L"Installed apps",L"Find apps by name or initials.",SearchUsage::enabled(SearchUsage::apps));
            row(252,L"Files and folders",L"Search names as you type. Ctrl+Enter shows a result in Explorer.",SearchUsage::enabled(SearchUsage::files));
            row(253,L"Search source",SearchUsage::source==0?L"Index names on local NTFS drives.":SearchUsage::source==1?
                L"Use Everything when running, or search personal folders.":L"Search your Desktop, Downloads, Documents and media.",
                -1,searchSources[SearchUsage::source],true);
            row(254,L"Rank by usage",L"Move frequently used apps and actions higher in search.",SearchUsage::enabled(SearchUsage::ranking));
            row(256,L"Remember files",L"Keep the last 32 opens and exports in Kitski. Turn off to clear.",FileActivity::enabled());
            row(255,L"Reset ranking",L"Clear local app and action counts.");
        }else{
            using namespace Companion;
            fill(RectF(368,133,369,479),fg,.09f);
            bool master=item(260,RectF(29,123,344,165));
            text(L"Desktop fox",41,144,220,master?accent:fg);
            toggle(313,144,foxValues[Enabled]);
            // A still pose uses this panel's render target, even with the pet off.
            FoxRig sample{canvas};
            int previewCoat=foxChoices[Coat];
            for(int i=0;i<Companion::choices[Coat].count;i++){
                float x=52+30*i;
                if(item(1500+i,RectF(x-15,267,x+15,296)))previewCoat=i;
                auto dot=Point2F(x,281);
                auto fur=FoxRig::colours[i];
                rt->FillEllipse(Ellipse(dot,9,9),canvas.color(ColorF(fur.mid)));
                if(i==foxChoices[Coat]||hot==1500+i)
                    rt->DrawEllipse(Ellipse(dot,12,12),canvas.color(i==foxChoices[Coat]?accent:muted),1.5f);
            }
            if(sample.init(previewCoat)){
                float n=66+13*foxChoices[Companion::Size];
                FoxRig::Pose pose;
                pose.awake=pose.stand=1;
                sample.render(pose,n,Matrix3x2F::Translation(187-n*.5f,261-n*.94f)*canvas.transform());
                rt->SetTransform(canvas.transform());
            }
            for(int i=0;i<ChoiceCount;++i){
                float y=315+36*i;
                bool hover=item(280+i,RectF(29,y-18,344,y+18));
                auto& c=Companion::choices[i];
                text(c.title,41,y,140,hover?accent:fg);
                body->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                text(c.labels[i==Coat?previewCoat:foxChoices[i]],181,y,125,hover?accent:muted);
                body->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                canvas.symbol("M6 9L12 15L18 9",325,y,.74f,hover?accent:muted);
            }
            bool hold=item(260+HoldFiles,RectF(29,443,344,494));
            text(L"Hold dropped files",41,457,245,hold?accent:fg);
            text(L"Drag the paper to copy files elsewhere.",41,477,300,muted,small.Get());
            toggle(313,457,foxValues[HoldFiles]);
            constexpr LPCWSTR labels[]={L"Pointer",L"Movement",L"Reactions"};
            tabs(labels,behaviorSpans,290,foxTab,405,831,144,muted);
            float y=191;
            auto behavior=[&](Option key,LPCWSTR title,LPCWSTR hint){
                bool hover=item(260+key,RectF(396,y-24,843,y+24));
                text(title,405,y-9,370,hover?accent:fg);
                text(hint,405,y+10,378,muted,small.Get());
                toggle(812,y,foxValues[key]);
                y+=51;
            };
            if(foxTab==0){
                behavior(LookAtPointer,L"Follow the pointer",L"Look up when the pointer comes close.");
                behavior(HoverPet,L"Pet on hover",L"Snuggle when you move over the fox.");
                behavior(Hearts,L"Hearts",L"Show a heart after three quick pets.");
                behavior(Boops,L"Paw taps",L"Hold the pointer still near the nose.");
                behavior(Pounces,L"Pounce",L"Wiggle the pointer to invite a leap.");
                behavior(Ears,L"Ear flicks",L"Twitch the nearer ear on approach.");
            }else if(foxTab==1){
                behavior(Wander,L"Wander",L"Take occasional walks, including across displays.");
                behavior(Perches,L"Window surfing",L"Ride a moving window while wandering.");
                behavior(Sprints,L"Sprints",L"Sometimes run instead of walking.");
                behavior(Stumbles,L"Sleepy steps",L"Stumble a little on waking up for a walk.");
                behavior(Rolls,L"Forward rolls",L"Occasionally roll after a quick throw.");
                behavior(Shakes,L"Shake off",L"Sometimes shake after you put the fox down.");
            }else{
                behavior(MusicReaction,L"Music",L"Bob along when music plays in Kitski.");
                behavior(Events,L"Timers and downloads",L"Nap during a timer and perk up on completion.");
                behavior(Chases,L"Tail chasing",L"Chase the tail during idle moments.");
                behavior(Gifts,L"Leaf gifts",L"Bring you a leaf from time to time.");
                behavior(Sneezes,L"Sneezes",L"Occasionally sneeze while resting.");
                behavior(Flakes,L"Snowflakes",L"Sometimes sneeze out a snowflake.");
            }
        }
    }
    if(page==Languages){
        row(230,L"Text recognition",L"English is included. Add writing systems for screenshots and scans.");
        row(231,L"Offline translation",L"Choose which language pairs to install.");
        row(232,L"Media and speech",L"Manage yt-dlp, FFmpeg, offline transcription and GPU speech.");
    }
    if(page==About){
        text(L"Kitski  "+Updates::version(Updates::current),40,82,300,accent);top=104;
        bool available=Updates::latest>Updates::current;
        auto status=available?L"Kitski "+Updates::version(Updates::latest)+L" is available":
            Updates::busy?L"Checking GitHub…":Updates::failed?L"Couldn’t reach GitHub. Select to retry.":
            Updates::latest?L"You’re up to date":L"Check GitHub for a newer release.";
        row(240,available?L"View update":L"Check for updates",status.c_str());
        row(245,L"Automatic update checks",L"Check once a day. You choose when to install.",Updates::enabled);
        row(241,L"Benchmark",L"Download Kitski Benchmark and compare results.");
        row(242,L"Report a problem",L"Review a draft on GitHub before you submit it.");
        row(243,L"User manual",L"");
        row(244,L"Source code",L"MIT License");
    }
    if(!warning.empty())text(warning,40,481,760,accent);
}
