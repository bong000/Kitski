#include "Studio.hpp"
#include "OrynVersion.hpp"
#include "Glacier.hpp"
#include "ShortcutConfig.hpp"
#include <shobjidl.h>
#include <tlhelp32.h>
static atomic<bool> cancelled{false};
static void checkpoint(){if(cancelled)throw Str(L"Cancelled");}
#include "Hash.hpp"
struct Asset{Str path,url,hash;uint64_t bytes;};
struct Pack{Str title;vector<Asset> files;};
#include "Catalog.hpp"
#include "ToolLookup.hpp"
static constexpr int videoPack=14,speechPack=15,mediaPack=16,gpuPack=17;
static Str packName(int i){
    if(i==videoPack)return L"Video downloads (yt-dlp)";
    if(i==mediaPack)return L"FFmpeg and ffprobe";
    if(catalog[i].title==L"Devanagari")return L"Hindi, Marathi, Nepali (Devanagari)";
    return catalog[i].title;
}
static Str purpose(int i){
    if(i==gpuPack)return L"Requires offline transcription and a Vulkan GPU.";
    if(i==videoPack)return L"Save videos from browser links.";
    if(i==mediaPack)return L"Record your screen, convert video and extract audio.";
    return L"Turn voice notes into text on this PC.";
}
static uint64_t packBytes(int i){
    uint64_t bytes=0;for(auto& f:catalog[i].files)bytes+=f.bytes;return bytes;
}
static Path dest,self;
static bool setup=false,removing=false;
static const wchar_t *runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
 *unKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\OrynDesktop";
#ifdef ORYN_INSTALL_FIXTURE
static Path testProfile;
#endif
static Path folder(int id){
#ifdef ORYN_INSTALL_FIXTURE
    if(!testProfile.empty())return testProfile/(id==CSIDL_PROGRAMS?L"Start":L"Local");
#endif
    wchar_t p[MAX_PATH];require(SUCCEEDED(SHGetFolderPathW(nullptr,id,nullptr,0,p)),L"User folder unavailable.");return p;
}
#include "Process.hpp"
static Str quoted(Path p){return Child::quote(p.wstring());}
static void command(Str exe,Str args,function<void()> tick={}){
    wchar_t sys[MAX_PATH];auto len=GetSystemDirectoryW(sys,MAX_PATH);
    require(len&&len<MAX_PATH,L"Cannot locate Windows tools.");auto path=Path(sys)/exe;
    Str cmd=quoted(path)+L" "+args;STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};
    require(CreateProcessW(path.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,sys,&si,&pi),L"Windows tool unavailable: "+exe);
    CloseHandle(pi.hThread);
    while(WaitForSingleObject(pi.hProcess,100)==WAIT_TIMEOUT){
        if(tick)tick();
        if(cancelled){TerminateProcess(pi.hProcess,2);WaitForSingleObject(pi.hProcess,2000);break;}
    }
    DWORD code=1;GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hProcess);checkpoint();
    require(!code,exe==L"curl.exe"?L"Download failed. Check your connection and retry.":L"Could not extract the package.");
}
static void registry(const wchar_t* key,const wchar_t* name,Str value){
    require(RegSetKeyValueW(HKEY_CURRENT_USER,key,name,REG_SZ,value.c_str(),DWORD((value.size()+1)*2))==ERROR_SUCCESS,L"Could not save Windows settings.");
}
static void shortcut(Path root){
    ComPtr<IShellLinkW> link;ComPtr<IPersistFile> file;
    require(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))&&SUCCEEDED(link.As(&file)),L"Cannot create shortcut.");
    link->SetPath((root/L"Oryn.exe").c_str());link->SetWorkingDirectory(root.c_str());
    require(SUCCEEDED(file->Save((folder(CSIDL_PROGRAMS)/L"Kitski.lnk").c_str(),TRUE)),L"Cannot save shortcut.");
}
// Keep the original install identity for upgrades and pinned shortcuts.
static void retireOldShortcut(){
    auto old=folder(CSIDL_PROGRAMS)/L"Oryn.lnk";
    ComPtr<IShellLinkW> link;ComPtr<IPersistFile> file;
    wchar_t target[MAX_PATH]={};
    error_code ec;
    if(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))&&
       SUCCEEDED(link.As(&file))&&SUCCEEDED(file->Load(old.c_str(),STGM_READ))&&
       link->GetPath(target,MAX_PATH,nullptr,0)==S_OK&&Path(target).is_absolute()&&
       !_wcsicmp(Path(target).root_name().c_str(),dest.root_name().c_str())&&
       // Shell links can expand a short profile path to its long spelling.
       fs::equivalent(target,dest/L"Oryn.exe",ec)){
        file.Reset();link.Reset();DeleteFileW(old.c_str());
    }
}
static bool startup(){
    wchar_t val[2048]={};DWORD size=sizeof val;
    return RegGetValueW(HKEY_CURRENT_USER,runKey,L"Oryn",RRF_RT_REG_SZ,nullptr,val,&size)==ERROR_SUCCESS&&Str(val)==quoted(dest/L"Oryn.exe")+L" --quiet";
}
static const vector<Path> speechFiles={
    L"whisper-cli.exe",L"whisper.dll",L"ggml.dll",L"ggml-base.dll",
    L"ggml-cpu-alderlake.dll",L"ggml-cpu-cannonlake.dll",L"ggml-cpu-cascadelake.dll",
    L"ggml-cpu-haswell.dll",L"ggml-cpu-icelake.dll",L"ggml-cpu-sandybridge.dll",
    L"ggml-cpu-skylakex.dll",L"ggml-cpu-sse42.dll",L"ggml-cpu-x64.dll"
};
static vector<Path> filesOf(const Pack& p){
    if(p.files.front().path==L"Oryn-GPU-x64.zip")return {L"accel/whisper-vulkan.exe",L"accel/Whisper-LICENSE.txt"};
    if(p.files.front().path==L"whisper.zip"){
        vector<Path> files={L"speech/base.bin"};
        for(auto& file:speechFiles)files.push_back(Path(L"speech")/file);
        return files;
    }
    if(p.files.front().path==L"ffmpeg.zip")return {L"ffmpeg.exe",L"ffprobe.exe",L"licenses/ffmpeg.txt"};
    vector<Path> result;for(auto& f:p.files)result.emplace_back(f.path);return result;
}
static bool installed(const Pack& p){
    for(auto f:filesOf(p))if(!fs::is_regular_file(dest/f))return false;
    return true;
}
static void unpack(Path stage,Path zip){
    auto r=FindResourceW(nullptr,MAKEINTRESOURCEW(301),RT_RCDATA);
    auto bytes=SizeofResource(nullptr,r);auto ptr=LockResource(LoadResource(nullptr,r));
    require(bytes&&ptr,L"Installer payload missing.");
    ofstream f(zip,ios::binary);f.write((char*)ptr,bytes);f.close();require(bool(f),L"Cannot write setup files.");
    command(L"tar.exe",L"-xf "+quoted(zip)+L" -C "+quoted(stage));
    require(fs::is_regular_file(stage/L"Oryn.exe")&&fs::is_regular_file(stage/L"Oryn.Packs.exe"),L"Setup is incomplete.");
}
static void getAsset(const Asset& f,Path stage,Path cache={},function<void(uint64_t)> reportBytes={}){
    Path output=stage/f.path;fs::create_directories(output.parent_path());
    auto local=cache/f.path;
    if(!cache.empty()&&fs::exists(local))fs::copy_file(local,output);
    else command(L"curl.exe",L"-q -fsSL --proto =https --proto-redir =https --connect-timeout 20 --max-time 900 --retry 2 -o "+quoted(output)+L" \""+f.url+L"\"",[&]{
        error_code ec;auto bytes=fs::file_size(output,ec);
        if(!ec&&reportBytes)reportBytes(min<uint64_t>(bytes,f.bytes));
    });
    require(fs::file_size(output)==f.bytes&&hashFile(output)==f.hash,L"Pack verification failed. Nothing installed.");
    if(f.path==L"Oryn-GPU-x64.zip"){
        auto dir=stage/L"accel";fs::create_directories(dir);
        command(L"tar.exe",L"-xf "+quoted(output)+L" -C "+quoted(dir)+L" whisper-vulkan.exe Whisper-LICENSE.txt");
        for(auto& path:filesOf(catalog[gpuPack]))require(fs::is_regular_file(stage/path),L"Incomplete GPU pack.");
        fs::remove(output);
    }
    if(f.path==L"whisper.zip"){
        auto dir=stage/L"speech";fs::create_directories(dir);
        Str args=L"-xf "+quoted(output)+L" -C "+quoted(dir)+L" --strip-components 1";
        for(auto& file:speechFiles)args+=L" Release/"+file.wstring();
        command(L"tar.exe",args);fs::remove(output);
    }
    if(f.path==L"ffmpeg.zip"){
        auto dir=stage/L"ffmpeg-9.1-essentials_build";
        command(L"tar.exe",L"-xf "+quoted(output)+L" -C "+quoted(stage)+L" ffmpeg-9.1-essentials_build/bin/ffmpeg.exe ffmpeg-9.1-essentials_build/bin/ffprobe.exe ffmpeg-9.1-essentials_build/LICENSE");
        fs::create_directories(stage/L"licenses");
        fs::rename(dir/L"bin/ffmpeg.exe",stage/L"ffmpeg.exe");fs::rename(dir/L"bin/ffprobe.exe",stage/L"ffprobe.exe");
        fs::rename(dir/L"LICENSE",stage/L"licenses/ffmpeg.txt");fs::remove(output);
        fs::remove(dir/L"bin");fs::remove(dir);
    }
}
// The manifest lives in a user-writable directory. Check every component,
// including existing junctions, before changing or removing installed files.
static bool localEntry(const Path& root,const Path& relative){
    if(relative.empty()||relative.has_root_path()||!relative.has_filename())return false;
    Path current=root;
    auto plain=[](const Path& path){
        DWORD attr=GetFileAttributesW(path.c_str());
        if(attr!=INVALID_FILE_ATTRIBUTES)return !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
        auto error=GetLastError();
        return error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND;
    };
    if(!plain(root))return false;
    for(auto& part:relative){
        auto& s=part.native();
        if(s.empty()||s.back()==L'.'||s.back()==L' '||s.find_first_of(L":*?\"<>|")!=Str::npos||
           any_of(s.begin(),s.end(),[](wchar_t c){return c<32;}))return false;
        current/=part;if(!plain(current))return false;
    }
    return true;
}
static void checkEntry(const Path& root,const Path& f){
    require(localEntry(root,f),L"Setup stopped because the installation contains an invalid path or linked folder.");
}
static vector<Path> listing(Path root){
    vector<Path> paths;
    for(auto& f:fs::recursive_directory_iterator(root)){
        auto rel=f.path().lexically_relative(root);checkEntry(root,rel);
        if(f.is_regular_file())paths.push_back(rel);
    }
    return paths;
}
struct SetupJournal {
    struct Value {Str key,name;DWORD type=0;vector<BYTE> data;bool existed=false;};
    vector<Value> entries;
    Path link,saved;
    bool hadLink=false;
    void watch(Str key,Str name){
        Value v{key,name};
        DWORD n=0;
        auto read=[&](BYTE* data){return RegGetValueW(HKEY_CURRENT_USER,key.c_str(),name.c_str(),
            RRF_RT_ANY|RRF_NOEXPAND,&v.type,data,&n);};
        auto status=read(nullptr);
        if(!status){
            require(n<=1048576,L"Unexpected Windows setting size.");
            v.data.resize(n+2);n+=2;
            require(!read(v.data.data()),L"Cannot back up Windows settings.");
            v.data.resize(n);v.existed=true;
        }else require(status==ERROR_FILE_NOT_FOUND||status==ERROR_PATH_NOT_FOUND,L"Cannot read Windows settings.");
        entries.push_back(move(v));
    }
    bool restore(){
        bool ok=true;
        for(auto& v:entries){
            auto rc=v.existed?RegSetKeyValueW(HKEY_CURRENT_USER,v.key.c_str(),v.name.c_str(),v.type,v.data.data(),DWORD(v.data.size())):
                RegDeleteKeyValueW(HKEY_CURRENT_USER,v.key.c_str(),v.name.c_str());
            if(rc&&(v.existed||(rc!=ERROR_FILE_NOT_FOUND&&rc!=ERROR_PATH_NOT_FOUND)))ok=false;
        }
        if(!link.empty()){
            error_code ec;
            if(hadLink)fs::copy_file(saved,link,fs::copy_options::overwrite_existing,ec);
            else fs::remove(link,ec);
            if(ec)ok=false;
        }
        return ok;
    }
};
static void commit(Path stage,Path backup,vector<Path> remove,function<void()> configure={},
                   SetupJournal* journal=nullptr,Temp* scratch=nullptr){
    auto put=listing(stage);vector<Path> old,added;
    for(auto& f:remove)checkEntry(dest,f);
    for(auto& f:put){checkEntry(stage,f);checkEntry(dest,f);}
    old.reserve(remove.size()+put.size());added.reserve(put.size());
    bool configuring=false;
    try{
        for(auto& f:put)remove.push_back(f);
        for(auto& f:remove){
            if(!fs::exists(dest/f))continue;
            require(fs::is_regular_file(dest/f),L"Unexpected folder: "+f.wstring());
            fs::create_directories((backup/f).parent_path());fs::rename(dest/f,backup/f);old.push_back(f);
        }
        for(auto& f:put){
            fs::create_directories((dest/f).parent_path());
            fs::rename(stage/f,dest/f);added.push_back(f);
        }
        if(configure){configuring=true;configure();}
    }catch(...){
        bool ok=true;
        error_code ec;
        for(auto& f:added){fs::remove(dest/f,ec);if(ec)ok=false;}
        for(auto& f:old){fs::rename(backup/f,dest/f,ec);if(ec)ok=false;}
        if(configuring&&journal&&!journal->restore())ok=false;
        if(!ok&&scratch){
            auto recovery=move(scratch->root);scratch->root.clear();
            throw Str(L"Setup could not restore every file or setting. Recovery folder: ")+recovery.wstring();
        }
        throw;
    }
}
static Path manifest(){return dest/(fs::exists(dest/L"oryn.files")?L"oryn.files":L"orbit.files");}
static bool runningInstalledCopy(){
    HANDLE list=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(list==INVALID_HANDLE_VALUE)return true;
    PROCESSENTRY32W e{sizeof e};
    bool active=false;
    if(Process32FirstW(list,&e))do{
        if(e.th32ProcessID==GetCurrentProcessId()||_wcsnicmp(e.szExeFile,L"Oryn.",5))continue;
        auto p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,e.th32ProcessID);
        if(!p)continue;
        wchar_t path[32768];DWORD n=32768;
        bool read=QueryFullProcessImageNameW(p,0,path,&n)!=0;CloseHandle(p);
        if(read&&!_wcsicmp(path,(dest/e.szExeFile).c_str())){active=true;break;}
    }while(Process32NextW(list,&e));
    CloseHandle(list);return active;
}
static void uninstall(){
    require(fs::exists(manifest())&&!_wcsicmp(dest.c_str(),(folder(CSIDL_LOCAL_APPDATA)/L"Programs"/L"Oryn").c_str()),L"Not an installed copy.");
    require(!runningInstalledCopy(),L"Quit Kitski from its tray menu first.");
    checkEntry(dest,manifest().filename());
    require(fs::file_size(manifest())<=1024*1024,L"Invalid installation manifest.");
    wistringstream input(readText(manifest()));vector<Path> files;
    for(Str s;getline(input,s);){
        if(!s.empty()&&s.back()==L'\r')s.pop_back();
        if(!s.empty()){checkEntry(dest,s);files.emplace_back(s);}
    }
    for(auto& p:catalog)if(installed(p))for(auto f:filesOf(p))files.push_back(f);
    for(auto& f:files)checkEntry(dest,f);
    auto temp=folder(CSIDL_LOCAL_APPDATA)/L"Temp";
    fs::create_directories(temp);
    GUID id;CoCreateGuid(&id);wchar_t name[48];StringFromGUID2(id,name,48);
    auto moved=temp/(Str(L"Oryn-remove-")+name+L".exe");
    // Keep the uninstaller in place until all other files have been
    // staged successfully. A sharing violation restores the previous layout.
    Temp scratch(dest.parent_path());
    fs::create_directory(scratch.root/L"empty");
    auto retire=files;
    retire.erase(remove_if(retire.begin(),retire.end(),[](const Path& f){
        return !_wcsicmp((dest/f).c_str(),self.c_str());
    }),retire.end());
    retire.push_back(manifest().filename());
    commit(scratch.root/L"empty",scratch.root/L"old",move(retire),[&]{fs::rename(self,moved);},nullptr,&scratch);
    if(!DeleteFileW(moved.c_str()))MoveFileExW(moved.c_str(),nullptr,MOVEFILE_DELAY_UNTIL_REBOOT);
    error_code ec;
    for(auto& f:files)for(Path dir=f.parent_path();!dir.empty();dir=dir.parent_path())
        if(localEntry(dest,dir)&&fs::is_directory(dest/dir,ec))fs::remove(dest/dir,ec);
    fs::remove(dest,ec);fs::remove(folder(CSIDL_PROGRAMS)/L"Kitski.lnk",ec);
    if(startup())RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,L"Oryn");
    RegDeleteKeyW(HKEY_CURRENT_USER,unKey);
    // The running uninstaller lives in the user's temporary directory until Windows cleans it up.

}
static void toggle(Graphics& g,int x,int y,bool on){
    roundBox(g,{x,y,32,18},9,on?tint:Color(255,75,78,86));SolidBrush dot(on?bg:ink);g.FillEllipse(&dot,x+(on?17:3),y+3,12,12);
}
struct Setup:View{
    Glacier::Mark logo;
    bool customizing=false,extras=false,searchStep=false;
    // SearchSource uses the same values as Settings. Off only changes the
    // file-search bit so the previous provider and app preferences survive.
    enum Source:DWORD {Index=0,Everything=1,Personal=2,Off=3};
    DWORD source=Index,choice=Index,disabled=0;
    bool everythingRunning=false,everythingFound=false;
    void readSearch(){
#ifndef ORYN_INSTALL_FIXTURE
        everythingRunning=FindWindowW(L"EVERYTHING_TASKBAR_NOTIFICATION",nullptr)!=nullptr;
        everythingFound=everythingRunning;
        for(auto hive:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE}){
            for(auto key:{L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Everything",
                          L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\Everything.exe"}){
                HKEY detectedKey=nullptr;
                if(RegOpenKeyExW(hive,key,0,KEY_QUERY_VALUE,&detectedKey)==ERROR_SUCCESS){
                    everythingFound=true;RegCloseKey(detectedKey);
                }
            }
        }
        for(int location:{CSIDL_PROGRAM_FILES,CSIDL_PROGRAM_FILESX86,CSIDL_LOCAL_APPDATA}){
            wchar_t path[MAX_PATH]{};
            if(SUCCEEDED(SHGetFolderPathW(nullptr,location,nullptr,0,path))){
                error_code ec;
                if(fs::is_regular_file(Path(path)/L"Everything"/L"Everything.exe",ec))everythingFound=true;
            }
        }
#endif
        DWORD n=4;
        if(RegGetValueW(HKEY_CURRENT_USER,AppPaths::key,L"SearchDisabled",RRF_RT_REG_DWORD,nullptr,&disabled,&n))disabled=0;
        n=4;
        if(RegGetValueW(HKEY_CURRENT_USER,AppPaths::key,L"SearchSource",RRF_RT_REG_DWORD,nullptr,&source,&n)||source>Personal){
            source=(disabled&4)||fs::is_regular_file(dest/L"Oryn.exe")?Personal:(everythingRunning?Everything:Index);
            // Early Index builds used an implicit default.
            if(!(disabled&4)&&fs::is_regular_file(dest/L"Oryn.exe")){
                auto dir=folder(CSIDL_LOCAL_APPDATA)/L"Oryn"/L"Index";
                for(wchar_t d='A';d<='Z';++d){
                    error_code ec;
                    if(fs::is_regular_file(dir/(Str(1,d)+L".oxi5"),ec)||fs::is_regular_file(dir/(Str(1,d)+L".oxi4"),ec)){source=Index;break;}
                }
            }
        }
        choice=disabled&2?Off:source;
    }
    void saveSearch(){
        DWORD provider=choice==Off?source:choice;
        DWORD flags=choice==Off?disabled|2u:disabled&~2u;
        require(!RegSetKeyValueW(HKEY_CURRENT_USER,AppPaths::key,L"SearchSource",REG_DWORD,&provider,4),L"Cannot save the search source.");
        if(flags!=disabled)require(!RegSetKeyValueW(HKEY_CURRENT_USER,AppPaths::key,L"SearchDisabled",REG_DWORD,&flags,4),L"Cannot save file search preferences.");
    }
    int offer=-1;
    bool detected[3]{};
    bool found(int i)const{return i>=videoPack&&i<=mediaPack&&detected[i-videoPack];}
    void suggest(int i){
        offer=i;
        if(prior[i]||found(i))done=true;
        else selected[i]=true;
    }
    int focusId=-1,lastPack=-2;
    float entrance=1,fill=0;
    double entered=0,lastTick=0;
    UINT animationMessage()const override{
        if(!setup||!motion)return 0;
        if(working)return current.load()<0&&progress.load()<97?1:0;
        return entrance<1?2:0;
    }
    void enter(){
        focusId=hover=-1;
        entered=lastTick=frameTime();
        entrance=h&&motion&&(!customizing||done||!failure.empty())?0.f:1.f;
        repaint();
    }
    vector<bool> selected=vector<bool>(catalog.size()),prior=selected;bool start=false,working=false,done=false;
    atomic<int> progress{0},current{-1};thread job;Str failure;int page=0;
    DWORD keys[_countof(Keys::list)]{},original[_countof(Keys::list)]{};
    void init(){
        start=startup();
        if(removing)return;
        if(setup)readSearch();
        detected[0]=!findTool(dest,L"yt-dlp").empty();
        detected[2]=mediaPair(findTool(dest,L"ffmpeg"));
        if(setup)for(int i=0;i<int(_countof(keys));++i){
            auto& entry=Keys::list[i];
            DWORD value=0,n=4;
            auto name=Keys::name(entry.id);
            if(RegGetValueW(HKEY_CURRENT_USER,AppPaths::key,name.c_str(),RRF_RT_REG_DWORD,nullptr,&value,&n)&&
               RegGetValueW(HKEY_CURRENT_USER,AppPaths::legacy,name.c_str(),RRF_RT_REG_DWORD,nullptr,&value,&n))
                value=Keys::freshValue(entry);
            keys[i]=original[i]=value;
        }
        for(int i=0;i<int(catalog.size());i++)prior[i]=selected[i]=installed(catalog[i]);
    }
    void apply(){
        if(removing){uninstall();return;}
        checkEntry(dest,L"oryn.files");fs::create_directories(dest);Temp temp(dest);auto stage=temp.root/L"new";fs::create_directory(stage);
        vector<Path> remove;
        if(setup){
            unpack(stage,temp.root/L"core.zip");
            Str paths;for(auto f:listing(stage))paths+=f.generic_wstring()+L"\n";
            // Retire the separate DirectML runtime from earlier GPU builds.
            // The speech pack now owns its own files across upgrades.
            if(fs::is_regular_file(manifest())){
                checkEntry(dest,manifest().filename());
                require(fs::file_size(manifest())<=1024*1024,L"Invalid installation manifest.");
                wistringstream priorFiles(readText(manifest()));
                for(Str s;getline(priorFiles,s);){
                    if(!s.empty()&&s.back()==L'\r')s.pop_back();
                    if(s==L"accel/onnxruntime.dll"||s==L"accel/LICENSE"||s==L"accel/ThirdPartyNotices.txt")
                        remove.emplace_back(s);
                }
            }
            writeText(stage/L"oryn.files",paths);
        }
        // Retire the previous bundled segmenter on upgrade, leaving custom files alone.
        if(setup){
            checkEntry(dest,L"ocr/u2netp.onnx");
            if(fs::is_regular_file(dest/L"ocr"/L"u2netp.onnx")&&
               lower(hashFile(dest/L"ocr"/L"u2netp.onnx"))==L"309c8469258dda742793dce0ebea8e6dd393174f89934733ecc8b14c76f4ddd8")
                remove.push_back(L"ocr/u2netp.onnx");
        }
        uint64_t total=0,completed=0;
        for(int i=0;i<int(catalog.size());i++)if(selected[i]&&!prior[i])for(auto& f:catalog[i].files)total+=f.bytes;
        for(int i=0;i<int(catalog.size());i++){
            if(prior[i]==selected[i])continue;
            if(!selected[i]){for(auto& f:filesOf(catalog[i]))remove.push_back(f);continue;}
            current=i;
            for(auto& f:catalog[i].files){
                checkpoint();getAsset(f,stage,{},[&](uint64_t n){progress=int(95*(completed+n)/total);});
                completed+=f.bytes;progress=int(95*completed/total);
            }
        }
        checkpoint();current=-1;progress=97;
        if(setup)require(!runningInstalledCopy(),L"Quit Oryn or Kitski and close its tools before upgrading.");
        SetupJournal journal;
        if(setup){
            journal.link=folder(CSIDL_PROGRAMS)/L"Kitski.lnk";
            journal.saved=temp.root/L"previous.lnk";
            if(fs::exists(journal.link)){
                fs::copy_file(journal.link,journal.saved);journal.hadLink=true;
            }
            for(auto name:{L"DisplayName",L"DisplayIcon",L"Publisher",L"DisplayVersion",L"QuietUninstallString",
                           L"InstallLocation",L"UninstallString",L"ModifyPath"})journal.watch(unKey,name);
            for(auto name:{L"SearchSource",L"SearchDisabled"})journal.watch(AppPaths::key,name);
            for(int i=0;i<int(_countof(keys));++i)if(keys[i]!=original[i])
                journal.watch(AppPaths::key,Keys::name(Keys::list[i].id));
        }
        if(offer<0&&(start||startup()))journal.watch(runKey,L"Oryn");
        commit(stage,temp.root/L"backup",remove,[&]{
        if(setup){
            shortcut(dest);
            saveSearch();
            for(int i=0;i<int(_countof(keys));++i)if(keys[i]!=original[i])
                require(!RegSetKeyValueW(HKEY_CURRENT_USER,AppPaths::key,Keys::name(Keys::list[i].id).c_str(),
                    REG_DWORD,&keys[i],4),L"Cannot save shortcut preferences.");
            registry(unKey,L"DisplayName",L"Kitski");registry(unKey,L"DisplayIcon",(dest/L"Oryn.exe").wstring());
            registry(unKey,L"Publisher",L"bong000");
            registry(unKey,L"DisplayVersion",OrynVersion::version(OrynVersion::current));
            registry(unKey,L"QuietUninstallString",quoted(dest/L"Oryn.Packs.exe")+L" --uninstall --silent");
            registry(unKey,L"InstallLocation",dest.wstring());
            registry(unKey,L"UninstallString",quoted(dest/L"Oryn.Packs.exe")+L" --uninstall");
            registry(unKey,L"ModifyPath",quoted(dest/L"Oryn.Packs.exe")+L" --manage");
        }
        if(offer>=0){progress=100;return;}
        if(start)registry(runKey,L"Oryn",quoted(dest/L"Oryn.exe")+L" --quiet");
        else if(startup())require(!RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,L"Oryn"),L"Cannot update startup.");
        },&journal,&temp);
        if(setup)retireOldShortcut();
        // A removed pack no longer appears in the uninstall inventory. Retire
        // only its empty directories, leaving shared folders and user files.
        error_code ec;
        for(auto& f:remove)for(Path dir=f.parent_path();!dir.empty();dir=dir.parent_path())
            if(localEntry(dest,dir)&&fs::is_directory(dest/dir,ec))fs::remove(dest/dir,ec);
        progress=100;
    }
    ~Setup(){cancelled=true;if(job.joinable())job.join();}
    void close()override{if(working){cancelled=true;return;}View::close();}
    void welcome(Graphics& g){
        float t=Glacier::entranceMark(logo,g,W,light,motion,entrance);
        const int mid=W/2;
        const bool failed=!working&&!failure.empty();
        auto center=[&](Str s,int y,int height,float size,Color color,bool strong=false){
            text(g,s,{18,y,W-36,height},size,color,strong,true);
        };
        auto action=[&](int id,Str label,int y,bool primary){
            Rect r(mid-146,y,292,primary?46:38);
            hits.emplace_back(r,id);
            if(primary)roundBox(g,r,10,hover==id?(light?Color(255,65,73,188):Color(255,162,221,255)):tint);
            text(g,label,r,15,primary?bg:hover==id?tint:muted,true,true);
        };
        int top=222+int(10*(1-t));
        center(failed?L"Setup paused":done?L"Kitski is ready":working?L"Installing Kitski":L"Welcome to Kitski",top,48,32,ink,true);
        if(working){
            int i=current.load();
            center(cancelled?L"Cancelling…":i>=0?L"Downloading "+catalog[i].title:
                progress>=97?L"Finishing setup":L"Unpacking files",284,30,15,muted);
            Rect bar(mid-146,346,292,6);
            roundBox(g,bar,3,panel);
            if(i<0&&progress<97){
                float phase=motion?float(fmod(frameTime()-entered,1400.)/1400.):0.5f;
                roundBox(g,{bar.X+int(107*(1-cosf(phase*6.283185f))),bar.Y,78,6},3,tint);
            }else{
                int width=int(fill*bar.Width/100);
                if(width>=6)roundBox(g,{bar.X,bar.Y,width,6},3,tint);
                if(i>=0)center(to_wstring(int(fill))+L"%",360,24,13,muted);
            }
            if(!cancelled&&progress<97)action(25,L"Cancel",426,false);
        }else if(failed){
            text(g,failure,{38,287,W-76,110},15,muted,false,true,true);
            action(24,L"Back",411,true);
        }else if(done){
            bool off=keys[0]&Keys::disabled;
            center(off?L"Open the ring from the Kitski tray icon.":L"Open the ring from anywhere.",top+57,28,16,muted);
            center(off?L"Shortcut off":Keys::label(keys[0]),top+96,30,18,ink,true);
            center(off?L"Turn on this shortcut in Settings > Shortcuts.":L"Start typing to find a tool.",top+132,24,14,muted);
            action(24,L"Open Kitski",411,true);
        }else{
            center(L"Capture your screen, take notes, and work",top+56,25,16,muted);
            center(L"with files from one ring.",top+80,25,16,muted);
            uint64_t bytes=0;
            int removed=0;
            for(size_t i=0;i<catalog.size();i++){
                if(selected[i]&&!prior[i])for(auto& file:catalog[i].files)bytes+=file.bytes;
                if(!selected[i]&&prior[i])++removed;
            }
            Str summary=bytes?sizeText(bytes)+L" extra download":removed?L"":L"Core app included. Language packs are optional.";
            if(removed)summary+=(bytes?Str(L"   "):Str())+L"Remove "+to_wstring(removed)+(removed==1?L" pack":L" packs");
            center(summary,337,24,13,muted);
            action(24,L"Continue",376,true);
            action(26,L"Customize installation",434,false);
        }
    }
    void draw(Graphics& g)override{
        if(setup)tint=light?Color(255,53,61,161):Color(255,131,208,255);
        if(offer>=0)prompt(g);
        else if(searchStep&&!working&&!done&&failure.empty())searchOptions(g);
        else if(extras&&!working&&!done&&failure.empty())general(g);
        else if(setup&&(!customizing||working||done||!failure.empty()))welcome(g);
        else options(g);
        for(auto& item:hits)if(item.second==focusId){
            auto r=item.first;
            Pen outline(tint,1.5f);
            g.DrawRectangle(&outline,r.X-2,r.Y-2,r.Width+4,r.Height+4);
        }
    }
    void prompt(Graphics& g){
        Str title=done?L"Ready to use":working?L"Installing":failure.empty()?L"Install "+packName(offer)+L"?":L"Download paused";
        text(g,title,{24,26,W-48,34},19,ink,true);
        Str message=done&&offer==gpuPack?L"GPU speech support is installed.":done?packName(offer)+L" is ready. Try your action again.":working?
            (cancelled?L"Cancelling...":packName(offer)+L"   "+to_wstring(progress.load())+L"%"):
            failure.empty()?purpose(offer)+L"\n"+sizeText(packBytes(offer))+L" download":failure;
        text(g,message,{24,64,W-48,78},14,muted,false,false,true);
        if(working){
            int width=(W-48)*progress.load()/100;
            roundBox(g,{24,147,W-48,4},2,panel);
            if(width>=4)roundBox(g,{24,147,width,4},2,tint);
        }
        if(!done)btn(g,25,working?L"Cancel":L"Not now",{W-230,H-54,96,34});
        if(!working)btn(g,24,done?L"Done":failure.empty()?L"Install":L"Retry",{W-124,H-54,100,34},true);
    }
    void general(Graphics& g){
        hits.emplace_back(Rect(14,17,42,42),27);
        Pen back(hover==27?tint:ink,1.8f);
        g.DrawLine(&back,39,31,32,38);g.DrawLine(&back,32,38,39,45);
        text(g,L"Tools and startup",{60,16,W-85,44},21,ink,true);
        text(g,L"Optional. You can add these later in Settings.",{25,65,W-50,25},14,muted);
        int top=94;
        for(int i:{videoPack,mediaPack,speechPack,gpuPack}){
            bool ready=prior[i]||found(i);
            if(!ready){
                hits.emplace_back(Rect(14,top,W-28,66),100+i);

                toggle(g,W-60,top+12,selected[i]);
            }
            text(g,packName(i),{25,top+3,254,34},15,hover==100+i?tint:ink,true);
            text(g,ready?(prior[i]?L"Installed":L"Detected"):sizeText(packBytes(i)),
                {W-163,top+4,92,32},13,ready?tint:muted,false,true);
            text(g,purpose(i),{25,top+34,W-50,27},14,muted);
            top+=70;
        }
        Pen rule(panel);g.DrawLine(&rule,24,top,W-24,top);
        hits.emplace_back(Rect(14,top+7,W-28,54),190);
        text(g,L"Launch at sign-in",{25,top+10,W-94,46},15,ink,true);
        toggle(g,W-60,top+24,start);
        g.DrawLine(&rule,24,H-72,W-24,H-72);
        uint64_t total=0;
        for(int i=0;i<int(catalog.size());i++)if(selected[i]&&!prior[i])total+=packBytes(i);
        text(g,total?sizeText(total)+L" download":L"No extra downloads",{24,H-62,W-180,48},14,muted);
        btn(g,24,L"Continue",{W-153,H-56,130,39},true);
    }
    void searchOptions(Graphics& g){
        hits.emplace_back(Rect(14,17,42,42),27);
        Pen back(hover==27?tint:ink,1.8f);
        g.DrawLine(&back,39,31,32,38);g.DrawLine(&back,32,38,39,45);
        text(g,L"File search",{60,16,W-85,44},21,ink,true);
        text(g,L"Where should Kitski look for files?",{25,68,W-50,26},15,muted);
        bool showEverything=everythingFound||source==Everything;
        int y=112,step=showEverything?74:94;
        auto option=[&](DWORD value,LPCWSTR title,LPCWSTR description){
            int id=300+int(value);
            bool active=choice==value;
            hits.emplace_back(Rect(14,y,W-28,step),id);
            Pen edge(active||hover==id?tint:muted,1.6f);
            g.DrawEllipse(&edge,26,y+12,16,16);
            if(active){SolidBrush dot(tint);g.FillEllipse(&dot,30,y+16,8,8);}
            text(g,title,{57,y+4,W-80,31},16,active||hover==id?tint:ink,true);
            text(g,description,{57,y+35,W-84,39},14,muted,false,false,true);
            y+=step;
        };
        option(Index,everythingRunning?L"Kitski Index":L"Kitski Index (recommended)",L"Search local NTFS drives by name, date and size. The first scan runs in the background.");
        if(showEverything)option(Everything,everythingRunning?L"Everything (recommended)":L"Everything",
            everythingRunning?L"Reuse your Everything index for file names. No second index needed.":
                              L"Use Everything when running. Otherwise search personal folders.");
        option(Personal,L"Personal folders",L"Search your Desktop, Downloads, Documents, Pictures, Music and Videos.");
        option(Off,L"Off",L"Search apps and commands only.");
        text(g,L"Change this later in Settings > Features > Search.",{25,415,W-45,25},14,muted);
        Pen rule(panel);g.DrawLine(&rule,24,H-72,W-24,H-72);
        btn(g,24,L"Install Kitski",{W-153,H-56,130,39},true);
    }
    void options(Graphics& g){
        if(setup){
            hits.emplace_back(Rect(14,17,42,42),27);
            Pen back(hover==27?tint:ink,1.8f);
            g.DrawLine(&back,39,31,32,38);g.DrawLine(&back,32,38,39,45);
        }else Glacier::symbol(logo,g,80,36,38,1);
        text(g,removing?L"Remove Kitski":setup?L"Customize installation":L"Languages and components",{setup?60:69,16,W-85,44},21,ink,true);
        Pen edge(Color(255,52,55,62));g.DrawLine(&edge,22,75,W-22,75);
        if(done||working||!failure.empty()||removing){
            int i=current.load();
            Str title=working?(cancelled?L"Cancelling…":i>=0?L"Downloading "+catalog[i].title:removing?L"Removing…":L"Installing…"):
                !working&&!failure.empty()?failure:done?(removing?L"Kitski removed":setup?L"Kitski is ready":L"Changes saved"):L"Uninstall Kitski and its language packs? Your personal data will stay on this PC.";
            text(g,title,{23,102,W-46,97},16,ink,true,false,true);
            if(working){
                text(g,to_wstring(progress.load())+L"%",{23,165,100,30},14,muted);
                roundBox(g,{24,201,W-48,5},2,panel);roundBox(g,{24,201,int((W-48)*progress/100.),5},2,tint);
            }
            if(working||(!done&&failure.empty()))btn(g,25,L"Cancel",{W-224,H-54,90,34});
            if(!working)btn(g,24,!failure.empty()?L"Back":!done?L"Uninstall":L"Done",{W-124,H-54,101,34},true);
            return;
        }
        Str tabs[]={L"Recognition",L"Translation",L"General",L"Shortcuts"};
        int tabsCount=3,cell=(W-32)/tabsCount;
        for(int i=0;i<tabsCount;i++){
            int tab=setup&&i==2?3:i;
            Rect r(16+i*cell,85,cell-2,38);hits.emplace_back(r,10+tab);
            text(g,tabs[tab],r,14,page==tab?tint:hover==10+tab?ink:muted,true,true);
            if(page==tab)roundBox(g,{r.X+15,124,cell-32,2},1,tint);
        }
        int y=141;
        if(page==1){
            text(g,L"Each direction uses a separate offline model.",{25,134,W-50,24},13,muted);
            y=163;
        }
        auto row=[&](int i,Str title,Str detail,bool on){
            int step=page==1?36:44;Rect r(14,y,W-28,step-1);if(i>=0)hits.emplace_back(r,100+i);

            text(g,title,{25,y,248,step},15,i>=0&&hover==100+i?tint:ink);
            text(g,detail,{W-161,y,91,step},13,muted,false,true);
            if(i>=0)toggle(g,W-60,y+(step-18)/2,on);
            else {Pen p(tint,2);g.DrawLine(&p,W-51,y+21,W-46,y+26);g.DrawLine(&p,W-46,y+26,W-37,y+16);}
            y+=step;
        };
        if(!page)row(-1,L"English",L"Included",true);
        uint64_t total=0;int add=0,del=0;
        for(int i=0;i<int(catalog.size());i++){
            auto& p=catalog[i];uint64_t bytes=0;for(auto& f:p.files)bytes+=f.bytes;
            if(selected[i]&&!prior[i]){total+=bytes;add++;}if(!selected[i]&&prior[i])del++;
            if(page==(i<6?0:i<videoPack?1:2)){
                bool external=found(i)&&!prior[i];
                row(external?-1:i,packName(i),external?L"Detected":prior[i]?(selected[i]?L"Installed":L"Remove"):sizeText(bytes),selected[i]);
            }
        }
        if(page==3)for(int i=0;i<int(_countof(keys));++i){
            int x=16+i/6*218,top=137+i%6*51;
            Rect r(x,top,214,49);hits.emplace_back(r,200+i);

            text(g,Keys::list[i].title,{x+10,top+3,155,23},14,hover==200+i?tint:ink);
            text(g,Keys::label(keys[i]),{x+10,top+24,155,21},12,muted);
            toggle(g,x+169,top+15,!(keys[i]&Keys::disabled));
        }
        if(page==2){row(90,L"Launch at sign-in",L"",start);text(g,dest.wstring(),{22,y+18,W-44,70},13,muted,false,false,true);}
        g.DrawLine(&edge,22,H-72,W-22,H-72);
        Str label=add?L"Total download: "+sizeText(total):L"No extra downloads";
        if(del)label+=L"    Remove "+to_wstring(del);
        text(g,label,{22,H-61,W-164,44},13,muted);
        btn(g,24,setup?L"Continue":L"Apply",{W-132,H-55,110,36},true);
    }
    void click(int id)override{
        if(id==25){close();return;}
        if(working)return;
        if(setup&&(id==26||id==27)&&!done&&failure.empty()){
            if(searchStep)searchStep=false;else if(extras)extras=false;else customizing=id==26;
            enter();return;
        }
        if(id==24){
            if(!failure.empty()){failure.clear();focusId=-1;if(offer<0){repaint();return;}}
            if(done){
                if(setup&&(INT_PTR)ShellExecuteW(nullptr,L"open",(dest/L"Oryn.exe").c_str(),nullptr,nullptr,SW_SHOWNORMAL)<=32){
                    report(L"Could not open Kitski. Try opening it from the Start menu.");
                    return;
                }
                close();return;
            }
            if(setup&&!extras){extras=true;focusId=hover=-1;entrance=1;repaint();return;}
            if(setup&&!searchStep){searchStep=true;focusId=hover=-1;repaint();return;}
            entrance=1;hover=-1;
            cancelled=false;progress=0;current=-1;working=true;fill=0;focusId=-1;
            entered=lastTick=frameTime();
            lastPack=-2;
            SetTimer(h,1,setup&&motion?50:120,nullptr);
            job=thread([this]{
                CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
                try{apply();}catch(const Str& e){failure=e;}catch(...){failure=L"Could not change files. Close Kitski and check disk space.";}
                CoUninitialize();PostMessageW(h,Protocol::SetupDone,0,0);
            });
        }else if(id>=10&&id<=(setup?13:12))page=id-10;
        else if(setup&&id>=200&&id<200+int(_countof(keys)))keys[id-200]^=Keys::disabled;
        else if(searchStep&&id>=300&&id<=303)choice=DWORD(id-300);
        else if(id==190)start=!start;
        else if(id>=100&&id<100+int(catalog.size()))selected[id-100]=!selected[id-100];
        repaint();
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_TIMER&&w==2){
            entrance=min(1.f,float(frameTime()-entered)/650.f);
            repaint();return 0;
        }
        if(m==WM_TIMER&&w==1){
            auto now=frameTime();
            int pack=current.load();
            float target=float(progress.load()),previous=fill;
            if(setup&&pack>=0)target=min(100.f,target*100.f/95);
            fill=motion&&abs(target-fill)>.1f?fill+(target-fill)*(1-expf(-float(now-lastTick)/85.f)):target;
            lastTick=now;
            bool moving=motion&&pack<0&&target<97;
            if(setup&&!moving&&previous==fill&&pack==lastPack&&!cancelled)return 0;
            lastPack=pack;
            if(!IsIconic(h))repaint();
            return 0;
        }
        if(m==WM_MOUSEMOVE&&(setup||offer>=0)&&!working){
            int id=hit(GET_X_LPARAM(l),GET_Y_LPARAM(l));
            ShortcutTip::hover(h,id+100,[&]()->Str{
                if(id==27&&(extras||customizing)&&!done&&failure.empty())return L"Back (Esc)";
                if(id==(focusId<0?24:focusId))return L"Activate (Enter)";
                return {};
            });
        }
        if(m==WM_KEYDOWN&&(setup||offer>=0)){
            if(w==VK_ESCAPE&&(extras||customizing)&&!working&&!done&&failure.empty()){click(27);return 0;}
            if(w==VK_TAB&&!hits.empty()){
                int count=int(hits.size()),step=GetKeyState(VK_SHIFT)<0?-1:1;
                int at=step==1?-1:0;
                for(int i=0;i<count;i++)if(hits[i].second==focusId)at=i;
                focusId=hits[(at+step+count)%count].second;repaint();return 0;
            }
            if(w==VK_RETURN||w==VK_SPACE){
                if(!(l&(1L<<30)))click(focusId<0?24:focusId);
                return 0;
            }
        }
        if(m==WM_LBUTTONDOWN&&focusId!=-1){focusId=-1;repaint();}
        if(m==Protocol::SetupDone){
            KillTimer(h,1);job.join();working=false;done=failure.empty();
            if(cancelled)View::close();else if(setup)enter();else repaint();return 0;
        }
        return View::message(m,w,l);
    }
};

// Keep unattended setup independent of window creation, optional downloads and first launch.
static int unattended(const string& args){
    if((setup&&args!="--silent")||(!setup&&args!="--uninstall --silent"))return ERROR_INVALID_PARAMETER;
    removing=!setup;
    cancelled=false;
    try{
        if(runningInstalledCopy())return ERROR_SHARING_VIOLATION;
        Setup ui;ui.init();ui.apply();
        return ERROR_SUCCESS;
    }catch(...){return ERROR_INSTALL_FAILURE;}
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR cmd,int){
    instance=inst;SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    OleInitialize(nullptr);GdiplusStartupInput gd;ULONG_PTR token;GdiplusStartup(&token,&gd,nullptr);
    const bool silent=string(cmd).find("--silent")!=string::npos;
    if(silent){
        int code=ERROR_INSTALL_FAILURE;
        try{
            wchar_t path[32768];DWORD n=GetModuleFileNameW(nullptr,path,32768);
            require(n&&n<32768,L"Cannot locate setup.");
            self=path;home=self.parent_path();
            setup=FindResourceW(nullptr,MAKEINTRESOURCEW(301),RT_RCDATA)!=nullptr;
            dest=setup?folder(CSIDL_LOCAL_APPDATA)/L"Programs"/L"Oryn":home;
            code=unattended(cmd);
        }catch(...){}
        GdiplusShutdown(token);OleUninitialize();return code;
    }
    auto typeEngine=make_unique<ToolTypography>();
    int result=0;
#ifdef ORYN_ENABLE_TESTS
    bool network=string(cmd)=="--download-test";bool test=network||string(cmd)=="--self-test";
#else
    constexpr bool test=false;
#endif
    try{
        wchar_t path[32768];DWORD length=GetModuleFileNameW(nullptr,path,32768);
        require(length&&length<32768,L"Cannot locate setup.");self=path;home=self.parent_path();
        setup=FindResourceW(nullptr,MAKEINTRESOURCEW(301),RT_RCDATA)!=nullptr;
        removing=!setup&&string(cmd)=="--uninstall";
        dest=setup?folder(CSIDL_LOCAL_APPDATA)/L"Programs"/L"Oryn":home;
        Setup ui;
#ifdef ORYN_ENABLE_TESTS
        if(test){
            Temp t;dest=t.root/L"app";fs::create_directory(dest);
            require(localEntry(dest,L"docs/manual.md")&&!localEntry(dest,L"../other")&&
                !localEntry(dest,L"dir/../file")&&!localEntry(dest,L"file:stream")&&
                !localEntry(dest,L"C:/other")&&!localEntry(dest,L"bad. /file"),L"Installation path checks");
            auto checks=home/L"checks";fs::create_directories(checks);ofstream log(checks/L"setup.log");
            ui.init();ui.W=464;ui.H=528;
            ui.customizing=setup;
            for(int i=0;i<3;i++){
                ui.hits.clear();ui.page=setup&&i==2?3:i;ui.selected[0]=ui.selected[6]=true;
                auto pic=canvas(ui.W,ui.H);
                {Graphics g(pic.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);ui.draw(g);}
                savePic(pic,checks/(L"Setup"+to_wstring(i)+L".png"));
                if(i==2&&setup)require(ui.hit(180,160)==200,L"Shortcut options");
                if(i==1)for(int k=6;k<videoPack;++k)
                    require(ui.hit(418,160+38*(k-6))==100+k,L"Translation switch mapping");
            }
            if(network){
                getAsset(catalog[0].files[0],dest);
                require(installed(catalog[0]),L"Download incomplete");
                log<<"Download and SHA-256 verification passed"<<endl;
            }else if(setup){
                auto stage=t.root/L"stage";fs::create_directory(stage);
                unpack(stage,t.root/L"payload.zip");commit(stage,t.root/L"backup",{});
                require(fs::exists(dest/L"ocr/onnxruntime.dll")&&fs::exists(dest/L"Oryn.Translate.exe")&&!installed(catalog[6]),L"Core layout");
                for(auto& f:catalog[0].files)getAsset(f,stage,home/L"release");
                for(auto& f:catalog[6].files)getAsset(f,stage,home/L"release");
                commit(stage,t.root/L"backup2",{});
                require(installed(catalog[0])&&installed(catalog[6]),L"Add packs");
                commit(stage,t.root/L"backup3",filesOf(catalog[6]));
                require(!installed(catalog[6])&&installed(catalog[0]),L"Remove pack");
                auto cache=checks/L"translation-test";
                for(int k=8;k<videoPack;k++){
                    auto& pack=catalog[k];
                    if(!fs::exists(cache/pack.files.front().path))continue;
                    for(auto& f:pack.files)getAsset(f,stage,cache);
                    commit(stage,t.root/L"add",{});require(installed(pack),L"Translation install");
                    commit(stage,t.root/L"drop",filesOf(pack));require(!installed(pack),L"Translation removal");
                    log<<utf8(pack.title)<<" verified, added and removed\n";
                }
                if(fs::exists(checks/L"whisper.zip")&&fs::exists(checks/L"voice.bin")){
                    auto& speech=catalog[speechPack];fs::create_directories(t.root/L"speech");
                    fs::copy_file(checks/L"voice.bin",t.root/L"speech/base.bin");
                    fs::copy_file(checks/L"whisper.zip",t.root/L"whisper.zip");
                    for(auto& f:speech.files)getAsset(f,stage,t.root);
                    commit(stage,t.root/L"speech-add",{});require(installed(speech),L"Speech install");
                    commit(stage,t.root/L"speech-drop",filesOf(speech));require(!installed(speech),L"Speech removal");
                    log<<"Speech pack integrity, install and removal passed\n";
                }
                if(fs::exists(checks/L"ff.zip")){
                    fs::copy_file(checks/L"ff.zip",t.root/L"ffmpeg.zip");
                    getAsset(catalog[mediaPack].files[0],stage,t.root);
                    require(fs::exists(stage/L"ffmpeg.exe")&&fs::exists(stage/L"ffprobe.exe"),L"FFmpeg test");
                    log<<"FFmpeg integrity and extraction passed\n";
                }
                log<<"Unpack, install core, verify checksums, add and remove packs passed\n";
            }
            log<<"UI passed\n";
        }else
#endif
        {
            ui.init();if(!setup&&string(cmd)=="--general")ui.page=2;
            if(string(cmd)=="--translation"){ui.page=1;ui.customizing=true;}
            if(!setup&&!removing){
                if(string(cmd)=="--offer-video")ui.suggest(videoPack);
                if(string(cmd)=="--offer-media")ui.suggest(mediaPack);
                if(string(cmd)=="--offer-speech")ui.suggest(speechPack);
                if(string(cmd)=="--offer-gpu")ui.suggest(gpuPack);
            }
            ui.create(removing?L"Kitski Uninstall":setup?L"Kitski Setup":ui.offer>=0?L"Kitski":L"Kitski Languages",464,removing?300:ui.offer>=0?226:528);
            if(setup){ui.entrance=ui.motion?0.f:1.f;ui.show();ui.enter();}
            ui.loop();
        }
    }catch(const Str& e){if(!test)report(e);else ofstream(home/L"checks/setup-error.log")<<utf8(e);result=1;}
    catch(const exception& e){if(!test)report(L"Setup could not open.");else ofstream(home/L"checks/setup-error.log")<<e.what();result=1;}
    Notice::drain();typeEngine.reset();GdiplusShutdown(token);OleUninitialize();return result;
}
