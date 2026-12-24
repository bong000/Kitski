#pragma once
static HGLOBAL dropData(Items paths){
    Str payload;
    for(auto& f:paths){payload+=f.wstring();payload.push_back(0);}
    auto mem=GlobalAlloc(GHND,sizeof(DROPFILES)+(payload.size()+1)*2);
    require(mem,L"Insufficient memory for selection.");auto drop=(DROPFILES*)GlobalLock(mem);
    if(!drop){GlobalFree(mem);throw Str(L"Could not prepare files.");}
    drop->pFiles=sizeof(DROPFILES);drop->fWide=TRUE;
    memcpy(drop+1,payload.c_str(),(payload.size()+1)*2);GlobalUnlock(mem);return mem;
}
static void copyFiles(HWND h,Items paths){
    auto mem=dropData(paths);bool ok=false;
    if(OpenClipboard(h)){EmptyClipboard();ok=SetClipboardData(CF_HDROP,mem)!=nullptr;CloseClipboard();}
    if(!ok){GlobalFree(mem);throw Str(L"Could not copy files.");}
}
struct Source:IDropSource{
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out)override{
        if(iid==IID_IUnknown||iid==IID_IDropSource){*out=this;return S_OK;}*out=nullptr;return E_NOINTERFACE;}
    ULONG STDMETHODCALLTYPE AddRef()override{return 2;}
    ULONG STDMETHODCALLTYPE Release()override{return 1;}
    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escape,DWORD state)override{return escape?DRAGDROP_S_CANCEL:state&MK_LBUTTON?S_OK:DRAGDROP_S_DROP;}
    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD)override{return DRAGDROP_S_USEDEFAULTCURSORS;}
};
static void dragPath(Path p){
    ComPtr<IShellItem> item;ComPtr<IDataObject> data;Source src;DWORD eff=0;
    if(SUCCEEDED(SHCreateItemFromParsingName(p.c_str(),nullptr,IID_PPV_ARGS(&item)))&&SUCCEEDED(item->BindToHandler(nullptr,BHID_DataObject,IID_PPV_ARGS(&data))))
        DoDragDrop(data.Get(),&src,DROPEFFECT_COPY,&eff);
}
static void dragGroup(const Items& files){
    ComPtr<IDataObject> data;
    require(SUCCEEDED(SHCreateDataObject(nullptr,0,nullptr,nullptr,IID_PPV_ARGS(&data))),L"Cannot drag files.");
    FORMATETC fmt{CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
    STGMEDIUM medium{};medium.tymed=TYMED_HGLOBAL;medium.hGlobal=dropData(files);
    if(FAILED(data->SetData(&fmt,&medium,TRUE))){GlobalFree(medium.hGlobal);throw Str(L"Could not prepare files.");}
    Source source;DWORD effect=0;DoDragDrop(data.Get(),&source,DROPEFFECT_COPY,&effect);
}
static void followDesktop(HWND h,HWND foreground){
    ComPtr<IVirtualDesktopManager> manager;
    IID cls{},id{};IIDFromString(L"{AA509086-5CA9-4C25-8F95-589D3C07B48A}",&cls);
    IIDFromString(L"{A5CD92FF-29BE-454C-8D04-D82879FB3F1B}",&id);
    GUID desktop;
    if(foreground&&SUCCEEDED(CoCreateInstance(cls,nullptr,CLSCTX_ALL,id,(void**)manager.GetAddressOf()))&&
       SUCCEEDED(manager->GetWindowDesktopId(foreground,&desktop)))manager->MoveWindowToDesktop(h,desktop);
}
static Shelf *shelf=nullptr;
static Items clipboardFiles(HWND);
static Path importShelfClip(const ClipEntry&,Path);
// Explorer's Copy as path uses quoted absolute names, one per line.
static Items shelfTextFiles(const Str& value){
    Items files;
    for(auto line:split(value,'\n')){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.empty())continue;
        if(line.size()>=2&&line.front()=='"'&&line.back()=='"')line=line.substr(1,line.size()-2);
        if(line.size()<4||line[1]!=':'||line[2]!='\\'||line.find(':',2)!=Str::npos||
           files.size()>=256||GetDriveTypeW(line.substr(0,3).c_str())!=DRIVE_FIXED)return {};
        std::error_code ec;
        if(!fs::is_regular_file(line,ec))return {};
        files.emplace_back(line);
    }
    return files;
}

#include "ShelfLinks.hpp"
struct Shelf:ToolView{
    void repaintHover(int previous)override{repaintRows(previous);}
    int capacity()const{return max(1,(H-68)/70);}
    // Keep just the visible thumbnails. Resolve them on one short-lived COM worker.
    map<Path,Pic> tiles;
    thread tileWorker;
    atomic<bool> stopTiles{false};
    vector<pair<Path,HBITMAP>> results;
    ~Shelf(){stopTiles=true;if(tileWorker.joinable())tileWorker.join();for(auto& t:results)DeleteObject(t.second);}
    void requestTiles(){
        if(!h||tileWorker.joinable())return;
        const auto& paths=rows();
        Items batch;
        for(auto i=tiles.begin();i!=tiles.end();){
            // Retain a few recently visible thumbnails for short scroll reversals.
            auto first=paths.begin()+clamp(top-3,0,int(paths.size())),end=paths.begin()+min(int(paths.size()),top+capacity()+3);
            if(find(first,end,i->first)==end)i=tiles.erase(i);else ++i;
        }
        for(int i=top;i<min(int(paths.size()),top+capacity());++i){
            auto& f=paths[i];
            if(!tiles.count(f)&&PathMatchSpecW(f.c_str(),L"*.png;*.jpg;*.jpeg;*.webp;*.bmp;*.heic;*.tif;*.pdf;*.mp4;*.mov")){
                tiles[f]={};batch.push_back(f);
            }
        }
        if(batch.empty())return;
        tileWorker=thread([this,batch]{
            HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
            if(SUCCEEDED(hr)){
                for(auto& f:batch){
                    if(stopTiles)break;
                    ComPtr<IShellItemImageFactory> factory;HBITMAP bmp=nullptr;
                    if(SUCCEEDED(SHCreateItemFromParsingName(f.c_str(),nullptr,IID_PPV_ARGS(&factory)))&&
                        SUCCEEDED(factory->GetImage({96,96},SIIGBF_THUMBNAILONLY,&bmp)))results.emplace_back(f,bmp);
                }
                CoUninitialize();
            }
            PostMessageW(h,Protocol::TileReady,0,0);
        });
    }
    Str toolName(int id)override{
        if(id==1)return L"Add files";
        if(id>=300000)return L"Quick Look (Space)";
        if(id>=200000)return L"Copy clean link";
        if(id>=100000)return L"Remove from shelf";
        if(id>=100&&id-100<int(rows().size())){
            auto it=links.entries.find(rows()[id-100]);
            if(it!=links.entries.end())return it->second.preview();
            return L"Open (Enter)   Preview (Space)";
        }
        if(id==8)return L"Clear search (Esc)";
        if(id==4)return L"Rename files";
        if(id==5)return temporary?L"Return to saved shelf":L"Temporary shelf";
        if(id==6)return L"Add from clipboard (Ctrl+V)";
        if(id==7)return L"Compare images";
        if(id==9)return L"Quick actions (Ctrl+K)";
        if(id==10)return L"Collections";
        if(id==2)return selection.empty()?L"Copy all (Ctrl+C)":L"Copy selection (Ctrl+C)";
        if(id==3)return L"Clear shelf";
        return {};
    }
    static constexpr int shelfWidth=444;
    Items other;
    bool temporary=false;set<Path> selection;unique_ptr<Temp> scratch;
    ShelfLinks links;
    Items matches;
    Str query;
    const Items& rows()const{return query.empty()?paths:matches;}
    Path linkFile()const{return save.parent_path()/L"shelf-links.dat";}
    Path collectionsFile()const{return save.parent_path()/L"shelf-collections.dat";}
    using Json=nlohmann::json;
    Json collections()const{
        auto file=collectionsFile();
        if(!fs::exists(file))return Json::array();
        auto n=fs::file_size(file);
        require(n&&n<=8*1024*1024,L"Cannot read collections.");
        vector<BYTE> raw(n);ifstream in(file,ios::binary);
        require(bool(in.read((char*)raw.data(),n)),L"Cannot read collections.");
        auto plain=protect(std::move(raw),false,false,true);ScopedWipe wipe{plain};
        return Json::parse(plain.begin(),plain.end());
    }
    void storeCollections(const Json& groups){
        auto data=groups.dump();
        require(data.size()<=7*1024*1024,L"Remove an old collection to make room.");
        auto bytes=protect(vector<BYTE>(data.begin(),data.end()),true,false,true);
        auto dest=collectionsFile(),tmp=dest;tmp+=L".new";
        ofstream out(tmp,ios::binary);out.write((char*)bytes.data(),bytes.size());out.close();
        require(out&&MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING),L"Cannot save collections.");
    }
    void collectionMenu(){
        auto groups=collections();Actions::Menu options;
        auto picked=chosen();
        bool canSave=!temporary&&!picked.empty()&&groups.size()<10;
        if(canSave)options.emplace_back(L"Save selection as collection",86);
        for(auto& group:groups)options.emplace_back(wide(group.at("name").get<string>()),82);
        require(!options.empty(),L"Add files or links to the saved shelf first.");
        int i=Actions::choose(L"Collections",options)-int(canSave);
        if(i<0){
            auto name=Prompt().ask(L"Collection name",L"");
            require(!name.empty()&&name.size()<=36,L"Use a name up to 36 characters.");
            Json group={{"name",utf8(name)},{"files",Json::array()},{"links",Json::array()}};
            for(auto& p:picked){
                auto it=links.entries.find(p);
                if(it==links.entries.end())group["files"].push_back(utf8(p.wstring()));
                else group["links"].push_back({utf8(it->second.url),utf8(it->second.title)});
            }
            groups.push_back(group);
        }else{
            auto& group=groups.at(i);auto name=wide(group.at("name").get<string>());
            int action=Actions::choose(name,{{L"Add to shelf",86},{L"Rename collection",Type},{L"Delete collection",33}});
            if(action==0){
                Items restored;
                for(auto& f:group.at("files"))restored.emplace_back(wide(f.get<string>()));
                add(restored);
                for(auto& link:group.at("links"))addLink({wide(link.at(0).get<string>()),wide(link.at(1).get<string>())});
                filter({});selection.insert(restored.begin(),restored.end());
                for(auto& p:paths)if(auto it=links.entries.find(p);it!=links.entries.end())
                    for(auto& link:group.at("links"))if(utf8(it->second.url)==link.at(0))selection.insert(p);
                repaint();return;
            }
            if(action==1){
                auto label=Prompt().ask(L"Collection name",name);
                require(!label.empty()&&label.size()<=36,L"Use a name up to 36 characters.");
                group["name"]=utf8(label);
            }else groups.erase(groups.begin()+i);
        }
        storeCollections(groups);
    }
    void filter(Str value){
        query=std::move(value);matches.clear();selection.clear();drag=-1;top=0;
        if(!query.empty())for(auto& p:paths){
            auto it=links.entries.find(p);
            auto label=it==links.entries.end()?p.filename().wstring():it->second.title+L" "+it->second.url;
            if(StrStrIW(label.c_str(),query.c_str()))matches.push_back(p);
        }
        if(h)hideTip();
        repaint();
    }
    void addLink(ShelfLink link){
        auto& entries=links.entries;
        auto found=paths.end();size_t count=0;
        for(auto i=paths.begin();i!=paths.end();++i){
            auto it=entries.find(*i);
            if(it==entries.end())continue;
            ++count;
            if(it->second.url==link.url){
                found=i;
                if(link.title.empty())link.title=it->second.title;
            }
        }
        require(found!=paths.end()||count<ShelfLinks::limit,L"The shelf holds up to 256 links.");
        auto key=links.insert(std::move(link));
        Items next=paths;
        if(found!=paths.end())next.erase(next.begin()+(found-paths.begin()));
        next.insert(next.begin(),key);
        try{if(!temporary)links.store(linkFile(),next);}
        catch(...){entries.erase(key);throw;}
        if(found!=paths.end())entries.erase(*found);
        paths.swap(next);filter({});resizeShelf();
    }
    void removeRows(Items remove){
        Items next;bool web=false,files=false;
        set<Path> keys(remove.begin(),remove.end());
        for(auto& p:paths){
            if(!keys.count(p))next.push_back(p);
            else if(links.entries.count(p))web=true;
            else files=true;
        }
        if(web&&!temporary)links.store(linkFile(),next);
        for(auto& p:remove)links.entries.erase(p);
        paths.swap(next);filter(query);
        if(files)persist();else resizeShelf();
    }
    void copyRows(const Items& picked){
        if(picked.empty())return;
        if(none_of(picked.begin(),picked.end(),[&](auto& p){return links.entries.count(p);})){
            copyFiles(h,picked);return;
        }
        Str lines;
        for(auto& p:picked){
            if(!lines.empty())lines+=L"\r\n";
            auto it=links.entries.find(p);
            lines+=it==links.entries.end()?p.wstring():it->second.url;
        }
        copyText(h,lines);
    }
    void openRow(Path p){
        auto it=links.entries.find(p);
        if(it==links.entries.end()){
            auto ext=lower(p.extension().wstring());
            if(ext.empty()||AssocIsDangerous(ext.c_str())||ext==L".lnk"||ext==L".url"||ext==L".appref-ms"){
                revealFile(p);return;
            }
            require((INT_PTR)ShellExecuteW(h,L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32,L"Could not open file.");
            return;
        }
        Str url=it->second.url;
        require(OrbitLinks::valid(url)&&(INT_PTR)ShellExecuteW(h,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32,L"Could not open link.");
    }
    Items chosen(){
        const auto& paths=rows();
        if(selection.empty())return paths;
        Items data;for(auto& f:paths)if(selection.count(f))data.push_back(f);return data;
    }
    int preferredHeight()const{return paths.empty()?174:68+min(6,int(paths.size()))*70;}
    void resizeShelf(){
        if(!h||placement.fixedHeight||IsZoomed(h)||H==preferredHeight())return;
        RECT r;GetWindowRect(h,&r);
        MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi);
        int height=px(preferredHeight()+header);
        SetWindowPos(h,nullptr,r.left,max(int(mi.rcWork.top),min(int(r.top),int(mi.rcWork.bottom)-height)),r.right-r.left,height,SWP_NOZORDER|SWP_NOACTIVATE);
    }
    Items paths;Path save;int top=0,drag=-1;Point down;
    void persist(){Str s;for(auto& p:paths)if(!links.entries.count(p))s+=p.wstring()+L"\n";if(!temporary)writeText(save,s);resizeShelf();repaint();}
    void add(Items items){
        for(auto& f:items)if(find(paths.begin(),paths.end(),f)==paths.end())paths.push_back(f);
        if(!items.empty()){filter({});persist();}
        SetForegroundWindow(h);repaint();
    }
    void draw(Graphics& g)override{
        if(paths.empty()){
            tiles.clear();
            int x=W/2,offset=(H-174)/2;
            Rect area(x-70,23+offset,140,112);hits.emplace_back(area,1);
            auto state=g.Save();g.TranslateTransform(float(x),65.f+offset);
            Pen stroke(hover==1?tint:muted,2.1f);stroke.SetLineJoin(LineJoinRound);
            stroke.SetStartCap(LineCapRound);stroke.SetEndCap(LineCapRound);
            Point rim[]={{-26,1},{-20,-15},{-11,-15}};
            Point rest[]={{11,-15},{20,-15},{26,1},{26,18},{-26,18},{-26,1},{-10,1},{-6,8},{6,8},{10,1},{26,1}};
            softGlyph(g,stroke,rim,false,6);softGlyph(g,stroke,rest,false,6);
            stroke.SetColor(tint);g.DrawLine(&stroke,-7,-13,7,-13);g.DrawLine(&stroke,0,-20,0,-6);
            g.Restore(state);
            text(g,L"Add files",{x-66,92+offset,132,32},15,hover==1?tint:ink,true,true);
            toolChip(*this,g,5,121,{12,H-46,32,34},temporary,3);
            toolChip(*this,g,10,82,{52,H-46,32,34},false,3);
            toolChip(*this,g,6,83,{W-50,H-46,32,34},false,3);
            return;
        }
        const auto& paths=rows();
        if(paths.empty())text(g,L"No matches",{16,10,W-32,50},14,muted,false,true);
        top=clamp(top,0,max(0,int(paths.size())-capacity()));
        requestTiles();
        bool priorHighlight=false;
        for(int i=top;i<min(int(paths.size()),top+capacity());i++){
            int y=8+(i-top)*70;
            auto& f=paths[i];Rect r(0,y,W,70);
            bool over=hover==100+i||hover==100000+i||hover==200000+i||hover==300000+i;
            bool selected=selection.count(f)!=0;
            if((over&&look.highlight)||selected){
                SolidBrush fill(selected?Color(38,tint.GetR(),tint.GetG(),tint.GetB()):Color(17,ink.GetR(),ink.GetG(),ink.GetB()));
                g.FillRectangle(&fill,r);
                if(selected){Pen mark(tint,2);g.DrawLine(&mark,1,y+13,1,y+57);}
            }else if(i>top&&!priorHighlight){
                Pen line(Color(28,ink.GetR(),ink.GetG(),ink.GetB()));g.DrawLine(&line,83,y,W-18,y);
            }
            priorHighlight=(over&&look.highlight)||selected;
            hits.emplace_back(r,100+i);
            auto link=links.entries.find(f);
            if(link!=links.entries.end()){
                const auto& page=link->second;
                auto domain=page.domain();
                auto initial=domain.substr(domain.rfind(L"www.",0)==0&&domain.size()>4?4:0,1);
                CharUpperBuffW(initial.data(),1);
                SolidBrush badge(Color(28,tint.GetR(),tint.GetG(),tint.GetB()));
                g.FillEllipse(&badge,22,y+13,42,42);
                text(g,initial,{22,y+12,42,42},19,tint,true,true);
                int width=W-(over?179:109);
                text(g,page.label(),{83,y+10,width,24},15,over?tint:ink,true);
                text(g,domain,{83,y+35,width,21},12,muted);
                if(over){
                    toolChip(*this,g,200000+i,22,{W-86,y+17,32,34},false,3);
                    toolChip(*this,g,100000+i,44,{W-50,y+17,32,34},false,3);
                }
                continue;
            }
            auto tile=tiles.find(f);
            if(tile!=tiles.end()&&tile->second){
                if(g.IsVisible(r))fit(g,tile->second,{14,y+7,58,54});
            }else if(g.IsVisible(r)){
                auto state=g.Save();g.TranslateTransform(43.f,y+34.f);
                Pen outline(tint,1.7f);outline.SetLineJoin(LineJoinRound);outline.SetStartCap(LineCapRound);outline.SetEndCap(LineCapRound);
                if(PathMatchSpecW(f.c_str(),L"*.png;*.jpg;*.jpeg;*.webp;*.heic;*.avif;*.bmp;*.tif;*.tiff")){
                    glyphBox(g,outline,-13,-11,26,22);
                    g.DrawEllipse(&outline,-8,-6,4,4);
                    Point peaks[]={{-12,8},{-5,2},{-1,5},{6,-2},{13,5}};
                    softGlyph(g,outline,peaks);
                }else{
                    Point sheet[]={{-10,-13},{3,-13},{10,-6},{10,13},{-10,13}};
                    softGlyph(g,outline,sheet,true,3.6f);
                    softGlyph(g,outline,{{3,-12},{3,-6},{9,-6}});
                    g.DrawLine(&outline,-5,1,5,1);g.DrawLine(&outline,-5,6,2,6);
                }
                g.Restore(state);
            }
            int nameWidth=W-(over?179:142);
            if(over)toolChip(*this,g,300000+i,113,{W-86,y+17,32,34},false,3,false,true);
            text(g,f.filename().wstring(),{83,y+10,nameWidth,24},15,over?tint:ink,true);
            text(g,f.parent_path().filename().empty()?f.parent_path().wstring():f.parent_path().filename().wstring(),{83,y+35,nameWidth,21},12,muted);
            if(over)toolChip(*this,g,100000+i,44,{W-50,y+17,32,34},false,3);
        }
        if(int(paths.size())>capacity()){
            int track=H-72,length=max(12,int(track*capacity()/paths.size()));
            roundBox(g,{W-6,8+int((track-length)*top/(paths.size()-capacity())),3,length},1,muted);
        }
        Pen line(Color(37,ink.GetR(),ink.GetG(),ink.GetB()));g.DrawLine(&line,0,H-58,W,H-58);
        toolChip(*this,g,1,86,{12,H-46,32,34},false,3);
        if(!query.empty()){
            text(g,query,{56,H-46,W-198,34},14,tint);
            toolChip(*this,g,8,44,{W-142,H-46,32,34},false,3);
            if(!paths.empty())toolChip(*this,g,2,22,{W-102,H-46,32,34},false,3);
            return;
        }
        int x=W-142;
        auto feature=[&](int action,int symbol){toolChip(*this,g,action,symbol,{x,H-46,32,34},false,3);x-=40;};
        toolChip(*this,g,5,121,{52,H-46,32,34},temporary,3);
        toolChip(*this,g,10,82,{92,H-46,32,34},false,3);
        feature(6,83);
        auto hasLink=[&](const auto& keys){
            return any_of(keys.begin(),keys.end(),[&](auto& key){return links.entries.count(key);});
        };
        bool web=!links.entries.empty()&&(selection.empty()?hasLink(paths):hasLink(selection));
        if(!web)feature(4,Type);
        if(!web)toolChip(*this,g,9,160,{132,H-46,32,34},false,3);
        if(W>=400&&!web&&(selection.empty()?paths.size():selection.size())==2){
            auto picked=chosen();
            if(all_of(picked.begin(),picked.end(),[](auto& p){
                return PathMatchSpecW(p.filename().c_str(),L"*.png;*.jpg;*.jpeg;*.webp;*.heic;*.avif;*.bmp;*.tiff");
            }))feature(7,96);
        }
        toolChip(*this,g,2,22,{W-102,H-46,32,34},false,3);
        g.DrawLine(&line,W-59,H-39,W-59,H-19);
        toolChip(*this,g,3,33,{W-48,H-46,32,34},false,3);
    }
    void click(int id)override{
        if(id==10){collectionMenu();return;}
        if(id==9){
            auto picked=chosen();
            require(!picked.empty()&&none_of(picked.begin(),picked.end(),[&](auto& f){return links.entries.count(f);}),L"Select files for quick actions.");
            Actions::start(L"QuickActions",picked,h,temporary);return;
        }
        if(id==1)add(pick());
        if(id==2)copyRows(chosen());
        if(id==8)filter({});
        if(id>=300000&&id-300000<int(rows().size())){
            auto file=rows()[id-300000];
            if(!links.entries.count(file))Look().start(file);
            return;
        }
        if(id>=200000&&id-200000<int(rows().size())){
            auto it=links.entries.find(rows()[id-200000]);
            if(it!=links.entries.end())copyText(h,OrbitLinks::cleanURL(it->second.url));
            return;
        }
        if(id==4){
            auto old=chosen();for(auto& key:old)if(links.entries.count(key))return;
            auto renamed=Batch().start(old);if(renamed.size()!=old.size())return;
            for(auto& p:paths)for(size_t i=0;i<old.size();i++)if(p==old[i]){p=renamed[i];break;}
            selection.clear();persist();
        }
        if(id==5)switchShelf();
        if(id==6){
            if(IsClipboardFormatAvailable(CF_HDROP)){
                auto files=clipboardFiles(h);
                require(!files.empty(),L"Could not read the copied files.");
                add(std::move(files));return;
            }
            ClipEntry clip;
            require(clip.read(h),L"Copy files, a screenshot or text first.");
            if(!clip.thumb){
                if(OrbitLinks::valid(clip.value)){addLink({clip.value,{}});return;}
                auto files=shelfTextFiles(clip.value);
                if(!files.empty()){add(std::move(files));return;}
            }
            if(!scratch)scratch=make_unique<Temp>();
            auto imported=importShelfClip(clip,scratch->root);
            if(!temporary)switchShelf();
            add({imported});
        }
        if(id==7)Compare().start(chosen());
        if(id>=100&&id<100000&&id-100<int(rows().size())){
            auto p=rows()[id-100];
            if(GetKeyState(VK_CONTROL)<0){if(!selection.erase(p))selection.insert(p);}
            else{selection.clear();selection.insert(p);}
            repaint();
        }
        if(id==3)removeRows(paths);
        if(id>=100000&&id<200000&&id-100000<int(rows().size()))removeRows({rows()[id-100000]});
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        track(m,l,w);
        if(m==Protocol::TileReady&&tileWorker.joinable()){
            tileWorker.join();
            for(auto& t:results){
                auto b=Bitmap::FromHBITMAP(t.second,nullptr);DeleteObject(t.second);
                tiles[t.first]=Pic(b);
            }
            results.clear();repaint();return 0;
        }
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);int id=hit(x,y);
        if(m==WM_KEYDOWN){
            if(GetKeyState(VK_CONTROL)<0){
                if(w=='V'){click(6);return 0;}
                if(w=='K'){click(9);return 0;}
                if(w=='C'){click(2);return 0;}
                if(w=='A'){selection.insert(rows().begin(),rows().end());repaint();return 0;}
            }
            if(w==VK_ESCAPE&&!query.empty()){filter({});return 0;}
            if(w==VK_DELETE&&!selection.empty()){removeRows(chosen());return 0;}
            if(w==VK_RETURN&&chosen().size()==1){openRow(chosen().front());return 0;}
        }
        if(m==WM_CHAR&&!paths.empty()){
            if(w==L' '&&(query.empty()||selection.size()==1)){
                auto files=chosen();
                if(files.size()==1&&!links.entries.count(files.front()))Look().start(files.front());
                return 0;
            }
            if(w==8&&!query.empty())filter(query.substr(0,query.size()-1));
            else if(w>=32&&w!=127&&query.size()<100)filter(query+wchar_t(w));
            return 0;
        }
        const auto& paths=rows();
        if(m==WM_MOUSEWHEEL){
            int next=clamp(top-wheelSteps(w),0,max(0,int(paths.size())-capacity()));
            if(next!=top){top=next;hover=-1;hideTip();repaint();}
            return 0;
        }
        if(m==WM_RBUTTONUP&&id>=100&&id<100000&&id-100<int(paths.size())){
            Path file=paths[id-100];bool link=links.entries.count(file);
            hideTip();POINT pt;GetCursorPos(&pt);
            auto menu=CreatePopupMenu();
            AppendMenuW(menu,MF_STRING,1,link?L"Open link":L"Open");
            if(!link){
                AppendMenuW(menu,MF_STRING,2,L"Quick Look\tSpace");
                AppendMenuW(menu,MF_STRING,3,L"Show in Explorer");
                AppendMenuW(menu,MF_STRING,6,L"Quick actions\tCtrl+K");
            }
            AppendMenuW(menu,MF_STRING,4,L"Copy");
            AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
            AppendMenuW(menu,MF_STRING,5,L"Remove from shelf");
            int choice=OrynMenu::show(menu,h,pt);DestroyMenu(menu);
            if(choice==1)openRow(file);
            if(choice==2)Look().start(file);
            if(choice==3)revealFile(file);
            if(choice==4)copyRows({file});
            if(choice==5)removeRows({file});
            if(choice==6){if(!selection.count(file)){selection.clear();selection.insert(file);repaint();}click(9);}
            return 0;
        }
        if(m==WM_LBUTTONDOWN&&id>=100&&id<100000){drag=id-100;down={x,y};}
        if(m==WM_LBUTTONUP)drag=-1;
        if(m==WM_MOUSEMOVE&&drag>=0&&drag<int(paths.size())&&(w&MK_LBUTTON)&&hypot(x-down.X,y-down.Y)>5){
            auto f=paths[drag];drag=-1;
            if(selection.size()>1&&selection.count(f)){
                auto files=chosen();
                require(none_of(files.begin(),files.end(),[&](auto& p){return links.entries.count(p);}),L"Drag links individually.");
                dragGroup(files);
            }else if(links.entries.count(f))dragLink(links.entries.at(f).url);else dragPath(f);
            return 0;
        }
        if(m==WM_LBUTTONDBLCLK&&id>=100&&id-100<int(paths.size())){openRow(paths[id-100]);return 0;}
        if(m==WM_DROPFILES){
            Items files;auto d=(HDROP)w;int n=DragQueryFileW(d,-1,nullptr,0);
            for(int i=0;i<n;i++){Str f(DragQueryFileW(d,i,nullptr,0)+1,0);DragQueryFileW(d,i,f.data(),UINT(f.size()));f.pop_back();files.emplace_back(f);}
            DragFinish(d);add(files);return 0;
        }
        return View::message(m,w,l);
    }
    void switchShelf(){
        temporary=!temporary;paths.swap(other);filter({});
        resizeShelf();repaint();
    }
    void start(Items items,ShelfLink link={}){
        wchar_t local[MAX_PATH];SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,local);save=Path(local)/L"Oryn"/L"shelf.txt";
        fs::create_directories(save.parent_path());
        paths=links.load(linkFile());
        if(fs::exists(save))for(auto s:split(readText(save),'\n')){if(!s.empty()&&s.back()=='\r')s.pop_back();if(!s.empty()&&s[0]!=L':')paths.emplace_back(s);}
        if(!link.url.empty())addLink(link);
        placement.autoHeight=true;
        create(L"Kitski Shelf",shelfWidth,preferredHeight(),false,0,0,true,L"Window.Shelf",380,168);
        ShelfDrop drop(h,[this](Str url){addLink({std::move(url),{}});});
        if(!drop.window)DragAcceptFiles(h,TRUE);
        add(items);shelf=this;loop();shelf=nullptr;
    }
};
static void parkLink(ShelfLink link){
    if(!shelf){Shelf().start({},link);return;}
    followDesktop(shelf->h,GetForegroundWindow());
    if(shelf->temporary)shelf->switchShelf();
    shelf->addLink(link);
    if(IsIconic(shelf->h))ShowWindow(shelf->h,SW_RESTORE);
    SetForegroundWindow(shelf->h);
}
static void park(Items paths){if(shelf){followDesktop(shelf->h,GetForegroundWindow());shelf->add(paths);}else Shelf().start(paths);}
