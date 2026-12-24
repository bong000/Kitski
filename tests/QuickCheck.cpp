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
int main(int argc,char** argv){
    if(ActionCatalog::parse(L"shrink my last recording to 10 MB").op!=L"RecentLimit:10"||
       ActionCatalog::parse(L"make my last recording 15 mb each").op!=L"RecentLimit:15"||
       ActionCatalog::parse(L"compress these to 10 MB each").op!=L"Limit:10")return 304;
    OleInitialize(nullptr);
    if(argc==1){
        for(auto [term,target]:std::initializer_list<std::pair<wstring,wstring>>{
            {L"control panel",L"control.exe"},{L"windows settings",L"ms-settings:"},
            {L"bluetooth",L"ms-settings:bluetooth"},{L"refresh rate",L"ms-settings:display-advanced"},
            {L"settings",L"Settings"},{L"wifi",L"ms-settings:network-wifi"},
            {L"bluetooth settings",L"ms-settings:bluetooth"},{L"customize tools",L"CustomizeTools"}}){
            palette.query=term;palette.collect();
            if(palette.rows.empty()||palette.rows.front().op!=target){
                std::wcerr<<L"Settings search failed: "<<term<<std::endl;return 305;
            }
        }
        palette.reset();
        kind=L"Quick tools";menu(kind);menu(L"Tools");
        if(slots!=8||actions.front()!=L"Smart"||actions.back()!=L"Pick:Sign")return 306;
        auto custom=Home::defaults;custom[1]=8;
        auto resolved=Home::resolve(Home::toolDefaults,custom);
        if(!Home::valid(resolved)||resolved[0]!=14||resolved[5]==8)return 307;
        menu(kind);
        {
            if(Companion::hwnd||Companion::fox)return 221;
            Companion::Fox f;
            std::fill(std::begin(f.enabled),std::end(f.enabled),true);
            for(int mode=1;mode<=3;mode++){
                f.temper=mode;f.personality();if(f.energy!=mode-1)return 263;
            }
            f.temper=0;f.personality();
            Companion::Traits traits;
            traits.adjust(-110,100,120,-5);
            Companion::Traits restored;restored.unpack(traits.pack());
            if(restored.stamina||restored.curiosity!=100||restored.bond!=100||restored.boredom)return 297;
            if(!f.p.init()||!f.p.surface(92,92)||!f.rig.init())return 222;
            {
                Companion::Fox sim;
                sim.p.side=100;
                for(int hz:{60,120,144,240}){
                    sim.grab={};sim.lastDrag=0;sim.throwSpeed=sim.verticalSpeed=0;
                    for(int i=1;i<=hz/4;++i)sim.pull({lround(800.*i/hz),lround(-400.*i/hz)},1000.*i/hz);
                    auto flight=sim.coast(250);
                    if(flight.x<95||flight.x>105||abs(flight.x+2*flight.y)>3)return 308;
                    sim.landing={};sim.rest=flight;
                    if(sim.settling(0).x||sim.settling(20).x<=0||sim.settling(520).y!=flight.y)return 309;
                    if(sim.coast(500).x||sim.impact)return 310;
                    sim.stretchLag=.075f;sim.stretchSpeed=0;sim.tailLag=18;
                    for(int j=0;j<hz;++j)sim.flex(1.f/hz);
                    if(fabsf(sim.stretchLag)>.0001f||fabsf(sim.tailLag)>.001f)return 311;
                }
            }
            for(int hz:{60,120,144,240}){
                float previous=-1;
                for(float amplitude:{.03f,.17f,.55f}){
                    Companion::Fox sim;sim.p.side=100;
                    float peak=0;
                    for(int j=1;j<=hz;++j){
                        sim.pull({lroundf(100*amplitude*sinf(31.416f*j/hz)),0},1000.*j/hz);
                        sim.stepCarry(1.f/hz);
                        peak=std::max(peak,fabsf(sim.whip));
                    }
                    if(peak<=previous||peak>3)return 312;
                    previous=peak;
                    for(int j=0;j<2*hz;j++)sim.stepCarry(1.f/hz);
                    if(sim.whip||sim.whipSpeed||sim.shakeEnergy)return 313;
                }
            }
            for(int i=Companion::choices[Companion::Coat].count-1;i>=0;--i)
                if(!f.rig.init(i)||!f.render({}))return 298;
            {
                Companion::Fox carrier;
                carrier.enabled[Companion::HoldFiles]=true;
                if(!carrier.p.init()||!carrier.p.surface(92,92)||!carrier.rig.init())return 299;
                carrier.work={0,0,800,600};
                Files paths{L"C:\\test folder\\one.png",L"C:\\test folder\\two.pdf"};
                ComPtr<IDataObject> packet;
                if(FAILED(Companion::fileData(paths,packet)))return 300;
                Companion::Target target;
                DWORD effect=DROPEFFECT_COPY;
                Companion::fox=&carrier;
                target.DragEnter(packet.Get(),0,{},&effect);
                target.Drop(packet.Get(),0,{},&effect);
                Companion::fox=nullptr;
                if(effect!=DROPEFFECT_COPY||carrier.held!=paths||!carrier.hold(paths)||carrier.held!=paths)return 301;
                if(carrier.hold(Files(256,L"extra")))return 302;
                carrier.releaseFiles();if(!carrier.held.empty())return 303;
            }
            f.mailUntil=1;
            for(float turn:{-1.f,0.f,1.f}){
                decltype(f.pose) v;v.turn=turn;v.awake=1;
                if(!f.render(v))return 292;
                auto screen=f.paper.local;
                if(!screen.Invert())return 293;
                auto centre=screen.TransformPoint({28,34});
                if(!f.paper.contains(centre.x,centre.y)||f.paper.contains(80,15)||
                   (turn<0&&centre.x>=46)||(turn>0&&centre.x<=46))return 294;
            }
            f.mailUntil=0;
            // On first show span is zero. Check the forehead, above the torso.
            f.draw(1);GdiFlush();
            if(!std::isfinite(f.pose.awake)||(static_cast<DWORD*>(f.p.bits)[34*92+58]>>24)<240)return 226;
            // Exercise both modes regardless of the host's animation preference.
            f.halt();f.mood=Companion::Walk;f.span=3800;
            f.p.motion=false;f.draw(.5f);GdiFlush();
            if(f.pose.stand||f.pose.awake||(static_cast<DWORD*>(f.p.bits)[34*92+58]>>24)<240)return 305;
            std::cout<<"Reduced motion: resting pose; walk sample alpha "
                     <<(static_cast<DWORD*>(f.p.bits)[43*92+71]>>24)<<std::endl;
            f.p.motion=true;f.draw(.5f);GdiFlush();
            if(!std::isfinite(f.pose.awake)||(static_cast<DWORD*>(f.p.bits)[43*92+71]>>24)<240)return 227;
            f.mood=Companion::Carry;f.span=260;f.draw(250.f/260);
            if(f.p.motion&&(f.pose.hang<.999f||f.pose.stand<.999f))return 228;
            f.halt();
            f.work={0,0,900,600};f.at=f.rest={300,200};f.to={346,246};
            // Cancelling a click before the drag threshold must not start a landing.
            f.down=true;
            f.message(WM_CAPTURECHANGED,0,0);
            if(f.down||f.drag||f.previous!=-1||f.active)return 248;
            f.halt();
            for(auto action:{Companion::Land,Companion::Walk}){
                f.mood=action;f.span=action==Companion::Land?f.nestMs:5000;
                f.draw(1-f.nestMs*.61f/float(f.span));if(f.p.motion&&(f.pose.turn>-.99f||f.position().x>260))return 229;
                f.draw(1-f.nestMs*.4f/float(f.span));if(f.p.motion&&(f.pose.turn<.99f||f.position().x<270))return 230;
                f.draw(1);if(f.position().x!=300||f.pose.stand||f.pose.hang)return 231;
                f.halt();
            }
            f.mood=Companion::Land;f.span=f.protestMs+f.nestMs;f.toss={0,400};f.landing=f.rest;
            f.draw(110.f/f.span);if(f.p.motion&&f.position().y!=600)return 232;
            f.draw(180.f/f.span);if(f.p.motion&&f.position().y>=600)return 235;
            f.draw(975.f/f.span);if(f.p.motion&&(f.pose.anger<.99f||f.pose.stomp<.99f||f.position().y!=200))return 233;
            f.draw(1);if(f.pose.anger||f.pose.stomp||f.position().y!=200)return 234;
            f.toss={};f.halt();
            f.seed=42;
            f.mood=Companion::Pet;f.span=950;f.draw(.45f);
            if(f.p.motion&&(f.pose.tuckIn<.99f||f.pose.nod||!f.pose.rub))return 238;
            f.draw(1);if(f.pose.tuckIn||f.pose.rub)return 239;
            f.halt();
            for(int i=0;i<24;i++){
                int last=f.previous;
                f.chooseRitual();
                if(last==f.ritual)return 236;
                if(f.ritual==Companion::Fox::Circle){
                    for(int t=1;t<=2050;t++)if(f.nestTime(t)<=f.nestTime(t-1))return 314;
                    if(f.nestTime(2050)!=2050||f.nestTime(950)-f.nestTime(900)>=50)return 315;
                }
                f.mood=Companion::Land;f.span=f.nestMs;
                f.draw(.36f);f.draw(1);
                if(f.pose.stand||f.pose.stretch||f.pose.ear||f.pose.tuckIn||f.pose.rub||f.position().x!=300)return 237;
                f.halt();
            }
            for(int i=0;i<5;i++){
                bool hunt=f.wiggle({320+(i%2)*55,250},1000+i*80);
                if(hunt!=(i==4))return 240;
            }
            if(f.wiggle({320,250},1500))return 241;
            f.approach({528,300});f.mood=Companion::Hunt;f.span=2120;f.draw(.63f);
            if(f.position().x!=482)return 242;
            f.draw(1);if(f.position().x!=482)return 243;
            f.halt();
            f.aimHunt({347,246});if(f.pounce.x<80)return 249;
            f.at.x=808;f.aimHunt({860,246});if(f.pounce.x>-80)return 250;
            f.at.x=300;f.facing=1;
            if(f.p.motion){
                f.mood=Companion::Walk;f.sprint=true;f.nestMs=2100;f.span=5050;
                f.draw(.38f);
                if(f.pose.run<.99f||f.pose.stride)return 244;
                f.draw(1);if(f.pose.run)return 245;
                f.halt();f.sprint=false;
                f.mood=Companion::Land;f.shake=true;f.span=f.nestMs+950;
                f.draw(480.f/3050);
                if(fabsf(f.pose.jiggle-f.pose.hips)<.5f||f.pose.stride||f.pose.nod||f.pose.shakeTurn<.99f)return 246;
                f.draw(1);if(f.pose.jiggle||f.pose.swish||f.pose.hips||f.pose.shoulders)return 247;
                f.halt();f.shake=false;
                f.mood=Companion::Chase;f.span=4380;
                f.draw(.33f);float step=f.pose.phase;
                f.draw(.4f);if(step==f.pose.phase||f.pose.turn>=0)return 251;
                f.draw(1);if(f.pose.chase||f.pose.stride||f.position().x!=300)return 252;
                f.halt();f.mood=Companion::Perch;f.span=4960;f.perchAt={400,70};
                f.draw(.5f);if(f.position().x!=400||f.position().y!=70||f.pose.perch!=1)return 253;
                f.draw(1);if(f.pose.perch||f.position().y!=200)return 254;
                f.halt();f.mood=Companion::Boop;f.span=1490;
                f.draw(.53f);if(f.pose.reach<.99f)return 255;
                f.draw(1);if(f.pose.reach||f.pose.stand)return 256;
                f.halt();f.mood=Companion::Land;f.tumble=true;f.span=f.nestMs+1180;
                f.draw(550/f.span);if(f.pose.spin<160||f.pose.spin>200)return 257;
                f.draw(1);if(f.pose.spin||f.pose.stand)return 258;
                f.halt();f.tumble=false;
                // Check the fastest handoff at 60 Hz: picking up a curled fox.
                f.mood=Companion::Carry;f.span=260;
                float lastStand=0;
                for(int frame=0;frame<=15;frame++){
                    f.draw(frame*1000.f/(60*f.span));
                    if(f.pose.stand<lastStand||f.pose.stand-lastStand>.105f)return 261;
                    lastStand=f.pose.stand;
                }
                f.halt();f.mood=Companion::Chase;f.span=4380;
                f.draw(0);if(f.pose.stand!=lastStand)return 262;
                f.draw(1);f.halt();
                f.pets=3;f.mood=Companion::Pet;f.span=1120;
                f.draw(.5f);if(f.pose.heart<=0||f.pose.heart>=1)return 259;
                f.enabled[Companion::Hearts]=false;f.draw(.5f);if(f.pose.heart)return 264;
                f.draw(1);f.halt();f.flake=true;f.mood=Companion::Sneeze;f.span=1520;
                f.draw(.6f);if(f.pose.snow<=0||f.pose.puff)return 260;
                f.draw(1);f.halt();f.flake=false;
            }
            for(auto pose:{Companion::Dream,Companion::Hunt,Companion::Reluctant,Companion::Sneeze,
                           Companion::Curious,Companion::Pet,Companion::Gift,Companion::Yawn,
                           Companion::Sleep,Companion::Wake,Companion::Happy,Companion::Carry,Companion::Walk,Companion::Stretch}){
                f.span=3300;f.mood=pose;f.draw(.5f);GdiFlush();
                auto pixels=static_cast<DWORD*>(f.p.bits);
                auto count=std::count_if(pixels,pixels+92*92,[](DWORD px){return px>>24;});
                if(count<900||count>6000||pixels[0])return 223;
            }
            // The brush and paws must move between adjacent walk poses.
            f.mood=Companion::Walk;f.draw(.47f);GdiFlush();
            auto pixels=static_cast<DWORD*>(f.p.bits);
            std::vector<DWORD> before(pixels,pixels+92*92);
            f.draw(.475f);GdiFlush();
            if(std::equal(before.begin(),before.end(),pixels))return 225;
            if(Companion::hwnd||Companion::fox)return 224;
        }
        Painter p;
        if(!p.init()||!p.resize(120))return 201;
        Appearance look;look.style=Appearance::Liquid;
        p.theme(look);p.opaque=false;
        std::vector<DWORD> sample(360*360);
        for(unsigned i=0;i<sample.size();++i)sample[i]=0xff000000u|(i*76543u);
        auto draw=[&](){
            p.begin(true);p.end();GdiFlush();
            auto pixels=static_cast<DWORD*>(p.bits);
            return std::vector<DWORD>(pixels,pixels+p.side*p.rows);
        };
        p.prepare(sample.data(),.61f);
        if(!p.finish)return 202;
        auto reference=draw();float tint=p.alpha;
        p.finish.Reset();p.clearLens();
        p.prepare(sample.data(),.61f,true);
        if(p.finish||p.alpha!=tint||draw()==reference)return 203;
        p.shade(.61f);
        if(draw()!=reference)return 204;
        p.finish.Reset();p.prepare(nullptr,.61f,true);
        if(!p.filtered.empty())return 205;
    }
    if(argc==2&&std::string(argv[1])=="--index-benchmark"){
        using namespace LocalSearch;
        std::atomic<unsigned> seq{1};
        Index::Engine index;
        for(auto term:{L"oryn.exe",L"video I just recorded",L"pdf:assignment",L"that pdf I downloaded yesterday",
            L"screenshots from last week",L"big videos on d",L"photos from december",L"last powerpoint I edited",
            L"files larger than 500mb",L"the excel sheet from monday",L"recent downloads except images",
            L"that thing I recorded in obs",L"video:",L"image:",L"pdf:",L"re",L"notepad.exe"}){
            auto t=nowMs();Query query(term);Results results;DWORD missing=0;
            auto ok=index.find(query,seq,1,results,missing);
            std::wcout<<term<<L": "<<nowMs()-t<<L" ms; "<<results.size()<<L" hits; missing "<<missing<<std::endl;
            if(missing||!ok)return 4;
        }
        return 0;
    }
    {
        using namespace LocalSearch;
        Query q(L"FILE: ride plan ");
        if(q.scope!=Query::FilesOnly||Query(L"app:photos").scope!=Query::Apps)return 151;
        Query recorded(L"video I just recorded"),slides(L"last PowerPoint I edited");
        if(!recorded.intent.just||!recorded.intent.recording||!recorded.text.empty()||
           !slides.intent.edited||slides.intent.type!=Intent::Slides)return 163;
        Query video(L"big videos on D:"),photos(L"photos from December"),yesterday(L"that PDF I downloaded yesterday");
        if(!video.intent.large||video.intent.drive!='D'||!photos.intent.begin||
           !yesterday.intent.downloads||yesterday.intent.type!=Intent::Pdf)return 164;
        if(Query(L"pdf:May").text!=L"may"||Query(L"file:video I just recorded").intent.active||
           Query(L"recent downloads except images").intent.matchesType(L"wallpaper.jpg")||
           Query(L"files larger than 500 MB").intent.minimum!=500000000||
           Query(L"files under 2gb").intent.maximum!=2000000000||
           Query(L"15% of 840").intent.active||Query(L"compress video").intent.active)return 165;
        if(!Query(L"recent files").intent.historyOnly()||!Query(L"last thing I converted").intent.historyOnly())return 166;
        Palette blended;
        for(auto term:{L"companion",L"fox",L"desktop fox"}){
            blended.query=term;blended.collect();
            if(blended.rows.empty()||blended.rows.front().op!=L"Companion")return 291;
        }
        blended.query=L"storage";blended.collect();
        if(blended.rows.empty()||blended.rows.front().op!=L"Storage")return 181;
        blended.query=L"largest folders in downloads";blended.collect();
        if(blended.rows.size()!=1||blended.rows.front().op!=L"Storage:5*")return 182;
        blended.query=L"music";blended.collect();
        if(blended.rows.empty()||blended.rows.front().op!=L"Music"||blended.rows.front().rank>2)return 167;
        blended.query=L"file:music";blended.collect();
        if(!blended.rows.empty())return 168;
        Results copies;
        insert(copies,{{LocalSearch::Folder,L"Music",L"C:\\Users\\Public\\Music",{}},1});
        insert(copies,{{LocalSearch::Folder,L"Music",L"D:\\Music",{}},1});
        if(copies.front().target.path!=L"D:\\Music")return 169;
        Catalog catalog;
        catalog.folders.push_back(L"C:\\Demo");
        catalog.add(0,L"Ride_Plan.pdf",false);
        catalog.add(0,L"Ride.txt",false);
        std::atomic<unsigned> token{1};
        auto hits=catalog.find(q,token,1);
        if(hits.size()!=1||hits[0].target.title!=L"Ride_Plan.pdf"||revealOnly(hits[0].target))return 152;
        if(!catalog.find(q,token,2).empty()||!revealOnly({Document,L"Ride.pdf.exe",{},nullptr}))return 153;
        Catalog many;many.folders.push_back(L"C:\\Demo");
        for(int i=30;i>=0;--i){
            many.add(0,(i%2?L"Test_":L"test ")+std::to_wstring(i)+L".jpg",false);
            many.meta.push_back({1,1,100});
        }
        auto top=many.find(Query(L"test"),token,1);
        if(top.size()!=12||top.front().target.title!=L"Test_1.jpg"||
           top[5].target.title!=L"test 0.jpg"||many.names.size()>=many.characters*2)return 183;
        EverythingSearch reply(q);
        DWORD bad[]={1,1,0,4,1,0,0xffffffff};
        COPYDATASTRUCT data{reply.cookie,sizeof bad,bad};
        if(reply.read(data)||EverythingSearch::local(L"\\\\host\\share\\ride.pdf"))return 154;
        // Build a tiny index over test-only data, then query its mapped blocks.
        wchar_t temp[MAX_PATH],root[MAX_PATH];
        if(!GetTempPathW(MAX_PATH,temp)||!GetTempFileNameW(temp,L"ori",0,root))return 156;
        wstring folder(temp),file(root);
        auto title=file.substr(file.rfind(L'\\')+1);
        {
            Index::Builder writer;
            writer.out.h=CreateFileW(root,GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,0,nullptr);
            if(!writer.out||!writer.write(&writer.head,sizeof writer.head))return 157;
            writer.addFolder(folder,17);
            writer.add(title,false);
            if(!writer.finishBlock())return 158;
            writer.addFolder(folder,21);
            writer.add(L"never-found",false);
            if(!writer.finish())return 159;
        }
        {
            Index::Snapshot snap;
            if(!snap.openPath(file)||snap.directory(17)!=Index::utf8(folder)||snap.directory(21)!=Index::utf8(folder))return 160;
            Query term(L"file:"+title);
            Index::Search lookup(term,token,1);
            Index::Delta delta;
            if(!lookup.run(file[0],snap,delta)||lookup.found.size()!=1||lookup.found[0].target.path!=file)return 161;
        }
        if(!DeleteFileW(root))return 162;
        SearchUsage::History history;
        for(int i=0;i<32;i++)history.record(L"Notes");
        if(history.bonus(L"Notes")!=8||history.bonus(L"Timer")||SearchUsage::adjust(0,false,L"Notes")!=0)return 155;
    }
    if(Updates::parse(L"https://github.com/bong000/Kitski/releases/tag/v0.10.0")!=10000||
       Updates::parse(L"https://github.com/bong000/Kitski/releases/tag/v1.0.0-rc1")||
       Updates::parse(L"https://github.com/bong000/Kitski/releases/tag/benchmark-v1.1.0"))return 102;
    if(Updates::releaseTag(R"({"tag_name": "v0.6.0"})")!=6000||
       Updates::releaseTag(R"({"tag_name":"v0.6.0-beta"})")||
       Updates::releaseTag(R"({"tag_name":"v0.6.0)") )return 190;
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
