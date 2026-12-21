#pragma once
#include "Protocol.hpp"
namespace Keys {
constexpr DWORD disabled=1u<<24;
constexpr DWORD chord(UINT vk,UINT mods=MOD_ALT|MOD_CONTROL){return vk|(mods<<8);}
struct Entry {int id;LPCWSTR title;DWORD initial,value=0;bool active=false;};
static Entry list[]={
    {Protocol::Ring,L"Kitski ring",chord(VK_SPACE)},{Protocol::Peek,L"Peek  (hold)",chord('Q',MOD_ALT)|disabled},
    {Protocol::Mixer,L"Audio mixer",chord('M')|disabled},{Protocol::Capture,L"Capture",chord('X')},
    {Protocol::LiveInk,L"Live Ink",chord('A')},{Protocol::Shelf,L"File shelf",chord('S')},{Protocol::Look,L"Quick Look",chord('Q')},
    {Protocol::Translate,L"Translate",chord('T')},{Protocol::Smart,L"Smart Paste",chord('V')},{Protocol::Compress,L"Compress",chord('J')},
    {Protocol::StopRecording,L"Stop recording",chord('R')},{Protocol::PinPeek,L"Pin Peek",chord('O')|disabled}
};
constexpr DWORD freshValue(const Entry& e){
    return e.id==Protocol::Ring?e.initial:e.initial|disabled;
}
static Entry& get(int id){for(auto& e:list)if(e.id==id)return e;return list[0];}
static std::wstring name(int id){return L"Shortcut"+std::to_wstring(id);}
static DWORD read(const Entry& e){
    DWORD value=0,size=4;
    if(RegGetValueW(HKEY_CURRENT_USER,Appearance::key,name(e.id).c_str(),RRF_RT_REG_DWORD,nullptr,&value,&size)||
        (value&~(disabled|0xfff))||!(value&255))return e.initial;
    return value;
}
static bool bind(HWND h,int id,DWORD value){
    return RegisterHotKey(h,id,MOD_NOREPEAT|((value>>8)&15),value&255)!=FALSE;
}
static std::wstring label(DWORD value){
    std::wstring s;
    if(value&(MOD_CONTROL<<8))s+=L"Ctrl+";
    if(value&(MOD_ALT<<8))s+=L"Alt+";
    if(value&(MOD_SHIFT<<8))s+=L"Shift+";
    if(value&(MOD_WIN<<8))s+=L"Win+";
    UINT vk=value&255;
    if(vk==VK_SPACE)return s+L"Space";
    if((vk>='A'&&vk<='Z')||(vk>='0'&&vk<='9'))return s+wchar_t(vk);
    wchar_t str[64]{};
    if(GetKeyNameTextW(MapVirtualKeyW(vk,MAPVK_VK_TO_VSC_EX)<<16,str,64))return s+str;
    return s+std::to_wstring(vk);
}
static std::wstring hint(int id){auto& e=get(id);return e.active?label(e.value):L"";}
}
