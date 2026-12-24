#pragma once


// All state and drawing live on the tray thread. No companion window, decoded
// artwork or wakeups until explicitly enabled.
namespace Companion {
enum Option {Enabled,Wander,MusicReaction,Events,LookAtPointer,HoverPet,Hearts,Boops,Pounces,Ears,
    Perches,Sprints,Stumbles,Rolls,Shakes,Chases,Sneezes,Flakes,Gifts,HoldFiles,OptionCount};
constexpr LPCWSTR keys[]={L"DesktopFox",L"FoxWander",L"FoxMusic",L"FoxEvents",L"FoxLook",L"FoxHover",
    L"FoxHearts",L"FoxBoops",L"FoxPounces",L"FoxEars",L"FoxPerches",L"FoxSprints",L"FoxStumbles",
    L"FoxRolls",L"FoxShakes",L"FoxChases",L"FoxSneezes",L"FoxFlakes",L"FoxGifts",L"FoxHoldFiles"};
static_assert(std::size(keys)==OptionCount);
enum Choice {Coat,Size,Personality,Frequency,ChoiceCount};
constexpr int sizes[]={64,92,124,156};
struct Choices {LPCWSTR key,title;int count,base;LPCWSTR labels[10];};
constexpr Choices choices[]={
    {L"FoxCoat",L"Theme",10,0,{L"Glacier",L"Ember",L"Lilac",L"Mint",L"Silver",L"Sakura",L"Midnight",L"Honey",L"Mocha",L"Aurora"}},
    {L"FoxSize",L"Size",4,1,{L"Small",L"Medium",L"Large",L"Extra large"}},
    {L"FoxPersonality",L"Personality",5,0,{L"Adaptive",L"Sleepy",L"Balanced",L"Playful",L"Changes daily"}},
    {L"FoxIdle",L"Idle animations",4,2,{L"Off",L"Occasional",L"Regular",L"Frequent"}}
};
static int choice(int i){
    auto& c=choices[i];DWORD v=Music::pref(c.key,c.base);
    return v<DWORD(c.count)?int(v):c.base;
}
static void configure(int i,int value);
constexpr UINT check=1,frame=2,follow=3,launch=WM_APP+1;
static bool option(int i){return Music::pref(keys[i],i>=2)!=0;}
static void toggle(int i);
static HWND hwnd;
struct Home {
    wchar_t device[128]{};
    DWORD x=9300,y=10000;
    HMONITOR monitor=nullptr;
    static BOOL CALLBACK match(HMONITOR m,HDC,LPRECT,LPARAM l){
        auto& a=*reinterpret_cast<Home*>(l);
        wchar_t id[128]{};
        if(DockMotion::Position::identity(m,id)&&!lstrcmpiW(id,a.device)){a.monitor=m;return FALSE;}
        return TRUE;
    }
};
#include "FoxRig.hpp"
static_assert(std::size(FoxRig::colours)==choices[Coat].count);
// Four small scores, no interaction history. Only adaptive mode reads or writes them.
struct Traits {
    int stamina=60,curiosity=45,bond=30,boredom=0;
    DWORD pack()const{return stamina|(curiosity<<8)|(bond<<16)|(boredom<<24);}
    void unpack(DWORD bits){
        auto score=[&](int n){return std::min(100,int((bits>>n)&255));};
        stamina=score(0);curiosity=score(8);bond=score(16);boredom=score(24);
    }
    void adjust(int rest,int interest,int affection,int idle){
        auto change=[](int& score,int n){score=std::clamp(score+n,0,100);};
        change(stamina,rest);change(curiosity,interest);change(bond,affection);change(boredom,idle);
    }
};
enum Mood {Sleep,Wake,Flick,Nod,Happy,Carry,Land,Walk,Stretch,Pet,Hunt,Dream,Curious,Sneeze,Reluctant,Gift,Yawn,Chase,Boop,Perch};
// Advertise a copy only. Keep paths in memory; no staging folder or clipboard writes.
static HRESULT fileData(const Files& items,ComPtr<IDataObject>& data){
    if(items.empty())return E_INVALIDARG;
    size_t chars=1;
    for(auto& path:items)chars+=path.size()+1;
    if(FAILED(SHCreateDataObject(nullptr,0,nullptr,nullptr,IID_PPV_ARGS(&data))))return E_FAIL;
    STGMEDIUM media{};media.tymed=TYMED_HGLOBAL;
    media.hGlobal=GlobalAlloc(GHND,sizeof(DROPFILES)+chars*sizeof(wchar_t));
    if(!media.hGlobal)return E_OUTOFMEMORY;
    auto info=(DROPFILES*)GlobalLock(media.hGlobal);
    if(!info){GlobalFree(media.hGlobal);return E_OUTOFMEMORY;}
    info->pFiles=sizeof(DROPFILES);info->fWide=TRUE;
    auto dst=(wchar_t*)(info+1);
    for(auto& path:items){
        memcpy(dst,path.c_str(),(path.size()+1)*sizeof(wchar_t));dst+=path.size()+1;
    }
    GlobalUnlock(media.hGlobal);
    FORMATETC fmt{CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
    if(FAILED(data->SetData(&fmt,&media,TRUE))){GlobalFree(media.hGlobal);return E_FAIL;}
    return S_OK;
}
static HRESULT offerFiles(HWND owner,const Files& items,DWORD& effect){
    ComPtr<IDataObject> data;
    auto result=fileData(items,data);
    if(FAILED(result))return result;
    return SHDoDragDrop(owner,data.Get(),nullptr,DROPEFFECT_COPY,&effect);
}
struct Fox {
    Painter p;
    FoxRig rig{p};
    HWND h=nullptr;
    POINT at{},press{},offset{},from{},to{};
    RECT work{},bounds{};
    HMONITOR mon=nullptr;
    Files pending;
    Files held;
    bool paperPress=false,offering=false;
    void releaseFiles(){
        held.clear();paperPress=false;paintSize=0;
        if(h&&!active)draw(1);
    }
    bool hold(const Files& input){
        if(input.empty()||held.size()+input.size()>256)return false;
        for(auto& path:input)
            if(std::find(held.begin(),held.end(),path)==held.end())held.push_back(path);
        paintSize=0;return true;
    }
    wstring latest;
    double mailUntil=0;
    double playBallAt=0,ballUntil=0;
    bool ball=false;
    bool reminders=Music::pref(L"FoxBreaks",0)!=0;
    double breakAt=DockMotion::now()+45*60000;
    void revealDelivery(){
        mailUntil=0;paintSize=0;play(Sleep,720);
        if(!LocalSearch::open({LocalSearch::Document,L"",latest,{}},true)){
            latest.clear();note(L"Download no longer available.");
        }
    }
    Mood mood=Sleep;
    bool down=false,drag=false,over=false,menu=false,accept=false,active=false;
    bool wander=false,music=false,events=false,nearby=false;
    bool enabled[OptionCount]{};
    int colour=0,sizeDip=92,temper=0,frequency=2;
    double start=0,span=0,next=0,travel=0,lastPet=0,lastMove=0;
    int pets=0;
    bool shake=false,sprint=false;
    bool stumble=false,flake=false,tumble=false;
    double noseSince=0,boopAfter=0,earAfter=0,lastDrag=0,perchCheck=0;
    float earSide=0,throwSpeed=0;
    HWND ledge=nullptr;
    POINT perchAt{},ledgeGoal{},nosePoint{};
    float ledgeX=0,ledgeY=0;
    LONG seatOffset=0;
    float balance=0;
    double rideUntil=0,rideLimit=0;
    int rollTravel=0;
    int day=-1,energy=1;
    Traits traits;
    DWORD savedTraits=0;
    double updated=0,lastSave=0;
    void saveTraits(bool force=false){
        if(!h||!updated||savedTraits==traits.pack())return;
        double now=DockMotion::now();
        if(!force&&now-lastSave<60000)return;
        savedTraits=traits.pack();lastSave=now;Music::store(L"FoxTraits",savedTraits);
    }
    void interact(int rest,int interest,int affection){
        if(temper)return;
        traits.adjust(rest,interest,affection,-35);
        saveTraits();
    }
    Mood previousIdle=Sleep;
    void personality(){
        if(temper>0&&temper<=3){energy=temper-1;return;}
        SYSTEMTIME now{};GetLocalTime(&now);
        if(!temper){
            double t=DockMotion::now();
            if(!updated&&h){
                savedTraits=Music::pref(L"FoxTraits",traits.pack());traits.unpack(savedTraits);
                updated=lastSave=t;
            }
            int ticks=int(std::min(60.,(t-updated)/30000.));
            if(updated&&ticks>0){
                traits.adjust(ticks*4,-std::min(ticks,std::max(0,traits.curiosity-35)),0,ticks*6);
                updated=t;saveTraits();
            }
            int drive=traits.stamina+(traits.curiosity-45)/3+traits.boredom/5;
            if(now.wHour>=23||now.wHour<7)drive-=26;
            energy=drive<40?0:drive<83?1:2;
            return;
        }
        int date=now.wYear*512+now.wMonth*32+now.wDay;
        if(day!=date){day=date;energy=int((unsigned(day)*2654435761u)>>16)%3;}
    }
    POINT wiggleAt{},pounce{};
    int reversals=0,direction=0;
    double lastWiggle=0,huntAfter=0;
    float gazeX=0,gazeY=0;
    double gazeTick=0;
    void options(){
        for(int i=0;i<OptionCount;++i)enabled[i]=option(i);
        wander=enabled[Wander];music=enabled[MusicReaction];events=enabled[Events];
        if(!enabled[HoldFiles]&&!held.empty())releaseFiles();
        int mode=choice(Personality);
        if(mode!=temper){saveTraits(true);updated=0;temper=mode;}
        day=-1;personality();
        int oldFrequency=frequency;
        frequency=choice(Frequency);
        if(oldFrequency!=frequency)next=DockMotion::now()+idleDelay();
        if(!enabled[Pounces])lastWiggle=reversals=direction=0;
        if(!enabled[Boops])noseSince=0;
        if(!events)pendingHappy=false;
        if(!events&&mailUntil){mailUntil=0;latest.clear();paintSize=0;if(!active&&h)draw(1);}
    }
    int idleDelay(){
        int base=vary(11500,20500)+(1-energy)*3800;
        return frequency==1?base*3:frequency==3?base*2/3:base;
    }
    bool display(HMONITOR m){
        MONITORINFO info={sizeof info};
        if(!GetMonitorInfoW(m,&info))return false;
        int n=MulDiv(sizeDip,monitorDpi(m),96);
        if(!p.surface(n,n))return false;
        mon=m;work=info.rcWork;bounds=info.rcMonitor;return true;
    }
    void clamp(){
        at.x=std::clamp(at.x,work.left,std::max(work.left,work.right-p.side));
        at.y=std::clamp(at.y,work.top,std::max(work.top,work.bottom-p.side));
    }
    bool home(){
        Home a{};DWORD n=offsetof(Home,monitor);
        if(RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"FoxHome",RRF_RT_REG_BINARY,nullptr,&a,&n)||
           n!=offsetof(Home,monitor)||a.device[127]||a.x>10000||a.y>10000)a=Home{};
        if(*a.device)EnumDisplayMonitors(nullptr,nullptr,Home::match,(LPARAM)&a);
        if(!display(a.monitor?a.monitor:MonitorFromPoint({},MONITOR_DEFAULTTOPRIMARY)))return false;
        at={work.left+MulDiv(work.right-work.left-p.side,a.x,10000),work.top+MulDiv(work.bottom-work.top-p.side,a.y,10000)};
        clamp();return true;
    }
    void remember(){
        Home a{};
        if(!DockMotion::Position::identity(mon,a.device))return;
        a.x=MulDiv(at.x-work.left,10000,std::max(1L,work.right-work.left-p.side));
        a.y=MulDiv(at.y-work.top,10000,std::max(1L,work.bottom-work.top-p.side));
        RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"FoxHome",REG_BINARY,&a,offsetof(Home,monitor));
    }
    static float ramp(float u,float a,float b){
        // The first resting frame has no animation duration.
        if(b<=a)return u>=a?1.f:0.f;
        return DockMotion::ease(std::clamp((u-a)/(b-a),0.f,1.f));
    }
    // Short eased shoulders and a steady middle. Nested smoothsteps on the
    // spine, paws and plume already ease the individual joints.
    static float travelRamp(float u,float a,float b){
        float x=std::clamp((u-a)/(b-a),0.f,1.f);
        constexpr float edge=.16f;
        float t=std::min(x,1-x);
        float y=(t<edge?t*t/(2*edge):t-edge*.5f)/(1-edge);
        return x<.5f?y:1-y;
    }
    static float chaseAngle(float ms){return 12.56637f*travelRamp(ms,790,3330);}
    FoxRig::Pose pose{},initial{};
    int paintSize=0;
    POINT paintAt{};
    FoxRig::Paper paper;
    bool render(const FoxRig::Pose& v){
        p.rt->BeginDraw();p.rt->Clear(ColorF(0,0.f));
        rig.render(v,0,Matrix3x2F::Identity(),mailUntil||accept||!held.empty()?&paper:nullptr);
        if(ball&&mood==Boop&&v.reach>0){
            float t=std::clamp(elapsed/float(span),0.f,1.f);
            float bounce=sinf(3.141593f*ramp(t,.47f,.78f));
            float x=50+facing*(33+9*bounce),y=70-14*bounce,r=5.3f*std::min(1.f,3*v.reach);
            p.rt->SetTransform(Matrix3x2F::Scale(p.side/100.f,p.side/100.f));
            p.rt->FillEllipse(Ellipse({x,y},r,r),rig.solid(0xff8855));
            p.rt->FillEllipse(Ellipse({x-r*.35f,y-r*.4f},r*.3f,r*.3f),rig.solid(0xffe4bc));
        }
        if(SUCCEEDED(p.end()))return true;
        if(p.recovered)rig.init(colour);
        return false;
    }
    float swing=0,speed=0,cycles=4,facing=1;
    // Velocities in fox widths per second, independent of monitor scaling.
    float verticalSpeed=0,stretchSpeed=0,stretchLag=0,tailLag=0,impact=0;
    float shakeEnergy=0,whip=0,whipSpeed=0;
    void pull(POINT pt,double now){
        float ms=std::clamp(float(now-lastDrag),1.f,140.f);
        float a=1-expf(-ms/36.f);
        float dx=float(pt.x-grab.x)/p.side,dy=float(pt.y-grab.y)/p.side;
        if(ms>115)throwSpeed=verticalSpeed=0;
        // Only changes against the previous velocity pump the extra spring.
        // Integrate displacement so a high polling rate doesn't amplify it.
        float reversal=std::max(0.f,-(dx*throwSpeed+dy*verticalSpeed));
        shakeEnergy=std::min(1.f,shakeEnergy+reversal*.27f);
        whipSpeed=std::clamp(whipSpeed+dx*shakeEnergy*46.f,-42.f,42.f);
        throwSpeed+=(1000*dx/ms-throwSpeed)*a;
        verticalSpeed+=(1000*dy/ms-verticalSpeed)*a;
        speed=std::clamp(speed+dx*(480+260*shakeEnergy),-360.f,360.f);
        stretchSpeed=std::clamp(stretchSpeed-dy*(2.8f+4*shakeEnergy),-4.f,4.f);
        lastDrag=now;grab=pt;
    }
    void flex(float dt){
        // Damped vertical spring at the scruff, slower follow-through at the tail.
        float decay=expf(-10*dt),c=cosf(17*dt),sn=sinf(17*dt)/17;
        float x=decay*(stretchLag*c+(stretchSpeed+10*stretchLag)*sn);
        stretchSpeed=decay*(stretchSpeed*c-(389*stretchLag+10*stretchSpeed)*sn);
        float limit=.082f+.03f*shakeEnergy;
        stretchLag=std::clamp(x,-limit,limit);
        if(whipSpeed||whip||shakeEnergy){
            shakeEnergy*=expf(-4.4f*dt);
            float d=expf(-8*dt),b=cosf(24*dt),k=sinf(24*dt)/24;
            float next=d*(whip*b+(whipSpeed+8*whip)*k);
            whipSpeed=d*(whipSpeed*b-(640*whip+8*whipSpeed)*k);
            whip=next;
            if(fabsf(whip)<.001f&&fabsf(whipSpeed)<.02f)whip=whipSpeed=0;
            if(shakeEnergy<.001f)shakeEnergy=0;
        }
        tailLag+=(swing-tailLag)*(1-expf(-dt*15));
    }
    void stepCarry(float dt){
        // Exact damped spring step; same pendulum response at different refresh rates.
        constexpr float omega=10.677078f; // sqrt(150 - 6^2)
        float decay=expf(-6*dt),c=cosf(omega*dt),sn=sinf(omega*dt)/omega;
        float angle=decay*(swing*c+(speed+6*swing)*sn);
        speed=decay*(speed*c-(150*swing+6*speed)*sn);
        swing=std::clamp(angle,-18.f,18.f);
        flex(dt);
    }
    POINT coast(double now){
        float age=std::max(0.f,float(now-lastDrag)-12);
        float freshness=expf(-age/33.f);
        float velocity=hypotf(throwSpeed,verticalSpeed)*freshness;
        // Preserve deliberate placement. Beyond the dead zone, friction sets
        // the travel distance, with diminishing returns for a very fast flick.
        float drive=std::max(0.f,velocity-1.45f);
        float distance=3.6f*tanhf(.043f*drive)*p.side;
        impact=std::min(1.f,drive*.09f);
        float factor=distance*freshness/std::max(.001f,velocity);
        return {lroundf(throwSpeed*factor),lroundf(verticalSpeed*factor)};
    }
    POINT settling(float ms)const{
        float u=std::clamp(ms/520.f,0.f,1.f);
        float glide=impact>0?1-powf(1-u,3.6f):ramp(ms,0,260);
        float roll=tumble?rollTravel*(ramp(ms,205,890)-glide):0;
        return {landing.x+lroundf((rest.x-landing.x)*glide+roll),
                landing.y+lroundf((rest.y-landing.y)*glide)};
    }
    double lastTick=0;
    POINT grab{},landing{},rest{};
    POINT toss{};
    static constexpr float protestMs=1650;
    enum Ritual { Circle, Bow, Doze };
    Ritual ritual=Circle;
    int previous=-1;
    unsigned seed=unsigned(GetTickCount64())|1;
    float nestMs=2860,elapsed=0,driftX=0,driftY=0;
    bool gliding=false;
    int vary(int low,int high){
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        return low+int(seed%unsigned(high-low+1));
    }
    float turnDelay=0,bedDelay=0,stepBias=0,shuffleWidth=.53f;
    float nestTime(float t)const{
        if(ritual!=Circle||t<=0||t>=2050)return t;
        // One continuous clock for paw phase, pivots, travel and settling.
        // Sample the rhythm once per ritual, never once per frame.
        auto ease=[](float a){a=std::clamp(a,0.f,1.f);return a*a*(3-2*a);};
        return t+stepBias*(ease((t-340)/390)-ease((t-1090)/350))
            -turnDelay*(ease((t-790)/320)-ease((t-1110)/800))
            -bedDelay*(ease((t-1370)/290)-ease((t-1660)/390));
    }
    void chooseRitual(){
        int pick=vary(0,previous<0?2:1);
        if(previous>=0&&pick>=previous)++pick;
        previous=pick;ritual=Ritual(pick);
        nestMs=ritual==Circle?vary(2980,3490):ritual==Bow?vary(2410,2890):vary(1880,2370);
        if(ritual==Circle){
            turnDelay=vary(55,125);bedDelay=vary(25,85);
            stepBias=vary(-30,34);shuffleWidth=vary(45,60)*.01f;
        }
    }
    POINT outerEdge(int margin)const{
        auto outside=[](POINT pt){return !MonitorFromPoint(pt,MONITOR_DEFAULTTONULL);};
        if(grab.y>=bounds.bottom-margin&&outside({grab.x,bounds.bottom}))return {0,1};
        if(grab.x<bounds.left+margin&&outside({bounds.left-1,grab.y}))return {-1,0};
        if(grab.x>=bounds.right-margin&&outside({bounds.right,grab.y}))return {1,0};
        return {};
    }
    static float excursion(float ms){
        return ramp(ms,480,835)-ramp(ms,1040,1395);
    }
    POINT position()const{
        POINT pos=at;
        if(mood==Perch){
            float f=ramp(elapsed,690,1260)-ramp(elapsed,3610,4180);
            pos.x+=lroundf((perchAt.x-at.x)*f);
            pos.y+=lroundf((perchAt.y-at.y)*f);
        }
        if(mood==Chase){
            float r=ramp(elapsed,860,1370)-ramp(elapsed,2760,3320);
            float room=std::max(0L,std::min(at.x-work.left,work.right-at.x-p.side));
            pos.x+=lroundf(std::min(room,p.side*.55f)*facing*r*sinf(chaseAngle(elapsed)));
        }
        if(mood==Hunt||mood==Gift){
            float u=elapsed/float(span);
            float jump=mood==Hunt?ramp(u,.45f,.59f):ramp(u,.22f,.43f)-ramp(u,.73f,.89f);
            pos.x+=lroundf(pounce.x*jump);
            pos.y+=lroundf(pounce.y*jump);
        }
        if(p.motion&&mood==Land&&(toss.x||toss.y)){
            float out=std::max(0.f,1-elapsed/110),back=ramp(elapsed,110,565);
            auto rebound=[&](long a,long b,long delta){
                return b+lroundf((a-b-delta)*out*out+delta*(1-back));
            };
            pos={rebound(landing.x,rest.x,toss.x),rebound(landing.y,rest.y,toss.y)};
        }
        if(p.motion&&ritual==Circle&&(mood==Walk||mood==Land)){
            auto end=mood==Walk?to.x-p.side/2:rest.x;
            float room=facing>0?end-work.left:work.right-p.side-end;
            pos.x-=lroundf(facing*std::clamp(room,0.f,p.side*shuffleWidth)*excursion(nesting));
        }
        return pos;
    }
    float nesting=0;
    bool wantsEyes()const{return (enabled[LookAtPointer]&&(over||nearby))||accept;}
    bool watching=false,pendingHappy=false;
    void draw(float u){
        FoxRig::Pose v;
        float t=elapsed=u*float(span),wave=sinf(u*3.141593f),pulse=wave*wave;
        float release=ramp(t,30,600);
        float target=watching?1.f:0.f;
        v.awake=initial.awake+(target-initial.awake)*ramp(t,0,target?360:float(std::min(span,530.)));
        v.stand=initial.stand*(1-release);v.hang=initial.hang*(1-ramp(t,0,365));
        v.x=gazeX;v.y=gazeY;v.turn=initial.turn+(facing-initial.turn)*ramp(t,520,1010);
        if(active&&u<1&&mood!=Boop){
            float follow=1-expf(-.045f*float(lastTick-gazeTick));
            v.x=pose.x+(v.x-pose.x)*follow;
            v.y=pose.y+(v.y-pose.y)*follow;
        }
        gazeTick=lastTick;
        auto beat=[&](float a,float b,float c,float d){return ramp(u,a,b)-ramp(u,c,d);};
        switch(mood){
        case Perch:{
            float rest=ramp(t,1210,1560)-ramp(t,3250,3590);
            float up=ramp(t,690,1260),down=ramp(t,3610,4180);
            v.awake=std::max(v.awake,beat(0,.1f,.87f,1));
            v.stand=beat(.02f,.14f,.84f,.99f)-.32f*rest;
            v.lift=50*(sinf(3.141593f*up)+sinf(3.141593f*down))+41*rest;
            v.perch=rest;v.rock=rest*sinf((t-1250)*.006f);
            float lean=balance*rest*facing;
            v.rock+=.6f*lean;
            v.swish=.32f*v.rock-.85f*lean;v.nod=12*rest+3*v.rock-9*lean;
            v.shoulders=-lean;v.hips=.5f*lean;v.ear+=9*lean;
            v.stretch=.46f*(beat(.09f,.13f,.14f,.18f)+beat(.65f,.70f,.72f,.76f));
            break;
        }
        case Chase:{
            float angle=chaseAngle(t);
            v.awake=std::max(v.awake,beat(0,.1f,.86f,1));
            v.stand=beat(.02f,.18f,.78f,.99f);
            v.chase=beat(.12f,.23f,.69f,.8f);
            v.shakeTurn=beat(.12f,.18f,.21f,.29f);v.jiggle=-.76f*v.shakeTurn;
            v.swish=-.5f*v.chase*cosf(angle-.7f);
            v.stride=.82f*beat(.18f,.29f,.65f,.76f);
            v.phase=angle*3;v.lift=14*v.stride*sinf(angle)*sinf(angle);
            v.tuckIn=.7f*beat(.81f,.91f,.93f,1);
            break;
        }
        case Boop:
            v.stand=.64f*(travelRamp(u,0,.34f)-travelRamp(u,.67f,1));
            v.awake=std::max(v.awake,beat(0,.17f,.78f,1));
            v.reach=beat(.24f,.50f,.57f,.78f);
            v.nod=-9*v.reach;v.ear=11*beat(.46f,.57f,.58f,.73f);
            break;
        case Yawn:
            v.awake=std::max(v.awake,beat(0,.19f,.65f,1));
            v.yawn=beat(.17f,.45f,.56f,.77f);
            v.nod=-21*v.yawn;v.ear=-11*v.yawn;v.tuckIn=.6f*beat(.69f,.85f,.87f,1);
            break;
        case Hunt:
            v.stand=beat(0,.29f,.82f,1);
            v.awake=std::max(v.awake,beat(0,.16f,.86f,1));
            v.wiggle=beat(.2f,.29f,.4f,.48f)*sinf(68*u);
            v.stretch=.81f*beat(.24f,.43f,.43f,.5f)+.74f*beat(.54f,.605f,.62f,.70f);
            v.run=beat(.44f,.505f,.525f,.60f);
            v.lift=53*sinf(3.141593f*ramp(u,.45f,.59f));
            v.ear=-11*v.run;
            v.squash=-.12f*beat(.56f,.60f,.61f,.70f);
            break;
        case Dream:
            v.ear=-18*beat(.1f,.18f,.19f,.29f)-11*beat(.31f,.38f,.39f,.54f);
            v.tuckIn=.23f*beat(.33f,.58f,.64f,1);v.wiggle=.32f*beat(.38f,.58f,.62f,.85f);
            break;
        case Curious:
            v.awake=std::max(v.awake,ramp(u,0,.37f));
            v.nod=-19*ramp(u,.11f,.68f)+5*ramp(u,.7f,1);v.ear=13*ramp(u,0,.52f);
            break;
        case Sneeze:
            v.awake=beat(0,.18f,.24f,.43f)+beat(.57f,.65f,.81f,1)-.94f*beat(.68f,.71f,.72f,.76f);
            v.nod=-14*beat(.09f,.42f,.43f,.51f)+15*beat(.43f,.51f,.52f,.66f);
            v.squash=.05f*beat(.1f,.38f,.43f,.51f)-.09f*beat(.43f,.51f,.52f,.64f);
            v.ear=-19*beat(.43f,.52f,.54f,.69f);
            if(flake)v.snow=std::clamp((u-.49f)/.5f,0.f,1.f);
            else v.puff=beat(.49f,.52f,.52f,.68f);
            v.lift=9*beat(.54f,.62f,.62f,.72f);
            break;
        case Reluctant:
            v.peek=beat(0,.22f,.43f,.56f);v.awake=.82f*v.peek;
            v.tuckIn=beat(.46f,.70f,.8f,1);v.ear=15*v.tuckIn;v.nod=9*v.tuckIn;
            break;
        case Gift:
            v.stand=beat(0,.25f,.83f,1);v.awake=beat(0,.19f,.8f,1);
            v.leaf=beat(.12f,.23f,.66f,.73f);v.fall=ramp(u,.47f,.58f);
            v.nod=15*beat(.39f,.46f,.47f,.54f)-16*beat(.55f,.63f,.69f,.79f);
            v.awake*=1-beat(.445f,.48f,.65f,.73f);
            v.stride=.57f*(beat(.2f,.27f,.37f,.44f)+beat(.73f,.77f,.82f,.88f));v.phase=u*42;
            break;
        case Wake: v.awake=std::max(v.awake,ramp(u,0,.39f)*(1-ramp(u,.5f,1)));v.ear=-12*sinf(6.28f*u)*pulse;break;
        case Flick:v.ear=-19*pulse;v.nod=-2*pulse;break;
        case Nod:v.tuckIn=.28f*powf(sinf(u*9.42478f),2);v.ear=6*v.tuckIn;break;
        case Pet:{
            // Keep a stable target through the snuggle. A pointer exit in the
            // last frames is eased by the follow-up sleep transition.
            float pressIn=ramp(u,0,.37f)-ramp(u,.61f,1);
            v.tuckIn=pressIn;
            if(enabled[Hearts]&&pets>=3)v.heart=std::clamp((u-.19f)/.78f,0.f,1.f);
            v.rub=pressIn*sinf((u-.19f)*(pets>=3?17.f:10.f));
            v.ear=12*(ramp(u,.09f,.43f)-ramp(u,.68f,.97f));
            v.squash=-.028f*pressIn;
            v.awake=initial.awake+(float(watching)-initial.awake)*ramp(u,.68f,1);
            break;
        }
        case Happy:v.lift=36*pulse;v.nod=-13*pulse;v.tuckIn=.56f*pulse;v.ear=8*pulse;break;
        case Carry:{
            v.hang=initial.hang+(1-initial.hang)*ramp(t,40,250);
            v.stand=initial.stand+(1-initial.stand)*travelRamp(t,0,204);
            v.awake=initial.awake+(1-initial.awake)*ramp(t,0,95);
            v.swing=swing*facing;
            break;
        }
        case Land:
            v.stand=initial.stand+(1-initial.stand)*ramp(t,0,235);
            v.hang=initial.hang*(1-ramp(t,0,235));
            v.swing=swing*facing;
            if(tumble){
                float f=travelRamp(t,228,864);
                v.stand*=1-(ramp(t,40,250)-ramp(t,840,1120));
                v.spin=f<1?360*f:0;
                v.lift=24*sinf(3.141593f*f);
                v.tuckIn=ramp(t,35,270)-ramp(t,810,1120);
                v.squash=-.09f*(ramp(t,775,865)-ramp(t,865,1030));
            }
            if(shake&&!toss.x&&!toss.y){
                // Each joint follows the same shake a little later. Keep the
                // oscillation independent of the length of the settling pose.
                auto shakeAt=[&](float delay){
                    float ms=t-delay;
                    return (ramp(ms,230,375)-ramp(ms,635,855))*sinf((ms-230)*.043f);
                };
                v.jiggle=shakeAt(0);v.shoulders=shakeAt(27);
                v.hips=shakeAt(55);v.swish=shakeAt(91);
                v.ear=12*shakeAt(34);
                v.shakeTurn=ramp(t,195,350)-ramp(t,655,910);
                v.awake=1-ramp(t,196,306)+ramp(t,735,928);
                v.awake*=1-ramp(t,950+nestMs*.64f,950+nestMs*.96f);
            }
            if(toss.x||toss.y){
                v.awake=std::max(v.awake,ramp(t,0,120)*(1-ramp(t,protestMs+1330,protestMs+1980)));
                v.anger=ramp(t,535,690)-ramp(t,1410,1630);
                v.stomp=ramp(t,740,973)-ramp(t,973,1050);
                v.squash=-.10f*(ramp(t,1020,1080)-ramp(t,1080,1220));
                v.stretch=.48f*(ramp(t,995,1090)-ramp(t,1120,1330));
                v.nod=10*v.anger-14*v.stomp;
                v.ear=-16*v.anger;
                v.lift=24*sinf(3.141593f*ramp(t,150,565));
            }
            break;
        case Stretch:
        case Walk:{
            float out=ramp(t,100,1060),back=ramp(t,float(span)-1080,float(span)-60);
            v.stand=(initial.stand+(1-initial.stand)*out)*(mood==Walk?1.f:1-back);
            v.awake=std::max(v.awake,ramp(t,0,375)*(1-ramp(t,float(span)-480,float(span))));
            if(mood==Stretch){
                v.archBack=ramp(u,.205f,.30f)*(1-ramp(u,.32f,.47f));
                v.stretch=ramp(u,.34f,.54f)*(1-ramp(u,.67f,.80f));
                v.ear=-13*v.stretch+6*sinf(16*u)*pulse;
            }else{
                float progress=walkProgress(u);
                v.phase=progress*6.283185f*cycles;
                if(sprint){
                    v.run=ramp(t,855,1090)*(1-ramp(t,float(span)-nestMs-135,float(span)-nestMs+65));
                    v.nod=v.run*(6+5*sinf(v.phase));
                    v.ear=-13*v.run;
                }else{
                    v.stride=ramp(t,930,1240)*(1-ramp(t,float(span)-nestMs-320,float(span)-nestMs));
                    v.nod=2*v.stride*sinf(2*v.phase);
                    if(stumble){
                        float dip=ramp(t,1050,1220)-ramp(t,1220,1530);
                        v.stretch=.42f*dip;v.ear=-16*dip;v.nod+=8*dip;
                        v.lift=13*sinf(3.141593f*ramp(t,1220,1480));
                    }
                }
                if(initial.turn!=facing)v.lift=12*sinf(ramp(t,500,1030)*3.141593f);
            }
            break;
        }
        default:break;
        }
        float nest=nesting=nestTime((t-float(span)+nestMs)*(2050.f/nestMs));
        if((mood==Land||mood==Walk)&&nest>=0){
            float settle=ramp(nest,ritual==Circle?1340:ritual==Bow?1170:700,2030);
            float step=ritual==Circle?ramp(nest,405,555)-ramp(nest,750,880)+ramp(nest,985,1120)-ramp(nest,1290,1430):0;
            v.stand*=1-settle;
            v.awake=std::max(v.awake,ramp(nest,0,230)*(1-ramp(nest,1410,1970)));
            v.nod+=step*3;
            v.tuckIn=.86f*(ramp(nest,1450,1780)-ramp(nest,1810,2050));
            v.rub=v.tuckIn*sinf((nest-1550)*.013f);
            v.squash=-.075f*(ramp(nest,120,260)-ramp(nest,260,390))-.022f*step;
            v.ear+=9*step+9*v.tuckIn;
            v.stride+=.72f*step;
            if(ritual==Bow){
                v.stretch=.91f*(ramp(nest,330,825)-ramp(nest,955,1390));
                v.ear-=14*v.stretch;
            }else if(ritual==Doze){
                v.tuckIn+=.63f*(ramp(nest,310,660)-ramp(nest,710,1100));
                v.ear-=18*(ramp(nest,650,785)-ramp(nest,785,1070));
                v.awake*=1-.96f*(ramp(nest,420,632)-ramp(nest,700,890));
            }
            if(step>0)v.phase=6.283185f*(nest-(nest<930?445:1005))/396;
        }
        // Preserve the playback position when an action is interrupted.
        float blend=ramp(t,0,mood==Carry?165:240);
        if(mood==Wake||mood==Reluctant||mood==Pet)
            v.listen=earSide*(ramp(t,0,104)-ramp(t,104,340));
        auto mix=[&](float& value,float old){value=old+(value-old)*blend;};
        // Preserve the silhouette on a handoff, including a perch interrupted
        // by a moving window or a chase started during a stretch.
        if(mood==Chase||mood==Perch||mood==Boop||mood==Hunt||mood==Gift)
            v.stand+=initial.stand*(1-blend)*(1-v.stand);
        if(mood==Gift||mood==Reluctant||mood==Sneeze||(mood==Land&&shake))
            mix(v.awake,initial.awake);
        if((initial.stride||initial.run)&&blend<1)
            v.phase+=std::remainder(initial.phase,12.56637f)*(1-blend);
        mix(v.ear,initial.ear);mix(v.nod,initial.nod);mix(v.lift,initial.lift);
        mix(v.archBack,initial.archBack);mix(v.stretch,initial.stretch);
        mix(v.squash,initial.squash);mix(v.stride,initial.stride);
        if(mood!=Walk){
            if(mood!=Hunt&&mood!=Gift&&mood!=Chase&&(mood!=Land||nest<405))v.phase=initial.phase;
            v.turn=initial.turn+(facing-initial.turn)*ramp(t,0,300);
        }
        if(mood==Chase)v.turn*=cosf(chaseAngle(t));
        if(ritual==Circle&&(mood==Land||mood==Walk)&&nest>=250){
            float pivot=ramp(nest,250,510)-ramp(nest,803,1063);
            v.turn*=1-2*pivot;
            v.lift+=36*pivot*(1-pivot);
        }
        mix(v.wiggle,initial.wiggle);mix(v.jiggle,initial.jiggle);mix(v.shakeTurn,initial.shakeTurn);
        mix(v.run,initial.run);mix(v.shoulders,initial.shoulders);mix(v.hips,initial.hips);mix(v.swish,initial.swish);
        mix(v.peek,initial.peek);mix(v.puff,initial.puff);mix(v.leaf,initial.leaf);mix(v.fall,initial.fall);
        mix(v.tuckIn,initial.tuckIn);mix(v.rub,initial.rub);
        mix(v.anger,initial.anger);mix(v.stomp,initial.stomp);
        mix(v.swing,initial.swing);
        if(!active||mood==Boop){mix(v.x,initial.x);mix(v.y,initial.y);}
        mix(v.perch,initial.perch);mix(v.rock,initial.rock);mix(v.reach,initial.reach);
        mix(v.chase,initial.chase);mix(v.yawn,initial.yawn);
        v.listen+=initial.listen*(1-blend);
        if(!v.heart&&initial.heart>0&&initial.heart<1)v.heart=initial.heart+(1-initial.heart)*blend;
        if(!v.snow&&initial.snow>0&&initial.snow<1)v.snow=initial.snow+(1-initial.snow)*blend;
        if(!v.spin&&initial.spin)v.spin=std::remainder(initial.spin,360.f)*(1-blend);
        if(mood==Carry||mood==Land){
            float weight=mood==Carry?ramp(t,0,100):1-ramp(t,0,400);
            float flick=weight*facing*tanhf(whip);
            v.swing+=9*flick;
            v.shoulders-=.55f*flick;
            v.hips+=.8f*flick;
            v.jiggle-=.62f*flick;
            v.ear+=14*flick;
            v.swish+=.74f*flick;
            v.squash+=stretchLag*weight;
            v.swish+=.036f*(tailLag-swing)*weight*facing;
            v.ear+=weight*(stretchLag*75-speed*.029f*facing);
            if(mood==Land&&impact>0&&!toss.x&&!toss.y){
                float flight=std::min(1.f,t/(tumble?205.f:320.f));
                v.lift+=impact*22*4*flight*(1-flight);
                float after=t-(tumble?205.f:320.f);
                if(after>0&&after<450){
                    float response=impact*expf(-.012f*after)*sinf(.034f*after);
                    v.squash-=.12f*response;v.nod+=11*response;v.swish-=.42f*response;
                }
            }
        }
        if(!p.motion)v={};
        bool dirty=p.side!=paintSize||!(pose==v);
        pose=v;
        if(dirty){
            if(!render(v)){paintSize=0;return;}
            paintSize=p.side;
        }
        auto pos=position();
        if(h&&(dirty||pos.x!=paintAt.x||pos.y!=paintAt.y)){
            if(p.present(h,pos))paintAt=pos;
            else paintSize=0;
        }
    }
    float walkProgress(float u)const{
        float x=std::clamp((float(span)*u-970)/std::max(1.f,float(span)-970-nestMs),0.f,1.f);
        return x<.1f?x*x/.18f:x>.9f?1-(1-x)*(1-x)/.18f:(x-.05f)/.9f;
    }
    void halt(){
        ball=false;
        if(active)DockMotion::end(h,frame);
        active=false;mood=Sleep;initial=pose;
    }
    void play(Mood m,double ms){
        if(m==Chase||m==Walk||m==Hunt)interact(m==Walk?-18:-11,m==Hunt?8:-3,0);
        else if(m==Boop||m==Perch)interact(-4,4,1);
        halt();watching=wantsEyes();lastTick=start=DockMotion::now();span=ms;
        next=start+ms+idleDelay();
        earSide=0;
        if(enabled[Ears]&&(m==Wake||m==Reluctant||m==Pet)&&watching&&start>=earAfter){
            earSide=gazeX*facing<0?-1:1;earAfter=start+2200;
        }
        if(p.motion&&IsWindowVisible(h)){
            mood=m;active=DockMotion::begin(h,frame);
        }
        if(!active){initial={};clamp();draw(1);}
        else draw(0);
    }
    void celebrate(){
        if(!events||!p.motion||!IsWindowVisible(h)||menu||down||accept)return;
        if(active&&mood!=Sleep&&mood!=Wake&&mood!=Happy){
            pendingHappy=true;
            return;
        }
        if(mood!=Happy)play(Happy,720);
    }
    // Only sample window geometry when considering a visit or already perched.
    bool ledgePoint(HWND window,POINT& dest,LONG* offset=nullptr,bool riding=false)const{
        if(!window||window==h||IsZoomed(window)||
           IsIconic(window)||!IsWindowVisible(window)||!(GetWindowLongPtrW(window,GWL_STYLE)&WS_CAPTION)||
           MonitorFromWindow(window,MONITOR_DEFAULTTONULL)!=mon)return false;
        RECT r{};
        if(FAILED(DwmGetWindowAttribute(window,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof r))&&
           !GetWindowRect(window,&r))return false;
        int n=p.side;
        LONG lo=std::max(work.left,r.left+n/4),hi=std::min(work.right-n,r.right-2*n);
        if(hi<lo||r.top<work.top+n||r.top>work.bottom-n)return false;
        dest={std::clamp(riding?r.left+seatOffset:at.x,lo,hi),r.top-n*81/100};
        if(offset)*offset=dest.x-r.left;
        // Opening our context menu temporarily takes foreground ownership.
        // Check the exposed title bar beside the paws without stealing focus.
        if(window!=GetForegroundWindow()){
            HWND hit=WindowFromPoint({dest.x+n+4,r.top+8});
            if(!hit||GetAncestor(hit,GA_ROOT)!=window)return false;
        }
        return true;
    }
    bool visit(HWND window){
        if(!p.motion||!ledgePoint(window,perchAt,&seatOffset))return false;
        ledge=window;ledgeGoal=perchAt;ledgeX=perchAt.x;ledgeY=perchAt.y;
        balance=0;rideUntil=0;rideLimit=DockMotion::now()+15000;
        perchCheck=0;play(Perch,4960);return true;
    }
    void tick(){
        if(!active)return;
        double t=DockMotion::now();
        float u=std::clamp(float((t-start)/span),0.f,1.f);
        if(mood==Perch&&u<.73f&&t>=perchCheck){
            POINT goal{};perchCheck=t+(t<rideUntil?8:32);
            if(!ledgePoint(ledge,goal,nullptr,true)||abs(goal.x-perchAt.x)>p.side*4||abs(goal.y-perchAt.y)>p.side*4){
                // Return from the current point instead of jumping to a vanished window.
                impact=0;landing=position();rest=at;at=landing;toss={};shake=tumble=false;swing=speed=0;
                ritual=Doze;nestMs=2010;play(Land,nestMs+350);return;
            }
            if(goal.x!=ledgeGoal.x||goal.y!=ledgeGoal.y)rideUntil=t+400;
            ledgeGoal=goal;
        }
        if(mood==Perch){
            float dt=float(t-lastTick);
            float target=std::clamp((ledgeGoal.x-ledgeX)/(p.side*.22f),-1.f,1.f);
            balance+=(target-balance)*(1-expf(-.016f*dt));
            if(t<rideUntil&&t<rideLimit&&u>.45f&&u<.65f){
                start+=dt;next+=dt;u=std::clamp(float((t-start)/span),0.f,1.f);
            }
            float ease=1-expf(-.09f*dt);
            ledgeX+=(ledgeGoal.x-ledgeX)*ease;ledgeY+=(ledgeGoal.y-ledgeY)*ease;
            if(fabsf(ledgeX-ledgeGoal.x)<.25f)ledgeX=ledgeGoal.x;
            if(fabsf(ledgeY-ledgeGoal.y)<.25f)ledgeY=ledgeGoal.y;
            perchAt={lroundf(ledgeX),lroundf(ledgeY)};
        }
        if(mood==Walk){
            float f=walkProgress(u);
            POINT center={from.x+lroundf((to.x-from.x)*f),from.y+lroundf((to.y-from.y)*f)};
            auto m=MonitorFromPoint(center,MONITOR_DEFAULTTONEAREST);
            if(m!=mon)display(m);
            at={center.x-p.side/2,center.y-p.side/2};
        }
        if(mood==Carry||mood==Land){
            float dt=std::clamp(float(t-lastTick)*.001f,0.f,.15f);
            stepCarry(dt);
            if(drag){
                float f=ramp(u,0,.73f);
                at={grab.x-offset.x+lroundf((offset.x-p.side/2)*f),grab.y-offset.y+lroundf((offset.y-p.side*.19f)*f)};
                // Continue the drag past an outer edge while the pointer is clamped.
                int zone=p.side/3;
                auto edge=outerEdge(zone);
                gliding=false;
                auto glide=[&](float& drift,float goal){
                    drift+=(goal-drift)*(1-expf(-dt*23));
                    if(fabsf(goal-drift)<.3f)drift=goal;
                    else gliding=true;
                    return lroundf(drift);
                };
                float dx=edge.x<0?grab.x-bounds.left:bounds.right-1-grab.x;
                at.x+=glide(driftX,edge.x*p.side*.39f*ramp(zone-dx,0,zone));
                at.y+=glide(driftY,edge.y*p.side*.17f*ramp(grab.y-bounds.bottom+1+zone,0,zone));
            }
        }
        if(mood==Land)at=settling(u*float(span));
        lastTick=t;draw(u);
        if(u>=1&&!drag){
            if(mood==Hunt)at=position();
            halt();clamp();
            if(pendingHappy&&events&&!accept){
                pendingHappy=false;play(Happy,720);
            }else if(watching!=wantsEyes()||fabsf(pose.awake-float(wantsEyes()))>.01f)play(Sleep,720);
        }
        else if(drag&&!gliding&&u>=1&&fabsf(speed)<.3f&&fabsf(swing)<.06f&&fabsf(tailLag)<.1f&&fabsf(stretchLag)<.0007f&&fabsf(stretchSpeed)<.01f&&!whip&&!whipSpeed){
            DockMotion::end(h,frame);active=false;
        }
    }
    bool covered(){
        return visible||departing||Music::Player::covers(GetForegroundWindow(),h,bounds);
    }
    void roaming(bool fast=false){
        sprint=fast;
        stumble=enabled[Stumbles]&&!fast&&pose.awake<.2f&&vary(0,5)==0;
        int n=p.side;
        from={at.x+n/2,at.y+n/2};
        int dir=from.x>(work.left+work.right)/2?1:-1;
        to=from;
        for(int sign:{dir,-dir}){
            POINT edge={sign>0?bounds.right:bounds.left-1,from.y};
            auto other=MonitorFromPoint(edge,MONITOR_DEFAULTTONULL);
            MONITORINFO info={sizeof info};
            if(other&&other!=mon&&GetMonitorInfoW(other,&info)&&!Music::Player::covers(GetForegroundWindow(),h,info.rcMonitor)){
                int size=MulDiv(sizeDip,monitorDpi(other),96);
                to.x=sign>0?info.rcWork.left+size*2:info.rcWork.right-size*2;
                to.y=std::clamp(from.y,info.rcWork.top+size/2,info.rcWork.bottom-size/2);
                break;
            }
        }
        if(to.x==from.x)to.x=std::clamp(from.x-dir*(fast?10:5)*n,work.left+n/2,work.right-n/2);
        if(!p.motion)return;
        float distance=std::hypot(float(to.x-from.x),float(to.y-from.y))/n;
        cycles=std::max(1.f,roundf(distance*(fast?.87f:1.52f)));
        facing=to.x<from.x?-1:1;
        chooseRitual();
        play(Walk,970+nestMs+distance*(fast?vary(165,207):vary(480,565)));
    }
    void approach(POINT target){
        int n=p.side;
        facing=target.x<at.x+n/2?-1:1;
        pounce={std::clamp(target.x-n/2,work.left,work.right-n)-at.x,
                std::clamp(target.y-n/2,work.top,work.bottom-n)-at.y};
    }
    void aimHunt(POINT cursor){
        // Short cursor wiggles still need room for a full bound. Turn inward
        // at a desktop edge rather than clipping the leap against the wall.
        int n=p.side,reach=n*9/10;
        int dx=cursor.x-at.x-n/2,dy=cursor.y-at.y-n/2;
        int dir=dx<0?-1:1;
        int left=at.x-work.left,right=work.right-at.x-n;
        if((dir<0?left:right)<reach&&(dir<0?right:left)>(dir<0?left:right))dir=-dir;
        int travelX=std::max(reach,abs(dx)-n/4);
        approach({at.x+n/2+dir*travelX,at.y+n/2+dy-n/4});
    }
    bool wiggle(POINT cursor,double now){
        if(now<huntAfter||abs(cursor.x-at.x-p.side/2)>p.side*1.5f||
           abs(cursor.y-at.y-p.side/2)>p.side*1.5f)return false;
        if(!lastWiggle||now-lastWiggle>380){
            reversals=direction=0;wiggleAt=cursor;lastWiggle=now;return false;
        }
        int dx=cursor.x-wiggleAt.x,dy=cursor.y-wiggleAt.y;
        if(std::max(abs(dx),abs(dy))<p.side/6)return false;
        int axis=abs(dx)>=abs(dy)?(dx>0?1:-1):(dy>0?2:-2);
        if(axis==-direction)++reversals;
        else if(direction!=axis)reversals=0;
        direction=axis;wiggleAt=cursor;lastWiggle=now;
        if(reversals<3)return false;
        huntAfter=now+9000;reversals=0;return true;
    }
    void track(POINT cursor){
        if(mood==Boop){KillTimer(h,follow);lastMove=0;return;}
        float x=gazeX,y=gazeY;point(cursor);
        double t=DockMotion::now();
        if(enabled[Pounces]&&!down&&!menu&&!accept&&(!active||mood==Wake||mood==Pet||mood==Sleep||mood==Reluctant)
           &&wiggle(cursor,t)){
            aimHunt(cursor);play(Hunt,2120);return;
        }
        if(x!=gazeX||y!=gazeY){
            if(!over&&t-lastMove>=600)SetTimer(h,follow,16,nullptr);
            lastMove=t;
            // Mouse reports can arrive much faster than the display. Let the
            // existing animation clock consume the latest target once per tick.
            if(!active&&p.motion&&wantsEyes())play(Sleep,145);
        }else if(t-lastMove>=600)KillTimer(h,follow);
    }
    void poll(){
        if(menu||down||accept||offering)return;
        if(mailUntil&&DockMotion::now()>=mailUntil){
            mailUntil=0;paintSize=0;if(!active)draw(1);
        }
        if(covered()){
            if(IsWindowVisible(h)){
                halt();clamp();pendingHappy=over=nearby=false;
                KillTimer(h,follow);lastMove=0;ShowWindow(h,SW_HIDE);
            }
            return;
        }
        if(!IsWindowVisible(h)){
            initial={};initial.turn=facing;watching=false;draw(1);
            ShowWindow(h,SW_SHOWNOACTIVATE);
        }
        if(!p.motion||!held.empty())return;
        POINT cursor{};
        bool napping=events&&Countdown::clock.state==Countdown::Clock::Running;
        bool close=!napping&&(enabled[LookAtPointer]||enabled[Boops]||enabled[Pounces])&&GetCursorPos(&cursor)&&abs(cursor.x-at.x-p.side/2)<p.side*1.4f&&
                   abs(cursor.y-at.y-p.side/2)<p.side*1.4f;
        if(close!=nearby){
            nearby=close;
            if(enabled[LookAtPointer]&&!over&&(!active||mood==Wake||mood==Sleep)){
                if(close&&vary(0,4)==0)play(Reluctant,1900);
                else play(close?Wake:Sleep,720);
            }
        }
        if(close&&!over)track(cursor);
        double t=DockMotion::now();
        if(enabled[Boops]&&(over||close)&&!napping&&t>=boopAfter&&GetCursorPos(&cursor)){
            int dx=cursor.x-at.x-p.side/2,dy=cursor.y-at.y-p.side/2;
            if(dx*facing>p.side*.13f&&dx*facing<p.side*.49f&&abs(dy)<p.side*.2f){
                if(!noseSince||abs(cursor.x-nosePoint.x)+abs(cursor.y-nosePoint.y)>4){
                    noseSince=t;nosePoint=cursor;
                }else if(!active&&t-noseSince>=650){
                    point(cursor);boopAfter=t+14000;noseSince=0;play(Boop,1490);return;
                }
            }else noseSince=0;
        }else noseSince=0;
        if(active||over||close||napping)return;
        if(events&&enabled[Boops]&&t<ballUntil&&t>=playBallAt&&ui&&IsWindow(ui)){
            playBallAt=t+vary(6500,9500);gazeX=.55f*facing;gazeY=.34f;
            play(Boop,1510);ball=true;return;
        }
        if(reminders&&t>=breakAt){
            breakAt=t+45*60000;play(Stretch,4250);note(L"Time for a stretch.");return;
        }
        personality();
        if(wander&&t>travel){
            travel=t+vary(75000,122000)+(1-energy)*18000;
            if(enabled[Perches]&&vary(0,99)<(temper?33:12+traits.curiosity/2)&&visit(GetForegroundWindow()))return;
            roaming(enabled[Sprints]&&vary(0,7)<1+energy);return;
        }
        if(t<next||(!frequency&&!music))return;
        HWND player=music?FindWindowW(Music::cls,nullptr):nullptr;
        if(player&&GetWindowThreadProcessId(player,nullptr)==GetCurrentThreadId()){
            auto a=(Music::Player*)GetWindowLongPtrW(player,GWLP_USERDATA);
            if(a&&a->track.playing){play(Nod,vary(1370,1620));next=t+vary(5800,8300);return;}
        }
        if(!frequency){next=t+6000;return;}
        auto choice=vary(0,31);
        if(!temper){
            if(traits.boredom>65&&energy>0&&enabled[Chases])choice=24;
            else if(enabled[Gifts]&&traits.bond>55&&vary(0,99)<(traits.bond-55)/5)choice=0;
            else if(!energy&&choice>=13&&vary(0,1))choice=6;
        }
        if((choice==0&&!enabled[Gifts])||(choice>0&&choice<3&&!enabled[Sneezes]))choice=6;
        if(choice>=24){
            Mood pick=enabled[Chases]&&choice<26+energy*2?Chase:Yawn;
            if(previousIdle==pick)pick=Dream;
            previousIdle=pick;
            play(pick,pick==Chase?4380:pick==Yawn?2070:1540);return;
        }
        previousIdle=Sleep;
        flake=enabled[Flakes]&&vary(0,2)==0;
        if(choice==0){
            int n=p.side;
            approach({at.x+n/2+(at.x<(work.left+work.right-n)/2?n:-n),at.y+n/2});
            play(Gift,4400);
        }else if(choice<3)play(Sneeze,vary(1390,1680));
        else if(choice<8)play(Dream,vary(1220,1650));
        else if(choice<13)play(Stretch,vary(3780,4730));
        else play(choice<18?Wake:Flick,vary(910,1420));
    }
    void point(POINT pt){
        gazeX=std::clamp((pt.x-at.x)*2.f/p.side-1,-1.f,1.f);
        gazeY=std::clamp((pt.y-at.y)*2.f/p.side-1,-1.f,1.f);
    }
    void land(bool save){
        drag=down=false;landing=at;clamp();rest=at;
        toss={};impact=0;
        if(save&&p.motion){
            auto edge=outerEdge(std::max(2,p.side/12));
            if(edge.y)toss.y=bounds.bottom-rest.y;
            if(edge.x)toss.x=(edge.x<0?bounds.left-p.side:bounds.right)-rest.x;
            if(!toss.x&&!toss.y){
                auto delta=coast(DockMotion::now());
                at.x+=delta.x;at.y+=delta.y;clamp();rest=at;
            }
            if(rest.x-work.left<p.side*.53f)facing=-1;
            else if(work.right-p.side-rest.x<p.side*.53f)facing=1;
        }
        tumble=enabled[Rolls]&&save&&p.motion&&!toss.x&&!toss.y&&DockMotion::now()-lastDrag<95&&
            impact>.55f&&fabsf(throwSpeed)>fabsf(verticalSpeed)*1.6f&&vary(0,2)==0;
        if(tumble){
            int dest=std::clamp<LONG>(at.x+lroundf(copysignf(p.side*impact*1.32f,throwSpeed)),work.left,std::max(work.left,work.right-p.side));
            rollTravel=dest-at.x;
            tumble=abs(rollTravel)>p.side/2;
            if(tumble){facing=throwSpeed>0?1:-1;rest.x=dest;}
        }
        if(save){at=rest;remember();}
        if(p.motion)at=landing;
        travel=DockMotion::now()+vary(75000,122000);
        chooseRitual();
        shake=enabled[Shakes]&&save&&!tumble&&!toss.x&&!toss.y&&vary(0,2)==0;
        play(Land,nestMs+((toss.x||toss.y)?protestMs:tumble?1180:shake?950:0));
    }
    void pet(){
        interact(2,2,3);
        double t=DockMotion::now();
        pets=t-lastPet<1300?std::min(3,pets+1):1;lastPet=t;
        play(Pet,pets>=3?vary(1040,1210):vary(850,1030));
    }
    void popup(POINT pt){
        menu=true;at=position();halt();
        HWND window=GetForegroundWindow();
        HMENU choices=CreatePopupMenu();
        if(!held.empty()){
            auto label=L"File actions ("+std::to_wstring(held.size())+L")";
            AppendMenuW(choices,MF_STRING,13,label.c_str());
            AppendMenuW(choices,MF_STRING,14,L"Release files");
        }
        AppendMenuW(choices,MF_STRING|(enabled[HoldFiles]?MF_CHECKED:0),15,L"Hold dropped files");
        if(events&&!latest.empty())AppendMenuW(choices,MF_STRING,9,L"Show last download");
        AppendMenuW(choices,MF_STRING,10,L"Open Shelf");
        AppendMenuW(choices,MF_STRING,11,L"Workflows");
        AppendMenuW(choices,MF_STRING,1,L"Pet the fox");
        AppendMenuW(choices,MF_STRING|(wander?MF_CHECKED:0),2,L"Let the fox wander");
        AppendMenuW(choices,MF_STRING,4,L"Take a walk");
        AppendMenuW(choices,MF_STRING,5,L"Stretch");
        AppendMenuW(choices,MF_STRING,6,L"Chase tail");
        POINT spot{};
        if(ledgePoint(window,spot))AppendMenuW(choices,MF_STRING,7,L"Perch on window");
        AppendMenuW(choices,MF_STRING,8,L"Companion settings");
        AppendMenuW(choices,MF_STRING|(reminders?MF_CHECKED:0),12,L"Stretch every 45 minutes");
        AppendMenuW(choices,MF_STRING,3,L"Hide companion");
        HWND owner=h;
        SetForegroundWindow(owner);
        int id=OrynMenu::show(choices,owner,pt);
        DestroyMenu(choices);
        if(hwnd!=owner)return;
        menu=false;
        if(!id||id==2)play(Sleep,720);
        if(id==1)pet();
        if(id==2)toggle(1);
        if(id==4){travel=DockMotion::now()+vary(75000,122000);roaming();}
        if(id==5)play(Stretch,4250);
        if(id==6)play(Chase,4380);
        if(id==7&&!visit(window))play(Sleep,720);
        if(id==8){play(Sleep,720);settingsWindow(4,6);}
        if(id==9)revealDelivery();
        if(id==10||id==11){
            play(Sleep,720);::pending=id==10?L"Shelf\n0":L"Workflows\n0";::launch(Protocol::Dispatch);
        }
        if(id==12){
            reminders=!reminders;Music::store(L"FoxBreaks",reminders);
            breakAt=DockMotion::now()+45*60000;play(Sleep,720);
        }
        if(id==3)toggle(0);
        if(id==13){pending=held;PostMessageW(owner,launch,0,0);}
        if(id==14){releaseFiles();play(Sleep,720);}
        if(id==15){toggle(HoldFiles);play(Sleep,720);}
    }
    LRESULT message(UINT msg,WPARAM w,LPARAM l){
        POINT pt{};
        switch(msg){
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_TIMER:
            if(w==check)poll();
            else if(w==frame)tick();
            else if(w==follow){
                if(nearby&&!over&&!down&&!menu&&GetCursorPos(&pt))track(pt);
                else {KillTimer(h,follow);lastMove=0;}
            }
            return 0;
        case WM_CLOSE:toggle(0);return 0;
        case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:
            p.theme();
            if(!down){halt();if(home()){paintSize=0;draw(1);}poll();}
            return 0;
        case WM_RBUTTONUP:GetCursorPos(&pt);if(!down&&!menu)popup(pt);return 0;
        case WM_LBUTTONDOWN:
            if(offering)return 0;
            paperPress=!held.empty()&&paper.contains(float(GET_X_LPARAM(l)),float(GET_Y_LPARAM(l)));
            if(!paperPress&&mailUntil&&paper.contains(float(GET_X_LPARAM(l)),float(GET_Y_LPARAM(l)))){
                revealDelivery();return 0;
            }
            lastDrag=DockMotion::now();throwSpeed=verticalSpeed=0;
            at=position();halt();GetCursorPos(&press);offset={press.x-at.x,press.y-at.y};
            down=true;SetCapture(h);return 0;
        case WM_MOUSEMOVE:
            GetCursorPos(&pt);
            if(down){
                if(!drag&&abs(pt.x-press.x)<GetSystemMetrics(SM_CXDRAG)&&abs(pt.y-press.y)<GetSystemMetrics(SM_CYDRAG))return 0;
                if(paperPress){
                    down=paperPress=false;offering=true;ReleaseCapture();
                    HWND owner=h;DWORD effect=0;
                    auto hr=offerFiles(owner,held,effect);
                    if(hwnd!=owner)return 0;
                    offering=false;
                    if(hr==DRAGDROP_S_DROP&&(effect&DROPEFFECT_COPY))releaseFiles();
                    else if(FAILED(hr))note(L"Could not drag the held files.");
                    play(Sleep,720);return 0;
                }
                auto m=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
                int old=p.side;
                if(m!=mon&&display(m))offset={MulDiv(offset.x,p.side,old),MulDiv(offset.y,p.side,old)};
                if(!drag){drag=true;driftX=driftY=0;grab=press;swing=pose.swing*facing;tailLag=swing;speed=0;stretchLag=stretchSpeed=shakeEnergy=whip=whipSpeed=0;play(Carry,260);}
                if(p.motion){
                    pull(pt,DockMotion::now());
                    if(!active){lastTick=DockMotion::now();active=DockMotion::begin(h,frame);}
                }else{at={pt.x-offset.x,pt.y-offset.y};draw(0);}
            }else{
                if(!over){
                    TRACKMOUSEEVENT track={sizeof track,TME_LEAVE,h,0};TrackMouseEvent(&track);
                    point(pt);over=true;
                    if(held.empty()&&enabled[HoverPet]&&(mood==Sleep||mood==Wake||mood==Flick||mood==Dream||mood==Reluctant))pet();
                }else if(p.motion&&held.empty())track(pt);
            }
            return 0;
        case WM_MOUSELEAVE:
            over=nearby=false;
            if(!down&&!accept&&!menu&&(watching||pose.awake>0)&&(mood==Wake||mood==Sleep||mood==Happy))play(Sleep,720);
            return 0;
        case WM_CAPTURECHANGED:
            if(down){
                down=paperPress=false;
                if(drag)land(false);
                else play(Sleep,720);
            }
            return 0;
        case WM_LBUTTONUP:
            if(!down)return 0;
            down=false;ReleaseCapture();
            if(drag){
                GetCursorPos(&pt);
                if(p.motion&&(pt.x!=grab.x||pt.y!=grab.y))pull(pt,DockMotion::now());
                if(active)tick();
                land(true);
            }
            else {if(paperPress)pending=held;paperPress=false;PostMessageW(h,launch,0,0);}
            return 0;
        case launch:{
            halt();pendingHappy=over=nearby=false;ShowWindow(h,SW_HIDE);
            GetCursorPos(&pt);Files input;input.swap(pending);
            openRingAt(TOOLS,std::move(input),GetForegroundWindow(),pt);
            return 0;
        }
        case WM_DESTROY:saveTraits(true);halt();KillTimer(h,check);KillTimer(h,follow);RevokeDragDrop(h);return 0;
        }
        return DefWindowProcW(h,msg,w,l);
    }
};

static Fox* fox=nullptr;
struct Target final:DropTarget {
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data,DWORD,POINTL pt,DWORD* effect)override{
        if(!fox||fox->offering){*effect=DROPEFFECT_NONE;return S_OK;}
        FORMATETC fmt={CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
        bool ok=data->QueryGetData(&fmt)==S_OK;
        fmt.cfFormat=CF_UNICODETEXT;
        ok=ok||data->QueryGetData(&fmt)==S_OK;
        if(fox&&ok){
            // Hold the actual drop target steady if the fox was mid-pounce.
            fox->at=fox->position();fox->accept=ok;fox->paintSize=0;fox->play(ok?Curious:Wake,600);
        }
        return DragOver(0,pt,effect);
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD,POINTL,DWORD* effect)override{
        *effect=fox&&fox->accept?(*effect&DROPEFFECT_COPY):DROPEFFECT_NONE;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave()override{
        if(fox&&fox->accept){fox->accept=false;fox->paintSize=0;fox->play(Sleep,720);}return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* data,DWORD keys,POINTL pt,DWORD* effect)override{
        DragOver(0,pt,effect);
        FORMATETC fmt={CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};STGMEDIUM st{};
        Files input;
        if(*effect&&SUCCEEDED(data->GetData(&fmt,&st))){
            auto drop=(HDROP)st.hGlobal;UINT n=DragQueryFileW(drop,0xffffffff,nullptr,0);
            if(n<=256)for(UINT i=0;i<n;i++){
                UINT size=DragQueryFileW(drop,i,nullptr,0);
                if(!size||size>32767){input.clear();break;}
                wstring path(size+1,0);
                if(DragQueryFileW(drop,i,path.data(),size+1)!=size){input.clear();break;}
                path.resize(size);input.push_back(std::move(path));
            }
            ReleaseStgMedium(&st);
        }
        wstring url;
        fmt.cfFormat=CF_UNICODETEXT;
        if(*effect&&input.empty()&&SUCCEEDED(data->GetData(&fmt,&st))){
            auto n=GlobalSize(st.hGlobal)/sizeof(wchar_t);
            if(auto s=(const wchar_t*)GlobalLock(st.hGlobal)){
                auto len=wcsnlen(s,std::min<size_t>(8193,n));
                if(len<n&&len<=8192)url.assign(s,len);
                GlobalUnlock(st.hGlobal);
            }
            ReleaseStgMedium(&st);
        }
        DragLeave();
        if(fox&&OrbitLinks::valid(url)){
            ::pending=L"DropLink\n0\n"+url;
            ::launch(Protocol::Dispatch);
            return S_OK;
        }
        if(!input.empty()&&fox&&fox->enabled[HoldFiles]&&!(keys&MK_CONTROL)){
            if(!fox->hold(input)){*effect=DROPEFFECT_NONE;note(L"The fox can hold up to 256 files.");}
            else{fox->interact(0,5,2);fox->play(Curious,600);}
        }
        else if(!input.empty()&&fox&&PostMessageW(hwnd,launch,0,0))fox->pending.swap(input);
        else *effect=DROPEFFECT_NONE;
        return S_OK;
    }
};
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_NCDESTROY&&hwnd==h){hwnd=nullptr;delete fox;fox=nullptr;}
    if(fox&&h==hwnd)return fox->message(msg,w,l);
    return DefWindowProcW(h,msg,w,l);
}
static void ringChanged(){if(hwnd)PostMessageW(hwnd,WM_TIMER,check,0);}
static void stop(){if(hwnd)DestroyWindow(hwnd);}
static void notify(){if(fox)fox->celebrate();}
static void compression(bool busy){
    if(!fox)return;
    double now=DockMotion::now();
    if(!busy&&fox->ballUntil>now&&now>fox->ballUntil-598000)notify();
    fox->ballUntil=busy?now+600000:0;fox->playBallAt=now+1400;
}
static bool delivery(const COPYDATASTRUCT& packet){
    if(!fox||!fox->events||!packet.lpData||packet.cbData<8||packet.cbData>65534||packet.cbData%2)return false;
    wstring path((const wchar_t*)packet.lpData,packet.cbData/2);
    if(path[1]!=':'||path[2]!='\\'||path.find_first_of(L"\r\n")!=wstring::npos||path.find(L'\0')!=wstring::npos)return false;
    fox->latest=std::move(path);fox->mailUntil=DockMotion::now()+12000;fox->paintSize=0;
    if(!fox->active&&!fox->down&&IsWindowVisible(fox->h))fox->draw(1);
    return true;
}
static bool create(){
    if(hwnd)return true;
    auto mod=GetModuleHandleW(nullptr);
    WNDCLASSW wc{};wc.hInstance=mod;wc.lpszClassName=L"Kitski.Fox";wc.lpfnWndProc=proc;
    wc.hCursor=LoadCursorW(nullptr,IDC_HAND);
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    auto a=std::make_unique<Fox>();
    a->sizeDip=sizes[choice(Size)];a->colour=choice(Coat);
    if(!a->p.init()||!a->home()||!a->rig.init(a->colour))return false;
    hwnd=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,
        wc.lpszClassName,L"Kitski",WS_POPUP,a->at.x,a->at.y,a->p.side,a->p.side,nullptr,nullptr,mod,nullptr);
    if(!hwnd)return false;
    fox=a.release();fox->h=hwnd;fox->options();fox->travel=DockMotion::now()+fox->vary(75000,122000);
    static Target target;
    if(FAILED(RegisterDragDrop(hwnd,&target))||!SetCoalescableTimer(hwnd,check,800,nullptr,100)){stop();return false;}
    fox->poll();return true;
}
static void restore(){if(option(0)&&!create())note(L"Could not start the desktop fox.");}
static void configure(int i,int value){
    if(i<0||i>=ChoiceCount||value<0||value>=choices[i].count)return;
    if(fox&&(i==Coat||i==Size)){
        auto& f=*fox;
        if(i==Coat){
            if(!f.rig.init(value)){f.rig.init(f.colour);return;}
            f.colour=value;
        }else{
            int old=f.p.side,prior=f.sizeDip;
            POINT pos=f.position();
            f.sizeDip=sizes[value];
            if(!f.display(f.mon)){f.sizeDip=prior;return;}
            f.halt();f.at=pos;
            f.at.x+=(old-f.p.side)/2;f.at.y+=old-f.p.side;
            f.clamp();f.initial={};f.initial.turn=f.facing;f.span=720;
        }
        f.paintSize=0;
        f.draw(f.active?f.elapsed/float(f.span):1.f);
    }
    Music::store(choices[i].key,value);
    if(fox)fox->options();
}
static void toggle(int i){
    bool value=!option(i);
    if(!i){
        if(!value)stop();
        else if(!create()){note(L"Could not start the desktop fox.");return;}
    }
    Music::store(keys[i],value);
    if(fox){
        fox->options();
        if(i==LookAtPointer&&!fox->active)fox->play(Sleep,520);
    }
}
}
