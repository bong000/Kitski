#pragma once
#include <atomic>
#include <memory>
#include <mutex>
#include <shlobj.h>
#include <algorithm>
#include <vector>
#include "FileIntent.hpp"

namespace LocalSearch {
constexpr UINT ready=WM_APP+167;
enum Kind { App, Document, Folder };
using Pidl=std::shared_ptr<ITEMIDLIST>;
struct Target {
    Kind kind;
    wstring title,path;
    Pidl pidl;
};
struct Match {Target target;int rank;unsigned long long order=0;};
using Results=std::vector<Match>;
static wstring lower(wstring s){
    if(!s.empty())CharLowerBuffW(s.data(),DWORD(s.size()));
    for(auto& c:s)if(c==L'_'||c==L'-')c=L' ';
    return s;
}
struct Query {
    enum Scope{All,Apps,FilesOnly} scope=All;
    wstring text;
    Intent intent;
    bool multipleWords=false;
    explicit Query(wstring s):text(lower(std::move(s))){
        for(auto prefix:{L"app:",L"apps:",L"file:",L"files:"}){
            if(text.rfind(prefix,0)==0){
                scope=prefix[0]==L'a'?Apps:FilesOnly;
                text.erase(0,wcslen(prefix));break;
            }
        }
        text.erase(0,text.find_first_not_of(L" "));
        text.erase(text.find_last_not_of(L" ")+1);
        if(scope==All){
            auto parsed=text;
            intent.parse(parsed);
            if(intent.active){scope=FilesOnly;text=std::move(parsed);}
            else intent={};
        }
        multipleWords=text.find(L' ')!=text.npos;
    }
    bool accepts(std::wstring_view folded,const wstring& parent,DWORD created,DWORD modified,
                 unsigned long long size,int& rank,unsigned long long& order)const{
        auto& f=intent;
        if(!f.matchesTime(created,modified,size)||!f.matchesType(folded))return false;
        if(!text.empty()&&score(folded)<0)return false;
        if(f.drive&&(parent.empty()||towupper(parent[0])!=f.drive))return false;
        auto has=[](std::wstring_view s,const wchar_t* token){return s.find(token)!=s.npos;};
        auto dir=f.downloads||f.screen||f.recording?lower(parent):wstring{};
        if(f.downloads&&!has(dir,L"download"))return false;
        if(f.screen&&!has(folded,L"screenshot")&&!has(folded,L"screen shot")&&!has(dir,L"screenshot")&&
           !has(folded,L"snip")&&folded.rfind(L"oryn ",0)!=0)return false;
        rank=3;
        DWORD stamp=f.edited?modified:f.recording||f.screen||f.downloads?created:std::max(created,modified);
        order=f.large?size:stamp;
        if(f.recording){
            auto obs=[](std::wstring_view s){
                for(auto pos=s.find(L"obs");pos!=s.npos;pos=s.find(L"obs",pos+3))
                    if((!pos||!iswalnum(s[pos-1]))&&(pos+3==s.size()||!iswalnum(s[pos+3])))return true;
                return false;
            };
            bool studio=obs(dir)||obs(folded);
            bool likely=studio||has(dir,L"\\record")||has(dir,L"\\capture")||has(folded,L"record")||
                has(folded,L"capture")||(folded.size()>10&&folded.rfind(L"20",0)==0&&folded[4]==' '&&folded[7]==' ');
            if(f.obs&&!studio&&!likely)return false;
            if(f.just&&static_cast<unsigned long long>(stamp)+900<f.now)rank+=4;
            if(f.obs&&!studio)++rank;
            // Favor a recording over a near-simultaneous download, without
            // letting an old OBS clip outrank a video created minutes ago.
            if(likely&&!f.large)order+=300;
        }
        return true;
    }
    int score(std::wstring_view label)const{
        if(text.empty())return -1;
        size_t at=label.find(text);
        if(at==0)return label.size()==text.size()?1:9;
        if(at!=label.npos)return label[at-1]==' '?13:19;
        if(!multipleWords)return -1;
        auto parts=std::wstring_view(text);
        while(!parts.empty()){
            auto split=parts.find(' ');
            if(label.find(parts.substr(0,split))==label.npos)return -1;
            if(split==parts.npos)break;
            parts.remove_prefix(split+1);
        }
        return 21;
    }
};
// Prefer the user's own copy when the same name appears across profiles.
static int location(const Target& target){
    static const wstring home=[]{
        wchar_t path[1024];auto n=GetEnvironmentVariableW(L"USERPROFILE",path,1024);
        return n&&n<1024?wstring(path)+L"\\":wstring{};
    }();
    const auto& path=target.path;
    if(!home.empty()&&!_wcsnicmp(path.c_str(),home.c_str(),home.size())){
        auto rest=path.c_str()+home.size();
        if(!_wcsnicmp(rest,L"AppData\\",8))return 1;
        return wcschr(rest,L'\\')?4:5;
    }
    if(path.size()>3){
        auto p=path.c_str()+3;
        if(!_wcsnicmp(p,L"Users\\",6)||!_wcsnicmp(p,L"Windows\\",8)||
           !_wcsnicmp(p,L"Program Files",13)||!_wcsnicmp(p,L"ProgramData\\",12))return 0;
    }
    return 2;
}
static bool better(const Match& a,const Match& b){
    if(a.rank!=b.rank)return a.rank<b.rank;
    if(a.order!=b.order)return a.order>b.order;
    if(a.target.title.size()!=b.target.title.size())return a.target.title.size()<b.target.title.size();
    if(a.target.title!=b.target.title)return a.target.title<b.target.title;
    if(a.target.kind==b.target.kind&&a.target.kind!=App){
        int x=location(a.target),y=location(b.target);
        if(x!=y)return x>y;
        return a.target.path.size()<b.target.path.size();
    }
    return a.target.kind<b.target.kind;
}
static void insert(Results& found,Match m){
    auto pos=std::upper_bound(found.begin(),found.end(),m,better);
    if(pos==found.end()&&found.size()>=12)return;
    found.insert(pos,std::move(m));if(found.size()>12)found.pop_back();
}
struct Application {Target target;wstring folded;};
using AppsList=std::vector<Application>;
static AppsList installedApps(){
    AppsList list;
    ComPtr<IShellItem> apps;
    ComPtr<IEnumShellItems> items;
    if(FAILED(SHCreateItemFromParsingName(L"shell:AppsFolder",nullptr,IID_PPV_ARGS(&apps)))||
       FAILED(apps->BindToHandler(nullptr,BHID_EnumItems,IID_PPV_ARGS(&items))))return list;
    ComPtr<IShellItem> item;
    while(list.size()<4096&&items->Next(1,item.ReleaseAndGetAddressOf(),nullptr)==S_OK){
        PWSTR name=nullptr;PIDLIST_ABSOLUTE id=nullptr;
        if(FAILED(item->GetDisplayName(SIGDN_NORMALDISPLAY,&name)))continue;
        wstring title(name);CoTaskMemFree(name);
        if(title.empty()||FAILED(SHGetIDListFromObject(item.Get(),&id)))continue;
        list.push_back({{App,title,{},Pidl(id,CoTaskMemFree)},lower(title)});
    }
    return list;
}
// Only open document types directly. Scripts, shortcuts and unknown types are revealed.
static bool revealOnly(const Target& t){
    if(t.kind!=Document)return false;
    auto dot=t.title.rfind('.');
    if(dot==wstring::npos)return true;
    auto ext=lower(t.title.substr(dot));
    static const wstring safe=L" .pdf .txt .md .csv .docx .xlsx .pptx .odt .ods .odp .png .jpg .jpeg .webp .avif .heic .gif .bmp .tif .tiff .mp4 .mkv .mov .webm .mp3 .wav .flac .m4a .ogg .zip ";
    return ext.find(' ')!=wstring::npos||safe.find(L" "+ext+L" ")==wstring::npos;
}
static bool open(const Target& t,bool reveal){
    if(t.kind==App){
        SHELLEXECUTEINFOW info{sizeof info};
        info.fMask=SEE_MASK_IDLIST|SEE_MASK_FLAG_NO_UI|SEE_MASK_NOASYNC;
        info.lpIDList=t.pidl.get();info.nShow=SW_SHOWNORMAL;
        return info.lpIDList&&ShellExecuteExW(&info);
    }
    if(reveal||revealOnly(t)){
        PIDLIST_ABSOLUTE id=nullptr;
        if(FAILED(SHParseDisplayName(t.path.c_str(),nullptr,&id,0,nullptr)))return false;
        HRESULT result=SHOpenFolderAndSelectItems(id,0,nullptr,0);
        CoTaskMemFree(id);return SUCCEEDED(result);
    }
    return (INT_PTR)ShellExecuteW(nullptr,L"open",t.path.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32;
}

// Store names and directory references only. No content reads or persistent filesystem database.
struct Catalog {
    struct File {unsigned parent,start;unsigned short size;bool directory,original;};
    std::vector<wstring> folders;
    std::vector<File> entries;
    struct Info {DWORD created,modified;unsigned long long size;};
    std::vector<Info> meta;
    std::vector<wchar_t> names;
    size_t characters=0;
    std::vector<HANDLE> changes;
    ULONGLONG built=0;
    bool limited=false;
    ~Catalog(){for(auto h:changes)FindCloseChangeNotification(h);}
    bool stale()const{
        if(!built||GetTickCount64()-built>120000)return true;
        for(auto h:changes)if(WaitForSingleObject(h,0)!=WAIT_TIMEOUT)return true;
        return false;
    }
    void add(unsigned parent,const wstring& name,bool dir){
        auto f=lower(name);
        // Store the display spelling immediately after the search key only if different.
        entries.push_back({parent,unsigned(names.size()),(unsigned short)name.size(),dir,f!=name});
        names.insert(names.end(),f.begin(),f.end());
        if(entries.back().original)names.insert(names.end(),name.begin(),name.end());
        characters+=name.size();
    }
    void build(const std::atomic<bool>& stop){
        for(auto h:changes)FindCloseChangeNotification(h);
        changes.clear();folders.clear();entries.clear();meta.clear();names.clear();characters=0;limited=false;built=0;
        for(auto id:{&FOLDERID_Desktop,&FOLDERID_Downloads,&FOLDERID_Documents,&FOLDERID_Pictures,&FOLDERID_Music,&FOLDERID_Videos}){
            PWSTR path=nullptr;
            if(FAILED(SHGetKnownFolderPath(*id,KF_FLAG_DONT_VERIFY,nullptr,&path)))continue;
            wstring root(path);CoTaskMemFree(path);
            if(root.size()<4||root[1]!=':'||GetDriveTypeW(root.substr(0,3).c_str())!=DRIVE_FIXED||
               std::find(folders.begin(),folders.end(),root)!=folders.end())continue;
            folders.push_back(root);
            HANDLE h=FindFirstChangeNotificationW(root.c_str(),TRUE,FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_DIR_NAME|
                FILE_NOTIFY_CHANGE_SIZE|FILE_NOTIFY_CHANGE_LAST_WRITE);
            if(h!=INVALID_HANDLE_VALUE)changes.push_back(h);
        }
        for(unsigned i=0;i<folders.size();i++){
            if(stop)return;
            auto dir=folders[i]+L"\\";
            WIN32_FIND_DATAW data{};
            auto h=FindFirstFileExW((L"\\\\?\\"+dir+L"*").c_str(),FindExInfoBasic,&data,FindExSearchNameMatch,nullptr,0);
            if(h==INVALID_HANDLE_VALUE)continue;
            do{
                if(stop)break;
                if(entries.size()>=65536||characters>=2096800||folders.size()>=12288){limited=true;break;}
                auto attr=data.dwFileAttributes;
                if(attr&(FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_HIDDEN)||data.cFileName[0]=='.')continue;
                bool folder=(attr&FILE_ATTRIBUTE_DIRECTORY)!=0;
                if(folder&&(attr&FILE_ATTRIBUTE_REPARSE_POINT))continue;
                if(!folder&&(attr&FILE_ATTRIBUTE_REPARSE_POINT)&&!IsReparseTagMicrosoft(data.dwReserved0))continue;
                wstring name(data.cFileName);
                if(folder){
                    if(name==L"node_modules"||name==L"__pycache__"||name==L"vendor"||name==L"target")continue;
                    folders.push_back(dir+name);
                }
                add(i,name,folder);
                auto seconds=[](FILETIME t){ULARGE_INTEGER v{t.dwLowDateTime,t.dwHighDateTime};
                    return DWORD(std::min(0xffffffffull,v.QuadPart/10000000>11644473600ull?v.QuadPart/10000000-11644473600ull:0ull));};
                meta.push_back({seconds(data.ftCreationTime),seconds(data.ftLastWriteTime),
                                (static_cast<unsigned long long>(data.nFileSizeHigh)<<32)|data.nFileSizeLow});
            }while(FindNextFileW(h,&data));
            FindClose(h);
            if(limited)break;
        }
        if(!stop)built=GetTickCount64();
    }
    Results find(const Query& q,const std::atomic<unsigned>& seq,unsigned token)const{
        Results found;
        for(size_t i=0;i<entries.size();i++){
            auto e=entries[i];
            if(seq!=token)break;
            std::wstring_view key(names.data()+e.start,e.size);
            int rank;
            unsigned long long order=0;
            if(q.intent.active){
                if(e.directory||i>=meta.size())continue;
                auto m=meta[i];
                if(!q.accepts(key,folders[e.parent],m.created,m.modified,m.size,rank,order))continue;
            }else{
                rank=q.score(key);if(rank<0)continue;
                if(rank>1)rank+=3;
            }
            std::wstring_view title(key.data()+(e.original?e.size:0),e.size);
            // Reject noncompetitive hits before allocating a path. Keep exact
            // title ties for the location and path tie-breakers in better().
            if(found.size()==12){
                const auto& last=found.back();
                const auto& tail=last.target.title;
                if(rank!=last.rank){if(rank>last.rank)continue;}
                else if(order!=last.order){if(order<last.order)continue;}
                else if(title.size()!=tail.size()?title.size()>tail.size():title>tail)continue;
            }
            auto path=folders[e.parent]+L"\\";path.append(title);
            insert(found,{{e.directory?Folder:Document,wstring(title),std::move(path),{}},rank,order});
        }
        return found;
    }
};

}
#include "Index.hpp"
namespace LocalSearch {
#include "EverythingSearch.hpp"
constexpr UINT expireTimer=17,warmTimer=18;
static void activityMatches(const Query& q,Results& results){
    bool boost=!q.intent.active&&!q.text.empty()&&q.scope!=Query::Apps;
    if(!q.intent.event&&!boost)return;
    for(auto& entry:FileActivity::load()){
        if(entry.event!=(boost?DWORD(FileActivity::Opened):q.intent.event))continue;
        wstring path(entry.path);
        if(path.size()<4||!EverythingSearch::local(path)||GetDriveTypeW(path.substr(0,3).c_str())!=DRIVE_FIXED)continue;
        auto slash=path.rfind(L'\\');
        auto name=path.substr(slash+1),folded=lower(name);
        if(!q.intent.matchesType(folded)||(!q.text.empty()&&q.score(folded)<0))continue;
        if(q.intent.drive&&towupper(path[0])!=q.intent.drive)continue;
        if(q.intent.downloads&&lower(path).find(L"download")==wstring::npos)continue;
        if(q.intent.obs&&lower(path).find(L"obs")==wstring::npos)continue;
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if(!GetFileAttributesExW((L"\\\\?\\"+path).c_str(),GetFileExInfoStandard,&data)||
            (data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))continue;
        if(!q.intent.matchesTime(entry.when,entry.when,(Index::Id(data.nFileSizeHigh)<<32)|data.nFileSizeLow))continue;
        if(q.intent.just&&Index::Id(entry.when)+900<q.intent.now&&!q.intent.historyOnly())continue;
        results.erase(std::remove_if(results.begin(),results.end(),[&](auto& m){return !_wcsicmp(m.target.path.c_str(),path.c_str());}),results.end());
        int rank=boost?std::max(1,q.score(folded)-3):0;
        insert(results,{{Document,name,path,{}},rank,entry.when});
    }
}
struct Session {
    std::mutex mutex;
    std::atomic<bool> stop{false};
    std::atomic<unsigned> seq{0};
    bool busy=false;
    wstring pending;
    HWND owner=nullptr;
    int source=0;
    Index::Engine index;
    std::unique_ptr<Catalog> catalog;
    Results documents;
    unsigned delivered=0;
    bool truncated=false;
    void work(){
        for(;;){
            std::unique_lock<std::mutex> lock(mutex);
            if(stop||pending.empty()){busy=false;return;}
            Query q(pending);unsigned token=seq;
            lock.unlock();
            if(stop||seq!=token)continue;
            Results matches;
            bool searchFiles=q.scope!=Query::Apps&&(q.text.size()>=2||q.intent.active);
            bool cap=false;
            if(searchFiles&&!q.intent.historyOnly()){
                EverythingSearch engine(q);
                DWORD missing=0;
                bool indexed=source==0&&index.find(q,seq,token,matches,missing);
                if(missing&&seq==token)PostMessageW(owner,Index::request,missing,0);
                if(indexed&&!missing){
                    catalog.reset();
                }else if(source==1&&!q.intent.active&&engine.run(seq,token)){
                    matches=std::move(engine.found);catalog.reset();
                }else if(!stop&&seq==token){
                    if(!catalog)catalog=std::make_unique<Catalog>();
                    if(catalog->stale())catalog->build(stop);
                    if(stop||seq!=token)continue;
                    auto local=catalog->find(q,seq,token);
                    if(!indexed)matches=std::move(local);
                    else for(auto& hit:local){
                        auto& path=hit.target.path;
                        if(path.size()<3||path[1]!=L':')continue;
                        auto drive=towupper(path[0]);
                        if(drive>=L'A'&&drive<=L'Z'&&(missing&(1u<<(drive-L'A'))))
                            insert(matches,std::move(hit));
                    }
                    cap=catalog->limited;
                }
            }
            if(searchFiles&&seq==token){
                activityMatches(q,matches);
                if(q.intent.recording&&q.intent.just&&!matches.empty()&&matches.front().rank<7)
                    matches.erase(std::remove_if(matches.begin(),matches.end(),[](auto& m){return m.rank>=7;}),matches.end());
            }
            lock.lock();
            if(stop||seq!=token)continue;
            delivered=token;documents=std::move(matches);truncated=cap;
            busy=false;
            if(searchFiles)PostMessageW(owner,ready,0,0);
            return;
        }
    }
    static DWORD WINAPI run(void* ptr){
        std::unique_ptr<std::shared_ptr<Session>> hold((std::shared_ptr<Session>*)ptr);
        auto hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        try{(*hold)->work();}catch(...){
            auto& self=**hold;std::lock_guard<std::mutex> lock(self.mutex);
            self.busy=false;self.delivered=self.seq.load();self.documents.clear();
            PostMessageW(self.owner,ready,0,0);
        }
        if(SUCCEEDED(hr))CoUninitialize();
        return 0;
    }
};
static std::shared_ptr<Session> session;
static AppsList brokerApps();
struct Applications {
    std::mutex mutex;
    std::shared_ptr<AppsList> list;
    bool busy=false;
    ULONGLONG loaded=0;
    HWND owner=nullptr;
    static DWORD WINAPI run(void* param){
        std::unique_ptr<std::shared_ptr<Applications>> holder((std::shared_ptr<Applications>*)param);
        auto& state=**holder;
        std::shared_ptr<AppsList> fresh;
        try{fresh=std::make_shared<AppsList>(brokerApps());}catch(...){}
        std::lock_guard<std::mutex> guard(state.mutex);
        if(fresh&&!fresh->empty())state.list=std::move(fresh);
        state.loaded=GetTickCount64();state.busy=false;
        PostMessageW(state.owner,ready,0,0);return 0;
    }
};
static std::shared_ptr<Applications> applications;
static std::shared_ptr<AppsList> loadApps(bool& loading){
    if(testing||!ring||!SearchUsage::enabled(SearchUsage::apps))return {};
    if(!applications){applications=std::make_shared<Applications>();applications->owner=ring;}
    auto& state=*applications;
    std::lock_guard<std::mutex> guard(state.mutex);
    if(!state.busy&&(!state.loaded||GetTickCount64()-state.loaded>(state.list?300000:15000))){
        auto p=new std::shared_ptr<Applications>(applications);
        state.busy=QueueUserWorkItem(Applications::run,p,WT_EXECUTEDEFAULT)!=0;
        if(!state.busy)delete p;
    }
    loading=state.busy;
    return state.list;
}
static void expire(){
    if(session){session->stop=true;++session->seq;}
    session.reset();
}
static void cancel(){
    if(!session)return;
    std::lock_guard<std::mutex> lock(session->mutex);
    session->pending.clear();++session->seq;
}
static Results search(const Query& q,const wstring& raw,bool& waiting,bool& limited){
    Results results;
    if((q.text.empty()&&!q.intent.active)||testing||!ring||!visible)return results;
    bool appsLoading=false;
    auto apps=q.scope==Query::FilesOnly?nullptr:loadApps(appsLoading);
    bool filesEnabled=q.scope!=Query::Apps&&(q.text.size()>=2||q.intent.active)&&SearchUsage::enabled(SearchUsage::files);
    if(!session){session=std::make_shared<Session>();session->owner=ring;session->source=SearchUsage::source;}
    auto& state=*session;
    std::unique_lock<std::mutex> lock(state.mutex);
    if(!filesEnabled){state.pending.clear();++state.seq;}
    else if(state.pending!=raw){
        state.pending=raw;++state.seq;
        SetTimer(ring,expireTimer,120000,nullptr);
        if(!state.busy){
            auto param=new std::shared_ptr<Session>(session);
            state.busy=QueueUserWorkItem(Session::run,param,WT_EXECUTEDEFAULT)!=0;
            if(!state.busy)delete param;
        }
    }

    if(state.delivered==state.seq){results=state.documents;limited=state.truncated;}
    waiting=appsLoading||(filesEnabled&&state.busy);
    lock.unlock();
    Results appHits;
    if(apps)for(auto& app:*apps){
        auto rank=q.score(app.folded);
        if(rank<0&&q.text.size()>=2&&q.text.size()<=6){
            wstring initials;bool start=true;
            for(auto ch:app.folded){if(start&&ch!=L' ')initials+=ch;start=ch==L' ';}
            if(initials==q.text)rank=11;
        }
        if(rank>=0)insert(appHits,{app.target,SearchUsage::adjust(rank,false,L"App:"+app.folded)});
    }
    if(q.scope==Query::FilesOnly)return results;
    // Keep apps independent of the file result cap. Only collapse identical
    // folder labels in blended search; file: still exposes every matching path.
    for(auto& m:results){
        if(m.target.kind==Folder&&std::any_of(appHits.begin(),appHits.end(),[&](auto& prior){
            return prior.target.kind==Folder&&!_wcsicmp(prior.target.title.c_str(),m.target.title.c_str());
        }))continue;
        appHits.push_back(std::move(m));
    }
    return appHits;
}
}
