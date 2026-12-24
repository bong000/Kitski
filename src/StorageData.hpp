#pragma once
#include "IndexData.hpp"
#include <array>
#include <ctime>
namespace Storage {
namespace ix=LocalSearch::Index;
using Size=ix::Id;
enum Mode {Contents,FilesBySize,Recent,Types,Old,Folders};
constexpr const wchar_t* labels[]={L"Videos",L"Images",L"Audio",L"Documents",L"Archives",L"Apps",L"Disk images",L"Other"};
static constexpr Size extCode(ix::View ext){
    Size code=0;
    for(unsigned char c:ext)code=(code<<8)|(c>='A'&&c<='Z'?c+32:c);
    return code;
}
static int category(ix::View name){
    auto p=name.rfind('.');
    if(p==name.npos||name.size()-p>7)return 7;
    switch(extCode(name.substr(p+1))){
        case extCode("mp4"):case extCode("mov"):case extCode("mkv"):case extCode("avi"):case extCode("webm"):case extCode("wmv"):case extCode("flv"):case extCode("m4v"):case extCode("mts"):case extCode("mpg"):case extCode("mpeg"):return 0;
        case extCode("jpeg"):case extCode("jpg"):case extCode("png"):case extCode("gif"):case extCode("webp"):case extCode("svg"):case extCode("avif"):case extCode("heic"):case extCode("tiff"):case extCode("bmp"):case extCode("raw"):case extCode("psd"):case extCode("dng"):return 1;
        case extCode("mp3"):case extCode("wav"):case extCode("m4a"):case extCode("flac"):case extCode("ogg"):case extCode("aac"):case extCode("opus"):case extCode("aiff"):return 2;
        case extCode("pdf"):case extCode("doc"):case extCode("docx"):case extCode("txt"):case extCode("md"):case extCode("ppt"):case extCode("pptx"):case extCode("xls"):case extCode("xlsx"):case extCode("csv"):case extCode("rtf"):case extCode("odt"):case extCode("epub"):return 3;
        case extCode("zip"):case extCode("7z"):case extCode("rar"):case extCode("gz"):case extCode("tar"):case extCode("xz"):case extCode("bz2"):case extCode("cab"):case extCode("zst"):return 4;
        case extCode("exe"):case extCode("dll"):case extCode("msi"):case extCode("msix"):case extCode("appx"):case extCode("sys"):case extCode("pyd"):return 5;
        case extCode("iso"):case extCode("vhd"):case extCode("vhdx"):case extCode("img"):case extCode("vmdk"):case extCode("vdi"):return 6;
        default:return 7;
    }
}
struct Request {
    Str root;
    bool disk=false,useIndex=true;
};
struct Item {
    Str name,path;
    Size size=0,count=0;
    bool folder=false;
    int type=-1;
    Size logical=0;
    bool showBoth()const{
        auto larger=max(size,logical),smaller=min(size,logical);
        return !folder&&type<0&&larger-smaller>=4096&&larger-smaller>=larger/20;
    }
};
static bool bigger(const Item& a,const Item& b){return a.size>b.size;}
struct List {
    vector<Item> items;
    Size size=0,count=0;
    void file(const Str& dir,ix::View name,Size n,Size logical){
        size+=n;count++;
        if(!n)return;
        constexpr size_t cap=180;
        if(items.size()==cap&&n<=items.front().size)return;
        auto s=ix::wide(name);
        if(s.empty()||s.find_first_of(L"\\/:*?\"<>|")!=Str::npos||s.find(L'\0')!=Str::npos)return;
        if(items.size()==cap){
            pop_heap(items.begin(),items.end(),bigger);items.pop_back();
        }
        items.push_back({s,dir+s,n,1,false,-1,logical});
        push_heap(items.begin(),items.end(),bigger);
    }
    void add(const Item& a){if(a.size)items.push_back(a);size+=a.size;count+=a.count;}
    void finish(){
        sort(items.begin(),items.end(),bigger);
        if(items.size()>256)items.resize(256);
    }
};
struct Report {
    array<List,6> lists;
    array<List,8> byType;
    Size skipped=0;
    bool indexed=false;
    Str error;
    size_t retainedBytes()const{
        size_t bytes=sizeof(*this);
        auto count=[&](const List& list){
            bytes+=list.items.capacity()*sizeof(Item);
            for(const auto& item:list.items)
                bytes+=(item.name.capacity()+item.path.capacity()+2)*sizeof(wchar_t);
        };
        for(auto& list:lists)count(list);
        for(auto& list:byType)count(list);
        return bytes;
    }
};
struct Progress {
    atomic<unsigned> epoch{1},visited{0};
    atomic<Size> measured{0};
};
static bool valid(const Str& path,wchar_t drive){
    if(!ix::validPath(path,drive))return false;
    for(size_t i=3;i<path.size();){
        auto end=path.find(L'\\',i);
        if(end==i)return false;
        if(end==Str::npos)end=path.size();
        if(path[end-1]=='.'||path[end-1]==' ')return false;
        i=end+1;
    }
    return true;
}
struct Collector {
    Request req;
    Progress& progress;
    unsigned token;
    Report out;
    map<Str,Item> children;
    Item* parent=nullptr;
    Str dir;
    array<Item,8> kinds{};
    DWORD now=DWORD(time(nullptr));
    unsigned seen=0;
    // Allocate a bit per visited record, in sparse pages. Scope the set to
    // this folder so a hard link is still visible when opened separately.
    unordered_map<Size,array<Size,64>> allocated;
    bool first(Size key){
        if(!key)return true;
        Size bit=1ull<<(key%64);
        auto& word=allocated[key>>12][(key>>6)&63];
        if(word&bit)return false;
        word|=bit;
        return true;
    }
    void indexedFile(ix::View name,ix::Meta meta,ix::Allocation allocation){
        auto logical=meta.size;
        if(req.disk){
            if(!first(allocation.key))return;
            meta.size=allocation.bytes;
        }
        file(name,meta,logical);
    }
    bool stopped()const{return progress.epoch!=token;}
    bool enter(Str path){
        dir.clear();parent=nullptr;
        if(path.size()<req.root.size()||_wcsnicmp(path.c_str(),req.root.c_str(),req.root.size())||
            path.back()!='\\'||!valid(path,req.root.front()))return false;
        dir=move(path);
        if(dir.size()>req.root.size()){
            Str key=dir.substr(req.root.size(),dir.find('\\',req.root.size())-req.root.size());
            auto result=children.try_emplace(key);
            parent=&result.first->second;
            if(result.second)*parent={key,req.root+key,0,0,true};
        }
        return true;
    }
    void file(ix::View name,ix::Meta m,Size logical=~Size(0)){
        if(logical==~Size(0))logical=m.size;
        if(name.empty()||name.find('\\')!=name.npos||name.back()=='.'||name.back()==' ')return;
        if((++seen&2047)==0){
            progress.visited=seen;progress.measured=out.lists[FilesBySize].size;
        }
        int k=category(name);
        out.byType[k].file(dir,name,m.size,logical);
        auto n=m.size;
        kinds[k].size+=n;kinds[k].count++;
        if(parent){parent->size+=n;parent->count++;}
        else out.lists[Contents].file(dir,name,n,logical);
        out.lists[FilesBySize].file(dir,name,n,logical);
        if(m.created>=now-7*86400&&m.created<=now)out.lists[Recent].file(dir,name,n,logical);
        if(m.modified&&m.modified<=now-365*86400)out.lists[Old].file(dir,name,n,logical);
    }
    Report finish(){
        for(auto& kv:children){
            out.lists[Contents].add(kv.second);
            out.lists[Folders].add(kv.second);
        }
        for(int i=0;i<8;i++){
            kinds[i].name=labels[i];kinds[i].type=i;
            out.lists[Types].add(kinds[i]);
        }
        for(auto& a:out.lists)a.finish();
        for(auto& a:out.byType)a.finish();
        return move(out);
    }
    // NTFS may still list the pre-write length for another link to a
    // changed file. Only open a handle when directory entries disagree.
    void reconcile(ix::Delta& delta){
        unordered_map<Size,ix::Delta::Change*> firstLink;
        unordered_set<Size> conflicts;
        for(auto& kv:delta.groups)for(auto& item:kv.second.items){
            if(item.folder||!item.allocation.key)continue;
            auto key=item.allocation.key;
            auto [i,inserted]=firstLink.emplace(key,&item);
            if(inserted||conflicts.count(key))continue;
            auto& prior=*i->second;
            if(prior.meta.size==item.meta.size&&prior.allocation.bytes==item.allocation.bytes)continue;
            auto path=L"\\\\?\\"+kv.second.path+item.name;
            ix::File handle;
            handle.h=CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,7,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
            FILE_STANDARD_INFO info{};BY_HANDLE_FILE_INFORMATION id{};
            if(handle&&GetFileInformationByHandle(handle.h,&id)&&(ix::fileId(id)&0xffffffffffffull)==key&&
                GetFileInformationByHandleEx(handle.h,FileStandardInfo,&info,sizeof info)){
                prior.meta.size=info.EndOfFile.QuadPart;prior.allocation.bytes=info.AllocationSize.QuadPart;
                conflicts.insert(key);
            }
        }
        if(!conflicts.empty())for(auto& kv:delta.groups)for(auto& item:kv.second.items){
            if(item.folder||!conflicts.count(item.allocation.key))continue;
            auto& actual=*firstLink.at(item.allocation.key);
            item.meta.size=actual.meta.size;item.allocation.bytes=actual.allocation.bytes;
        }
    }
    bool snapshot(const wstring& source={}){
        wchar_t drive=req.root.front();
        ix::Snapshot s;ix::Volume v;ix::Delta changes;
        if(!(source.empty()?s.open(drive):s.openPath(source))||!v.open(drive)||!v.current(s.h)||!changes.sync(v,s,progress.epoch,token))return false;
        s.release();
        reconcile(changes);
        auto prefix=ix::utf8(req.root);
        bool ascii=prefix.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 :._-\\")==string::npos;
        unordered_set<ix::View> changed;
        for(auto& kv:changes.groups)changed.insert(kv.first);
        set<Str> gone;
        for(auto& kv:changes.groups)if(!kv.second.id)gone.insert(kv.second.path);
        for(auto& kv:changes.groups){
            auto& a=kv.second;
            if(!a.id||!enter(a.path))continue;
            for(auto& e:a.items)if(!e.folder)indexedFile(ix::utf8(e.name),e.meta,e.allocation);
        }
        // Reused paths can have live entries above but stale descendants
        // in the base snapshot. Suppress only the snapshot subtree.
        gone.insert(changes.replaced.begin(),changes.replaced.end());
        // Retain only outermost deleted directory prefixes.
        for(auto i=gone.begin();i!=gone.end();){
            auto j=std::next(i);
            while(j!=gone.end()&&j->rfind(*i,0)==0)j=gone.erase(j);
            i=j;
        }
        auto removed=[&](const Str& path){
            if(gone.empty())return false;
            auto it=gone.upper_bound(path);
            return it!=gone.begin()&&path.rfind(*prev(it),0)==0;
        };
        DWORD pos=sizeof(ix::Header);
        for(DWORD block=0;block<s.h.blocks;block++){
            if(stopped()||s.h.table-pos<sizeof(ix::Block))return false;
            DWORD start=pos&~65535u,len=min(32ul<<20,s.h.table-start);
            struct Window{const char* p;~Window(){if(p)UnmapViewOfFile(p);}};
            Window win{(const char*)MapViewOfFile(s.map.h,FILE_MAP_READ,0,start,len)};
            if(!win.p)return false;
            auto base=win.p+(pos-start);
            auto& b=*(const ix::Block*)base;
            if(b.count>ix::chunkSize||b.bytes>len-(pos-start)||b.bytes%8||b.data>b.bytes||
               b.data<sizeof b+(sizeof(ix::Entry)+sizeof(ix::Meta))*b.count)return false;
            auto entries=(const ix::Entry*)(base+sizeof b);
            auto meta=(const ix::Meta*)(entries+b.count);
            auto cursor=(const char*)(meta+b.count);
            auto end=base+b.data;
            if(b.offset[ix::buckets]>size_t(end-cursor)/2)return false;
            cursor+=2*b.offset[ix::buckets];
            auto read=[&](DWORD off,DWORD limit)->ix::View{
                if(off>=b.bytes-b.data)return {};
                auto a=base+b.data+off,end=(const char*)memchr(a,0,min(limit,b.bytes-b.data-off));
                return end?ix::View(a,end-a):ix::View{};
            };
            DWORD last=~0u;bool match=false;
            for(DWORD j=0;j<b.count;j++){
                if(!(j&2047)&&stopped())return false;
                auto e=entries[j];if(e.name>>31)continue;
                ix::Allocation allocation;
                if(req.disk&&!allocation.read(cursor,end))return false;
                DWORD p=e.parent&0xffffff;
                if(p!=last){
                    last=p;auto parentName=read(p,100000);
                    bool outside=ascii&&req.root.size()>3&&parentName.size()>=prefix.size()&&
                        memcmp(parentName.data(),prefix.data(),prefix.size())&&
                        _strnicmp(parentName.data(),prefix.data(),prefix.size())&&
                        none_of(parentName.begin(),parentName.begin()+prefix.size(),[](unsigned char c){return c>=128;});
                    match=!outside&&!parentName.empty()&&!changed.count(parentName)&&
                        enter(ix::wide(parentName))&&!removed(dir);
                }
                if(match)indexedFile(read(e.name&0xffffff,1024),meta[j],allocation);
            }
            if(req.disk&&cursor!=end)return false;
            pos+=b.bytes;
        }
        out.indexed=true;return true;
    }
    void walk(){
        vector<Str> pending{req.root};
        ix::Delta batch;
        auto& group=batch.groups[""];
        auto flush=[&]{
            if(group.items.size()>1)reconcile(batch);
            for(auto& e:group.items)indexedFile(ix::utf8(e.name),e.meta,e.allocation);
            group.items.clear();
        };
        while(!pending.empty()&&!stopped()){
            auto path=move(pending.back());pending.pop_back();
            if(!enter(move(path)))continue;
            ix::Id folder=0;
            group.path=dir;
            auto accept=[&](const Str& name,bool sub,Size,ix::Meta meta,ix::Allocation allocation){
                if(stopped())return false;
                if(sub)pending.push_back(dir+name+L"\\");
                else {
                    group.items.push_back({name,{},false,meta,allocation});
                    if(group.items.size()==4096)flush();
                }
                return true;
            };
            bool ok=ix::scan<true>(dir,folder,accept);
            flush();
            if(!ok||!folder)out.skipped++;
        }
    }
};
static Report run(Request req,Progress& state,unsigned token){
    if(req.useIndex){
        Collector fast{req,state,token};
        if(fast.snapshot())return fast.finish();
    }
    if(state.epoch!=token)return {};
    state.visited=0;
    Collector live{req,state,token};
    live.walk();return live.finish();
}
}
