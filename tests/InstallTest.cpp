// Run the actual install transactions, without touching the interactive profile.
#define ORYN_INSTALL_FIXTURE
#define WinMain SetupEntry
#include "Setup.cpp"
#undef WinMain
#include <iostream>
static void exercise(){
    ToolTypography typeEngine;
    setup=true;dest=folder(CSIDL_LOCAL_APPDATA)/L"Programs"/L"Oryn";
    require(localEntry(dest,L"docs/manual.md")&&!localEntry(dest,L"../other")&&
        !localEntry(dest,L"dir/../file")&&!localEntry(dest,L"file:stream")&&
        !localEntry(dest,L"C:/other")&&!localEntry(dest,L"bad. /file"),L"Installation path checks");
    auto link=folder(CSIDL_PROGRAMS)/L"Kitski.lnk";
    require(!fs::exists(dest)&&!fs::exists(link),L"Expected a fresh profile.");
    fs::create_directories(link.parent_path());
    auto bin=testProfile/L"mock-bin";fs::create_directories(bin);
    writeText(bin/L"yt-dlp.exe",L"fixture");writeText(bin/L"ffmpeg.exe",L"fixture");
    auto local=findTool(bin,L"ffmpeg");
    require(!mediaPair(local),L"Missing ffprobe");
    writeText(bin/L"ffprobe.exe",L"fixture");
    require(mediaPair(local)&&findTool(bin,L"yt-dlp")==bin/L"yt-dlp.exe",L"Media discovery");
    Setup detected;detected.everythingRunning=detected.everythingFound=true;detected.readSearch();
    require(detected.choice==Setup::Everything,L"Reuse a running Everything index");
    detected.everythingRunning=false;detected.readSearch();
    require(detected.choice==Setup::Index,L"Inactive Everything should remain optional");
    Setup first;first.init();
    require(first.keys[0]==Keys::chord(VK_SPACE),L"Ring shortcut should default to Ctrl+Alt+Space.");
    for(size_t i=1;i<_countof(first.keys);i++)require(first.keys[i]&Keys::disabled,L"Unexpected opt-in.");
    first.W=464;first.H=528;
    Bitmap image(first.W,first.H,PixelFormat32bppPARGB);
    Graphics graphics(&image);
    auto render=[&]{first.hits.clear();first.draw(graphics);};
    {
        auto shot=canvas(first.W,first.H);Graphics g(shot.get());
        g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);first.entrance=1;first.draw(g);
        savePic(shot,L"checks/KitskiWelcome.png");
    }
    detected.W=first.W;detected.H=first.H;detected.searchStep=true;
    detected.everythingRunning=true;detected.readSearch();
    detected.draw(graphics);
    require(detected.hit(120,205)==301,L"Everything choice missing");
    detected.click(302);
    require(detected.choice==Setup::Personal,L"Cannot override Everything");
    render();
    require(first.hit(232,398)==24&&first.hit(232,452)==26,L"Welcome actions");
    first.click(24);render();
    require(first.extras&&!first.working&&first.hit(410,405)==190,L"Standard setup tools");
    require(first.hit(410,325)==100+gpuPack&&!first.selected[gpuPack],L"GPU download must be optional");
    first.click(first.hit(410,325));
    require(first.selected[gpuPack]&&!first.selected[speechPack],L"Independent GPU selection");
    first.click(100+gpuPack);
    auto options=canvas(first.W,first.H);
    {Graphics g(options.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);first.draw(g);}
    savePic(options,L"checks/SetupTools.png");
    first.click(24);render();
    require(first.searchStep&&!first.working&&first.choice==Setup::Index&&
        first.hit(120,132)==300&&first.hit(120,226)==302&&first.hit(120,320)==303,L"Search choices");
    first.click(302);render();
    require(first.choice==Setup::Personal,L"Personal folder opt-out");
    first.click(300);render();
    require(first.choice==Setup::Index&&first.hit(390,490)==24,L"Index selection");
    first.message(WM_KEYDOWN,VK_ESCAPE,0);render();
    require(first.extras&&!first.searchStep,L"Back to tools");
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
    first.click(24);render();first.click(24);render();
    require(first.searchStep&&first.choice==Setup::Index,L"Custom setup lost search choice");
    graphics.Clear(bg);graphics.SetSmoothingMode(SmoothingModeAntiAlias);render();
    auto preview=canvas(first.W,first.H);
    {Graphics g(preview.get());g.DrawImage(&image,0,0);}
    savePic(preview,L"checks/SetupSearch.png");
    first.apply();
    first.done=true;render();
    require(first.hit(232,430)==24&&first.hits.size()==1,L"Open Kitski action");
    require(startup()&&fs::exists(link)&&fs::exists(manifest()),L"First install failed.");
    for(auto file:{L"cutout12.onnx",L"cutout-detail.onnx",L"cutout-select.onnx"})
        require(fs::is_regular_file(dest/L"ocr"/file),L"Missing Cutout model");
    require(!fs::exists(dest/L"ocr/u2netp.onnx"),L"Old model bundled");
    require(fs::is_regular_file(dest/L"ocr/onnxruntime.dll")&&!fs::exists(dest/L"accel"),L"Expected one shared runtime and no optional GPU payload");
    const auto& gpu=catalog.at(gpuPack);
    const auto& archive=gpu.files.front();
    bool havePack=fs::is_regular_file(archive.path);
    if(havePack){
        Temp work(dest);auto stage=work.root/L"new";fs::create_directory(stage);
        getAsset(archive,stage,fs::current_path());
        require(listing(stage).size()==2,L"Unexpected GPU files");
        commit(stage,work.root/L"backup",{});
        require(installed(gpu),L"GPU pack installation");
    }
    for(auto path:{L"LICENSE",L"README.md",L"assets/Oryn.svg",L"docs/setup.md",L"docs/convert.md"})
        require(fs::is_regular_file(dest/path),L"Offline documentation missing.");
    auto exe=dest/L"Oryn.exe";auto size=fs::file_size(exe);
    require(size>100000,L"Missing binary.");
    writeText(exe,L"old build");
    {
        Temp work(dest);
        auto stage=work.root/L"new";fs::create_directory(stage);
        writeText(stage/L"Oryn.exe",L"replacement");
        SetupJournal journal;journal.watch(runKey,L"Oryn");
        bool failed=false;
        try{
            commit(stage,work.root/L"backup",{},[&]{
                registry(runKey,L"Oryn",L"broken");
                throw Str(L"Fixture failure");
            },&journal,&work);
        }catch(const Str&){failed=true;}
        require(failed&&startup()&&readText(exe)==L"old build",L"Failed upgrade rollback");
    }
    fs::copy_file(L"vendor/ocr/u2netp.onnx",dest/L"ocr/u2netp.onnx");
    fs::create_directories(dest/L"accel");
    writeText(dest/L"accel/onnxruntime.dll",L"old runtime");
    writeText(manifest(),readText(manifest())+L"accel/onnxruntime.dll\n");
    auto legacy=link.parent_path()/L"Oryn.lnk";
    auto other=testProfile/L"Other program";
    fs::create_directories(other);
    writeText(other/L"Oryn.exe",L"unrelated");
    shortcut(other);fs::rename(link,legacy);
    retireOldShortcut();
    require(fs::exists(legacy),L"Unrelated shortcut removed");
    fs::remove(legacy);
    shortcut(dest);fs::rename(link,legacy);
    Setup upgrade;upgrade.init();require(upgrade.keys[0]==first.keys[0],L"Lost shortcut.");
    require(upgrade.choice==Setup::Index,L"Index preference not saved");
    upgrade.disabled=9;upgrade.choice=Setup::Off;
    upgrade.start=false;upgrade.apply();
    require(fs::exists(link)&&!fs::exists(legacy),L"Start menu migration");
    require(!fs::exists(dest/L"accel/onnxruntime.dll"),L"Duplicate runtime after upgrade");
    if(havePack){
        require(installed(gpu),L"GPU pack lost on upgrade");
        setup=false;
        Setup manager;manager.init();manager.selected[gpuPack]=false;manager.apply();
        require(!fs::exists(dest/L"accel")&&fs::exists(dest/L"ocr/onnxruntime.dll"),L"GPU removal left files or changed the core runtime");
        setup=true;
    }
    require(!fs::exists(dest/L"ocr/u2netp.onnx"),L"Legacy segmenter retained after upgrade");
    upgrade.readSearch();
    require(upgrade.choice==Setup::Off&&upgrade.disabled==11&&upgrade.source==Setup::Index,L"File search opt-out");
    upgrade.choice=Setup::Everything;upgrade.saveSearch();upgrade.readSearch();
    require(upgrade.disabled==9&&upgrade.choice==Setup::Everything,L"Provider selection");
    require(!startup()&&fs::file_size(exe)==size,L"Upgrade failed.");
    self=dest/L"Oryn.Packs.exe";setup=false;removing=true;uninstall();
    require(!fs::exists(dest)&&!fs::exists(link),L"Incomplete removal.");
    setup=true;removing=false;
    require(unattended("--uninstall --silent")==ERROR_INVALID_PARAMETER,L"Unexpected uninstall");
    require(unattended("--silent")==0&&fs::exists(link)&&fs::exists(exe)&&!startup(),L"Silent install");
    upgrade.readSearch();
    require(upgrade.choice==Setup::Everything&&upgrade.disabled==9,L"Silent upgrade lost search preferences");
    auto value=[](LPCWSTR name){
        wchar_t buf[2048]{};DWORD n=sizeof buf;
        require(!RegGetValueW(HKEY_CURRENT_USER,unKey,name,RRF_RT_REG_SZ,nullptr,buf,&n),L"Missing uninstall metadata");
        return Str(buf);
    };
    require(value(L"DisplayName")==L"Kitski"&&value(L"Publisher")==L"bong000"&&value(L"DisplayVersion")==OrynVersion::version(OrynVersion::current)&&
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
