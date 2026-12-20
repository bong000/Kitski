#pragma once
#include <sherrors.h>
namespace Storage {
static bool safeLocal(const Str& path){
    if(path.size()<3||path.front()<'A'||path.front()>'Z'||!valid(path,path.front()))return false;
    auto root=path.substr(0,3);wchar_t fsName[32]{};
    if(GetDriveTypeW(root.c_str())!=DRIVE_FIXED||!GetVolumeInformationW(root.c_str(),nullptr,0,nullptr,nullptr,nullptr,fsName,32)||_wcsicmp(fsName,L"NTFS"))return false;
    for(size_t i=3;i<path.size();){
        auto end=path.find('\\',i);
        if(GetFileAttributesW(path.substr(0,end).c_str())&FILE_ATTRIBUTE_REPARSE_POINT)return false;
        if(end==Str::npos)break;
        i=end+1;
    }
    return true;
}
// Validate the whole batch before queueing any items.
struct RecycleGuard {
    vector<Str> roots,trees;
    static bool within(const Str& path,const Str& root){
        return !root.empty()&&path.size()>=root.size()&&
            CompareStringOrdinal(path.data(),int(root.size()),root.data(),int(root.size()),TRUE)==CSTR_EQUAL&&
            (path.size()==root.size()||root.back()=='\\'||path[root.size()]=='\\');
    }
    RecycleGuard(){
        auto known=[](const GUID& id){
            PWSTR raw=nullptr;Str p;
            if(SUCCEEDED(SHGetKnownFolderPath(id,KF_FLAG_DONT_VERIFY,nullptr,&raw))){p=raw;CoTaskMemFree(raw);}
            while(p.size()>3&&p.back()=='\\')p.pop_back();
            return p;
        };
        for(auto id:{&FOLDERID_Profile,&FOLDERID_Public,&FOLDERID_Desktop,&FOLDERID_Documents,
            &FOLDERID_Downloads,&FOLDERID_Pictures,&FOLDERID_Music,&FOLDERID_Videos,&FOLDERID_OneDrive,
            &FOLDERID_PublicDesktop,&FOLDERID_PublicDocuments,&FOLDERID_PublicDownloads,&FOLDERID_PublicPictures,
            &FOLDERID_PublicMusic,&FOLDERID_PublicVideos,&FOLDERID_SavedGames,&FOLDERID_Favorites}){
            roots.push_back(known(*id));
        }
        for(auto id:{&FOLDERID_Windows,&FOLDERID_ProgramFiles,&FOLDERID_ProgramFilesX86,
            &FOLDERID_ProgramData,&FOLDERID_LocalAppData,&FOLDERID_RoamingAppData,&FOLDERID_LocalAppDataLow})
            trees.push_back(known(*id));
        trees.push_back(home.wstring());
    }
    bool allowed(const Item& a)const{
        auto& p=a.path;
        if(p.size()<=3||p.back()=='\\'||p.size()>=MAX_PATH||!valid(p,p.front()))return false;
        auto rel=lower(p.substr(3));
        if(a.folder&&rel.find('\\')==Str::npos)return false;
        for(auto name:{L"windows",L"program files",L"program files (x86)",L"programdata",L"windowsapps",
            L"system volume information",L"$recycle.bin",L"recovery",L"boot",L"efi",L"windows.old",L"msocache"})
            if(within(rel,name))return false;
        if(within(rel,L"users")&&a.folder&&rel.find('\\',6)==Str::npos)return false;
        if((L"\\"+rel+L"\\").find(L"\\appdata\\")!=Str::npos)return false;
        for(auto& root:roots)if(within(root,p))return false;
        for(auto& tree:trees)if(within(p,tree)||within(tree,p))return false;
        return true;
    }
    struct Target {Item item;Size id;DWORD serial;FILETIME created,modified;};
    static bool identify(const Item& a,Target& target){
        if(!safeLocal(a.path))return false;
        ix::File f;
        f.h=CreateFileW(a.path.c_str(),FILE_READ_ATTRIBUTES,7,nullptr,OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr);
        BY_HANDLE_FILE_INFORMATION info{};
        wchar_t name[MAX_PATH+8]{};
        if(!f||!GetFileInformationByHandle(f.h,&info)||
            (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_HIDDEN))||
            bool(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=a.folder)return false;
        DWORD n=GetFinalPathNameByHandleW(f.h,name,DWORD(size(name)),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
        if(!n||n>=size(name)||_wcsicmp(name,(L"\\\\?\\"+a.path).c_str()))return false;
        target={a,ix::fileId(info),info.dwVolumeSerialNumber,info.ftCreationTime,info.ftLastWriteTime};return true;
    }
    static bool unchanged(const Target& t){
        Target now;
        return identify(t.item,now)&&t.id==now.id&&t.serial==now.serial&&
            !CompareFileTime(&t.created,&now.created)&&!CompareFileTime(&t.modified,&now.modified);
    }
    vector<Target> prepare(const vector<Item>& items){
        vector<Target> out;
        for(auto& a:items){
            require(a.path.size()<MAX_PATH,L"Path too long for the Recycle Bin. No items were moved.");
            for(auto& previous:out)
                require(!within(previous.item.path,a.path)&&!within(a.path,previous.item.path),
                        L"Select each item or its parent folder only once.");
            require(allowed(a),L"Protected location: "+a.name+L". No items were moved.");
            Target target;
            require(identify(a,target),L"Protected or unavailable: "+a.name+L". Refresh Storage and check the selection.");
            out.push_back(move(target));
        }
        return out;
    }
};
// Reject shell operations that switch from recycling to permanent removal.
struct BinSink final:IFileOperationProgressSink {
    const vector<RecycleGuard::Target>& batch;
    explicit BinSink(const vector<RecycleGuard::Target>& items):batch(items){}
    ULONG done=0;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** p)override{
        if(!p)return E_POINTER;
        *p=nullptr;if(iid!=IID_IUnknown&&iid!=IID_IFileOperationProgressSink)return E_NOINTERFACE;
        *p=this;AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return 2;}
    ULONG STDMETHODCALLTYPE Release()override{return 1;}
    HRESULT STDMETHODCALLTYPE PreDeleteItem(DWORD flags,IShellItem* item)override{
        if(!(flags&TSF_DELETE_RECYCLE_IF_POSSIBLE)||!item)return E_ABORT;
        PWSTR raw=nullptr;
        if(FAILED(item->GetDisplayName(SIGDN_FILESYSPATH,&raw)))return E_ABORT;
        HRESULT hr=E_ABORT;
        try{for(auto& t:batch)if(!_wcsicmp(raw,t.item.path.c_str())&&RecycleGuard::unchanged(t)){hr=S_OK;break;}}
        catch(...){}
        CoTaskMemFree(raw);return hr;
    }
    HRESULT STDMETHODCALLTYPE PostDeleteItem(DWORD,IShellItem*,HRESULT result,IShellItem*)override{
        if(result==S_OK||result==COPYENGINE_S_DONT_PROCESS_CHILDREN)++done;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE StartOperations()override{return S_OK;}
    HRESULT STDMETHODCALLTYPE FinishOperations(HRESULT)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE PreRenameItem(DWORD,IShellItem*,LPCWSTR)override{return E_ABORT;}
    HRESULT STDMETHODCALLTYPE PostRenameItem(DWORD,IShellItem*,LPCWSTR,HRESULT,IShellItem*)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE PreMoveItem(DWORD,IShellItem*,IShellItem*,LPCWSTR)override{return E_ABORT;}
    HRESULT STDMETHODCALLTYPE PostMoveItem(DWORD,IShellItem*,IShellItem*,LPCWSTR,HRESULT,IShellItem*)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE PreCopyItem(DWORD,IShellItem*,IShellItem*,LPCWSTR)override{return E_ABORT;}
    HRESULT STDMETHODCALLTYPE PostCopyItem(DWORD,IShellItem*,IShellItem*,LPCWSTR,HRESULT,IShellItem*)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE PreNewItem(DWORD,IShellItem*,LPCWSTR)override{return E_ABORT;}
    HRESULT STDMETHODCALLTYPE PostNewItem(DWORD,IShellItem*,LPCWSTR,LPCWSTR,DWORD,HRESULT,IShellItem*)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE UpdateProgress(UINT,UINT)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE ResetTimer()override{return S_OK;}
    HRESULT STDMETHODCALLTYPE PauseTimer()override{return S_OK;}
    HRESULT STDMETHODCALLTYPE ResumeTimer()override{return S_OK;}
};
static bool toBin(HWND owner,const vector<RecycleGuard::Target>& batch,ULONG* completed=nullptr){
    if(batch.empty())return false;
    BinSink guard(batch);
    ComPtr<IFileOperation> op;BOOL aborted=TRUE;
    if(FAILED(CoCreateInstance(CLSID_FileOperation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&op)))||
       FAILED(op->SetOwnerWindow(owner))||
       FAILED(op->SetOperationFlags(FOFX_RECYCLEONDELETE|FOF_ALLOWUNDO|FOF_WANTNUKEWARNING|FOF_NOERRORUI|FOFX_EARLYFAILURE)))return false;
    for(auto& t:batch){
        ComPtr<IShellItem> file;
        if(!RecycleGuard::unchanged(t)||
           FAILED(SHCreateItemFromParsingName(t.item.path.c_str(),nullptr,IID_PPV_ARGS(&file)))||
           FAILED(op->DeleteItem(file.Get(),&guard)))return false;
    }
    auto result=op->PerformOperations();
    if(completed)*completed=guard.done;
    return SUCCEEDED(result)&&SUCCEEDED(op->GetAnyOperationsAborted(&aborted))&&!aborted&&guard.done==batch.size();
}

}
