#pragma once
namespace VideoDownload {
static bool valid(const Str& url){
    if(url.empty()||url.size()>8192)return false;
    for(auto ch:url)if(ch<=32||ch==127||ch=='"'||ch=='\\'||iswspace(ch))return false;
    auto start=lower(url.substr(0,8));
    size_t pos=start==L"https://"?8:start.rfind(L"http://",0)==0?7:0;
    if(!pos)return false;
    auto host=url.substr(pos,url.find_first_of(L"/?#",pos)-pos);
    return !host.empty()&&host.find_first_of(L"@%")==Str::npos&&host.front()!=L':';
}
static Path downloader(){
    try{return binary(L"yt-dlp");}
    catch(const Str&){throw Str(L"Install Video downloads in Settings > Languages and components > General.");}
}
static Path fetch(const Str& url,Path dir,int height,Transfer& task){
    require(valid(url),L"Enter a video link.");
    require(height==0||height==720||height==1080,L"Choose a video quality.");
    const auto exe=downloader();
    Str limit=height?L"[height<=?"+to_wstring(height)+L"]":L"";
    Args args={L"--ignore-config",L"--no-plugin-dirs",L"--no-remote-components",L"--no-cache-dir",
        L"--no-playlist",L"--playlist-items",L"1",L"--no-overwrites",L"--no-progress",L"--quiet",
        L"--socket-timeout",L"20",L"--retries",L"2",L"--fragment-retries",L"2",
        L"--match-filter",L"!is_live",L"--windows-filenames",L"--restrict-filenames",
        L"-o",L"Video-%(title).80s.%(ext)s"};
    Str formats=L"b[ext=mp4]"+limit+L"/b"+limit;
    try{
        auto ffmpeg=binary(L"ffmpeg");
        args.insert(args.end(),{L"--ffmpeg-location",ffmpeg.wstring(),L"--merge-output-format",L"mp4/mkv"});
        formats=L"bv[ext=mp4]"+limit+L"+ba[ext=m4a]/bv"+limit+L"+ba/"+formats;
    }catch(const Str&){}
    args.insert(args.end(),{L"-f",formats+L"/bv"+limit,L"--",url});
    Str cmd=quote(exe);for(auto& arg:args)cmd+=L" "+quote(arg);
    struct Group{
        HANDLE job=CreateJobObjectW(nullptr,nullptr);PROCESS_INFORMATION pi{};
        ~Group(){if(job)CloseHandle(job);if(pi.hThread)CloseHandle(pi.hThread);if(pi.hProcess)CloseHandle(pi.hProcess);}
    } group;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    require(group.job&&SetInformationJobObject(group.job,JobObjectExtendedLimitInformation,&limits,sizeof limits),L"Could not prepare the download.");
    task.check();
    STARTUPINFOW si{sizeof si};auto& pi=group.pi;
    require(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW|CREATE_SUSPENDED,
        nullptr,dir.c_str(),&si,&pi),L"Could not start yt-dlp.");
    if(!AssignProcessToJobObject(group.job,pi.hProcess)||ResumeThread(pi.hThread)==DWORD(-1)){
        TerminateProcess(pi.hProcess,1);throw Str(L"Could not start the download.");
    }
    ULONGLONG nextUpdate=0;
    while(WaitForSingleObject(pi.hProcess,125)==WAIT_TIMEOUT){
        if(GetTickCount64()>=nextUpdate){
            nextUpdate=GetTickCount64()+500;
            std::error_code ec;uint64_t received=0;
            for(fs::directory_iterator it(dir,ec),end;!ec&&it!=end;it.increment(ec)){
                auto size=it->file_size(ec);
                if(!ec)received+=size;
            }
            if(!ec)task.bytes=max(task.bytes.load(),received);
        }
        if(task.stop||cancelled){
            TerminateJobObject(group.job,1);WaitForSingleObject(pi.hProcess,3000);task.check();
        }
    }
    task.check();
    DWORD code=1;
    require(GetExitCodeProcess(pi.hProcess,&code)&&!code,L"Download failed. Check the link, try another quality, or update yt-dlp.");
    for(const auto& entry:fs::directory_iterator(dir)){
        auto path=entry.path();
        if(!entry.is_regular_file()||GetFileAttributesW(path.c_str())&FILE_ATTRIBUTE_REPARSE_POINT||
           path.filename().wstring().rfind(L"Video-",0)!=0||matchesType(path)!=L"Video"||!entry.file_size())continue;
        return path;
    }
    throw Str(L"No downloadable video found at this link.");
}
static void start(Str link){
    downloader();
    auto url=Prompt().ask(L"Video link",valid(link)?link:L"");
    require(valid(url),L"Enter an HTTP or HTTPS video link.");
    int quality=Choices().choose(L"Download video",L"Video quality",{{L"Best available",21},{L"Prefer 1080p",21},{L"Prefer 720p",21}});
    if(quality<0)return;
    auto folder=pick(true);if(folder.empty())return;
    Temp work(folder.front());Transfer task;Path saved;
    task.run(L"Downloading video",[&]{
        auto file=fetch(url,work.root,quality==1?1080:quality==2?720:0,task);
        task.check();saved=available(folder.front()/file.filename());
        require(MoveFileW(file.c_str(),saved.c_str()),L"Choose a writable folder with a shorter path.");
    });
    if(!saved.empty())revealFile(saved);
}
}
