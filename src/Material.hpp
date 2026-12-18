#pragma once
#include "AppPaths.hpp"
#include "Protocol.hpp"
struct Appearance {
    enum Style {Smoke,Liquid,Frost,Acrylic,Solid};
    int style=Smoke,transparency=33;
    bool adaptive=true,follow=false,reduced=false;
    int hue=0;
    DWORD custom=0x91d5ff;
    bool highlight=false;
    static constexpr unsigned colors[2][8]={
        {0x91d5ff,0xb8afff,0xfca6d7,0xffa28f,0xffcf76,0x9be69a,0x6ce4cf,0xe3e5eb},
        {0x00579e,0x5f40af,0x9a2066,0xab3926,0x835000,0x23632b,0x00665b,0x414650}
    };
    unsigned accent(bool light)const{return hue==8?custom:colors[light][hue];}
    static constexpr LPCWSTR key=AppPaths::key;
    DWORD encode()const{return style|(transparency<<8)|(adaptive<<16)|(follow<<17)|(reduced<<18)|(hue<<19)|(highlight<<23);}
    static Appearance decode(DWORD d){
        if((d&255)>Solid||((d>>8)&255)>100||((d>>19)&15)>8||(d>>24))return {};
        return {int(d&255),int((d>>8)&255),bool(d&65536),bool(d&131072),bool(d&262144),int((d>>19)&15),0x91d5ff,bool(d&(1u<<23))};
    }
    static Appearance read(){
        DWORD d,size=sizeof d;
        Appearance a=RegGetValueW(HKEY_CURRENT_USER,key,L"Appearance",RRF_RT_REG_DWORD,nullptr,&d,&size)==0?decode(d):Appearance{};
        DWORD rgb;size=sizeof rgb;
        if(RegGetValueW(HKEY_CURRENT_USER,key,L"CustomAccent",RRF_RT_REG_DWORD,nullptr,&rgb,&size)==0&&rgb<=0xffffff)a.custom=rgb;
        return a;
    }
    bool store()const{
        if(hue==8&&RegSetKeyValueW(HKEY_CURRENT_USER,key,L"CustomAccent",REG_DWORD,&custom,sizeof custom)!=0)return false;
        DWORD d=encode();return RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Appearance",REG_DWORD,&d,sizeof d)==0;
    }
};

