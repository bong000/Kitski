#pragma once
#include <filesystem>
namespace Components {
inline constexpr auto video=L"Install Video downloads in Settings > Languages and components > General.";
inline constexpr auto media=L"Install FFmpeg media tools in Settings > Languages and components > General.";
inline constexpr auto speech=L"Install Offline transcription in Settings > Languages and components > General.";
inline bool offer(const std::wstring& message){
    auto opt=message==video?L"--offer-video":message==media?L"--offer-media":message==speech?L"--offer-speech":nullptr;
    if(!opt)return false;
    wchar_t path[32768];auto n=GetModuleFileNameW(nullptr,path,32768);
    if(!n||n>=32768)return false;
    auto exe=std::filesystem::path(path).parent_path()/L"Oryn.Packs.exe";
    return (INT_PTR)ShellExecuteW(nullptr,L"open",exe.c_str(),opt,nullptr,SW_SHOWNORMAL)>32;
}
}
