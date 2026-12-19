#pragma once
#include "AppPaths.hpp"
// Shared between the tray settings and the short-lived conversion helper.
namespace OfficeEngine {
enum Preference {Automatic,Microsoft,Libre};
inline Preference preference(){
#ifdef ORYN_ENABLE_TESTS
    if(GetEnvironmentVariableW(L"ORYN_TEST_LIBRE",nullptr,0))return Libre;
#endif
    DWORD value=0,n=sizeof value;
    return !RegGetValueW(HKEY_CURRENT_USER,AppPaths::key,L"OfficeEngine",RRF_RT_REG_DWORD,nullptr,&value,&n)&&value<=Libre?Preference(value):Automatic;
}
inline bool save(DWORD value){
    return RegSetKeyValueW(HKEY_CURRENT_USER,AppPaths::key,L"OfficeEngine",REG_DWORD,&value,sizeof value)==0;
}
inline std::filesystem::path libre(){
    namespace fs=std::filesystem;
    auto valid=[](const fs::path& p){
        std::error_code ec;
        return p.is_absolute()&&fs::is_regular_file(p,ec);
    };
#ifdef ORYN_ENABLE_TESTS
    wchar_t test[2048]{};
    if(GetEnvironmentVariableW(L"ORYN_TEST_SOFFICE",test,2048)&&valid(test))return test;
#endif
    for(DWORD view:{RRF_SUBKEY_WOW6464KEY,RRF_SUBKEY_WOW6432KEY}){
        wchar_t buf[2048]{};DWORD n=sizeof buf;
        if(!RegGetValueW(HKEY_LOCAL_MACHINE,L"SOFTWARE\\LibreOffice\\UNO\\InstallPath",nullptr,RRF_RT_REG_SZ|view,nullptr,buf,&n)){
            auto path=fs::path(buf)/L"soffice.com";if(valid(path))return path;
        }
    }
    for(int dir:{CSIDL_PROGRAM_FILES,CSIDL_PROGRAM_FILESX86}){
        wchar_t buf[MAX_PATH]{};
        if(SUCCEEDED(SHGetFolderPathW(nullptr,dir,nullptr,0,buf))){
            auto path=fs::path(buf)/L"LibreOffice/program/soffice.com";if(valid(path))return path;
        }
    }
    return {};
}
inline void download(){
    ShellExecuteW(nullptr,L"open",L"https://www.libreoffice.org/download/download-libreoffice/",nullptr,nullptr,SW_SHOWNORMAL);
}
}
