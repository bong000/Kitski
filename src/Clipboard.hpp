#pragma once
#include "Sensitive.hpp"
#include "History.hpp"
namespace History {inline HWND receiver=nullptr;}
// The window materializes previews only while visible.
struct ClipEntry{
    Str value;ULONGLONG serial=0;
    vector<BYTE> png;
    Pic thumb;
    bool previewFailed=false;
    // History and favourites need searchable dimensions before the first paint.
    // Read only the PNG header here; the decoder still validates visible images.
    bool describePng(){
        static constexpr BYTE header[]={137,80,78,71,13,10,26,10,0,0,0,13,'I','H','D','R'};
        if(png.size()<33||memcmp(png.data(),header,sizeof header))return false;
        auto dimension=[&](int offset){
            auto p=png.data()+offset;
            return (UINT(p[0])<<24)|(UINT(p[1])<<16)|(UINT(p[2])<<8)|p[3];
        };
        UINT w=dimension(16),h=dimension(20);
        if(!w||!h||uint64_t(w)*h>40000000)return false;
        value=to_wstring(w)+L" × "+to_wstring(h);
        return true;
    }
    static constexpr size_t budget=32*1024*1024;
    size_t cost()const{return png.capacity()+2*value.capacity()+(thumb?72*44*4:0);}
    void preview(Pic image){
        UINT w=image->GetWidth(),h=image->GetHeight();
        require(w&&h&&uint64_t(w)*h<=40000000,L"Image is too large for history.");
        value=to_wstring(w)+L" × "+to_wstring(h);
        thumb=canvas(72,44);
        Graphics g(thumb.get());g.Clear(panel);g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
        fit(g,image,{0,0,72,44});
    }
    void previewPng(){
        // Render the thumbnail directly from the stream.
        ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(png.data(),UINT(png.size())));
        require(stream.Get()!=nullptr,L"Image stream unavailable.");
        preview(make_shared<Bitmap>(stream.Get()));
    }
    Pic decode()const{
        ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(png.data(),UINT(png.size())));
        require(stream.Get()!=nullptr,L"Image stream unavailable.");
        Bitmap image(stream.Get());UINT w=image.GetWidth(),h=image.GetHeight();
        require(w&&h&&uint64_t(w)*h<=40000000,L"Unsupported clipboard image.");
        auto output=canvas(w,h);Graphics g(output.get());g.SetCompositingMode(CompositingModeSourceCopy);
        require(g.DrawImage(&image,0,0,int(w),int(h))==Ok,L"Image unavailable.");return output;
    }
    void encode(Pic image){
        preview(image);
        ComPtr<IStream> stream;
        require(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)),L"Image stream unavailable.");
        const CLSID encoder={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        require(image->Save(stream.Get(),&encoder,nullptr)==Ok,L"Image encoding failed.");
        STATSTG stat{};
        require(SUCCEEDED(stream->Stat(&stat,STATFLAG_NONAME))&&stat.cbSize.QuadPart+cost()<=budget,L"Image exceeds the clipboard history limit.");
        png.resize(size_t(stat.cbSize.QuadPart));ULONG n=0;
        stream->Seek({},STREAM_SEEK_SET,nullptr);
        require(SUCCEEDED(stream->Read(png.data(),ULONG(png.size()),&n))&&n==png.size(),L"Image unavailable.");
    }
    static UINT pngFormat(){static UINT id=RegisterClipboardFormatW(L"PNG");return id;}
    bool read(HWND owner,bool textOnly=false){
        Pic bitmap;
        {
            if(!OpenClipboard(owner))return false;
            struct Close{~Close(){CloseClipboard();}} close;
            if(History::excluded())return false;
            auto bytes=[](UINT format){
                auto handle=GetClipboardData(format);SIZE_T n=handle?GlobalSize(handle):0;
                vector<BYTE> raw;if(!n||n>budget||(format==CF_UNICODETEXT&&(n>128004||n<2)))return raw;
                raw.resize(n);
                if(auto p=GlobalLock(handle)){memcpy(raw.data(),p,n);GlobalUnlock(handle);}
                else raw.clear();
                return raw;
            };
            if(!textOnly&&IsClipboardFormatAvailable(pngFormat()))png=bytes(pngFormat());
            if(!textOnly&&png.empty()&&IsClipboardFormatAvailable(CF_BITMAP)){
                auto src=(HBITMAP)GetClipboardData(CF_BITMAP);BITMAP b{};
                if(src&&GetObjectW(src,sizeof b,&b)&&uint64_t(b.bmWidth)*abs(b.bmHeight)<=40000000)
                    bitmap.reset(Bitmap::FromHBITMAP(src,nullptr));
            }
            if(png.empty()&&!bitmap){
                if(!IsClipboardFormatAvailable(CF_UNICODETEXT))return false;
                auto raw=bytes(CF_UNICODETEXT);
                if(raw.empty()||raw.size()>128004)return false;
                auto p=(wchar_t*)raw.data();value.assign(p,wcsnlen(p,raw.size()/2));return !value.empty();
            }
        }
        if(bitmap)encode(bitmap);else previewPng();
        return true;
    }
    void copy(HWND owner)const{
        if(png.empty()){copyText(owner,value);return;}
        copyPic(owner,decode(),&png);
    }
};
#include <wincrypt.h>
static Path localData(){
    wchar_t path[MAX_PATH];require(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,path)),L"Local app data unavailable.");
    auto dir=Path(path)/L"Oryn";fs::create_directories(dir);return dir;
}
static vector<BYTE> protect(vector<BYTE> bytes,bool encode,bool signature=false,bool shelfLinks=false){
    DATA_BLOB input{DWORD(bytes.size()),bytes.data()},output{};
    const char* purpose=shelfLinks?"Oryn.Shelf.v1":signature?"Oryn.Signature.v1":"Oryn.Favourites.v1";
    DATA_BLOB salt{DWORD(strlen(purpose)),(BYTE*)purpose};
    BOOL ok=encode?CryptProtectData(&input,shelfLinks?L"Kitski shelf":signature?L"Kitski signature":L"Kitski favourites",&salt,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output):
        CryptUnprotectData(&input,nullptr,&salt,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output);
    if(!ok&&!encode&&!shelfLinks)ok=CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output);
    if(encode)SecureZeroMemory(bytes.data(),bytes.size());
    require(ok,shelfLinks?L"Could not access saved links.":L"Could not unlock clipboard favourites.");
    vector<BYTE> result(output.pbData,output.pbData+output.cbData);SecureZeroMemory(output.pbData,output.cbData);LocalFree(output.pbData);return result;
}
struct Clips:ToolView{
    void repaintHover(int previous)override{repaintRows(previous);}
    vector<ClipEntry> stars;
    Str query;bool saved=false,search=true,allSelected=false;
    vector<int> visible;
    Path starFile;
    int starIndex(const ClipEntry& item){
        for(int i=0;i<int(stars.size());i++)if(stars[i].value==item.value&&stars[i].png==item.png)return i;
        return -1;
    }
    void persist(){
        vector<BYTE> bytes;
        for(auto& e:stars){
            DWORD len=DWORD(e.png.empty()?e.value.size()*2:e.png.size()),header=len|(e.png.empty()?0:0x80000000u);
            size_t n=bytes.size();require(n+len+4<=History::limit,L"Favourites are full (8 MiB).");
            bytes.resize(n+4+len);memcpy(bytes.data()+n,&header,4);
            memcpy(bytes.data()+n+4,e.png.empty()?(BYTE*)e.value.data():e.png.data(),len);
        }
        if(bytes.empty()){fs::remove(starFile);return;}
        auto data=protect(std::move(bytes),true);
        auto tmp=starFile;tmp+=L".new";
        ofstream f(tmp,ios::binary);f.write((char*)data.data(),data.size());f.close();
        require(f&&MoveFileExW(tmp.c_str(),starFile.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),L"Could not save favourites.");
    }
    void restore(){
        if(!fs::exists(starFile))return;
        auto n=fs::file_size(starFile);require(n<History::limit+4096,L"Invalid favourites.");
        vector<BYTE> raw(n);ifstream f(starFile,ios::binary);f.read((char*)raw.data(),n);
        auto data=protect(std::move(raw),false);
        ScopedWipe wipe{data};
        for(size_t at=0;at+4<=data.size();){
            DWORD len;memcpy(&len,data.data()+at,4);at+=4;
            bool img=len>>31;len&=0x7fffffff;
            require(len&&(img||len%2==0)&&len<=data.size()-at&&stars.size()<40,L"Invalid favourites.");
            ClipEntry e;
            if(img){e.png.assign(data.begin()+at,data.begin()+at+len);require(e.describePng(),L"Invalid favourite image.");}
            else{e.value.resize(len/2);memcpy(e.value.data(),data.data()+at,len/2*2);}
            at+=len;stars.push_back(std::move(e));
        }
    }
    auto& list(){return saved?stars:clips;}
    void filter(){
        visible.clear();auto q=lower(query);
        for(int i=0;i<int(list().size());i++){
            auto& item=list()[i];
            if(q.empty()||lower(item.value+(!item.png.empty()?L" image png":L"")).find(q)!=Str::npos)visible.push_back(i);
        }
    }
    Str toolName(int id)override{
        if(id==4)return search?L"Hide search":L"Search (Ctrl+F)";
        if(id==5)return saved?L"History":L"Saved favourites";
        if(id>=400)return L"Copy text from image";
        if(id>=300)return L"Pin reference";
        if(id>=200)return id-200<int(list().size())&&starIndex(list()[id-200])>=0?L"Remove favourite":L"Save encrypted favourite";
        if(id>=100)return !visible.empty()&&id==100+visible[clamp(top,0,int(visible.size())-1)]?L"Copy (Enter)":L"Copy";
        if(id==3)return L"Clear history";
        if(id==2)return record?L"Pause history":L"Track in background";
        if(id==1)return L"Add current clipboard (Ctrl+V)";
        return {};
    }
    vector<ClipEntry> clips;bool record=false;int top=0;
    inline static HWND activeWindow=nullptr;
    ULONGLONG revision=~0ull;
    ~Clips(){if(activeWindow==h)activeWindow=nullptr;if(record&&!History::tray)RemoveClipboardFormatListener(h);}
    void refresh(){
        using namespace History;
        if(!tray)return;
        vector<ClipEntry> next;
        {
            Guard lock(store.mutex,store.state);
            if(!lock.held||!store.valid()||revision==store.state->revision)return;
            record=store.state->recording;revision=store.state->revision;
            store.highWater=std::max(store.highWater,store.state->used);
            if(!store.state->used)store.releaseUnused();
            for(DWORD at=0;at<store.state->used;){
                auto& r=*(Record*)(store.data()+at);
                auto found=find_if(clips.begin(),clips.end(),[&](auto& item){return item.serial==r.serial;});
                if(found!=clips.end())next.push_back(std::move(*found));
                else{
                    ClipEntry e;e.serial=r.serial;
                    if(r.image)e.png.assign((BYTE*)(&r+1),(BYTE*)(&r+1)+r.bytes);
                    else e.value.assign((wchar_t*)(&r+1),r.bytes/2);
                    next.push_back(std::move(e));
                }
                at+=Store::span(r.bytes);
            }
        }
        reverse(next.begin(),next.end());clips.swap(next);top=0;
        for(auto& e:clips)if(!e.png.empty()&&e.value.empty())e.describePng();
        clips.erase(remove_if(clips.begin(),clips.end(),[](auto& e){return e.value.empty();}),clips.end());
        adjust();repaint();
    }
    void insert(ClipEntry item){
        if(History::tray){
            bool ok=item.png.empty()?History::store.add(false,item.value.data(),item.value.size()*2):History::store.add(true,item.png.data(),item.png.size());
            require(ok,L"Clipboard history holds up to 8 MiB.");refresh();return;
        }
        if(item.cost()>ClipEntry::budget)return;
        clips.erase(remove_if(clips.begin(),clips.end(),[&](auto& e){return e.value==item.value&&e.png==item.png;}),clips.end());
        clips.insert(clips.begin(),std::move(item));
        size_t used=0,keep=0;
        for(auto& entry:clips){used+=entry.cost();if(used>ClipEntry::budget||keep==40)break;keep++;}
        clips.resize(keep);top=0;repaint();
    }
    void collect(bool manual=false){
        ClipEntry item;
        try{if(item.read(h))insert(std::move(item));}catch(const Str&){if(manual)throw;}
    }
    int preferredHeight(){filter();return 62+(search?40:0)+clamp(int(visible.size()),1,6)*60;}
    int capacity()const{return max(1,(H-62-(search?40:0))/60);}
    void adjust(){
        if(!h||placement.fixedHeight||IsZoomed(h)||H==preferredHeight())return;
        RECT r;GetWindowRect(h,&r);MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi);
        int height=px(preferredHeight()+header);
        SetWindowPos(h,nullptr,r.left,max(int(mi.rcWork.top),min(int(r.top),int(mi.rcWork.bottom)-height)),r.right-r.left,height,SWP_NOACTIVATE|SWP_NOZORDER);
    }
    void draw(Graphics& g)override{
        filter();top=clamp(top,0,max(0,int(visible.size())-capacity()));
        if(search){
            toolChip(*this,g,4,94,{12,4,32,32},false,3);
            Pen edge(Color(34,ink.GetR(),ink.GetG(),ink.GetB()));g.DrawLine(&edge,16,42,W-16,42);
            if(allSelected){
                Rect highlight{51,8,W-70,24};
                if(typography){
                    auto line=typography->layout(query,15,W-70,32,false,false,false,Typography::rightToLeft(query));
                    DWRITE_TEXT_METRICS metrics{};
                    if(line&&SUCCEEDED(line->GetMetrics(&metrics))){
                        highlight.X+=int(metrics.left);
                        highlight.Width=min(W-70,int(ceil(metrics.widthIncludingTrailingWhitespace))+2);
                    }
                }
                roundBox(g,highlight,2,Color(85,tint.GetR(),tint.GetG(),tint.GetB()));
            }
            text(g,query.empty()?L"Search clipboard":allSelected?query:query+L"|",{51,4,W-70,32},15,query.empty()?muted:ink);
        }
        Pen rule(Color(27,ink.GetR(),ink.GetG(),ink.GetB()));
        for(int j=top;j<min(int(visible.size()),top+capacity());j++){
            int i=visible[j];auto& item=list()[i];int y=(search?44:4)+(j-top)*60;
            if(!item.png.empty()&&!item.thumb&&!item.previewFailed){
                try{item.previewPng();}catch(const Str&){item.previewFailed=true;}
            }
            bool over=hover>=100&&hover%100==i;
            hits.emplace_back(Rect(8,y,W-16,60),100+i);
            if(look.highlight&&over)roundBox(g,{8,y+2,W-16,56},5,Color(17,ink.GetR(),ink.GetG(),ink.GetB()));
            if(j!=top)g.DrawLine(&rule,16,y,W-16,y);
            if(item.thumb){
                g.DrawImage(item.thumb.get(),16,y+8,72,44);
                text(g,item.value,{100,y,W-269,60},14,over?tint:muted);
                if(over)toolChip(*this,g,400+i,90,{W-164,y+13,32,34},false,3);
                if(over)toolChip(*this,g,300+i,20,{W-126,y+13,32,34},false,3);
            }else{
                Str line=item.value.substr(0,300);
                for(auto& c:line)if(c<32)c=' ';
                text(g,line,{16,y,over?W-114:W-65,60},15,over?tint:ink);
            }
            if(over||starIndex(item)>=0)toolChip(*this,g,200+i,95,{W-88,y+13,32,34},starIndex(item)>=0,3);
            if(over)toolChip(*this,g,100+i,22,{W-50,y+13,32,34},false,3);
        }
        if(visible.empty())text(g,search?L"No matches":saved?L"No favourites":L"Empty clipboard",{0,search?44:4,W,60},14,muted,false,true);
        g.DrawLine(&rule,0,H-58,W,H-58);
        toolChip(*this,g,1,86,{12,H-46,32,34},false,3);
        hits.emplace_back(Rect(55,H-48,135,38),2);
        int x=58,y=H-38;
        roundBox(g,{x,y,34,18},9,record?tint:hover==2?muted:Color(255,93,96,105));
        SolidBrush knob(record?bg:ink);g.FillEllipse(&knob,x+(record?19:3),y+3,12,12);
        text(g,L"History",{x+41,y-7,80,32},14,ink);
        if(!search)toolChip(*this,g,4,94,{W-126,H-46,32,34},false,3);
        toolChip(*this,g,5,95,{W-88,H-46,32,34},saved,3);
        if(!saved&&!clips.empty())toolChip(*this,g,3,33,{W-50,H-46,32,34},false,3);
    }
    void click(int id)override{
        if(id==1)collect(true);
        if(id==2){
            if(History::tray){PostMessageW(History::tray,History::toggle,(WPARAM)History::receiver,0);return;}
            if(record){RemoveClipboardFormatListener(h);record=false;}
            else record=AddClipboardFormatListener(h)!=FALSE;
        }
        if(id==3){if(History::tray){History::store.clear();PostMessageW(History::tray,History::changed,1,0);refresh();}else clips.clear();}
        if(id==4){search=!search;allSelected=false;query.clear();top=0;}
        if(id==5){saved=!saved;top=0;}
        if(id>=100&&id%100<int(list().size())){
            auto& e=list()[id%100];
            if(id>=400)Vision::copyOCR(h,e.decode());
            else if(id>=300)pinHere(e.decode());
            else if(id>=200){
                int pos=starIndex(e);
                if(pos>=0){auto old=std::move(stars[pos]);stars.erase(stars.begin()+pos);try{persist();}catch(...){stars.insert(stars.begin()+pos,std::move(old));throw;}}
                else{require(stars.size()<40,L"Favourites full.");stars.insert(stars.begin(),e);try{persist();}catch(...){stars.erase(stars.begin());throw;}}
            }else e.copy(h);
        }
        adjust();repaint();
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_KEYDOWN&&w=='F'&&GetKeyState(VK_CONTROL)<0){if(!search)click(4);return 0;}
        if(m==WM_CHAR&&w==1&&search&&!query.empty()){allSelected=true;repaint();return 0;}
        if(allSelected&&(m==WM_LBUTTONDOWN||(m==WM_KEYDOWN&&(w==VK_LEFT||w==VK_RIGHT||w==VK_HOME||w==VK_END)))){
            allSelected=false;repaint();
        }
        if(m==WM_KEYDOWN&&((w==VK_ESCAPE&&!query.empty())||(w==VK_DELETE&&allSelected))){
            allSelected=false;top=0;query.clear();adjust();repaint();return 0;}
        if(m==WM_KEYDOWN&&w==VK_RETURN&&!visible.empty()){click(100+visible[clamp(top,0,int(visible.size())-1)]);return 0;}
        if(m==WM_CHAR&&w>=32&&!search)search=true;
        if(m==WM_CHAR&&search){
            if(allSelected&&(w==8||(w>=32&&w!=127))){query.clear();allSelected=false;}
            if(w==8){if(!query.empty())query.pop_back();}
            else if(w>=32&&w!=127&&query.size()<128)query+=wchar_t(w);
            top=0;adjust();repaint();return 0;
        }
        if(m==WM_KEYDOWN&&w=='V' &&GetKeyState(VK_CONTROL)<0){click(1);return 0;}
        if(m==WM_DROPFILES){
            auto drop=(HDROP)w;Items images;
            for(UINT i=0;i<min(40u,DragQueryFileW(drop,0xffffffff,nullptr,0));i++){
                Str path(DragQueryFileW(drop,i,nullptr,0)+1,0);
                DragQueryFileW(drop,i,path.data(),UINT(path.size()));path.pop_back();
                if(matchesType(path)==L"Images")images.emplace_back(path);
            }
            DragFinish(drop);
            for(auto& file:images){ClipEntry entry;entry.encode(load(file));insert(std::move(entry));adjust();}
            return 0;
        }
        if(m==WM_MOUSEWHEEL){
            int next=clamp(top-wheelSteps(w),0,max(0,int(visible.size())-capacity()));
            if(next!=top){top=next;hover=-1;hideTip();repaint();}
            return 0;
        }
        track(m,l,w);
        if(m==History::changed){refresh();return 0;}
        if(m==WM_CLIPBOARDUPDATE&&record&&GetClipboardOwner()!=h){collect();adjust();return 0;}
        return View::message(m,w,l);
    }
    // Opening history must not import a pre-launch or paused clipboard item.
    void openPanel(){
        fadeIn=true;
        placement.autoHeight=true;
        create(L"Kitski Clipboard",478,preferredHeight(),false,0,0,true,L"Window.Clipboard",380,192);
        DragAcceptFiles(h,TRUE);
    }
    void start(){
        starFile=localData()/L"favourites.dat";
        restore();refresh();
        openPanel();activeWindow=h;
        loop();
    }
};
