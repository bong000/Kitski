#pragma once
#include "Links.hpp"
namespace VideoDownload {
using OrbitLinks::valid;
static Path downloader(){
    try{return binary(L"yt-dlp");}
    catch(const Str&){throw Str(Components::video);}
}
enum class Format { Video,MP4,MP3,M4A,Opus,WAV };
static bool audio(Format format){return format>=Format::MP3;}
static const wchar_t* extension(Format format){
    switch(format){
    case Format::MP4:return L"mp4";
    case Format::MP3:return L"mp3";
    case Format::M4A:return L"m4a";
    case Format::Opus:return L"opus";
    case Format::WAV:return L"wav";
    default:return L"";
    }
}
static Path mediaTools(){
    auto path=binary(L"ffmpeg");
    require(mediaPair(path),Components::media);
    return path;
}
static Path fetch(const Str& url,Path dir,int height,Transfer& task,Format format=Format::Video){
    require(valid(url),L"Enter a video link.");
    require(height==0||height==720||height==1080,L"Choose a video quality.");
    const auto exe=downloader();
    Str limit=height?L"[height<=?"+to_wstring(height)+L"]":L"";
    Args args={L"--ignore-config",L"--no-plugin-dirs",L"--no-remote-components",L"--no-cache-dir",
        L"--no-playlist",L"--playlist-items",L"1",L"--no-overwrites",L"--no-progress",L"--quiet",
        L"--socket-timeout",L"20",L"--retries",L"2",L"--fragment-retries",L"2",
        L"--match-filter",L"!is_live",L"--windows-filenames",L"--restrict-filenames",
        L"-o",audio(format)?L"Audio-%(title).80s.%(ext)s":L"Video-%(title).80s.%(ext)s"};
    Str formats=L"b[ext=mp4]"+limit+L"/b"+limit+L"/bv"+limit;
    if(audio(format)){
        formats=L"ba/b";
        args.insert(args.end(),{L"--ffmpeg-location",mediaTools().wstring(),L"--extract-audio",L"--audio-format",extension(format),L"--audio-quality",L"0"});
    }else{
        Path ffmpeg;
        if(format==Format::MP4)ffmpeg=mediaTools();
        else try{ffmpeg=binary(L"ffmpeg");}catch(const Str&){}
        if(!ffmpeg.empty()){
            args.insert(args.end(),{L"--ffmpeg-location",ffmpeg.wstring(),L"--merge-output-format",L"mp4/mkv"});
            formats=L"bv[ext=mp4]"+limit+L"+ba[ext=m4a]/bv"+limit+L"+ba/"+formats;
        }
        if(format==Format::MP4)args.insert(args.end(),{L"--recode-video",L"mp4"});
    }
    args.insert(args.end(),{L"-f",formats,L"--",url});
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
           path.filename().wstring().rfind(audio(format)?L"Audio-":L"Video-",0)!=0||!entry.file_size())continue;
        if(format==Format::Video?matchesType(path)!=L"Video":lower(path.extension().wstring())!=Str(L".")+extension(format))continue;
        return path;
    }
    throw Str(L"No matching media found at this link.");
}
struct Options:ToolView{
    static constexpr int width=420,height=148;
    Str url;
    Format format=Format::Video;
    int quality=0;
    Path folder;
    Str toolName(int id)override{
        if(id==1)return L"Edit link";
        if(id==2)return L"Choose download folder (Enter)";
        if(id==10)return L"Original video format (Left/Right)";
        if(id==11)return L"MP4 video (Left/Right)";
        if(id>=12&&id<=15)return L"Audio only (Left/Right)";
        if(id>=20&&id<=22)return L"Video quality (Up/Down)";
        return {};
    }
    void draw(Graphics& g)override{
        auto host=url.find(L"://")+3;
        Str domain=url.substr(host,url.find_first_of(L"/?#",host)-host);
        int length=typography?typography->widthOf(domain,15,true):int(domain.size()*8);
        int titleWidth=min(W-72,length+4);
        text(g,domain,{18,0,titleWidth,34},15,ink,true);
        toolChip(*this,g,1,PenTool,{18+titleWidth,0,32,34},false,3,true);

        auto row=[&](int base,int y,int width,int current,initializer_list<const wchar_t*> names){
            int i=0,n=int(names.size());
            for(auto name:names){
                int left=10+width*i/n,right=10+width*(i+1)/n;
                bool chosen=i==current,over=hover==base+i;
                hits.emplace_back(Rect(left,y,right-left,38),base+i);
                text(g,name,{left,y,right-left,34},14,chosen||over?ink:muted,chosen,true);
                if(chosen||over){
                    Pen mark(chosen?tint:Color(95,ink.GetR(),ink.GetG(),ink.GetB()),chosen?2.f:1.f);
                    mark.SetStartCap(LineCapRound);mark.SetEndCap(LineCapRound);
                    g.DrawLine(&mark,left+12,y+35,right-12,y+35);
                }
                ++i;
            }
        };
        Pen rule(Color(36,ink.GetR(),ink.GetG(),ink.GetB()));
        g.DrawLine(&rule,18,77,W-18,77);
        row(10,42,W-20,int(format),{L"Auto",L"MP4",L"MP3",L"M4A",L"Opus",L"WAV"});
        if(audio(format)){
            Pen wave(muted,1.7f);wave.SetStartCap(LineCapRound);wave.SetEndCap(LineCapRound);
            int x=20;
            for(int height:{2,5,8,4,2}){g.DrawLine(&wave,x,113-height,x,113+height);x+=4;}
            text(g,L"Audio only",{48,96,W-126,34},14,muted);
        }else row(20,95,239,quality,{L"Best",L"1080p",L"720p"});
        toolChip(*this,g,2,120,{W-56,93,40,40},true,3);
    }
    void click(int id)override{
        if(id==1){
            auto link=Prompt().ask(L"Media link",url);
            require(valid(link),L"Enter an HTTP or HTTPS link.");url=link;
        }
        if(id>=10&&id<=15)format=Format(id-10);
        if(id>=20&&id<=22)quality=id-20;
        if(id==2){
            if(format!=Format::Video)mediaTools();
            hideTip();
            auto dest=pick(true,false,L"Choose download folder",h);
            if(!dest.empty()){folder=dest.front();close();return;}
        }
        repaint();
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        track(m,l,w);
        if(m==WM_KEYDOWN&&!(l&(1L<<30))){
            if(w==VK_RETURN){click(2);return 0;}
            if(w==VK_LEFT||w==VK_RIGHT){click(10+(int(format)+(w==VK_LEFT?5:1))%6);return 0;}
            if((w==VK_UP||w==VK_DOWN)&&!audio(format)){click(20+(quality+(w==VK_UP?2:1))%3);return 0;}
        }
        return View::message(m,w,l);
    }
};
static HWND tray=nullptr;
static void start(Str link){
    downloader();
    Options options;
    options.url=valid(link)?link:Prompt().ask(L"Media link",L"");
    require(valid(options.url),L"Enter an HTTP or HTTPS link.");
    options.create(L"Kitski Download",Options::width,Options::height);
    options.loop();
    if(options.folder.empty())return;
    Temp work(options.folder);Transfer task;Path saved;
    task.run(audio(options.format)?L"Downloading audio":L"Downloading video",[&]{
        auto file=fetch(options.url,work.root,options.quality==1?1080:options.quality==2?720:0,task,options.format);
        task.check();auto destination=available(options.folder/file.filename());
        require(MoveFileW(file.c_str(),destination.c_str()),L"Choose a writable folder with a shorter path.");
        saved=destination;
    });
    if(!saved.empty()){
        COPYDATASTRUCT packet{0x4B464F58,DWORD(saved.native().size()*2),(void*)saved.c_str()};
        DWORD_PTR accepted=0;
        if(tray&&History::receiver)SendMessageTimeoutW(tray,WM_COPYDATA,(WPARAM)History::receiver,(LPARAM)&packet,SMTO_ABORTIFHUNG,250,&accepted);
        if(tray)PostMessageW(tray,Protocol::DownloadFinished,0,0);
        revealFile(saved);
    }
}
}
