#pragma once
#include <ctime>
#include <sstream>
#include "FileActivity.hpp"

namespace LocalSearch {
struct Intent {
    enum Type {Any,Video,Image,Audio,Pdf,Sheet,Slides,DocumentFile,Archive};
    Type type=Any,exclude=Any;
    bool active=false,downloads=false,screen=false,recording=false,edited=false,large=false,obs=false,just=false;
    DWORD begin=0,end=0,event=0,now=0;
    wchar_t drive=0;
    unsigned long long minimum=0,maximum=~0ull;
    static bool in(const std::wstring& s,const wchar_t* set){
        return !s.empty()&&s.find(L' ')==s.npos&&std::wstring_view(set).find(L" "+s+L" ")!=std::wstring_view::npos;
    }
    static Type category(const std::wstring& s){
        if(in(s,L" video videos movie movies recordings recording clips clip "))return Video;
        if(in(s,L" photo photos images image pictures picture screenshot screenshots "))return Image;
        if(in(s,L" audio songs music song "))return Audio;
        if(in(s,L" pdf pdfs "))return Pdf;
        if(in(s,L" excel spreadsheet spreadsheets sheet sheets "))return Sheet;
        if(in(s,L" slides powerpoint presentation presentations "))return Slides;
        if(in(s,L" word documents document docs "))return DocumentFile;
        if(in(s,L" archives archive zip "))return Archive;
        return Any;
    }
    static Type format(std::wstring_view ext){
        if(ext==L"pdf")return Pdf;
        auto is=[&](std::wstring_view list){
            if(ext.empty()||ext.size()>6)return false;
            size_t at=0;
            while(at<list.size()){
                auto i=list.find(' ',at);
                if(list.substr(at,i-at)==ext)return true;
                if(i==list.npos)break;
                at=i+1;
            }
            return false;
        };
        if(is(L"mp4 mkv mov avi webm m4v mpg mpeg wmv ts flv mts"))return Video;
        if(is(L"png jpg jpeg gif bmp tif tiff webp avif heic heif svg raw dng"))return Image;
        if(is(L"mp3 wav flac aac opus m4a ogg wma aiff"))return Audio;
        if(is(L"csv xls xlsx xlsm ods tsv"))return Sheet;
        if(is(L"ppt pptx pptm odp"))return Slides;
        if(is(L"doc docx docm odt rtf txt md"))return DocumentFile;
        if(is(L"zip 7z rar gz tar"))return Archive;
        return Any;
    }
    static DWORD midnight(tm d,int days=0){
        d.tm_mday+=days;d.tm_hour=d.tm_min=d.tm_sec=0;d.tm_isdst=-1;
        auto t=mktime(&d);return t<0?0:DWORD(t);
    }
    void parse(std::wstring& text,time_t instant=time(nullptr)){
        now=DWORD(instant);
        auto colon=text.find(':');
        if(colon!=text.npos&&text.substr(0,colon).find(' ')==text.npos){
            type=category(text.substr(0,colon));
            if(type==Any)return;
            active=true;text.erase(0,colon+1);
            text.erase(0,text.find_first_not_of(L" "));
            return; // Prefixes are literal: pdf:May and image:today are filenames.
        }
        std::wistringstream words(text);
        std::vector<std::wstring> v;
        for(std::wstring w;words>>w;){
            if(w.back()=='?'||w.back()==',')w.pop_back();
            if(!w.empty())v.push_back(w);
        }
        if(v.empty())return;
        tm today{};localtime_s(&today,&instant);
        std::wstring rest;
        bool noun=false,signal=false,negate=false,last=false;
        const wchar_t* weekdays[]={L"sunday",L"monday",L"tuesday",L"wednesday",L"thursday",L"friday",L"saturday"};
        const wchar_t* months[]={L"january",L"february",L"march",L"april",L"may",L"june",L"july",L"august",L"september",L"october",L"november",L"december"};
        for(size_t i=0;i<v.size();i++){
            const auto& w=v[i];std::wstring prev=i?v[i-1]:L"",next=i+1<v.size()?v[i+1]:L"";
            if(in(w,L" except excluding without ")){negate=true;continue;}
            auto t=category(w);
            if(t!=Any){
                if(negate){exclude=t;negate=false;signal=true;continue;}
                if(type!=Any&&type!=t){rest+=w+L" ";continue;}
                type=t;noun=true;
                if(w==L"screenshot"||w==L"screenshots"){screen=true;event=FileActivity::Screen;}
                if(w==L"recording"||w==L"recordings"){recording=true;event=FileActivity::Recorded;}
                continue;
            }
            if(w==L"file"||w==L"files"){noun=true;continue;}
            if(in(w,L" downloaded downloads download ")){downloads=noun=true;signal=w!=L"download"||signal;continue;}
            if(in(w,L" recorded obs ")){recording=noun=signal=true;obs|=w==L"obs";type=Video;event=FileActivity::Recorded;continue;}
            if(in(w,L" opened compressed converted ")){
                event=w==L"opened"?FileActivity::Opened:w==L"compressed"?FileActivity::Compressed:FileActivity::Converted;
                noun=signal=true;continue;
            }
            if(in(w,L" edited modified changed ")){edited=signal=true;continue;}
            if(in(w,L" just earlier recently recent latest newest last took made saved ")){signal=true;last=w==L"last";just|=w==L"just";continue;}
            if(in(w,L" big biggest large largest ")){large=signal=true;continue;}
            if((w.size()==1||(w.size()==2&&w[1]==':'))&&w[0]>=L'a'&&w[0]<=L'z'&&(in(prev,L" drive on in from ")||next==L"drive")){
                drive=w[0]-32;signal=true;continue;
            }
            if(w==L"today"||w==L"yesterday"||w==L"week"||w==L"month"){
                if(w==L"week"){
                    auto day=-((today.tm_wday+6)%7)-(last?7:0);
                    begin=midnight(today,day);end=midnight(today,day+7);
                }else if(w==L"month"){
                    auto d=today;d.tm_mday=1;if(last)--d.tm_mon;
                    begin=midnight(d);++d.tm_mon;end=midnight(d);
                }else{int d=w==L"today"?0:-1;begin=midnight(today,d);end=midnight(today,d+1);}
                signal=true;continue;
            }
            bool date=false;
            for(int j=0;j<7;j++)if(w==weekdays[j]){
                int ago=(today.tm_wday-j+7)%7;if(!ago&&last)ago=7;
                begin=midnight(today,-ago);end=midnight(today,1-ago);date=signal=true;
            }
            for(int j=0;j<12;j++)if(w==months[j]){
                auto d=today;d.tm_mday=1;d.tm_mon=j;
                if(j>today.tm_mon||(last&&j==today.tm_mon))--d.tm_year;
                if(next.size()==4&&next.find_first_not_of(L"0123456789")==next.npos&&next>=L"1970"&&next<=L"2099"){
                    d.tm_year=_wtoi(next.c_str())-1900;++i;
                }
                begin=midnight(d);++d.tm_mon;end=midnight(d);date=signal=true;
            }
            if(date)continue;
            if(w[0]>='0'&&w[0]<='9'){
                wchar_t* tail=nullptr;double n=wcstod(w.c_str(),&tail);
                std::wstring unit=*tail?tail:next;
                double factor=unit==L"kb"?1e3:unit==L"mb"?1e6:unit==L"gb"?1e9:unit==L"tb"?1e12:0;
                if(factor&&n>=0&&n*factor<1e18){
                    if(!*tail)++i;
                    auto bytes=static_cast<unsigned long long>(n*factor);
                    if(in(prev,L" under below ")||(i>=(*tail?2u:3u)&&in(v[i-(*tail?2:3)],L" smaller less ")))maximum=bytes;
                    else minimum=bytes;
                    signal=true;continue;
                }
            }
            if(in(w,L" my a an the that this thing i on in from of with using oryn took made saved me show find all drive this larger bigger than smaller less over above under below named called "))continue;
            rest+=w+L" ";
        }
        if(!noun||!signal||v.size()<2)return;
        if(text==L"recent files"||text==L"recently opened files")event=FileActivity::Opened;
        active=true;
        if(!rest.empty())rest.pop_back();
        text=std::move(rest);
    }
    bool matchesTime(DWORD created,DWORD modified,unsigned long long size)const{
        auto time=edited?modified:downloads||recording||screen?created:std::max(created,modified);
        return (!begin||time>=begin)&&(!end||time<end)&&(!minimum||size>minimum)&&size<maximum;
    }
    bool matchesType(const std::wstring& name)const{
        auto dot=name.rfind('.');
        auto actual=dot==name.npos?Any:format(std::wstring_view(name).substr(dot+1));
        return (type==Any||type==actual)&&(exclude==Any||exclude!=actual);
    }
    bool historyOnly()const{return event==FileActivity::Compressed||event==FileActivity::Converted||event==FileActivity::Opened;}
};
}
