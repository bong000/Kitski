#pragma once
namespace Home {
struct Tool{LPCWSTR op,title,icon,keywords;};
constexpr Tool catalog[]={
    {L"Universal",L"Convert",L"Universal",L"format change file type png jpg webp audio video"},
    {L"Capture",L"Capture",L"Capture",L"take screenshot snip screen grab region picture"},
    {L"Annotate",L"Annotate",L"Annotate",L"pen draw write highlight screen"},
    {L"Shelf",L"Shelf",L"Shelf",L"save files later drag drop links"},
    {L"Clipboard",L"Clipboard",L"Clipboard",L"copy paste history clips"},
    {L"Colour",L"Pick colour",L"Colour",L"color picker hex sample pixel"},
    {L"Translate",L"Translate",L"Translate",L"translation language foreign english"},
    {L"Tools",L"Tools",L"Tools",L"submenu secondary ring"},
    {L"Compress",L"Compress",L"Compress",L"make video smaller shrink reduce file size images compress optimize"},
    {L"PreviewFile",L"Quick Look",L"Preview",L"view preview open files"},
    {L"ReadScreen",L"Copy text",L"OCR",L"read screen text ocr extract words image"},
    {L"Pick:Rename",L"Rename",L"Rename",L"rename files batch multiple"},
    {L"ReadQR",L"Scan QR",L"Scan",L"scan qr code"},
    {L"MakeQR",L"Create QR",L"Scan",L"generate qr code"},
    {L"Smart",L"Smart paste",L"Smart",L"paste format clipboard transform"},
    {L"Clean",L"Clean link",L"Shield",L"remove tracking urls"},
    {L"Present",L"Present",L"Annotate",L"presentation mode slides"},
    {L"Magnify",L"Magnifier",L"Reveal",L"zoom screen magnify"},
    {L"Spotlight",L"Spotlight",L"Focus",L"highlight cursor dim"},
    {L"Laser",L"Laser",L"Annotate",L"pointer red"},
    {L"Board",L"Whiteboard",L"Annotate",L"draw blank screen"},
    {L"FadeInk",L"Fading ink",L"Annotate",L"disappearing pen"},
    {L"Ruler",L"Ruler",L"Ruler",L"measure pixels dimensions"},
    {L"Pick:Crop",L"Crop",L"Crop",L"trim picture crop video"},
    {L"Plain",L"Plain text",L"Plain",L"paste without formatting"},
    {L"Count",L"Word count",L"Count",L"count words characters"},
    {L"Timer",L"Timer",L"Focus",L"countdown minutes"},
    {L"Awake",L"Stay awake",L"Awake",L"prevent computer sleep"},
    {L"Browse",L"Browse",L"Browse",L"open choose files"},
    {L"QuickRecord",L"Record",L"Capture",L"record screen video recording"},
    {L"Appearance",L"Appearance",L"Colour",L"theme colors transparency"},
    {L"Packs",L"Languages",L"Tools",L"models language packs components"},
    {L"Music",L"Music",L"Music",L"song player media volume"},
    {L"Pick:Cutout",L"Cutout",L"Cutout",L"remove background photo transparent isolate person image cutout"},
    {L"Pick:Sign",L"Sign",L"Sign",L"sign document pdf"},
    {L"Signature",L"Signature",L"Sign",L"draw save signature"},
    {L"Notes",L"Notes",L"Notes",L"take write note memo"},
    {L"Mixer",L"Audio mixer",L"Mixer",L"adjust volume sound apps"},
    {L"Peek",L"Peek",L"Peek",L"see through window transparent"},
    {L"Keys",L"Shortcuts",L"Keys",L"keyboard shortcuts remap hotkeys"},
    {L"SmartCapture",L"Smart Capture",L"SmartCapture",L"recognize read screen ocr capture"},
    {L"Storage",L"Storage",L"Storage",L"disk space large files usage drive"},
    {L"Workflows",L"Workflows",L"Tools",L"automate custom commands shortcuts"},
    {L"QuickActions",L"Quick actions",L"Universal",L"batch file actions"},
    {L"TextTools",L"Text tools",L"Clipboard",L"change case clean format clipboard"},
    {L"QuickGif",L"Quick GIF",L"Capture",L"record screen gif"},
    {L"Alarm",L"Alarm",L"Bell",L"wake up reminder"},
    {L"Settings",L"Settings",L"Settings",L"preferences options configuration"},
    {L"Swatches",L"Colour palette",L"Colour",L"extract colors colours picture image"},
    {L"FindDuplicates",L"Find duplicates",L"Files",L"duplicate files copies"},
    {L"DiffText",L"Compare text",L"Compare",L"compare text files differences"},
    {L"PackFiles",L"Create ZIP",L"Files",L"archive zip folder files"},
    {L"WebRecipe",L"Prepare for web",L"Resize",L"prepare images website"},
    {L"TableCapture",L"Copy table",L"OCR",L"extract table spreadsheet excel"},
    {L"Download",L"Download video",L"Video",L"download media url"},
    {L"Pick:Pages",L"Edit PDF",L"Pages",L"reorder merge split rotate pages pdf"},
    {L"Pick:ImageEditor",L"Edit image",L"ImageEditor",L"resize rotate flip photo image"},
    {L"Pick:VideoEditor",L"Edit video",L"VideoEditor",L"trim clip crop video speed"}
};
using Layout=std::array<BYTE,8>;
constexpr Layout defaults={36,1,2,3,4,32,6,7};
constexpr Layout toolDefaults={14,41,0,26,5,8,23,34};
static Layout current=defaults,tools=toolDefaults;
static bool allowed(BYTE id,const Layout& main){
    return id<_countof(catalog)&&id!=7&&std::find(main.begin(),main.end(),id)==main.end();
}
// Keep the user's preferred slots intact when a main-ring shortcut temporarily
// hides one. Fill only those collisions, preserving the other seven positions.
static Layout resolve(Layout preferred,const Layout& main){
    for(auto& id:preferred)if(!allowed(id,main)){
        auto free=[&](BYTE k){return allowed(k,main)&&std::find(preferred.begin(),preferred.end(),k)==preferred.end();};
        auto it=std::find_if(toolDefaults.begin(),toolDefaults.end(),free);
        if(it!=toolDefaults.end())id=*it;
        else for(BYTE k=0;k<_countof(catalog);k++)if(free(k)){id=k;break;}
    }
    return preferred;
}
static bool valid(Layout a){
    for(int i=0;i<8;i++)if(a[i]>=_countof(catalog)||std::find(a.begin(),a.begin()+i,a[i])!=a.begin()+i)return false;
    return true;
}
static void load(){
    Layout a;DWORD size=sizeof(a);
    if(!RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"HomeRingV1",RRF_RT_REG_BINARY,nullptr,a.data(),&size)&&size==sizeof(a)&&valid(a))current=a;
    size=sizeof(a);
    if(!RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"ToolsRingV1",RRF_RT_REG_BINARY,nullptr,a.data(),&size)&&size==sizeof(a)&&valid(a))tools=a;
}
static bool save(Layout a,bool secondary=false){
    if(!valid(a)||RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,secondary?L"ToolsRingV1":L"HomeRingV1",REG_BINARY,a.data(),sizeof(a)))return false;
    (secondary?tools:current)=a;return true;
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
