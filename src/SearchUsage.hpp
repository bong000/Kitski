#pragma once
// Fixed-size, local popularity counters. Never pass queries or document paths here.
namespace SearchUsage {
enum Option : DWORD { apps=1,files=2,everything=4,ranking=8 };
static DWORD options(){
    DWORD v=0,n=sizeof v;
    if(!testing)RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"SearchDisabled",RRF_RT_REG_DWORD,nullptr,&v,&n);
    return v;
}
static DWORD disabled=0,source=0;
static void load(){
    disabled=options();
    DWORD n=sizeof source;
    if(RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"SearchSource",RRF_RT_REG_DWORD,nullptr,&source,&n)||source>2)
        source=(disabled&everything)?2:0;
}
static bool setSource(DWORD value){
    if(value>2||RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"SearchSource",REG_DWORD,&value,sizeof value))return false;
    source=value;return true;
}
static bool enabled(Option bit){return !(disabled&bit);}
static bool toggle(Option bit){
    DWORD next=disabled^bit;
    if(RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"SearchDisabled",REG_DWORD,&next,sizeof next))return false;
    disabled=next;return true;
}
struct Entry {DWORD id,count;};
struct History {
    Entry items[128]{};
    static DWORD key(const wstring& name){
        DWORD h=2166136261u;
        for(auto ch:name)h=(h^DWORD(ch))*16777619u;
        return h?h:1;
    }
    int bonus(const wstring& name)const{
        DWORD id=key(name);
        for(auto e:items)if(e.id==id)return int(std::min(8ul,e.count));
        return 0;
    }
    void record(const wstring& name){
        DWORD id=key(name);Entry* least=items;
        for(auto& e:items){
            if(e.id==id){least=&e;break;}
            if(e.count<least->count)least=&e;
        }
        if(least->id!=id)*least={id,0};
        if(least->count>=24)for(auto& e:items)e.count/=2;
        ++least->count;
    }
};
static History& usage(){
    static History h=[](){
        History v{};DWORD bytes=sizeof v;
        if(!testing&&!RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"ActionCounts",RRF_RT_REG_BINARY,nullptr,&v,&bytes)&&bytes==sizeof v)return v;
        return History{};
    }();
    return h;
}
static void used(const wstring& op){
    if(testing||op.empty()||!enabled(ranking))return;
    auto& h=usage();h.record(op);
    RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"ActionCounts",REG_BINARY,&h,sizeof h);
}
static int adjust(int score,bool empty,const wstring& op){
    if(!enabled(ranking))return score;
    if(!empty&&score<3)return score;
    return std::max(empty?-8:3,score-usage().bonus(op));
}
}
