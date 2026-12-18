#pragma once
#include <filesystem>
#include <vector>
#include <shlobj.h>
namespace AppPaths {
inline constexpr wchar_t key[]=L"Software\\Oryn";
inline constexpr wchar_t notes[]=L"Software\\Oryn\\Notes";
inline constexpr wchar_t legacy[]=L"Software\\Orbit";
// Never delete legacy user data or replace new preferences. Runs before the first
// tray starts, not on each window creation. An interrupted copy can be retried.
static bool mergeValues(HKEY src,HKEY dest){
    DWORD chars=0,bytes=0;
    if(RegQueryInfoKeyW(src,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,&chars,&bytes,nullptr,nullptr))return false;
    std::vector<wchar_t> name(chars+1);
    std::vector<BYTE> data(bytes+1);
    for(DWORD i=0;;++i){
        DWORD len=chars+1,n=bytes,type;
        auto status=RegEnumValueW(src,i,name.data(),&len,nullptr,&type,data.data(),&n);
        if(status==ERROR_NO_MORE_ITEMS)return true;
        if(status)return false;
        if(!_wcsicmp(name.data(),L"ProfileVersion"))continue;
        status=RegQueryValueExW(dest,name.data(),nullptr,nullptr,nullptr,nullptr);
        if(status==ERROR_SUCCESS)continue;
        if(status!=ERROR_FILE_NOT_FOUND||RegSetValueExW(dest,name.data(),0,type,data.data(),n))return false;
    }
}
static bool migrate(const std::filesystem::path& base){
    DWORD version=0,n=4;
    if(!RegGetValueW(HKEY_CURRENT_USER,key,L"ProfileVersion",RRF_RT_REG_DWORD,nullptr,&version,&n)&&version>=1)return true;
    HKEY dest=nullptr,src=nullptr;
    if(RegCreateKeyExW(HKEY_CURRENT_USER,key,0,nullptr,0,KEY_READ|KEY_WRITE,nullptr,&dest,nullptr))return false;
    bool ok=true;
    auto status=RegOpenKeyExW(HKEY_CURRENT_USER,legacy,0,KEY_READ,&src);
    if(!status){
        ok=mergeValues(src,dest);
        HKEY from=nullptr,to=nullptr;
        auto statusNotes=RegOpenKeyExW(src,L"Notes",0,KEY_READ,&from);
        if(!statusNotes){
            if(RegCreateKeyExW(dest,L"Notes",0,nullptr,0,KEY_READ|KEY_WRITE,nullptr,&to,nullptr))ok=false;
            else{ok=ok&&mergeValues(from,to);RegCloseKey(to);}
            RegCloseKey(from);
        }else if(statusNotes!=ERROR_FILE_NOT_FOUND)ok=false;
        RegCloseKey(src);
    }else if(status!=ERROR_FILE_NOT_FOUND&&status!=ERROR_PATH_NOT_FOUND)ok=false;
    namespace fs=std::filesystem;
    {
        std::error_code ec;
        auto old=fs::path(base)/L"Orbit",dir=fs::path(base)/L"Oryn";
        for(auto name:{L"signature.dat",L"favourites.dat",L"shelf.txt"}){
            if(!fs::exists(old/name,ec)){if(ec)ok=false;continue;}
            fs::create_directories(dir,ec);
            if(ec){ok=false;continue;}
            fs::copy_file(old/name,dir/name,fs::copy_options::skip_existing,ec);
            if(ec)ok=false;
        }
    }
    version=1;
    if(ok)ok=!RegSetValueExW(dest,L"ProfileVersion",0,REG_DWORD,(BYTE*)&version,4);
    RegCloseKey(dest);return ok;
}
static bool migrate(){
    wchar_t base[MAX_PATH]{};
    return SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,base))&&migrate(base);
}
}
