#pragma once
#include "Links.hpp"

struct ShelfLink {
    Str url,title;
    Str domain()const{
        size_t start=url.find(L"://")+3;
        return url.substr(start,url.find_first_of(L"/?#",start)-start);
    }
    Str label()const{
        if(!title.empty())return title;
        auto address=url.substr(url.find(L"://")+3);
        return address.substr(0,address.find_first_of(L"?#"));
    }
    Str preview()const{
        auto pos=url.find(L'/',url.find(L"://")+3);
        Str path=pos==Str::npos?L"/":url.substr(pos);
        path.resize(min(path.size(),path.find_first_of(L"?#")));
        return domain()+L"\n"+label().substr(0,200)+L"\n"+path.substr(0,240);
    }
};

// Only the shelf understands these transient row IDs. No URL goes into shelf.txt.
struct ShelfLinks {
    map<Path,ShelfLink> entries;
    unsigned serial=0;
    static constexpr size_t limit=256, maxBytes=5*1024*1024;
    Path insert(ShelfLink link){
        require(OrbitLinks::valid(link.url),L"Enter an HTTP or HTTPS link.");
        auto& title=link.title;
        if(title.size()>256)title.resize(256);
        if(!title.empty()&&IS_HIGH_SURROGATE(title.back()))title.pop_back();
        for(auto& c:title)if(c<32||c==127)c=' ';
        Path key=L":oryn-link-"+to_wstring(++serial);
        entries.emplace(key,std::move(link));
        return key;
    }
    void store(Path file,const Items& rows)const{
        vector<BYTE> bytes;
        auto field=[&](const Str& s){
            DWORD len=DWORD(s.size()*sizeof(wchar_t));size_t offset=bytes.size();
            bytes.resize(offset+4+len);
            memcpy(bytes.data()+offset,&len,4);
            memcpy(bytes.data()+offset+4,s.data(),len);
        };
        for(auto& key:rows){
            auto it=entries.find(key);if(it==entries.end())continue;
            field(it->second.url);field(it->second.title);
        }
        if(bytes.empty()){fs::remove(file);return;}
        auto encrypted=protect(std::move(bytes),true,false,true);
        Path tmp=file;tmp+=L".new";
        ofstream out(tmp,ios::binary);out.write((char*)encrypted.data(),encrypted.size());out.close();
        require(out&&MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),L"Could not save links.");
    }
    Items load(Path file){
        if(!fs::exists(file))return {};
        auto n=fs::file_size(file);
        const auto error=L"Could not read saved links.";
        require(n&&n<=maxBytes,error);
        vector<BYTE> raw(n);ifstream in(file,ios::binary);
        require(bool(in.read((char*)raw.data(),n)),error);
        auto data=protect(std::move(raw),false,false,true);
        ScopedWipe wipe{data};
        size_t offset=0;
        auto field=[&](size_t cap){
            require(data.size()-offset>=4,error);
            DWORD len;memcpy(&len,data.data()+offset,4);offset+=4;
            require(len%2==0&&len<=2*cap&&len<=data.size()-offset,error);
            Str value(len/2,0);memcpy(value.data(),data.data()+offset,len);offset+=len;
            return value;
        };
        Items rows;
        while(offset<data.size()){
            require(rows.size()<limit,error);
            rows.push_back(insert({field(8192),field(256)}));
        }
        return rows;
    }
};

static ComPtr<IDataObject> linkData(const Str& url){
    ComPtr<IDataObject> data;
    require(SUCCEEDED(SHCreateDataObject(nullptr,0,nullptr,nullptr,IID_PPV_ARGS(&data))),L"Cannot drag link.");
    for(UINT format:{UINT(CF_UNICODETEXT),RegisterClipboardFormatW(L"UniformResourceLocatorW")}){
        FORMATETC fmt{CLIPFORMAT(format),nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
        STGMEDIUM medium{};medium.tymed=TYMED_HGLOBAL;
        auto bytes=(url.size()+1)*sizeof(wchar_t);
        auto mem=medium.hGlobal=GlobalAlloc(GMEM_MOVEABLE,bytes);
        auto dst=mem?GlobalLock(mem):nullptr;
        if(!dst){if(mem)GlobalFree(mem);return {};}
        memcpy(dst,url.c_str(),bytes);GlobalUnlock(mem);
        if(FAILED(data->SetData(&fmt,&medium,TRUE))){GlobalFree(mem);return {};}
    }
    return data;
}
static void dragLink(Str url){
    auto data=linkData(url);if(!data)return;
    Source src;DWORD effect=0;
    DoDragDrop(data.Get(),&src,DROPEFFECT_COPY|DROPEFFECT_LINK,&effect);
}

// The drag target exists only during the shelf's modal loop.
struct ShelfDrop:IDropTarget {
    HWND window;
    CLIPFORMAT format=0;
    std::function<void(Str)> accept;
    ShelfDrop(HWND owner,std::function<void(Str)> add):window(owner),accept(std::move(add)){
        if(FAILED(RegisterDragDrop(window,this)))window=nullptr;
    }
    ~ShelfDrop(){if(window)RevokeDragDrop(window);}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
        if(!out)return E_POINTER;
        *out=nullptr;
        if(id!=IID_IUnknown&&id!=IID_IDropTarget)return E_NOINTERFACE;
        *out=this;AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return 2;}
    ULONG STDMETHODCALLTYPE Release()override{return 1;}
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* obj,DWORD keys,POINTL pt,DWORD* effect)override{
        format=0;
        for(UINT f:{UINT(CF_HDROP),RegisterClipboardFormatW(L"UniformResourceLocatorW"),UINT(CF_UNICODETEXT)}){
            FORMATETC fmt{CLIPFORMAT(f),nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
            if(obj->QueryGetData(&fmt)==S_OK){format=fmt.cfFormat;break;}
        }
        return DragOver(keys,pt,effect);
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD,POINTL,DWORD* effect)override{
        *effect=!format?DROPEFFECT_NONE:(*effect&DROPEFFECT_COPY)?DROPEFFECT_COPY:(*effect&DROPEFFECT_LINK);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave()override{format=0;return S_OK;}
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* obj,DWORD keys,POINTL pt,DWORD* effect)override{
        DragOver(keys,pt,effect);
        if(!*effect)return S_OK;
        FORMATETC fmt{format,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
        STGMEDIUM st{};
        if(FAILED(obj->GetData(&fmt,&st))){*effect=DROPEFFECT_NONE;return S_OK;}
        safe([&]{
            if(fmt.cfFormat==CF_HDROP){
                auto copy=OleDuplicateData(st.hGlobal,CF_HDROP,0);
                if(copy)SendMessageW(window,WM_DROPFILES,(WPARAM)copy,0);
                else *effect=DROPEFFECT_NONE;
                return;
            }
            auto count=GlobalSize(st.hGlobal)/sizeof(wchar_t);
            Str url;
            if(count&&count<=16384){
                if(auto str=(wchar_t*)GlobalLock(st.hGlobal)){
                    url.assign(str,wcsnlen(str,count));GlobalUnlock(st.hGlobal);
                }
            }
            if(OrbitLinks::valid(url))accept(url);else *effect=DROPEFFECT_NONE;
        });
        ReleaseStgMedium(&st);format=0;return S_OK;
    }
};
