#pragma once
namespace Home {
struct Tool{LPCWSTR op,title,icon;};
constexpr Tool catalog[]={
    {L"Universal",L"Convert",L"Universal"},{L"Capture",L"Capture",L"Capture"},
    {L"Annotate",L"Annotate",L"Annotate"},{L"Shelf",L"Shelf",L"Shelf"},
    {L"Clipboard",L"Clipboard",L"Clipboard"},{L"Colour",L"Pick colour",L"Colour"},
    {L"Translate",L"Translate",L"Translate"},{L"Tools",L"Tools",L"Tools"},
    {L"Compress",L"Compress",L"Compress"},{L"PreviewFile",L"Quick Look",L"Preview"},
    {L"ReadScreen",L"Copy text",L"OCR"},{L"Pick:Rename",L"Rename",L"Rename"},
    {L"ReadQR",L"Scan QR",L"Scan"},{L"MakeQR",L"Create QR",L"Scan"},
    {L"Smart",L"Smart paste",L"Smart"},{L"Clean",L"Clean link",L"Shield"},
    {L"Present",L"Present",L"Annotate"},{L"Magnify",L"Magnifier",L"Reveal"},
    {L"Spotlight",L"Spotlight",L"Focus"},{L"Laser",L"Laser",L"Annotate"},
    {L"Board",L"Whiteboard",L"Annotate"},{L"FadeInk",L"Fading ink",L"Annotate"},
    {L"Ruler",L"Ruler",L"Ruler"},{L"Pick:Crop",L"Crop",L"Crop"},
    {L"Plain",L"Plain text",L"Plain"},{L"Count",L"Word count",L"Count"},
    {L"Timer",L"Timer",L"Focus"},{L"Awake",L"Stay awake",L"Awake"},
    {L"Browse",L"Browse",L"Browse"},{L"QuickRecord",L"Record",L"Capture"},
    {L"Appearance",L"Appearance",L"Colour"},{L"Packs",L"Languages",L"Tools"},
    {L"Music",L"Music",L"Music"},{L"Pick:Cutout",L"Cutout",L"Cutout"},
    {L"Pick:Sign",L"Sign",L"Sign"},{L"Signature",L"Signature",L"Sign"},
    {L"Notes",L"Notes",L"Notes"},{L"Mixer",L"Audio mixer",L"Mixer"},
    {L"Peek",L"Peek",L"Peek"},{L"Keys",L"Shortcuts",L"Keys"},
    {L"SmartCapture",L"Smart Capture",L"SmartCapture"},{L"Storage",L"Storage",L"Storage"},
    {L"Workflows",L"Workflows",L"Tools"},{L"QuickActions",L"Quick actions",L"Universal"},
    {L"TextTools",L"Text tools",L"Clipboard"},{L"QuickGif",L"Quick GIF",L"Capture"}
};
using Layout=std::array<BYTE,8>;
constexpr Layout defaults={36,1,2,3,4,32,6,7};
static Layout current=defaults;
static bool valid(Layout a){
    for(int i=0;i<8;i++)if(a[i]>=_countof(catalog)||std::find(a.begin(),a.begin()+i,a[i])!=a.begin()+i)return false;
    return true;
}
static void load(){
    Layout a;DWORD size=sizeof(a);
    if(!RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"HomeRingV1",RRF_RT_REG_BINARY,nullptr,a.data(),&size)&&size==sizeof(a)&&valid(a))current=a;
}
static bool save(Layout a){
    if(!valid(a)||RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"HomeRingV1",REG_BINARY,a.data(),sizeof(a)))return false;
    current=a;return true;
}
static void assign(Layout& a,int slot,BYTE tool){
    auto match=std::find(a.begin(),a.end(),tool);
    if(match!=a.end())std::swap(a[slot],*match);
    else a[slot]=tool;
}
static const wchar_t* icon(const wstring& op){
    for(auto& t:catalog)if(op==t.op)return t.icon;
    return op.c_str();
}
}
