#pragma once
#include "FileIntent.hpp"
#include "IndexData.hpp"
#include <condition_variable>
#include <mutex>
#include <thread>
namespace LocalSearch::Index {
struct Builder {
    File out;
    Header head{};
    DWORD offset=0;
    std::vector<Directory> dirs;
    std::vector<Entry> entries;
    std::vector<Meta> metadata;
    std::vector<std::vector<WORD>> posting{buckets};
    Bytes pool,allocations;
    DWORD parent=0;
    bool inDownloads=false;
    bool write(const void* data,size_t n){
        if(!n)return true;
        if(n>0x7fffffff-offset)return false;
        DWORD done;
        if(!WriteFile(out.h,data,DWORD(n),&done,nullptr)||done!=n)return false;
        offset+=done;return true;
    }
    bool flush(){
        if(pool.empty())return true;
        Block b{};b.count=DWORD(entries.size());
        std::vector<WORD> ids;
        for(unsigned i=0;i<buckets;i++){
            b.offset[i]=DWORD(ids.size());
            auto& p=posting[i];ids.insert(ids.end(),p.begin(),p.end());p.clear();
        }
        b.offset[buckets]=DWORD(ids.size());
        b.data=DWORD(sizeof b+entries.size()*(sizeof(Entry)+sizeof(Meta))+ids.size()*2+allocations.size());
        pool.resize((pool.size()+7)&~size_t(7),0);
        b.bytes=b.data+DWORD(pool.size());
        if(b.bytes%8){pool.resize(pool.size()+8-b.bytes%8,0);b.bytes=b.data+DWORD(pool.size());}
        lastData=b.data;
        bool ok=write(&b,sizeof b)&&write(entries.data(),entries.size()*sizeof(Entry))&&
                write(metadata.data(),metadata.size()*sizeof(Meta))&&write(ids.data(),ids.size()*2)&&
                write(allocations.data(),allocations.size())&&write(pool.data(),pool.size());
        allocations.clear();
        entries.clear();metadata.clear();pool.clear();++head.blocks;return ok;
    }
    void addFolder(const wstring& path,Id id){
        auto bytes=utf8(path);
        parent=DWORD(pool.size());
        inDownloads=lower(path).find(L"download")!=wstring::npos;
        pool+=bytes;pool+='\0';
        dirs.push_back({id,parent,DWORD(bytes.size())});
    }
    void add(const wstring& name,bool folder,Meta info={},Allocation allocated={}){
        metadata.push_back(info);
        auto folded=lower(name);
        if(!folder){
            allocated.append(allocations);
            auto dot=folded.rfind('.');
            auto type=dot==folded.npos?Intent::Any:Intent::format(std::wstring_view(folded).substr(dot+1));
            if(type)posting[2048+type].push_back(WORD(entries.size()));
            if(inDownloads)posting[2057].push_back(WORD(entries.size()));
            if(info.size>=1000000)posting[2058].push_back(WORD(entries.size()));
        }
        auto normalized=utf8(folded);
        for(size_t i=1;i<normalized.size();++i){
            auto& p=posting[pairKey(normalized[i-1],normalized[i])];
            if(p.empty()||p.back()!=entries.size())p.push_back(WORD(entries.size()));
        }
        entries.push_back({DWORD(pool.size())|(folder?0x80000000u:0),parent});
        tag(entries.back(),normalized,name.size());
        pool+=utf8(name);pool+='\0';++head.count;
    }
    size_t firstDir=0;
    bool finishBlock(){
        DWORD begin=offset;
        if(!flush())return false;
        for(size_t i=firstDir;i<dirs.size();i++)dirs[i].offset+=begin+lastData;
        firstDir=dirs.size();return true;
    }
    DWORD lastData=0;
    bool build(Volume& v,const wstring& temp,const std::atomic<bool>& stop,unsigned workers=0){
        out.h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(!out||!write(&head,sizeof head))return false;
        head.serial=v.serial;head.journal=v.journal.UsnJournalID;head.start=v.journal.NextUsn;
        // Overlap directory reads, but maintain a single bounded posting list
        // and file writer. A worker never holds the queue lock during I/O.
        std::vector<wstring> stack{v.root};
        std::mutex queue,writer;
        std::condition_variable wake;
        unsigned active=0;
        std::atomic<bool> failed{false};
        auto worker=[&]{
            try{
                struct Row {wstring name;bool folder;Meta meta;Allocation allocation;};
                std::vector<Row> batch;batch.reserve(256);
                std::vector<wstring> children;
                for(;;){
                    wstring path;
                    {
                        std::unique_lock<std::mutex> lock(queue);
                        wake.wait(lock,[&]{return !stack.empty()||!active||failed||stop;});
                        if(stack.empty()||failed||stop)return;
                        path=std::move(stack.back());stack.pop_back();++active;
                    }
                    Id id=0;
                    bool written=false;
                    DWORD folderBlock=0,folderOffset=0;
                    bool folderDownloads=false;
                    auto emit=[&]{
                        if(!id||(written&&batch.empty()))return true;
                        std::lock_guard<std::mutex> lock(writer);
                        // Reuse the directory record when another reader
                        // wrote between batches but the block is still open.
                        bool added=written&&folderBlock==head.blocks;
                        if(added){parent=folderOffset;inDownloads=folderDownloads;}
                        for(auto& r:batch){
                            if(entries.size()==chunkSize||pool.size()>8*1024*1024){
                                if(!finishBlock())return false;
                                added=false;
                            }
                            if(!added){addFolder(path,id);added=true;}
                            add(r.name,r.folder,r.meta,r.allocation);
                        }
                        if(!added){
                            if(pool.size()>8*1024*1024&&!finishBlock())return false;
                            addFolder(path,id);
                        }
                        folderBlock=head.blocks;folderOffset=parent;folderDownloads=inDownloads;
                        written=true;batch.clear();return true;
                    };
                    bool ok=path.size()>32000||scan(path,id,[&](const wstring& name,bool folder,Id,Meta meta,Allocation a){
                        if(stop||failed)return false;
                        batch.push_back({name,folder,meta,a});
                        if(folder)children.push_back(path+name+L"\\");
                        return batch.size()<256||emit();
                    });
                    if(!ok||!emit())failed=true;
                    bool notify;
                    {
                        std::lock_guard<std::mutex> lock(queue);
                        for(auto& child:children)stack.push_back(std::move(child));
                        --active;
                        notify=!children.empty()||!active||failed||stop;
                    }
                    children.clear();
                    if(notify)wake.notify_all();
                }
            }catch(...){
                {std::lock_guard<std::mutex> lock(queue);failed=true;}
                wake.notify_all();
            }
        };
        if(!workers)workers=std::clamp(std::thread::hardware_concurrency()*2/3,1u,8u);
        if(stop)return false;
        std::vector<std::thread> readers;readers.reserve(workers-1);
        for(unsigned i=1;i<workers;i++){
            try{readers.emplace_back([&]{SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);worker();});}
            catch(...){break;}
        }
        worker();
        for(auto& reader:readers)reader.join();
        if(failed||stop)return false;
        if(!v.refresh()||!v.current(head))return false;
        return finish();
    }
    bool finish(){
        if(!finishBlock()||dirs.empty())return false;
        std::sort(dirs.begin(),dirs.end(),[](auto a,auto b){return a.id<b.id;});
        head.table=offset;head.dirs=DWORD(dirs.size());
        if(!write(dirs.data(),dirs.size()*sizeof(Directory)))return false;
        head.bytes=offset;
        if(SetFilePointer(out.h,0,nullptr,FILE_BEGIN)!=0)return false;
        offset=0;return write(&head,sizeof head);
    }
};

}
