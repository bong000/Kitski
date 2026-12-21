#pragma once
#include <windows.h>
#include <wincrypt.h>
#include <string>
#include <ctime>
#include <vector>
#include <algorithm>

// Small, opt-in activity list shared by the tray and the tools process.
namespace FileActivity {
enum Event:DWORD {Opened=1,Recorded,Screen,Compressed,Converted};
constexpr wchar_t key[]=L"Software\\Oryn";
struct Item {DWORD event,when;wchar_t path[512];};
static bool enabled(){
    DWORD v=0,n=sizeof v;
    return !RegGetValueW(HKEY_CURRENT_USER,key,L"RememberFiles",RRF_RT_REG_DWORD,nullptr,&v,&n)&&v==1;
}
static std::vector<Item> load(){
    if(!enabled())return {};
    DWORD n=0;
    if(RegGetValueW(HKEY_CURRENT_USER,key,L"FileActivity",RRF_RT_REG_BINARY,nullptr,nullptr,&n)||!n||n>65536)return {};
    std::vector<BYTE> buf(n);
    if(RegGetValueW(HKEY_CURRENT_USER,key,L"FileActivity",RRF_RT_REG_BINARY,nullptr,buf.data(),&n))return {};
    DATA_BLOB data{n,buf.data()},plain{};
    if(!CryptUnprotectData(&data,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain))return {};
    std::vector<Item> items;
    if(plain.cbData%sizeof(Item)==0&&plain.cbData<=32*sizeof(Item)){
        items.resize(plain.cbData/sizeof(Item));
        if(!items.empty())memcpy(items.data(),plain.pbData,plain.cbData);
        for(auto& i:items)i.path[511]=0;
    }
    LocalFree(plain.pbData);return items;
}
struct UpdateLock {
    HANDLE handle=CreateMutexW(nullptr,FALSE,L"Local\\Oryn.FileActivity.Update");
    bool held=false;
    explicit UpdateLock(DWORD timeout){
        if(!handle)return;
        auto rc=WaitForSingleObject(handle,timeout);
        held=rc==WAIT_OBJECT_0||rc==WAIT_ABANDONED;
    }
    ~UpdateLock(){if(held)ReleaseMutex(handle);if(handle)CloseHandle(handle);}
};
static bool set(bool on){
    UpdateLock lock(250);
    if(!lock.held)return false;
    DWORD v=on;
    if(RegSetKeyValueW(HKEY_CURRENT_USER,key,L"RememberFiles",REG_DWORD,&v,sizeof v))return false;
    if(!on){
        auto result=RegDeleteKeyValueW(HKEY_CURRENT_USER,key,L"FileActivity");
        if(result&&result!=ERROR_FILE_NOT_FOUND)return false;
    }
    return true;
}
static void remember(Event event,const std::wstring& path){
#if defined(ORYN_ENABLE_TESTS) && !defined(ORYN_ISOLATED_FILE_HISTORY)
    return;
#endif
    if(!enabled()||path.size()<4||path.size()>=512||path[1]!=':'||path[2]!='\\')return;
    UpdateLock lock(75);
    if(!lock.held||!enabled())return;
    auto list=load();
    list.erase(std::remove_if(list.begin(),list.end(),[&](const Item& i){return i.event==event&&!_wcsicmp(i.path,path.c_str());}),list.end());
    Item item{event,DWORD(time(nullptr)),{}};wcscpy(item.path,path.c_str());
    list.insert(list.begin(),item);if(list.size()>32)list.resize(32);
    DATA_BLOB data{DWORD(list.size()*sizeof(Item)),(BYTE*)list.data()},sealed{};
    if(CryptProtectData(&data,L"Kitski recent files",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&sealed)){
        if(enabled())RegSetKeyValueW(HKEY_CURRENT_USER,key,L"FileActivity",REG_BINARY,sealed.pbData,sealed.cbData);
        LocalFree(sealed.pbData);
    }
}
}
