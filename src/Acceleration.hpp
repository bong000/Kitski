#pragma once
#include "AppPaths.hpp"

// Only helper processes create a GPU device.
namespace Acceleration {
enum Mode : DWORD { Automatic, Cpu, PreferGpu };
inline Mode mode(){
    DWORD value=0,n=sizeof value;
    if(RegGetValueW(HKEY_CURRENT_USER,AppPaths::key,L"Acceleration",RRF_RT_REG_DWORD,nullptr,&value,&n)||value>PreferGpu)
        return Automatic;
    return Mode(value);
}
inline bool save(DWORD value){
    return value<=PreferGpu&&!RegSetKeyValueW(HKEY_CURRENT_USER,AppPaths::key,L"Acceleration",REG_DWORD,&value,sizeof value);
}
inline bool available(const std::filesystem::path& dir,const wchar_t* file){
    DWORD attr=GetFileAttributesW((dir/L"accel"/file).c_str());
    return attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_DIRECTORY);
}
inline bool use(Mode setting,bool large){
    return setting==PreferGpu||(setting==Automatic&&large);
}
inline bool systemLibrary(const wchar_t* name){
    wchar_t system[MAX_PATH];
    auto n=GetSystemDirectoryW(system,MAX_PATH);
    return n&&n<MAX_PATH&&GetFileAttributesW((std::filesystem::path(system)/name).c_str())!=INVALID_FILE_ATTRIBUTES;
}
inline bool visionAvailable(){
    static const bool found=systemLibrary(L"DirectML.dll");
    return found;
}
inline bool speech(const std::filesystem::path& home,uint64_t pcmBytes){
    return use(mode(),pcmBytes>=30*32000)&&available(home,L"whisper-vulkan.exe")&&systemLibrary(L"vulkan-1.dll");
}
}
