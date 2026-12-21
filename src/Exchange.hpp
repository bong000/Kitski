#pragma once
#include <winhttp.h>
#include "Calculator.hpp"

// Fetch complete reference tables without transmitting amounts or currency codes.
namespace Rates {
using namespace Calc;
constexpr UINT ready=WM_APP+146;
constexpr wchar_t key[]=L"Software\\Oryn";
struct Table {
    ULONGLONG fetched=0;
    char date[11]{};
    struct Entry {char code[4];double value;};
    Entry data[48]{};
    double lookup(Calc::View code)const{
        if(code.size()!=3)return 0;
        if(code==L"EUR")return 1;
        for(auto& e:data)if(e.code[0]==code[0]&&e.code[1]==code[1]&&e.code[2]==code[2])
            return e.value>0&&e.value<1e9?e.value:0;
        return 0;
    }
    bool valid()const{
        for(int i=0;i<10;i++)if(i==4||i==7?date[i]!='-':!digit(date[i]))return false;
        return lookup(L"USD")&&lookup(L"GBP")&&lookup(L"JPY");
    }
};
inline ULONGLONG now(){
    FILETIME t;GetSystemTimeAsFileTime(&t);
    return (ULONGLONG(t.dwHighDateTime)<<32)|t.dwLowDateTime;
}
inline bool parse(std::string xml,Table& out){
    if(xml.size()>32768||xml.find("</gesmes:Envelope>")==xml.npos)return false;
    std::replace(xml.begin(),xml.end(),'"','\'');
    auto pos=xml.find("time='");
    if(pos==xml.npos||pos+16>=xml.size()||xml[pos+16]!='\'')return false;
    Table t{};memcpy(t.date,xml.data()+pos+6,10);
    size_t count=0;
    while((pos=xml.find("currency='",pos))!=xml.npos){
        pos+=10;
        if(pos+11>=xml.size()||count>=std::size(t.data)||xml.compare(pos+3,8,"' rate='"))return false;
        auto& e=t.data[count++];memcpy(e.code,xml.data()+pos,3);
        pos+=11;char* end=nullptr;
        e.value=std::strtod(xml.c_str()+pos,&end);
        if(*end!='\''||!(e.value>0&&e.value<1e9))return false;
    }
    if(count<20||!t.valid())return false;
    t.fetched=now();out=t;return true;
}
struct World {
    ULONGLONG fetched=0;
    struct Entry {char code[4];char date[11];double value;};
    Entry data[256]{};
    const Entry* find(Calc::View code)const{
        if(code.size()==3)for(auto& e:data)
            if(e.code[0]==code[0]&&e.code[1]==code[1]&&e.code[2]==code[2]&&e.value>0&&e.value<1e10)return &e;
        return nullptr;
    }
    bool valid()const{return find(L"USD")&&find(L"PKR")&&find(L"EUR");}
};
// Read the flat array of daily EUR quotations. Reject incomplete responses
// before replacing the last successful offline snapshot.
inline bool parseWorld(std::string data,World& out){
    if(data.size()>32768)return false;
    data.erase(std::remove_if(data.begin(),data.end(),[](char c){
        return c==' '||c=='\t'||c=='\n'||c=='\r';
    }),data.end());
    if(data.size()<2||data.front()!='['||data.back()!=']')return false;
    World table{};size_t count=0;
    for(size_t pos=1;pos<data.size()-1;){
        auto end=data.find('}',pos);
        if(data[pos]!='{'||end==data.npos)return false;
        std::string_view record(data.data()+pos,end-pos+1);
        auto field=[&](std::string_view key){
            auto i=record.find(key);
            if(i==record.npos)return std::string_view{};
            i+=key.size();
            return record.substr(i,record.find_first_of("\",}",i)-i);
        };
        auto code=field("\"quote\":\""),date=field("\"date\":\"");
        if(field("\"base\":\"")!="EUR")return false;
        if(code.size()==3){
            auto rate=field("\"rate\":");
            if(rate.empty()||rate.size()>32||date.size()!=10||count>=std::size(table.data))return false;
            for(int i=0;i<10;i++)if(i==4||i==7?date[i]!='-':!digit(date[i]))return false;
            auto& e=table.data[count++];
            char* tail=nullptr;e.value=std::strtod(rate.data(),&tail);
            if(tail!=rate.data()+rate.size()||!(e.value>0&&e.value<1e10))return false;
            memcpy(e.code,code.data(),3);memcpy(e.date,date.data(),10);
        }
        pos=end+1;
        if(pos<data.size()-1&&data[pos++]!=',')return false;
    }
    if(count<100||!table.valid())return false;
    table.fetched=now();out=table;return true;
}
inline bool fetch(bool world,std::string& body){
    // WinHTTP is only resident for the duration of the refresh.
    struct Module {
        HMODULE lib=LoadLibraryExW(L"winhttp.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        ~Module(){if(lib)FreeLibrary(lib);}
    } module;
    if(!module.lib)return false;
#define ORYN_HTTP(fn) auto fn##Ptr=reinterpret_cast<decltype(&fn)>(GetProcAddress(module.lib,#fn));if(!fn##Ptr)return false
    ORYN_HTTP(WinHttpOpen);ORYN_HTTP(WinHttpCloseHandle);ORYN_HTTP(WinHttpSetTimeouts);
    ORYN_HTTP(WinHttpConnect);ORYN_HTTP(WinHttpOpenRequest);ORYN_HTTP(WinHttpSetOption);
    ORYN_HTTP(WinHttpSendRequest);ORYN_HTTP(WinHttpReceiveResponse);ORYN_HTTP(WinHttpQueryHeaders);
    ORYN_HTTP(WinHttpReadData);
#undef ORYN_HTTP
    struct Http {
        HINTERNET h;decltype(&WinHttpCloseHandle) close;
        ~Http(){if(h)close(h);}
    };
    Http client{WinHttpOpenPtr(L"Kitski",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0),WinHttpCloseHandlePtr};
    if(!client.h||!WinHttpSetTimeoutsPtr(client.h,3500,3500,3500,5000))return false;
    Http connection{WinHttpConnectPtr(client.h,world?L"api.frankfurter.dev":L"www.ecb.europa.eu",443,0),WinHttpCloseHandlePtr};
    if(!connection.h)return false;
    Http req{WinHttpOpenRequestPtr(connection.h,L"GET",world?L"/v2/rates":L"/stats/eurofxref/eurofxref-daily.xml",nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE),WinHttpCloseHandlePtr};
    DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER,status=0,len=sizeof status;
    if(!req.h||!WinHttpSetOptionPtr(req.h,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof policy)||
       !WinHttpSendRequestPtr(req.h,nullptr,0,nullptr,0,0,0)||!WinHttpReceiveResponsePtr(req.h,nullptr)||
       !WinHttpQueryHeadersPtr(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&len,nullptr)||status!=200)return false;
    char part[4096];
    while(body.size()<=32768){
        DWORD n=0;if(!WinHttpReadDataPtr(req.h,part,sizeof part,&n))return false;
        if(!n)return true;
        body.append(part,n);
    }
    return false;
}
inline bool download(Table& t){
    std::string body;return fetch(false,body)&&parse(std::move(body),t);
}
inline bool download(World& t){
    std::string body;return fetch(true,body)&&parseWorld(std::move(body),t);
}
static HWND target=nullptr;
inline wstring baseCurrency(){
    wchar_t code[8]{};DWORD bytes=sizeof code;
    if(RegGetValueW(HKEY_CURRENT_USER,key,L"BaseCurrency",RRF_RT_REG_SZ,nullptr,code,&bytes)!=ERROR_SUCCESS)
        GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT,LOCALE_SINTLSYMBOL,code,8);
    CharLowerBuffW(code,DWORD(wcslen(code)));auto known=codeOf(code);
    return known.empty()?L"USD":known;
}
// Only accept a stand-alone price, not general search terms or unit expressions.
inline wstring price(wstring text){
    if(text.empty()||text.size()>64||text.find_first_of(L"0123456789")==text.npos)return {};
    CharLowerBuffW(text.data(),DWORD(text.size()));
    auto amount=trim(text);auto code=sourceCurrency(amount);
    if(code.empty()||amount.empty()||amount.find_first_not_of(L"0123456789.,+-")!=amount.npos)return {};
    auto value=evaluate(wstring(amount));if(!value.valid)return {};
    return value.copy+L" "+code;
}
template<class T> struct Feed {
    T cache{};
    bool loaded=false,busy=false;
    ULONGLONG retry=0;
    static constexpr bool world=std::is_same_v<T,World>;
    static constexpr auto name=world?L"WorldExchangeRates":L"ExchangeRates";
    static bool update(){
        T t{};
        bool success=false;
        try{
            success=download(t)&&RegSetKeyValueW(HKEY_CURRENT_USER,key,name,REG_BINARY,&t,sizeof t)==ERROR_SUCCESS;
        }catch(...){}
        return success;
    }
    static DWORD WINAPI refresh(void* window){
        PostMessageW(static_cast<HWND>(window),ready,update(),world);
        return 0;
    }
    void finished(bool success){
        loaded=false;busy=false;retry=GetTickCount64()+(success?0:60000);
    }
    // Capture calls this on its progress worker; Search schedules refreshes.
    void prepare(){
        ensure();
        if(!target&&now()-cache.fetched>=24ULL*3600*10000000&&GetTickCount64()>=retry){
            finished(update());ensure();
        }
    }
    void ensure(){
        if(!loaded){
            DWORD size=sizeof cache;
            if(RegGetValueW(HKEY_CURRENT_USER,key,name,RRF_RT_REG_BINARY,nullptr,&cache,&size)!=ERROR_SUCCESS||
                size!=sizeof cache||!cache.valid())cache={};
            loaded=true;
        }
        if(now()-cache.fetched>=24ULL*3600*10000000&&!busy&&GetTickCount64()>=retry&&target){
            busy=QueueUserWorkItem(refresh,target,WT_EXECUTEDEFAULT)!=FALSE;
            if(!busy)retry=GetTickCount64()+60000;
        }
    }
};
static Feed<Table> european;
static Feed<World> global;
inline void finished(bool success,bool world){
    if(world)global.finished(success);else european.finished(success);
}
inline Answer convert(double n,const wstring& from,const wstring& to){
    if(from==to)return result(n,L" "+to);
    double a,b;wstring detail;
    if(ecb(from)&&ecb(to)){
        european.ensure();
        const auto& t=european.cache;
        if(!t.fetched)return hint(european.busy?L"Getting exchange rates…":L"Rates unavailable offline");
        a=t.lookup(from);b=t.lookup(to);detail=L"ECB  "+wstring(t.date,t.date+10);
    }else{
        global.ensure();
        const auto& t=global.cache;
        if(!t.fetched)return hint(global.busy?L"Getting exchange rates…":L"Rates unavailable offline");
        auto src=t.find(from),dst=t.find(to);
        if(!src||!dst)return hint(L"Currency unavailable");
        a=src->value;b=dst->value;
        // Cross rates can have different as-of dates. Show the older quote.
        auto date=from==L"EUR"?dst->date:to==L"EUR"||memcmp(src->date,dst->date,10)<=0?src->date:dst->date;
        detail=L"Frankfurter  "+wstring(date,date+10);
    }
    if(!a||!b)return hint(L"Currency unavailable");
    double v=n*(b/a);
    if(!std::isfinite(v))return hint(L"Outside numeric range");
    if(std::abs(v)>=.01&&std::abs(v)<1e12)v=std::round(v*100)/100;
    return result(v,L" "+to,detail);
}
}
