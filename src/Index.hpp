#pragma once
#include "IndexBuilder.hpp"
namespace LocalSearch::Index {
static bool rebuild(wchar_t drive,const std::atomic<bool>& stop){
    Volume v;
    auto path=filename(drive);
    if(path.empty()||!v.open(drive))return false;
    auto temp=path+L".tmp";
    // A previous process may have quit mid-build. Active writers deny deletion.
    if(GetFileAttributesW(temp.c_str())!=INVALID_FILE_ATTRIBUTES&&!DeleteFileW(temp.c_str()))return false;
    Builder writer;
    if(!writer.build(v,temp,stop)){
        if(writer.out){writer.out.close();DeleteFileW(temp.c_str());}
        return false;
    }
    writer.out.close();
    for(unsigned attempt=0;!stop&&attempt<7;attempt++){
        if(MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING))return true;
        auto reason=GetLastError();
        if(reason!=ERROR_SHARING_VIOLATION&&reason!=ERROR_ACCESS_DENIED)break;
        Sleep(20u<<attempt);
    }
    DeleteFileW(temp.c_str());return false;
}

struct Search {
    const Query& q;
    const std::atomic<unsigned>& seq;
    unsigned token;
    std::vector<DWORD> pairs;
    Results found;
    Search(const Query& query,const std::atomic<unsigned>& counter,unsigned ticket):q(query),seq(counter),token(ticket){
        keys(utf8(q.text),[&](DWORD hash){pairs.push_back(hash);});
        if(q.intent.type)pairs.push_back(2048+q.intent.type);
        if(q.intent.downloads)pairs.push_back(2057);
        if(q.intent.minimum>=1000000)pairs.push_back(2058);
        std::sort(pairs.begin(),pairs.end());pairs.erase(std::unique(pairs.begin(),pairs.end()),pairs.end());
    }
    int score(const wstring& folded)const{
        int rank=q.score(folded);
        if(rank>1)rank+=q.scope==Query::All?8:3;
        if(found.size()>=12&&(rank>found.back().rank||(rank==found.back().rank&&folded.size()>found.back().target.title.size())))return -1;
        return rank;
    }
    void offer(int rank,const wstring& title,const wstring& parent,bool folder,wchar_t drive,Id order=0){
        if(rank<0||title.empty()||title.find(L'\\')!=wstring::npos||parent.empty()||parent.back()!='\\')return;
        auto path=parent+title;
        if(!validPath(path,drive)||path.back()=='.'||path.back()==' ')return;
        Match m{{folder?Folder:Document,title,path,{}},rank,order};
        if(found.size()==12&&!better(m,found.back()))return;
        auto attr=GetFileAttributesW((L"\\\\?\\"+path).c_str());
        if(attr==INVALID_FILE_ATTRIBUTES||skip(title.c_str(),attr)||bool(attr&FILE_ATTRIBUTE_DIRECTORY)!=folder)return;
        insert(found,std::move(m));
    }
    bool possible(Meta m)const{
        const auto& f=q.intent;
        if(!f.matchesTime(m.created,m.modified,m.size))return false;
        if(found.size()<12)return true;
        int best=f.just&&f.recording&&Id(f.edited?m.modified:m.created)+900<f.now?7:3;
        if(found.back().rank!=best)return found.back().rank>best;
        Id order=f.large?m.size:f.edited?m.modified:f.downloads||f.screen||f.recording?m.created:std::max(m.created,m.modified);
        if(f.recording&&!f.large)order+=300;
        return order>=found.back().order;
    }
    void filtered(const wstring& name,const wstring& path,Meta m,wchar_t drive){
        int rank;Id order;
        if(!path.empty()&&q.accepts(lower(name),path,m.created,m.modified,m.size,rank,order))
            offer(rank,name,path,false,drive,order);
    }
    // Map one block at a time. Don't pin previously searched names while
    // the cursor moves through the index.
    struct Window {
        const char* data=nullptr;
        ~Window(){if(data)UnmapViewOfFile(data);}
    };
    bool run(wchar_t drive,Snapshot& s,const Delta& delta){
        s.release();
        const bool simple=q.text.find(' ')==wstring::npos&&q.text.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789.")==wstring::npos;
        auto needle=utf8(q.text);
        auto prefix=needle.size()>=2?(pairKey(needle[0],needle[1])&255):0;
        auto prefixRank=q.scope==Query::All?17:12;
        std::vector<Bytes> gone;
        for(auto& path:delta.replaced)gone.push_back(utf8(path));
        std::sort(gone.begin(),gone.end());
        size_t kept=0;
        for(auto& prefix:gone)if(!kept||prefix.rfind(gone[kept-1],0)!=0){
            if(&gone[kept]!=&prefix)gone[kept]=std::move(prefix);
            ++kept;
        }
        gone.resize(kept);
        auto changed=[&](View dir){
            if(!delta.groups.empty()&&delta.groups.count(Bytes(dir)))return true;
            auto it=std::upper_bound(gone.begin(),gone.end(),dir);
            return it!=gone.begin()&&dir.rfind(*std::prev(it),0)==0;
        };
        for(auto& d:delta.groups){
            if(seq!=token)return false;
            for(auto& item:d.second.items){
                if(q.intent.active){
                    if(!item.folder&&possible(item.meta))filtered(item.name,d.second.path,item.meta,drive);
                    continue;
                }
                auto rank=score(item.folded);
                if(rank>=0)offer(rank,item.name,d.second.path,item.folder,drive);
            }
        }
        DWORD pos=sizeof(Header);
        for(unsigned i=0;i<s.h.blocks;i++){
            if(seq!=token||s.h.table-pos<sizeof(Block))return false;
            DWORD aligned=pos&~65535u;
            DWORD lengthBytes=std::min(32ul*1024*1024,s.h.table-aligned);
            Window window{(const char*)MapViewOfFile(s.map.h,FILE_MAP_READ,0,aligned,lengthBytes)};
            if(!window.data)return false;
            auto base=window.data+(pos-aligned);
            auto& b=*(const Block*)base;
            if(b.count>chunkSize||b.bytes>lengthBytes-(pos-aligned)||b.bytes%8||b.data>b.bytes||
               b.data<sizeof(Block)+(sizeof(Entry)+sizeof(Meta))*b.count)return false;
            pos+=b.bytes;
            auto entries=(const Entry*)(base+sizeof(Block));
            auto meta=(const Meta*)(entries+b.count);
            auto ids=(const WORD*)(meta+b.count);
            auto pool=base+b.data;
            DWORD size=b.bytes-b.data,words=b.offset[buckets];
            if(words>DWORD((pool-(const char*)ids)/2))return false;
            DWORD begin=0,length=b.count;
            bool indexed=false;
            DWORD secondStart=0,secondLength=b.count;
            for(auto hash:pairs){
                auto a=b.offset[hash],end=b.offset[hash+1];
                if(a>end||end>words)return false;
                if(end-a<length){
                    secondStart=begin;secondLength=length;
                    begin=a;length=end-a;indexed=true;
                }else if(end-a<secondLength){secondStart=a;secondLength=end-a;}
            }
            auto read=[&](DWORD offset,size_t max)->View{
                if(offset>=size)return {};
                auto p=pool+offset;
                auto end=(const char*)memchr(p,0,std::min<size_t>(size-offset,max));
                return end?View(p,end-p):View{};
            };
            // Intersect the two rarest pair lists before touching full names.
            DWORD other=secondStart,otherEnd=secondStart+secondLength;
            for(DWORD j=0;j<length;j++){
                if(!(j&255)&&seq!=token)return false;
                DWORD k=indexed?ids[begin+j]:j;
                if(k>=b.count)return false;
                if(secondLength<b.count&&secondLength<length*20){
                    while(other<otherEnd&&ids[other]<k)++other;
                    if(other==otherEnd)break;
                    if(ids[other]!=k)continue;
                }
                auto e=entries[k];
                if(q.intent.active){
                    if(e.name>>31||!possible(meta[k]))continue;
                    auto raw=read(e.name&0xffffffu,1024);
                    auto dir=read(e.parent&0xffffffu,100000);
                    if(changed(dir))continue;
                    filtered(wide(raw),wide(dir),meta[k],drive);
                    continue;
                }
                DWORD chars=(e.name>>24)&127;
                if(simple&&found.size()==12&&found.back().rank<=prefixRank){
                    if(needle.size()>=2&&prefix!=(e.parent>>24))continue;
                    if(chars>q.text.size()&&(found.back().rank==1||chars>found.back().target.title.size()))continue;
                }
                auto text=read(e.name&0xffffffu,1024);
                if(simple&&found.size()==12&&found.back().rank<=prefixRank){
                    if(text.size()<needle.size())continue;
                    bool mismatch=false;
                    for(size_t x=0;x<needle.size();++x){
                        unsigned char c=text[x];
                        if(c>=128)break;
                        if(c>='A'&&c<='Z')c+=32;
                        if(c!=needle[x]){mismatch=true;break;}
                    }
                    if(mismatch)continue;
                    if(text.size()>needle.size()&&(found.back().rank==1||text.size()>found.back().target.title.size())&&
                       std::all_of(text.begin(),text.end(),[](unsigned char c){return c<128;}))continue;
                }
                auto title=wide(text);
                int rank=score(lower(title));if(rank<0)continue;
                auto dir=read(e.parent&0xffffffu,100000);
                if(changed(dir))continue;
                offer(rank,title,wide(dir),e.name>>31,drive);
            }
        }
        return pos==s.h.table;
    }
};

struct Engine {
    std::unordered_map<wchar_t,Delta> changes;
    std::vector<wchar_t> roots;
    ULONGLONG loaded=0;
    bool find(const Query& q,const std::atomic<unsigned>& seq,unsigned token,Results& result,DWORD& missing){
        if(!loaded||GetTickCount64()-loaded>30000){
            roots=drives();loaded=GetTickCount64();
        }
        Search search(q,seq,token);
        bool available=false;
        for(auto drive:roots){
            if(q.intent.drive&&q.intent.drive!=drive)continue;
            if(seq!=token)return false;
            Volume v;
            if(!v.open(drive))continue;
            Snapshot snapshot;
            if(!snapshot.open(drive)||!v.current(snapshot.h)||
               !changes[drive].sync(v,snapshot,seq,token)||!search.run(drive,snapshot,changes[drive])){
                if(seq!=token)return false;
                missing|=1u<<(drive-'A');
                continue;
            }
            available=true;
        }
        result=std::move(search.found);
        return available;
    }
};

// Retire only verified v4 caches, after the replacement is ready. Delete
// through the validated handle, never following links or racing a rename.
static void retireV4(wchar_t drive,DWORD serial){
    auto dir=base();if(dir.empty())return;
    auto path=dir+L"\\"+drive+L".oxi4";
    File old;
    old.h=CreateFileW(path.c_str(),GENERIC_READ|DELETE,FILE_SHARE_READ|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    Header h{};BY_HANDLE_FILE_INFORMATION info{};DWORD n=0;
    if(!old||!GetFileInformationByHandle(old.h,&info)||info.nNumberOfLinks!=1||
        (info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))||
        !ReadFile(old.h,&h,sizeof h,&n,nullptr)||n!=sizeof h||h.signature!=magic||h.format!=4||
        h.serial!=serial||info.nFileSizeHigh||info.nFileSizeLow!=h.bytes||
        Id(h.table)+Id(h.dirs)*sizeof(Directory)!=h.bytes)return;
    FILE_DISPOSITION_INFO remove{TRUE};
    SetFileInformationByHandle(old.h,FileDispositionInfo,&remove,sizeof remove);
}
// The worker exits after refreshing missing or expired volumes. Opening a
// search never waits on a build. A cancelled scan leaves the last snapshot intact.
constexpr UINT finished=WM_APP+168,request=WM_APP+169;
struct Job {
    HWND owner;
    DWORD force;
    std::atomic<bool> stop{false};
    static DWORD WINAPI run(void* ptr){
        std::unique_ptr<std::shared_ptr<Job>> holder((std::shared_ptr<Job>*)ptr);
        auto& work=**holder;
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
        DWORD failed=0;
        try{
            for(auto drive:drives()){
                if(work.stop)break;
                DWORD bit=1u<<(drive-'A');
                if(work.force&&!(work.force&bit))continue;
                Volume v;
                {
                    Snapshot s;
                    if(!v.open(drive))continue;
                    if(!work.force&&s.open(drive)&&v.current(s.h)){retireV4(drive,v.serial);continue;}
                }
                if(!rebuild(drive,work.stop))failed|=bit;
                else retireV4(drive,v.serial);
            }
        }catch(...){failed=~0u;}
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_NORMAL);
        PostMessageW(work.owner,finished,failed,0);
        return 0;
    }
};
static std::shared_ptr<Job> job;
static ULONGLONG nextTry=0;
static DWORD queued=0;
static void start(HWND owner,DWORD force=0){
    if(!owner)return;
    if(job){queued|=force&~job->force;return;}
    if(force&&GetTickCount64()<nextTry)return;
    job=std::make_shared<Job>();job->owner=owner;job->force=force;
    auto arg=new std::shared_ptr<Job>(job);
    if(!QueueUserWorkItem(Job::run,arg,WT_EXECUTELONGFUNCTION)){delete arg;job.reset();}
}
static void cancel(){queued=0;if(job)job->stop=true;}
}
