#pragma once
// The countdown uses monotonic ticks. Alarm targets are stored as local
// calendar times so a recurring alarm keeps its hour across DST changes.
static constexpr char bell[]="M5 10Q5 4 12 4Q19 4 19 10V13L21 17H3L5 13Z M10 20Q12 22 14 20 M12 2V4";
static constexpr char again[]="M3 10Q3 6 7 6H20L17 3 M20 6L17 9 M21 14Q21 18 17 18H4L7 15 M4 18L7 21";
static constexpr char checkMark[]="M4 12L10 18L20 6";
static constexpr char snoozeIcon[]="M18 11A8 8 0 1 1 11 4 M10 8V13L13 15 M15 3H21L15 9H21";
struct Alarm {
    int minutes=480,repeat=0;
    time_t due=0;
    bool mode=false,snoozed=false;
    wstring label;
    wstring timeText()const{
        int m=minutes;
        if(snoozed&&due){tm local{};localtime_s(&local,&due);m=local.tm_hour*60+local.tm_min;}
        wchar_t out[8];swprintf(out,8,L"%02d:%02d",m/60,m%60);return out;
    }
    time_t next(time_t now,bool tomorrow=false)const{
        tm today{};localtime_s(&today,&now);
        for(int i=tomorrow?1:0;i<5;++i){
            auto day=today;day.tm_mday+=i;day.tm_hour=minutes/60;day.tm_min=minutes%60;day.tm_sec=0;day.tm_isdst=-1;
            auto target=mktime(&day);
            if(target>now&&(repeat!=2||(day.tm_wday>0&&day.tm_wday<6)))return target;
        }
        return 0;
    }
};
static Alarm alarm;
static DWORD tone=0;
static constexpr const wchar_t* tones[]={L"Glass",L"Marimba",L"Daybreak",L"Silent"};
static void chime(){
    static std::vector<short> data;
    if(!data.empty()){PlaySoundW(nullptr,nullptr,0);std::vector<short>().swap(data);}
    if(tone>=3)return;
    constexpr int hz=22050,n=hz*2;
    data.resize(22+n);
    DWORD header[]={0x46464952,36+n*2,0x45564157,0x20746d66,16,65537,hz,hz*2,1048578,0x61746164,n*2};
    memcpy(data.data(),header,44);
    constexpr float pitches[][3]={{659,988,1318},{523,659,784},{440,554,659}};
    for(int j=0;j<3;j++)for(int i=0;i<hz;i++){
        float t=float(i)/hz,a=6.2831853f*pitches[tone][j]*t;
        float env=std::min(1.f,110*t)*expf(-(tone==1?10.f:5.f)*t)*std::min(1.f,25*(1-t));
        data[22+j*hz/4+i]+=short(8100*env*(sinf(a)+.14f*sinf(a*(tone==1?4.f:2.01f))));
    }
    PlaySoundW((LPCWSTR)data.data(),nullptr,SND_ASYNC|SND_MEMORY|SND_NODEFAULT);
}
struct Request {
    Alarm spec;
    unsigned seconds=0;
    explicit operator bool()const{return spec.mode||seconds;}
    wstring title()const{
        if(spec.mode)return L"Alarm  "+spec.timeText();
        return L"Timer  "+std::to_wstring(seconds/(seconds%3600?seconds%60?1:60:3600))+
            (seconds%3600?seconds%60?L" sec":L" min":L" hr");
    }
};
static Request parse(wstring raw){
    if(raw.size()<7||raw.size()>96)return {};
    if(raw.front()>=L'0'&&raw.front()<=L'9')return {};
    auto s=raw;CharLowerBuffW(s.data(),DWORD(s.size()));
    size_t i=0;
    auto spaces=[&]{while(i<s.size()&&s[i]==' ')++i;};
    auto eat=[&](const wchar_t* token){
        size_t len=wcslen(token);
        if(s.compare(i,len,token))return false;
        i+=len;spaces();return true;
    };
    auto number=[&](int digits){
        int n=0;auto start=i;
        while(i<s.size()&&s[i]>='0'&&s[i]<='9'){
            if(!digits--)return -1;
            n=n*10+s[i++]-'0';
        }
        if(i==start)return -1;
        spaces();return n;
    };
    spaces();eat(L"set ");eat(L"an ")||eat(L"a ");
    bool relative=eat(L"timer ")||eat(L"remind me in ");
    if(!relative&&!eat(L"alarm ")&&!eat(L"wake me up ")&&!eat(L"remind me at "))return {};
    Request req;
    eat(L"for ")||eat(L"at ");
    if(relative){
        while(i<s.size()&&s[i]>='0'&&s[i]<='9'){
            int n=number(6);if(n<0)return {};
            int unit=eat(L"hours")||eat(L"hour")||eat(L"hrs")||eat(L"hr")||eat(L"h")?3600:
                eat(L"minutes")||eat(L"minute")||eat(L"mins")||eat(L"min")||eat(L"m")?60:
                eat(L"seconds")||eat(L"second")||eat(L"secs")||eat(L"sec")||eat(L"s")?1:0;
            if(!unit||n>int(359999-req.seconds)/unit)return {};
            req.seconds+=n*unit;
        }
        if(!req.seconds)return {};
    }else{
        bool tomorrow=eat(L"tomorrow ");eat(L"at ");
        int h=number(2),m=0;
        if(eat(L":")){auto start=i;m=number(2);if(start+1>=s.size()||s[start+1]<'0'||s[start+1]>'9')return {};}
        if(h<0||h>23||m<0||m>59)return {};
        bool pm=eat(L"pm");
        if(pm||eat(L"am")){if(!h||h>12)return {};h=h%12+(pm?12:0);}
        tomorrow=eat(L"tomorrow")||tomorrow;
        req.spec.mode=true;req.spec.minutes=h*60+m;
        req.spec.repeat=eat(L"daily")||eat(L"every day")?1:eat(L"weekdays")?2:0;
        req.spec.due=req.spec.next(time(nullptr),tomorrow);
    }
    if(i<raw.size()){
        if(!eat(L"to ")&&!eat(L"for ")&&!eat(L"called "))return {};
        req.spec.label=raw.substr(i,28);
    }
    return req;
}
struct SavedAlarm {time_t due;int minutes,repeat;DWORD snoozed;wchar_t label[29];};
static void persist(){
#ifndef ORYN_ENABLE_TESTS
    if(!alarm.mode||!alarm.due){
        RegDeleteKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"ScheduledAlarm");return;
    }
    SavedAlarm state{alarm.due,alarm.minutes,alarm.repeat,alarm.snoozed,{}};
    wcsncpy(state.label,alarm.label.c_str(),28);
    RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"ScheduledAlarm",REG_BINARY,&state,sizeof state);
#endif
}
static void arm(time_t target){
    alarm.due=target;
    clock.set(unsigned(std::clamp<time_t>(target-time(nullptr),1,359999)));
    clock.toggle(GetTickCount64());persist();
}
static void clear(){
    if(alarm.mode){alarm.due=0;alarm.snoozed=false;persist();}
    clock.reset();
}
static void resolve(bool snooze){
    if(!snooze&&alarm.mode&&alarm.repeat){
        alarm.snoozed=false;arm(alarm.next(time(nullptr)));return;
    }
    if(snooze){
        if(alarm.mode){alarm.snoozed=true;arm(time(nullptr)+300);}
        else{clock.deadline=GetTickCount64()+300000;clock.left=300000;clock.state=Clock::Running;}
    }else clear();
}
