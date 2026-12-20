#pragma once
#include <winioctl.h>
#include <unordered_map>
#include <unordered_set>
#include <string_view>
#include <cstring>
#include <cstddef>

// Per-user snapshots. Each chunk is independently searchable and has a compact
// inverted index of adjacent byte pairs. No resident database or service.
namespace LocalSearch::Index {
using Id=unsigned long long;
using Bytes=std::string;
using View=std::string_view;
constexpr DWORD magic=0x5849524f,version=5,buckets=2060,chunkSize=32768;
struct Header {
    DWORD signature=magic,format=version,serial=0,blocks=0;
    Id journal=0,start=0,count=0;
    DWORD dirs=0,table=0,bytes=0,reserved=0;
};
struct Directory {Id id;DWORD offset,length;};
struct Block {DWORD bytes,count,data,offset[buckets+1];};
// Pools fit in 24 bits. Use spare bits to reject broad matches before
// paging in their names. Length is in UTF-16 code units, saturated at 127.
struct Entry {DWORD name,parent;};
struct Meta {
    DWORD created=0,modified=0;
    Id size=0;
    static DWORD seconds(Id ft){
        constexpr Id epoch=116444736000000000ull;
        return ft<epoch?0:DWORD(std::min<Id>(0xffffffff,(ft-epoch)/10000000));
    }
    static Meta from(const FILE_ID_BOTH_DIR_INFO& info){
        return {seconds(info.CreationTime.QuadPart),seconds(info.LastWriteTime.QuadPart),Id(info.EndOfFile.QuadPart)};
    }
};
static_assert(sizeof(Meta)==16);
// Each non-directory entry has one record after the search postings.
// NTFS record number (48 bits) plus a count of 4 KiB units. Escape to
// exact bytes for unusual allocation units, compression and large files.
struct Allocation {
    Id key=0,bytes=0;
    void append(Bytes& stream)const{
        stream.append(reinterpret_cast<const char*>(&key),6);
        if(bytes%4096==0&&bytes/4096<255)stream.push_back(char(bytes/4096));
        else{stream.push_back(char(255));stream.append(reinterpret_cast<const char*>(&bytes),8);}
    }
    bool read(const char*& cursor,const char* end){
        if(end-cursor<7)return false;
        key=0;memcpy(&key,cursor,6);
        unsigned units=(unsigned char)cursor[6];cursor+=7;
        if(units==255){
            if(end-cursor<8)return false;
            memcpy(&bytes,cursor,8);cursor+=8;
        }else bytes=Id(units)*4096;
        return true;
    }
};
static DWORD pairKey(unsigned char a,unsigned char b){
    return ((a*257u+b)*2654435761u)>>21;
}
static void tag(Entry& e,View normalized,size_t size){
    e.name|=DWORD(std::min<size_t>(127,size))<<24;
    if(normalized.size()>=2)e.parent|=(pairKey(normalized[0],normalized[1])&255)<<24;
}
struct File {
    HANDLE h=INVALID_HANDLE_VALUE;
    File()=default;
    File(const File&)=delete;
    ~File(){close();}
    void close(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=INVALID_HANDLE_VALUE;}
    explicit operator bool()const{return h!=INVALID_HANDLE_VALUE;}
};
static Bytes utf8(std::wstring_view w){
    if(w.empty())return {};
    Bytes s(w.size()*3,0);
    s.resize(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,w.data(),int(w.size()),s.data(),int(s.size()),nullptr,nullptr));
    return s;
}
static wstring wide(View v){
    wstring w(v.size(),0);
    w.resize(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,v.data(),int(v.size()),w.data(),int(w.size())));
    return w;
}
template<class F> static void keys(View name,F emit){
    for(size_t i=1;i<name.size();++i)
        if(name[i]!=' '&&name[i-1]!=' ')emit(pairKey(name[i-1],name[i]));
}
static wstring base(){
    PWSTR p=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_DONT_VERIFY,nullptr,&p)))return {};
    wstring path(p);CoTaskMemFree(p);
    for(auto suffix:{L"\\Oryn",L"\\Index"}){
        path+=suffix;
        if(!CreateDirectoryW(path.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return {};
        if(GetFileAttributesW(path.c_str())&FILE_ATTRIBUTE_REPARSE_POINT)return {};
    }
    return path;
}
static wstring filename(wchar_t drive){auto p=base();return p.empty()?p:p+L"\\"+drive+L".oxi5";}
static std::vector<wchar_t> drives(){
    std::vector<wchar_t> list;
    auto mask=GetLogicalDrives();
    for(int i=0;i<26;++i)if(mask&(1u<<i)){
        wchar_t root[]={wchar_t('A'+i),':','\\',0},fs[32]{};
        if(GetDriveTypeW(root)==DRIVE_FIXED&&GetVolumeInformationW(root,nullptr,0,nullptr,nullptr,nullptr,fs,32)&&!_wcsicmp(fs,L"NTFS"))
            list.push_back(*root);
    }
    return list;
}
struct Volume {
    File handle;
    wstring root;
    DWORD serial=0;
    USN_JOURNAL_DATA journal{};
    bool open(wchar_t drive){
        root=wstring(1,drive)+L":\\";
        handle.h=CreateFileW(root.c_str(),GENERIC_READ,7,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        if(!handle||!GetFileInformationByHandle(handle.h,&info))return false;
        serial=info.dwVolumeSerialNumber;
        return refresh();
    }
    bool refresh(){
        DWORD n=0;
        return DeviceIoControl(handle.h,FSCTL_QUERY_USN_JOURNAL,nullptr,0,&journal,sizeof journal,&n,nullptr)!=0;
    }
    bool current(const Header& h)const{
        return serial==h.serial&&h.journal==journal.UsnJournalID&&h.start>=Id(journal.FirstUsn)&&h.start<=Id(journal.NextUsn);
    }
    bool changed(Id& cursor,std::unordered_set<Id>& dirty){
        struct Request {
            struct {USN StartUsn;DWORD ReasonMask,ReturnOnlyOnClose;Id Timeout,BytesToWaitFor,UsnJournalID;} r;
            WORD low,high;
        } in{};
        static_assert(offsetof(Request,low)==40);
        in.r.UsnJournalID=journal.UsnJournalID;
        in.r.ReasonMask=USN_REASON_FILE_CREATE|USN_REASON_FILE_DELETE|USN_REASON_RENAME_OLD_NAME|
                        USN_REASON_RENAME_NEW_NAME|USN_REASON_HARD_LINK_CHANGE|
                        USN_REASON_DATA_OVERWRITE|USN_REASON_DATA_EXTEND|USN_REASON_DATA_TRUNCATION|USN_REASON_BASIC_INFO_CHANGE|
                        USN_REASON_COMPRESSION_CHANGE|USN_REASON_REPARSE_POINT_CHANGE;
        in.low=in.high=2;
        // FSCTL_READ_UNPRIVILEGED_USN_JOURNAL returns parent IDs even when names are stripped.
        constexpr DWORD readChanges=CTL_CODE(FILE_DEVICE_FILE_SYSTEM,234,METHOD_NEITHER,FILE_ANY_ACCESS);
        alignas(8) BYTE buffer[65536];
        while(cursor<Id(journal.NextUsn)){
            in.r.StartUsn=cursor;
            DWORD n=0;
            if(!DeviceIoControl(handle.h,readChanges,&in,sizeof in,buffer,sizeof buffer,&n,nullptr)||n<8)return false;
            Id next;memcpy(&next,buffer,8);
            if(next<=cursor)return false;
            for(size_t i=8;i<n;){
                if(n-i<offsetof(USN_RECORD,FileName))return false;
                auto r=reinterpret_cast<const USN_RECORD*>(buffer+i);
                if(r->MajorVersion!=2||r->RecordLength<offsetof(USN_RECORD,FileName)||r->RecordLength>n-i||r->RecordLength%8)return false;
                dirty.insert(r->ParentFileReferenceNumber);
                // The old parent no longer lists a moved directory. Invalidate
                // its snapshot path as well, including descendants.
                if((r->FileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&
                   (r->Reason&(USN_REASON_RENAME_OLD_NAME|USN_REASON_RENAME_NEW_NAME|
                               USN_REASON_FILE_DELETE|USN_REASON_REPARSE_POINT_CHANGE|USN_REASON_BASIC_INFO_CHANGE)))
                    dirty.insert(r->FileReferenceNumber);
                if(dirty.size()>4096)return false;
                i+=r->RecordLength;
            }
            cursor=next;
        }
        return true;
    }
};
static bool skip(const wchar_t* name,DWORD attr){
    if(attr&(FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_REPARSE_POINT))return true;
    if(name[0]==L'.'&&(!name[1]||(name[1]==L'.'&&!name[2])))return true;
    return !_wcsicmp(name,L"$Recycle.Bin")||!_wcsicmp(name,L"System Volume Information");
}
static Id fileId(const BY_HANDLE_FILE_INFORMATION& info){return (Id(info.nFileIndexHigh)<<32)|info.nFileIndexLow;}
template<bool strict=false,class F> static bool scan(const wstring& path,Id& id,F visit){
    File folder;
    auto full=L"\\\\?\\"+path;
    folder.h=CreateFileW(full.c_str(),FILE_LIST_DIRECTORY,7,nullptr,OPEN_EXISTING,
                         FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    BY_HANDLE_FILE_INFORMATION info{};
    if(!folder||!GetFileInformationByHandle(folder.h,&info)||(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)||
       !(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(path.size()>3&&(info.dwFileAttributes&FILE_ATTRIBUTE_SYSTEM)))return true;
    id=fileId(info);
    alignas(8) BYTE buffer[32768];
    while(GetFileInformationByHandleEx(folder.h,FileIdBothDirectoryInfo,buffer,sizeof buffer)){
        DWORD pos=0;
        for(;;){
            auto item=(FILE_ID_BOTH_DIR_INFO*)(buffer+pos);
            wstring name(item->FileName,item->FileNameLength/2);
            if(!skip(name.c_str(),item->FileAttributes)){
                auto info=Meta::from(*item);
                Id bytes=std::max<LONGLONG>(0,item->AllocationSize.QuadPart);
                bool sub=(item->FileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;
                Id key=Id(item->FileId.QuadPart);
                if(!visit(name,sub,key,info,Allocation{key&0xffffffffffffull,bytes}))return false;
            }
            if(!item->NextEntryOffset)break;
            pos+=item->NextEntryOffset;
        }
    }
    return !strict||GetLastError()==ERROR_NO_MORE_FILES;
}

struct Snapshot {
    File disk,map;
    const char* bytes=nullptr;
    Header h{};
    void release(){if(bytes)UnmapViewOfFile(bytes);bytes=nullptr;}
    ~Snapshot(){release();}
    bool open(wchar_t drive){return openPath(filename(drive));}
    bool openPath(const wstring& path){
        disk.h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        LARGE_INTEGER size{};DWORD n=0;
        if(!disk||!GetFileSizeEx(disk.h,&size)||!ReadFile(disk.h,&h,sizeof h,&n,nullptr)||n!=sizeof h||
           h.signature!=magic||h.format!=version||h.bytes!=size.QuadPart||h.table<sizeof h||h.table%8||
           Id(h.table)+Id(h.dirs)*sizeof(Directory)!=h.bytes||h.blocks>h.table/sizeof(Block))return false;
        map.h=CreateFileMappingW(disk.h,nullptr,PAGE_READONLY,0,0,nullptr);
        if(map)bytes=(const char*)MapViewOfFile(map.h,FILE_MAP_READ,0,0,0);
        return bytes!=nullptr;
    }
    View directory(Id id)const{
        auto table=(const Directory*)(bytes+h.table);
        auto d=std::lower_bound(table,table+h.dirs,id,[](auto& a,Id b){return a.id<b;});
        if(d==table+h.dirs||d->id!=id||Id(d->offset)+d->length>=h.table)return {};
        return {bytes+d->offset,d->length};
    }
};
static bool validPath(const wstring& path,wchar_t drive){
    return path.size()>=3&&path[0]==drive&&path[1]==':'&&path[2]=='\\'&&
        path.find_first_of(L":*?\"<>|/",2)==wstring::npos&&path.find(L'\0')==wstring::npos&&
        path.find(L"\\..\\")==wstring::npos&&path.find(L"\\.\\")==wstring::npos;
}
struct Delta {
    Id start=0,cursor=0,journal=0;
    struct Change {wstring name,folded;bool folder;Meta meta;Allocation allocation;};
    struct Group {Id id=0;wstring path;std::vector<Change> items;};
    std::unordered_map<Bytes,Group> groups;
    std::unordered_set<wstring> replaced;
    size_t count=0;
    bool sync(Volume& v,const Snapshot& s,const std::atomic<unsigned>& seq,unsigned token){
        if(start!=s.h.start||journal!=s.h.journal){
            groups.clear();replaced.clear();count=0;start=cursor=s.h.start;journal=s.h.journal;
        }
        Id next=cursor;
        std::unordered_set<Id> dirty;
        if(!v.changed(next,dirty))return false;
        if(!dirty.empty()){
            // The session persists across queries. Never reuse an interrupted
            // replay; restart from the snapshot instead of a partial delta.
            struct Replay {
                Delta& delta;
                bool done=false;
                ~Replay(){if(!done)delta=Delta{};}
            } replay{*this};
            std::unordered_set<wstring> obsolete;
            std::vector<wstring> todo;
            std::unordered_map<wstring,Id> original;
            for(Id id:dirty){
                auto path=wide(s.directory(id));
                if(!path.empty()){original.emplace(path,id);todo.push_back(std::move(path));}
            }
            // Newly created directories have no entry in the base snapshot.
            for(auto& pair:groups)if(dirty.count(pair.second.id))todo.push_back(pair.second.path);
            std::unordered_set<wstring> seen;
            while(!todo.empty()){
                if(seq!=token)return false;
                auto path=std::move(todo.back());todo.pop_back();
                if(!validPath(path,v.root.front())||path.back()!='\\'||!seen.insert(path).second)continue;
                auto key=utf8(path);
                if(key.empty())return false;
                Group group;group.path=path;
                auto& prior=groups[key];
                if(groups.size()>4096)return false;
                if(!scan(path,group.id,[&](const wstring& name,bool folder,Id id,Meta info,Allocation allocated){
                    if(seq!=token||count-prior.items.size()+group.items.size()>=65536)return false;
                    group.items.push_back({name,lower(name),folder,info,allocated});
                    if(folder){
                        auto child=path+name+L"\\";
                        auto oldPath=s.directory(id);
                        if(oldPath!=utf8(child)){
                            if(!oldPath.empty())obsolete.insert(wide(oldPath));
                            todo.push_back(std::move(child));
                        }
                    }
                    return true;
                }))return false;
                auto old=original.find(path);
                if(old!=original.end()){
                    if(group.id!=old->second)replaced.insert(path);
                    else replaced.erase(path);
                }
                count=count-prior.items.size()+group.items.size();
                prior=std::move(group);
            }
            for(auto& path:obsolete){
                auto it=groups.find(utf8(path));
                if(it==groups.end()||!it->second.id||s.directory(it->second.id)==it->first)
                    replaced.insert(path);
            }
            // A case-only rename can still open under the old spelling.
            // Retire old descendants without discarding a replacement folder.
            for(auto& kv:groups)if(!kv.second.id)obsolete.insert(kv.second.path);
            for(auto& path:obsolete){
                auto i=groups.find(utf8(path));
                if(i!=groups.end()&&i->second.id&&s.directory(i->second.id)!=i->first)continue;
                for(auto& kv:groups)if(kv.second.id&&kv.second.path.rfind(path,0)==0){
                    count-=kv.second.items.size();kv.second.items.clear();kv.second.id=0;
                }
            }
            replay.done=true;
        }
        cursor=next;return true;
    }
};
}
