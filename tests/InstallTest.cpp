// Run the actual install transactions, without touching the interactive profile.
#define ORYN_INSTALL_FIXTURE
#define WinMain SetupEntry
#include "Setup.cpp"
#undef WinMain
#include <iostream>
static void exercise(){
    setup=true;dest=folder(CSIDL_LOCAL_APPDATA)/L"Programs"/L"Oryn";
    auto link=folder(CSIDL_PROGRAMS)/L"Oryn.lnk";
    require(!fs::exists(dest)&&!fs::exists(link),L"Expected a fresh profile.");
    fs::create_directories(link.parent_path());
    Setup first;first.init();
    for(auto chord:first.keys)require(chord&Keys::disabled,L"Unexpected opt-in.");
    first.keys[0]^=Keys::disabled;first.start=true;first.apply();
    require(startup()&&fs::exists(link)&&fs::exists(manifest()),L"First install failed.");
    for(auto path:{L"README.md",L"assets/Oryn.svg",L"docs/setup.md",L"docs/convert.md"})
        require(fs::is_regular_file(dest/path),L"Offline documentation missing.");
    auto exe=dest/L"Oryn.exe";auto size=fs::file_size(exe);
    require(size>100000,L"Missing binary.");
    writeText(exe,L"old build");
    Setup upgrade;upgrade.init();require(upgrade.keys[0]==first.keys[0],L"Lost shortcut.");
    upgrade.start=false;upgrade.apply();
    require(!startup()&&fs::file_size(exe)==size,L"Upgrade failed.");
    self=dest/L"Oryn.Packs.exe";setup=false;removing=true;uninstall();
    require(!fs::exists(dest)&&!fs::exists(link),L"Incomplete removal.");
    require(Keys::read(Keys::list[0])==first.keys[0],L"Uninstall lost preferences.");
}
int main(){
    OleInitialize(nullptr);int status=1;
    try{
        Temp t;testProfile=t.root;
        auto name=L"Software\\OrynInstallFixture-"+t.root.filename().wstring();
        HKEY key=nullptr;
        require(!RegCreateKeyExW(HKEY_CURRENT_USER,name.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&key,nullptr),L"Fixture key");
        require(!RegOverridePredefKey(HKEY_CURRENT_USER,key),L"Registry isolation");
        try{exercise();status=0;}catch(const Str& why){std::wcerr<<why<<std::endl;}
        catch(const std::exception& e){std::cerr<<e.what()<<std::endl;}
        RegOverridePredefKey(HKEY_CURRENT_USER,nullptr);RegCloseKey(key);RegDeleteTreeW(HKEY_CURRENT_USER,name.c_str());
    }catch(...){}
    if(!status)std::cout<<"Fresh install, shortcut opt-in, upgrade, uninstall and preserved preferences OK\n";
    OleUninitialize();return status;
}
