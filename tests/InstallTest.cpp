// Run the actual install transactions, without touching the interactive profile.
#define ORYN_INSTALL_FIXTURE
#define WinMain SetupEntry
#include "Setup.cpp"
#undef WinMain
#include <iostream>
static void exercise(){
    setup=true;dest=folder(CSIDL_LOCAL_APPDATA)/L"Programs"/L"Oryn";
    require(localEntry(dest,L"docs/manual.md")&&!localEntry(dest,L"../other")&&
        !localEntry(dest,L"dir/../file")&&!localEntry(dest,L"file:stream")&&
        !localEntry(dest,L"C:/other")&&!localEntry(dest,L"bad. /file"),L"Installation path checks");
    auto link=folder(CSIDL_PROGRAMS)/L"Oryn.lnk";
    require(!fs::exists(dest)&&!fs::exists(link),L"Expected a fresh profile.");
    fs::create_directories(link.parent_path());
    auto bin=testProfile/L"mock-bin";fs::create_directories(bin);
    writeText(bin/L"yt-dlp.exe",L"fixture");writeText(bin/L"ffmpeg.exe",L"fixture");
    auto local=findTool(bin,L"ffmpeg");
    require(!mediaPair(local),L"Missing ffprobe");
    writeText(bin/L"ffprobe.exe",L"fixture");
    require(mediaPair(local)&&findTool(bin,L"yt-dlp")==bin/L"yt-dlp.exe",L"Media discovery");
    Setup first;first.init();
    require(first.keys[0]==Keys::chord(VK_SPACE),L"Ring shortcut should default to Ctrl+Alt+Space.");
    for(size_t i=1;i<_countof(first.keys);i++)require(first.keys[i]&Keys::disabled,L"Unexpected opt-in.");
    first.W=464;first.H=528;
    Bitmap image(first.W,first.H,PixelFormat32bppPARGB);
    Graphics graphics(&image);
    auto render=[&]{first.hits.clear();first.draw(graphics);};
    render();
    require(first.hit(232,398)==24&&first.hit(232,452)==26,L"Welcome actions");
    first.click(24);render();
    require(first.extras&&!first.working&&first.hit(410,380)==190,L"Standard setup tools");
    first.message(WM_KEYDOWN,VK_ESCAPE,0);render();
    require(!first.extras&&!first.customizing,L"Back to welcome");
    first.message(WM_KEYDOWN,VK_TAB,0);
    first.message(WM_KEYDOWN,VK_TAB,0);
    first.message(WM_KEYDOWN,VK_RETURN,0);
    render();
    require(first.customizing&&first.hit(35,38)==27,L"Customize navigation");
    first.click(first.hit(392,104));render();
    require(first.page==3&&first.hit(180,160)==200,L"Shortcut controls");
    first.click(200);first.click(24);render();
    require(first.extras&&catalog.at(videoPack).files.front().path==L"yt-dlp.exe"&&
        catalog.at(mediaPack).files.front().path==L"ffmpeg.zip"&&catalog.at(speechPack).files.front().path==L"whisper.zip",L"Media options");
    first.detected[0]=true;first.detected[2]=false;render();
    require(first.hit(410,135)<0&&first.hit(410,215)==100+mediaPack,L"Detected tool");
    first.click(100+mediaPack);require(first.selected[mediaPack],L"Media selection");first.click(100+mediaPack);
    first.suggest(mediaPack);require(first.offer==mediaPack&&first.selected[mediaPack]&&!first.working,L"Download requires confirmation");
    first.offer=-1;first.selected[mediaPack]=false;
    for(size_t i=14;i<first.selected.size();++i)require(!first.selected[i],L"Unexpected media pack opt-in");
    auto startRow=std::find_if(first.hits.begin(),first.hits.end(),[](const auto& item){return item.second==190;});
    require(startRow!=first.hits.end(),L"Missing launch at sign-in switch");
    first.click(first.hit(410,startRow->first.Y+startRow->first.Height/2));
    first.message(WM_KEYDOWN,VK_ESCAPE,0);render();
    require(!first.extras&&first.customizing&&first.start&&(first.keys[0]&Keys::disabled),L"Lost custom settings");
    first.apply();
    first.done=true;render();
    require(first.hit(232,430)==24&&first.hits.size()==1,L"Open Oryn action");
    require(startup()&&fs::exists(link)&&fs::exists(manifest()),L"First install failed.");
    for(auto path:{L"LICENSE",L"README.md",L"assets/Oryn.svg",L"docs/setup.md",L"docs/convert.md"})
        require(fs::is_regular_file(dest/path),L"Offline documentation missing.");
    auto exe=dest/L"Oryn.exe";auto size=fs::file_size(exe);
    require(size>100000,L"Missing binary.");
    writeText(exe,L"old build");
    Setup upgrade;upgrade.init();require(upgrade.keys[0]==first.keys[0],L"Lost shortcut.");
    upgrade.start=false;upgrade.apply();
    require(!startup()&&fs::file_size(exe)==size,L"Upgrade failed.");
    self=dest/L"Oryn.Packs.exe";setup=false;removing=true;uninstall();
    require(!fs::exists(dest)&&!fs::exists(link),L"Incomplete removal.");
    setup=true;removing=false;
    require(unattended("--uninstall --silent")==ERROR_INVALID_PARAMETER,L"Unexpected uninstall");
    require(unattended("--silent")==0&&fs::exists(link)&&fs::exists(exe)&&!startup(),L"Silent install");
    auto value=[](LPCWSTR name){
        wchar_t buf[2048]{};DWORD n=sizeof buf;
        require(!RegGetValueW(HKEY_CURRENT_USER,unKey,name,RRF_RT_REG_SZ,nullptr,buf,&n),L"Missing uninstall metadata");
        return Str(buf);
    };
    require(value(L"Publisher")==L"bong000"&&value(L"DisplayVersion")==OrynVersion::version(OrynVersion::current)&&
        value(L"QuietUninstallString")==quoted(self)+L" --uninstall --silent",L"Wrong uninstall metadata");
    writeText(exe,L"old");
    require(!unattended("--silent")&&fs::file_size(exe)==size,L"Silent upgrade");
    setup=false;
    require(unattended("--silent")==ERROR_INVALID_PARAMETER,L"Unexpected pack install");
    require(!unattended("--uninstall --silent")&&!fs::exists(link)&&!fs::exists(dest),L"Silent removal");
    require(Keys::read(Keys::list[0])==first.keys[0],L"Uninstall lost preferences.");
}
int main(){
    OleInitialize(nullptr);int status=1;
    GdiplusStartupInput gd;ULONG_PTR token;
    if(GdiplusStartup(&token,&gd,nullptr)!=Ok)return 1;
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
    if(!status)std::cout<<"Fresh install, ring default and opt-out, upgrade, uninstall and preserved preferences OK\n";
    GdiplusShutdown(token);OleUninitialize();return status;
}
