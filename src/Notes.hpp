#pragma once
#include "Sensitive.hpp"
#include <wincrypt.h>
#include "Voice.hpp"

// The notebook is opened only while editing. A docked tab keeps just a short
// first-line preview and the same event-driven surface as the timer.
namespace Notes {
static const wchar_t* key=AppPaths::notes;
static HWND window=nullptr;
static bool pinned(){
    DWORD d=0,n=sizeof d;
    return !RegGetValueW(HKEY_CURRENT_USER,key,L"Docked",RRF_RT_REG_DWORD,nullptr,&d,&n)&&d;
}
static void pin(DWORD yes){RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Docked",REG_DWORD,&yes,sizeof yes);}
static void hide(){pin(0);}
struct Book {
    static DATA_BLOB domain(){
        static BYTE label[]="Oryn.Notes.v1";
        return {sizeof label,label};
    }
    std::vector<wstring> pages{L""};
    size_t index=0;
    std::map<size_t,wstring> audio;
    static constexpr DWORD limit=8*1024*1024;
    wstring title(size_t which=SIZE_MAX)const{
        if(which==SIZE_MAX)which=index;
        auto& s=pages[which];
        auto i=s.find_first_not_of(L" \r\n\t");
        if(i==wstring::npos)return audio.count(which)?L"Voice note":L"New note";
        auto line=s.substr(i,std::min<size_t>(64,s.find_first_of(L"\r\n",i)-i));
        if(IS_HIGH_SURROGATE(line.back()))line.pop_back();
        return line;
    }
    bool load(){
        DWORD n=0;
        auto rc=RegGetValueW(HKEY_CURRENT_USER,key,L"Book",RRF_RT_REG_BINARY,nullptr,nullptr,&n);
        if(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND)return true;
        if(rc||!n||n>limit)return false;
        std::vector<BYTE> bytes(n);
        if(RegGetValueW(HKEY_CURRENT_USER,key,L"Book",RRF_RT_REG_BINARY,nullptr,bytes.data(),&n))return false;
        DATA_BLOB input{n,bytes.data()},plain{};
        auto salt=domain();
        if(!CryptUnprotectData(&input,nullptr,&salt,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain)&&
           !CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain))return false;
        wstring data((wchar_t*)plain.pbData,plain.cbData/2);SecureZeroMemory(plain.pbData,plain.cbData);LocalFree(plain.pbData);
        ScopedWipe wipe{data};
        if(data.size()<3||(data[0]!=1&&data[0]!=2)||data.back())return false;
        std::vector<wstring> next;std::map<size_t,wstring> clips;
        for(size_t i=2;i<data.size();){
            if(data[0]==2){
                auto n=data[i++];if(n!=0&&n!=38)return false;
                if(n){auto id=data.substr(i,n);if(voicePath(id).empty())return false;clips[next.size()]=id;i+=n;}
            }
            auto end=data.find(L'\0',i);if(end==wstring::npos||end-i>32767)return false;
            next.emplace_back(data,i,end-i);i=end+1;
        }
        if(data[1]>=next.size())return false;
        index=data[1];pages.swap(next);audio.swap(clips);return true;
    }
    bool save()const{
        size_t count=2+pages.size()*2+audio.size()*38;
        for(auto& page:pages)count+=page.size();
        if(count>limit/sizeof(wchar_t))return false;
        wstring data;data.reserve(count);data+=wchar_t(2);data+=wchar_t(index);
        for(size_t i=0;i<pages.size();++i){
            auto clip=audio.find(i);
            if(clip==audio.end())data+=wchar_t(0);
            else {data+=wchar_t(clip->second.size());data+=clip->second;}
            data+=pages[i];data+=L'\0';}
        DATA_BLOB input{DWORD(data.size()*2),(BYTE*)data.data()},sealed{};
        auto salt=domain();
        BOOL encrypted=CryptProtectData(&input,L"Oryn Notes",&salt,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&sealed);
        SecureZeroMemory(data.data(),input.cbData);
        if(!encrypted)return false;
        bool ok=sealed.cbData<=limit&&!RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Book",REG_BINARY,sealed.pbData,sealed.cbData);
        LocalFree(sealed.pbData);return ok;
    }
};
static bool dock(HWND panel,const Book* loaded=nullptr){
    Book b;
    if(Countdown::noteTab)return true;
    if(!loaded&&!b.load()){note(L"Could not unlock your notes.");return false;}
    auto title=(loaded?*loaded:b).title();
    if(!Countdown::dock(panel,title.c_str(),hide))return false;
    pin(1);return true;
}
struct Editor {
    Book book;
    Painter p;
    Flow flow;
    HWND h=nullptr,edit=nullptr;
    HFONT font=nullptr;
    WNDPROC oldEdit=nullptr;
    float opacity=1,from=1;
    int leaving=0;
    void finishMotion(){
        DockMotion::end(h,2);
        int action=leaving;leaving=0;
        if(action==2){hide();DestroyWindow(h);return;}
        if(action==1&&dock(h,&book))return;
        opacity=1;
        if(GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_LAYERED)SetLayeredWindowAttributes(h,0,255,LWA_ALPHA);
        if(action==1)note(L"Could not dock Notes.");
    }
    void animate(int action){
        leaving=action;
        if(!p.motion||!Flow::beginFade(h)||!DockMotion::begin(h,2)){finishMotion();return;}
        from=action?opacity:0;
        opacity=from;start=DockMotion::now();
        SetLayeredWindowAttributes(h,0,BYTE(255*opacity+.5f),LWA_ALPHA);
    }
    void step(){
        float t=std::min(1.f,float(DockMotion::now()-start)/(leaving?105.f:142.f));
        opacity=leaving?from*Flow::exitCurve(t):1-(1-t)*(1-t)*(1-t);
        SetLayeredWindowAttributes(h,0,BYTE(255*opacity+.5f),LWA_ALPHA);
        if(t>=1)finishMotion();
    }
    float scale=1;
    int hot=-1,confirm=0,pressed=0,choice=12;
    void prompt(int action){
        confirm=action;choice=12;pressed=0;hot=-1;
        InvalidateRect(h,nullptr,FALSE);
    }
    void drawPrompt(){
        auto r=p.rt.Get();
        auto red=ColorF(p.light?0xb52330:0xff8e91);
        p.label(confirm==9?L"Remove audio?":attached()?L"Delete note & audio?":L"Delete note?",78,258,p.ink,150);
        for(int id:{11,12}){
            bool danger=id==11;
            float x=danger?201:279;
            auto c=danger?red:p.ink;
            auto b=RoundedRect(RectF(x-36,244,x+36,272),6,6);
            r->FillRoundedRectangle(b,p.color(c,hot==id?.2f:danger?.105f:.055f));
            if(choice==id&&hot!=11&&hot!=12)r->DrawRoundedRectangle(b,p.color(c,.25f),1);
            p.label(danger?(confirm==9?L"Remove":L"Delete"):L"Cancel",x,258,c,70);
        }
    }
    bool suppressEnter=false,loading=false,dirty=false,failed=false;
    double start=0;
    static constexpr int width=326,height=280;
    int firstTab=0,wheel=0;
    int tabCount()const{return std::min(3,int(book.pages.size()));}
    int tabEdge()const{return book.pages.size()>3?29:9;}
    float tabWidth()const{return (width-2.f*tabEdge())/tabCount();}
    int tabHit(int x,int y)const{
        if(book.pages.size()<2||y<40||y>=72)return 0;
        if(x<tabEdge())return tabEdge()==29?4:0;
        if(x>=width-tabEdge())return tabEdge()==29?5:0;
        return 20+firstTab+int((x-tabEdge())/tabWidth());
    }
    void tabs(ColorF gold){
        if(book.pages.size()<2)return;
        auto r=p.rt.Get();float span=tabWidth();
        for(int i=0;i<tabCount();i++){
            int j=i+firstTab;
            bool active=size_t(j)==book.index;
            float x=tabEdge()+span*i;
            if(p.look.highlight&&(active||hot==20+j))r->FillRectangle(RectF(x+1,40,x+span-1,72),p.color(active?gold:p.ink,active?.075f:.045f));
            auto label=book.title(j);
            if(book.pages[j].empty()&&!book.audio.count(j))label=L"Note "+std::to_wstring(j+1);
            p.label(label,x+span/2,55,active||hot==20+j?gold:p.ink,span-14,active||hot==20+j?1:.72f);
            if(active)r->FillRoundedRectangle(RoundedRect(RectF(x+9,70,x+span-9,72),1,1),p.color(gold));
        }
        if(book.pages.size()>3){
            p.symbol("M15 5L8 12L15 19",15,56,.72f,p.ink,hot==4?1:.68f);
            p.symbol("M9 5L16 12L9 19",311,56,.72f,p.ink,hot==5?1:.68f);
        }
    }
    bool tabWheel(WPARAM w,LPARAM l){
        POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);
        if(book.pages.size()<2||pt.y<px(40)||pt.y>=px(72))return false;
        wheel+=GET_WHEEL_DELTA_WPARAM(w);
        if(abs(wheel)>=WHEEL_DELTA){int dir=wheel>0?4:5;wheel%=WHEEL_DELTA;command(dir);}
        return true;
    }
    int px(int n)const{return int(n*scale+.5f);}
    ~Editor(){if(font)DeleteObject(font);}
    #include "VoiceEditor.hpp"
    void solidSurface(){
        // Use an opaque background with the theme colors and native corners.
        int dark=!p.light,corner=2;DWORD border=0xfffffffe;
        DwmSetWindowAttribute(h,20,&dark,sizeof dark);
        DwmSetWindowAttribute(h,33,&corner,sizeof corner);
        DwmSetWindowAttribute(h,34,&border,sizeof border);
        p.opaque=true;
    }
    void page(){
        prompt(0);
        firstTab=std::clamp(firstTab,std::max(0,int(book.index)-2),std::min(int(book.index),int(book.pages.size())-tabCount()));
        voice.load(attached()?book.audio.at(book.index):L"");voiceLayout();
        loading=true;
        SetWindowTextW(edit,book.pages[book.index].c_str());
        SendMessageW(edit,EM_SETSEL,book.pages[book.index].size(),book.pages[book.index].size());SendMessageW(edit,EM_SCROLLCARET,0,0);
        loading=false;
        SetFocus(edit);InvalidateRect(h,nullptr,FALSE);
    }
    void layout(UINT dpi){
        scale=dpi/96.f;
        p.surface(px(width),px(height));p.scale=scale;
        if(!edit)return;
        
        auto next=CreateFontW(-px(16),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        if(next){SendMessageW(edit,WM_SETFONT,(WPARAM)next,TRUE);if(font)DeleteObject(font);font=next;}
        voiceLayout();
    }
    bool flush(){
        KillTimer(h,1);
        if(!dirty)return true;
        wstring value(GetWindowTextLengthW(edit)+1,0);
        int n=GetWindowTextW(edit,value.data(),int(value.size()));
        value.resize(n);book.pages[book.index]=std::move(value);
        dirty=failed=!book.save();
        InvalidateRect(h,nullptr,FALSE);return !failed;
    }
    void select(size_t next){
        auto prev=book.index;book.index=next;
        if(!book.save()){book.index=prev;note(L"Could not save your notes.");return;}
        page();
    }
    void command(int id){
        if(leaving)return;
        bool approved=confirm&&id==11;
        if(approved)id=confirm;
        if(confirm)prompt(0);
        if(id==12||id==11)return;
        if(id==9&&!approved&&attached()&&!voice.mic&&!voice.job){
            stopVoice();prompt(9);return;
        }
        if(id>=20&&(size_t(id-20)>=book.pages.size()||book.index==size_t(id-20)))return;
        if((id==4||id==5)&&book.pages.size()==1)return;
        if(id>=7&&id<=9){voiceAction(id);return;}
        if(voice.job){note(L"Wait for transcription or cancel it first.");return;}
        stopVoice();
        if(!flush()){note(L"Unable to save. Your note is still open.");return;}
        if(id>=20){select(id-20);return;}
        if(id==1||id==2){animate(id);return;}
        if(id==3){
            if(book.pages.size()>=65535)return;
            book.pages.emplace_back();select(book.pages.size()-1);
            if(book.index+1!=book.pages.size())book.pages.pop_back();
        }
        if(id==4||id==5)select((book.index+book.pages.size()+(id==4?-1:1))%book.pages.size());
        if(id==6){
            if(!approved&&(attached()||!book.pages[book.index].empty())){prompt(6);return;}
            Book next=book;next.audio.clear();
            for(auto& [i,id]:book.audio)if(i!=book.index)next.audio[i-(i>book.index)]=id;
            next.pages.erase(next.pages.begin()+next.index);
            if(next.pages.empty())next.pages.emplace_back();
            next.index=std::min(next.index,next.pages.size()-1);
            if(!next.save()){note(L"Could not delete the note.");return;}
            if(attached())DeleteFileW(voice.path.c_str());
            book=std::move(next);page();
        }
    }
    int hit(int x,int y){
        x=int(x/scale);y=int(y/scale);
        auto inside=[&](int a,int b){return abs(x-a)<=15&&abs(y-b)<=15;};
        if(confirm&&y>=236){
            if(y>=244&&y<272){
                if(x>=165&&x<237)return 11;
                if(x>=243&&x<315)return 12;
            }
            return 0;
        }
        if(int id=tabHit(x,y))return id;
        if(inside(271,20))return 1;
        if(inside(304,20))return 2;
        if(!attached()&&inside(59,257))return 7;
        if(attached()){
            if(inside(25,215))return 7;
            if(!voice.mic){
                if(inside(268,215))return 8;
                if(inside(301,215))return 9;
                if(x>=42&&x<=193&&abs(y-215)<16)return 10;
            }
        }
        if(inside(25,257))return 3;
        if(inside(301,257))return 6;
        return 0;
    }
    void paint(HDC dc){
        auto r=p.rt.Get();r->BeginDraw();r->SetTransform(p.transform());
        auto gold=p.accent;
        auto base=p.light?0xfafbfc:0x202126;
        r->Clear(ColorF(p.light?0xedeef1:0x191a1e));
        r->FillRectangle(RectF(0,book.pages.size()>1?72:40,width,236),p.color(ColorF(base)));
        tabs(gold);
        p.symbol(outline(L"Notes"),24,20,.81f,gold);
        const wchar_t* tips[]={L"",L"Minimize",L"Close",L"New note",L"Previous",L"Next",L"Delete",
            voice.mic?L"Stop":!attached()?L"Record":voice.playing?L"Pause":L"Play",
            voice.job?L"Cancel":L"Transcribe",L"Remove audio",L"Seek"};
        if(!failed&&!voice.mic&&!voice.job&&hot>=20&&size_t(hot-20)<book.pages.size()){
            p.label(book.title(hot-20),143,20,p.ink,202,.85f);
        }else if(voice.mic||voice.job||failed||(hot>0&&hot<11)||!GetWindowTextLengthW(edit)){
            auto label=failed?L"Not saved":hot>0&&hot<11?tips[hot]:voice.mic?L"Recording":voice.job?L"Transcribing":attached()?L"Voice note":L"New note";
            p.label(label,86,20,failed?ColorF(0xf57971):p.ink,100,.85f);
        }
        auto button=[&](int id,int x,int y,const char* path){
            if(p.look.highlight&&hot==id)r->FillEllipse(Ellipse(Point2F(x,y),14,14),p.color(p.ink,.10f));
            p.symbol(path,x,y,.83f,id==3?gold:id==6&&hot==6?ColorF(0xff8686):hot==id?gold:p.ink,hot==id||id==3?1:.8f);
        };
        voicePaint(gold);
        button(1,271,20,"M5 12H19");button(2,304,20,"M5 5L19 19 M5 19L19 5");
        if(confirm)drawPrompt();else{
        button(3,25,257,"M3 12H21 M12 3V21");
        button(6,301,257,"M3 6H21 M9 6V3H15V6 M6 6L7 21H17L18 6 M10 10V17 M14 10V17");
        }
        if(p.end()==D2DERR_RECREATE_TARGET&&p.recovered)InvalidateRect(h,nullptr,FALSE);
        else BitBlt(dc,0,0,p.side,p.rows,p.dc,0,0,SRCCOPY);
    }
    static LRESULT CALLBACK input(HWND e,UINT msg,WPARAM w,LPARAM l){
        auto a=(Editor*)GetWindowLongPtrW(e,GWLP_USERDATA);
        if(a->leaving&&((msg>=WM_KEYFIRST&&msg<=WM_KEYLAST)||msg==WM_PASTE||msg==WM_CUT||msg==WM_CLEAR))return 0;
        if(msg==WM_KEYUP&&w==VK_RETURN)a->suppressEnter=false;
        if(a->suppressEnter&&(msg==WM_KEYDOWN||msg==WM_CHAR)&&w==VK_RETURN)return 0;
        if(a->confirm&&msg==WM_LBUTTONDOWN)a->prompt(0);
        if(a->confirm&&msg==WM_KEYDOWN){
            if(w==VK_ESCAPE||w==VK_RETURN){
                a->suppressEnter=w==VK_RETURN;
                if(!(l&(1L<<30)))a->command(w==VK_RETURN?a->choice:12);
                return 0;
            }
            if(w==VK_TAB||w==VK_LEFT||w==VK_RIGHT){
                a->choice=w==VK_LEFT?11:w==VK_RIGHT?12:23-a->choice;
                a->hot=-1;InvalidateRect(a->h,nullptr,FALSE);return 0;
            }
            if(w!=VK_SHIFT&&w!=VK_CONTROL)a->prompt(0);
        }
        if(a->confirm&&msg==WM_CHAR&&w==VK_TAB)return 0;
        if(msg==WM_MOUSEWHEEL&&a->tabWheel(w,l))return 0;
        if(msg==WM_KEYDOWN){
            bool ctrl=GetKeyState(VK_CONTROL)<0;
            int cmd=w==VK_ESCAPE?1:!ctrl?0:(w=='N'||w=='T')?3:w==VK_TAB?(GetKeyState(VK_SHIFT)<0?4:5):w==VK_PRIOR?4:w==VK_NEXT?5:0;
            if(ctrl&&w=='S'){a->flush();return 0;}
            if(cmd){if(!(l&(1L<<30)))PostMessageW(a->h,Protocol::NoteCommand,cmd,0);return 0;}
            if(ctrl&&w=='A'){SendMessageW(e,EM_SETSEL,0,-1);return 0;}
        }
        if(msg==WM_CHAR&&(w==27||w==20||w==9&&GetKeyState(VK_CONTROL)<0||w==14||w==19||w==1))return 0;
        return CallWindowProcW(a->oldEdit,e,msg,w,l);
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT m,WPARAM w,LPARAM l){
        auto a=(Editor*)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
        if(m==WM_NCCREATE){
            a=(Editor*)((CREATESTRUCTW*)l)->lpCreateParams;a->h=hwnd;
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)a);
        }
        if(!a)return DefWindowProcW(hwnd,m,w,l);
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
        switch(m){
        case WM_SETTINGCHANGE:case WM_THEMECHANGED:case Protocol::RefreshTheme:
            a->p.theme();a->solidSurface();
            RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{PAINTSTRUCT ps;auto dc=BeginPaint(hwnd,&ps);a->paint(dc);EndPaint(hwnd,&ps);return 0;}
        case WM_SETFOCUS:if(a->edit)SetFocus(a->edit);return 0;
        case WM_CTLCOLOREDIT:{
            auto dc=(HDC)w;auto color=a->p.light?RGB(250,251,252):RGB(32,33,38);
            SetTextColor(dc,a->p.light?RGB(22,23,27):RGB(247,248,250));
            SetBkColor(dc,color);SetDCBrushColor(dc,color);return (LRESULT)GetStockObject(DC_BRUSH);}
        case WM_COMMAND:if(!a->loading&&HIWORD(w)==EN_CHANGE){
            a->dirty=true;if(!SetTimer(hwnd,1,420,nullptr))a->flush();
        }return 0;
        case MM_WIM_DATA:
            if(a->voice.mic&&(HWAVEIN)w==a->voice.mic){
                if(!a->voice.packet((WAVEHDR*)l,true))a->stopVoice();
                InvalidateRect(hwnd,nullptr,FALSE);
            }return 0;
        case WM_QUERYENDSESSION:a->stopVoice();return a->flush();
        case WM_TIMER:
            if(w==3)a->voiceTick();
            if(w==1)a->flush();
            if(w==2)a->step();
            return 0;
        case Protocol::NoteCommand:a->command(int(w));return 0;
        case WM_CLOSE:a->command(2);return 0;
        case WM_NCHITTEST:{
            POINT pt{x,y};ScreenToClient(hwnd,&pt);
            if(pt.y<a->px(40)&&!a->hit(pt.x,pt.y))return HTCAPTION;
            return HTCLIENT;}
        case WM_MOUSEMOVE:{
            int id=a->hit(x,y);
            if(id!=a->hot){
                a->hot=id;InvalidateRect(hwnd,nullptr,FALSE);
                TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,hwnd,0};TrackMouseEvent(&t);
            }
            if(id)SetCursor(LoadCursor(nullptr,IDC_HAND));return 0;}
        case WM_MOUSEWHEEL:if(a->tabWheel(w,l))return 0;break;
        case WM_MOUSELEAVE:a->hot=-1;InvalidateRect(hwnd,nullptr,FALSE);return 0;
        case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE&&a->confirm)a->prompt(0);break;
        case WM_LBUTTONDOWN:a->pressed=a->hit(x,y);return 0;
        case WM_LBUTTONUP:{int id=a->hit(x,y);
            int down=a->pressed;a->pressed=0;
            if(!down||down!=id)return 0;
            if(id==10){
            if(a->confirm)a->prompt(0);
            auto& v=a->voice;v.pos=unsigned(std::clamp((x/a->scale-46)/141.f,0.f,1.f)*(v.bytes/32));
            if(v.playing)v.play();InvalidateRect(hwnd,nullptr,FALSE);
        }else if(id>0)a->command(id);else SetFocus(a->edit);return 0;}
        case WM_DPICHANGED:{
            auto b=*(RECT*)l;a->layout(HIWORD(w));
            SetWindowPos(hwnd,nullptr,b.left,b.top,a->px(width),a->px(height),SWP_NOZORDER|SWP_NOACTIVATE);return 0;}
        case WM_NCDESTROY:
            DockMotion::end(hwnd,2);
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);if(window==hwnd){window=nullptr;PostMessageW(host,Protocol::NotesClosed,0,0);}break;
        }
        return DefWindowProcW(hwnd,m,w,l);
    }
};
static std::unique_ptr<Editor> current;
static void flush(){if(window&&current)current->flush();}
static void shutdown(){
    if(window)current->stopVoice();flush();if(window)DestroyWindow(window);
    current.reset();if(Countdown::noteTab)DestroyWindow(Countdown::noteTab->h);
}
static bool append(Book& book,const wstring& value){
    if(book.audio.count(book.index)||!book.pages[book.index].empty()){
        if(book.pages.size()>=65535){note(L"Notebook full.");return false;}
        book.index=book.pages.size();book.pages.emplace_back();
    }
    book.pages[book.index]=value;
    if(book.save())return true;
    note(L"Unable to save note.");return false;
}
static void open(const wstring& clip={}){
    if(window){
        auto& e=*current;
        if(e.leaving){e.leaving=0;e.finishMotion();}
        if(!clip.empty()){
            if(e.voice.job||e.voice.mic||!e.flush())return;
            e.stopVoice();
            auto next=e.book;
            if(!append(next,clip))return;
            e.book=std::move(next);e.page();
        }
        SetForegroundWindow(window);SetFocus(e.edit);return;
    }
    auto a=std::make_unique<Editor>();
    if(!a->book.load()){note(L"Could not unlock your notes.");return;}
    if(!clip.empty()&&!append(a->book,clip))return;
    POINT cursor;GetCursorPos(&cursor);
    auto mon=MonitorFromPoint(cursor,MONITOR_DEFAULTTONEAREST);
    if(!a->p.init())return;
    a->layout(monitorDpi(mon));
    if(!a->p.bmp)return;
    MONITORINFO mi{sizeof mi};GetMonitorInfoW(mon,&mi);
    auto work=mi.rcWork;
    WNDCLASSW cls{};cls.lpfnWndProc=Editor::proc;cls.lpszClassName=L"Oryn.Notes";
    cls.hInstance=GetModuleHandleW(nullptr);cls.hCursor=LoadCursor(nullptr,IDC_ARROW);cls.hIcon=orbitIcon();RegisterClassW(&cls);
    HWND h=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,cls.lpszClassName,L"Oryn Notes",WS_POPUP|WS_CLIPCHILDREN,
        (work.left+work.right-a->p.side)/2,(work.top+work.bottom-a->p.rows)/2,a->p.side,a->p.rows,nullptr,nullptr,cls.hInstance,a.get());
    if(!h)return;
    a->flow.read();a->flow.place(h);
    a->edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_LEFT|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN|ES_NOHIDESEL,
        0,0,1,1,h,nullptr,cls.hInstance,nullptr);
    if(!a->edit){DestroyWindow(h);return;}
    SetWindowLongPtrW(a->edit,GWLP_USERDATA,(LONG_PTR)a.get());
    a->oldEdit=(WNDPROC)SetWindowLongPtrW(a->edit,GWLP_WNDPROC,(LONG_PTR)Editor::input);
    SendMessageW(a->edit,EM_SETLIMITTEXT,32767,0);a->layout(GetDpiForWindow(h));a->page();
    a->solidSurface();
    if(Countdown::noteTab)DestroyWindow(Countdown::noteTab->h);
    window=h;current=std::move(a);pin(1);
    current->animate(0);
    Flow::showPanel(h);SetForegroundWindow(h);SetFocus(current->edit);
    RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
    current->start=DockMotion::now();
}
// Accept plain text from the matching tool helper, never file paths or commands.
static wstring incoming;
static bool receive(HWND sender,const COPYDATASTRUCT* data){
    if(!data||data->dwData!=0x4f52564e||!data->lpData||!data->cbData||data->cbData%2||data->cbData>65534||!incoming.empty())return false;
    DWORD pid=0;GetWindowThreadProcessId(sender,&pid);
    HANDLE proc=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!proc)return false;
    wchar_t path[32768];DWORD len=_countof(path);
    bool valid=QueryFullProcessImageNameW(proc,0,path,&len)&&!_wcsicmp(path,exe);
    CloseHandle(proc);if(!valid)return false;
    if(window&&(current->voice.job||current->voice.mic))return false;
    incoming.assign((const wchar_t*)data->lpData,data->cbData/2);
    if(incoming.find(L'\0')!=wstring::npos||!PostMessageW(host,Protocol::ImportNote,0,0)){incoming.clear();return false;}
    return true;
}
static void importNote(){
    wstring value;value.swap(incoming);if(value.empty())return;
    open(value);
}

}
