#pragma once
#include <set>
#include <sstream>
namespace OrbitLinks {
using Str=std::wstring;
static Str lower(Str s){
    for(auto& c:s)if(c>=L'A'&&c<=L'Z')c+=32;
    return s;
}
static Str baseURL(const Str& url){return url.substr(0,url.find_first_of(L"?#"));}
static Str queryKey(const Str& field){
    // Decode only for matching. Retained fields stay byte-for-byte intact.
    Str key;
    auto hex=[](wchar_t c)->int{
        if(c>='0'&&c<='9')return c-'0';
        if(c>='a'&&c<='f')return c-'a'+10;
        if(c>='A'&&c<='F')return c-'A'+10;
        return -1;
    };
    for(size_t i=0;i<field.size()&&field[i]!='=';i++){
        if(field[i]=='%'&&i+2<field.size()){
            int a=hex(field[i+1]),b=hex(field[i+2]);
            if(a>=0&&b>=0){key+=wchar_t(a*16+b);i+=2;continue;}
        }
        key+=field[i];
    }
    return lower(key);
}
static Str cleanURL(const Str& url){
    auto hash=url.find(L'#'),q=url.find(L'?');
    if(q==Str::npos||q>hash)return url;
    Str out=url.substr(0,q);bool first=true;
    static const std::set<Str> trackers={
        L"fbclid",L"gclid",L"dclid",L"msclkid",L"yclid",L"twclid",L"ttclid",L"gbraid",L"wbraid",
        L"gad_source",L"gad_campaignid",L"gclsrc",L"srsltid",L"epik",L"li_fat_id",L"rdt_cid",L"irclickid",
        L"igshid",L"igsh",L"mibextid",L"mc_cid",L"mc_eid",L"mkt_tok",L"_hsenc",L"_hsmi",L"hsctatracking",
        L"vero_id",L"vero_conv",L"oly_anon_id",L"oly_enc_id",L"rb_clickid",L"wickedid",L"sc_cid",
        L"_ga",L"_gl",L"_gid",L"_ke",L"__s",L"__hstc",L"__hssc",L"__hsfp",L"ref_src",L"ref_url",
        L"share_id",L"share_app_id",L"share_link_id",L"share_token_id",L"trackingid",L"tracking_id"
    };
    static const std::set<Str> signatures={L"x-amz-signature",L"x-goog-signature",L"signature",L"sig",L"oauth_signature"};
    auto scheme=out.find(L"://");
    auto begin=scheme==Str::npos?0:scheme+3;
    auto host=lower(out.substr(begin,out.find(L'/',begin)-begin));
    host.erase(0,host.rfind(L'@')+1);
    host=host.substr(0,host.find(L':'));
    if(!host.empty()&&host.back()==L'.')host.pop_back();
    auto domain=[&](const Str& site){
        return host==site||(host.size()>site.size()&&host.compare(host.size()-site.size()-1,site.size()+1,L"."+site)==0);
    };
    const bool spotify=domain(L"spotify.com")||domain(L"spotify.link");
    const bool stripShareId=spotify||domain(L"youtu.be")||domain(L"youtube.com");
    const bool twitter=domain(L"x.com")||domain(L"twitter.com");
    const bool reddit=domain(L"reddit.com")||domain(L"redd.it");
    const bool tiktok=domain(L"tiktok.com");
    const bool linkedin=domain(L"linkedin.com");
    std::wistringstream fields(url.substr(q+1,hash==Str::npos?Str::npos:hash-q-1));
    for(Str field;std::getline(fields,field,L'&');){
        auto key=queryKey(field);
        if(signatures.count(key))return url;
        bool tracking=trackers.count(key)!=0;
        for(auto prefix:{L"utm_",L"mtm_",L"pk_campaign",L"pk_kwd",L"pk_source",L"pk_medium",L"pk_content",L"hsa_",L"vero_",L"ga_",L"matomo_",L"piwik_"})
            if(key.rfind(prefix,0)==0){tracking=true;break;}
        if(key==L"si"){
            auto val=field.substr(field.find('=')+1);
            // Unknown hosts: only treat long opaque share IDs as trackers.
            tracking=stripShareId||(val.size()>=16&&val.find_first_not_of(L"0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-")==Str::npos);
        }
        if(field.empty()||tracking||(spotify&&key==L"dlsi")||
           (twitter&&(key==L"s"||key==L"t"||key==L"ref_src"))||
           (reddit&&(key==L"share_id"||key==L"share_source"||key==L"share_medium"))||
           (tiktok&&(key==L"_r"||key==L"_t"||key==L"is_from_webapp"||key==L"sender_device"))||
           (linkedin&&(key==L"trk"||key==L"trkinfo"||key==L"lipi")))continue;
        out+=(first?L"?":L"&")+field;first=false;
    }
    if(hash!=Str::npos)out+=url.substr(hash);
    return out;
}
static bool valid(const Str& url){
    if(url.empty()||url.size()>8192)return false;
    for(auto ch:url)if(ch<=32||ch==127||ch=='"'||ch=='\\'||iswspace(ch))return false;
    auto start=lower(url.substr(0,8));
    size_t pos=start==L"https://"?8:start.rfind(L"http://",0)==0?7:0;
    if(!pos)return false;
    auto host=url.substr(pos,url.find_first_of(L"/?#",pos)-pos);
    return !host.empty()&&host.find_first_of(L"@%")==Str::npos&&host.front()!=L':';
}
}
