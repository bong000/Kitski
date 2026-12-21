#pragma once
#include "Sensitive.hpp"
#include <wincrypt.h>
#include "Voice.hpp"

// The notebook is opened only while editing. A docked tab keeps just a short
// title preview and the same event-driven surface as the timer.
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
    std::map<size_t,wstring> names;
    static constexpr size_t maxName=64;
    static constexpr DWORD limit=8*1024*1024;
    wstring title(size_t which=SIZE_MAX)const{
        if(which==SIZE_MAX)which=index;
        if(auto it=names.find(which);it!=names.end())return it->second;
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
        if(data.size()<3||data[0]<1||data[0]>3||data.back())return false;
        std::vector<wstring> next;std::map<size_t,wstring> clips,titles;
        for(size_t i=2;i<data.size();){
            if(data[0]>=2){
                auto n=data[i++];if(n!=0&&n!=38)return false;
                if(n){auto id=data.substr(i,n);if(voicePath(id).empty())return false;clips[next.size()]=id;i+=n;}
            }
            if(data[0]==3){
                auto end=data.find(L'\0',i);if(end==wstring::npos||end-i>maxName)return false;
                if(end>i)titles[next.size()]=data.substr(i,end-i);
                i=end+1;
            }
            auto end=data.find(L'\0',i);if(end==wstring::npos||end-i>32767)return false;
            next.emplace_back(data,i,end-i);i=end+1;
        }
        if(data[1]>=next.size())return false;
        index=data[1];pages.swap(next);audio.swap(clips);names.swap(titles);return true;
    }
    bool save()const{
        size_t count=2+pages.size()*2+audio.size()*38;
        if(!names.empty()){
            count+=pages.size();
            for(auto& [i,name]:names)count+=name.size();
        }
        for(auto& page:pages)count+=page.size();
        if(count>limit/sizeof(wchar_t))return false;
        wstring data;data.reserve(count);data+=wchar_t(names.empty()?2:3);data+=wchar_t(index);
        for(size_t i=0;i<pages.size();++i){
            auto clip=audio.find(i);
            if(clip==audio.end())data+=wchar_t(0);
            else {data+=wchar_t(clip->second.size());data+=clip->second;}
            if(!names.empty()){
                if(auto it=names.find(i);it!=names.end())data+=it->second;
                data+=L'\0';
            }
            data+=pages[i];data+=L'\0';}
        DATA_BLOB input{DWORD(data.size()*2),(BYTE*)data.data()},sealed{};
        auto salt=domain();
        BOOL encrypted=CryptProtectData(&input,L"Kitski Notes",&salt,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&sealed);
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
    HWND titleEdit=nullptr;
    WNDPROC oldTitle=nullptr;
    bool renaming=false;
    POINT titleDown{};
    wstring initialName;
    int titleWidth()const{return std::min(width-128,300);}
    void layoutTitle(){
        if(titleEdit)MoveWindow(titleEdit,px(44),px(10),px(titleWidth()),px(22),FALSE);
    }
    void finishName(bool accept){
        if(!renaming)return;
        renaming=false;
        wchar_t buf[Book::maxName+1]{};
        if(accept)GetWindowTextW(titleEdit,buf,int(std::size(buf)));
        ShowWindow(titleEdit,SW_HIDE);
        SetWindowTextW(titleEdit,L"");
        wstring name(buf);
        if(accept&&name!=initialName){
            size_t i=name.find_first_not_of(L" \r\n\t");
            if(i==wstring::npos)book.names.erase(book.index);
            else{
                name=name.substr(i,name.find_last_not_of(L" \r\n\t")-i+1);
                if(IS_HIGH_SURROGATE(name.back()))name.pop_back();
                if(!name.empty())book.names[book.index]=name;
            }
            dirty=true;flush();
        }
        initialName.clear();InvalidateRect(h,nullptr,FALSE);
    }
    static LRESULT CALLBACK titleInput(HWND e,UINT msg,WPARAM w,LPARAM l){
        auto a=(Editor*)GetWindowLongPtrW(e,GWLP_USERDATA);
        if(msg==WM_KEYDOWN){
            if(w==VK_RETURN||w==VK_ESCAPE||w==VK_TAB||(w=='S'&&GetKeyState(VK_CONTROL)<0)){
                a->finishName(w!=VK_ESCAPE);SetFocus(a->edit);return 0;
            }
            if(w=='A'&&GetKeyState(VK_CONTROL)<0){SendMessageW(e,EM_SETSEL,0,-1);return 0;}
        }
        if(msg==WM_CHAR&&(!a->renaming||w==1||w==VK_RETURN||w==VK_ESCAPE||w==VK_TAB||w==19))return 0;
        return CallWindowProcW(a->oldTitle,e,msg,w,l);
    }
    void renameNote(){
        if(leaving||renaming||!flush())return;
        if(confirm)prompt(0);
        if(!titleEdit){
            titleEdit=CreateWindowW(L"EDIT",L"",WS_CHILD|ES_AUTOHSCROLL,0,0,1,1,h,nullptr,GetModuleHandleW(nullptr),nullptr);
            if(!titleEdit)return;
            SetWindowLongPtrW(titleEdit,GWLP_USERDATA,(LONG_PTR)this);
            oldTitle=(WNDPROC)SetWindowLongPtrW(titleEdit,GWLP_WNDPROC,(LONG_PTR)titleInput);
            SendMessageW(titleEdit,EM_SETLIMITTEXT,Book::maxName,0);
            SendMessageW(titleEdit,WM_SETFONT,(WPARAM)font,FALSE);
            layoutTitle();
        }
        initialName=book.title();
        SetWindowTextW(titleEdit,initialName.c_str());
        renaming=true;ShowWindow(titleEdit,SW_SHOWNA);SetFocus(titleEdit);
        SendMessageW(titleEdit,EM_SETSEL,0,-1);
        InvalidateRect(h,nullptr,FALSE);
    }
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
        p.label(confirm==9?L"Remove audio?":attached()?L"Delete note & audio?":L"Delete note?",78,(height-22),p.ink,150);
        for(int id:{11,12}){
            bool danger=id==11;
            float x=danger?(width-125):(width-47);
            auto c=danger?red:p.ink;
            auto b=RoundedRect(RectF(x-36,(height-36),x+36,(height-8)),6,6);
            r->FillRoundedRectangle(b,p.color(c,hot==id?.2f:danger?.105f:.055f));
            if(choice==id&&hot!=11&&hot!=12)r->DrawRoundedRectangle(b,p.color(c,.25f),1);
            p.label(danger?(confirm==9?L"Remove":L"Delete"):L"Cancel",x,(height-22),c,70);
        }
    }
    bool suppressEnter=false,loading=false,dirty=false,failed=false;
    double start=0;
    int width=326,height=280;
    Flow::Placement placement{L"Window.Notes"};
    bool sizing=false;
    void resizeSurface(int w,int hgt){
        // Keep the Direct2D target bound across small moves of the border.
        if(sizing){w=(w+63)&~63;hgt=(hgt+63)&~63;}
        if(p.surface(w,hgt))p.scale=scale;
    }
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
            if(book.pages[j].empty()&&!book.audio.count(j)&&!book.names.count(j))label=L"Note "+std::to_wstring(j+1);
            p.label(label,x+span/2,55,active||hot==20+j?gold:p.ink,span-14,active||hot==20+j?1:.72f);
            if(active)r->FillRoundedRectangle(RoundedRect(RectF(x+9,70,x+span-9,72),1,1),p.color(gold));
        }
        if(book.pages.size()>3){
            p.symbol("M15 5L8 12L15 19",15,56,.72f,p.ink,hot==4?1:.68f);
            p.symbol("M9 5L16 12L9 19",(width-15),56,.72f,p.ink,hot==5?1:.68f);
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
        bool changeFont=!font||scale!=dpi/96.f;
        scale=dpi/96.f;
        p.surface(px(width),px(height));p.scale=scale;
        if(!edit)return;
        if(!changeFont){voiceLayout();return;}
        
        auto next=CreateFontW(-px(16),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        if(next){
            SendMessageW(edit,WM_SETFONT,(WPARAM)next,TRUE);
            if(titleEdit)SendMessageW(titleEdit,WM_SETFONT,(WPARAM)next,TRUE);
            if(font)DeleteObject(font);font=next;
        }
        voiceLayout();
    }
    bool indexPending=false;
    bool flush(bool switching=false){
        if(!dirty&&switching)return true;
        KillTimer(h,1);
        if(!dirty&&!indexPending)return true;
        if(dirty){
            wstring value(GetWindowTextLengthW(edit)+1,0);
            int n=GetWindowTextW(edit,value.data(),int(value.size()));
            value.resize(n);book.pages[book.index]=std::move(value);
        }
        indexPending=false;
        dirty=failed=!book.save();
        InvalidateRect(h,nullptr,FALSE);return !failed;
    }
    void select(size_t next,bool creating=false){
        auto prev=book.index;book.index=next;
        // Coalesce only navigation. Edited content is flushed before switching.
        if(creating||!SetTimer(h,1,420,nullptr)){
            if(!book.save()){book.index=prev;note(L"Could not save your notes.");return;}
            indexPending=false;
        }else indexPending=true;
        page();
    }
    void command(int id){
        if(leaving)return;
        if(id==13||id==20+int(book.index)){renameNote();return;}
        finishName(true);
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
        if(!flush(id>=20||id==4||id==5)){note(L"Unable to save. Your note is still open.");return;}
        if(id>=20){select(id-20);return;}
        if(id==1||id==2){animate(id);return;}
        if(id==3){
            if(book.pages.size()>=65535)return;
            book.pages.emplace_back();select(book.pages.size()-1,true);
            if(book.index+1!=book.pages.size())book.pages.pop_back();
        }
        if(id==4||id==5)select((book.index+book.pages.size()+(id==4?-1:1))%book.pages.size());
        if(id==6){
            if(!approved&&(attached()||book.names.count(book.index)||!book.pages[book.index].empty())){prompt(6);return;}
            Book next=book;next.audio.clear();
            next.names.clear();
            for(auto& [i,name]:book.names)if(i!=book.index)next.names[i-(i>book.index)]=name;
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
        if(confirm&&y>=(height-44)){
            if(y>=(height-36)&&y<(height-8)){
                if(x>=(width-161)&&x<(width-89))return 11;
                if(x>=(width-83)&&x<(width-11))return 12;
            }
            return 0;
        }
        if(int id=tabHit(x,y))return id;
        if(y>=6&&y<34&&x>=44&&x<44+titleWidth())return 13;
        if(inside((width-55),20))return 1;
        if(inside((width-22),20))return 2;
        if(!attached()&&inside(59,(height-23)))return 7;
        if(attached()){
            if(inside(25,(height-65)))return 7;
            if(!voice.mic&&voiceControls>=1){
                if(inside((width-58),(height-65)))return 8;
                if(inside((width-25),(height-65)))return 9;
                if(x>=42&&x<=(width-133)&&abs(y-(height-65))<16)return 10;
            }
        }
        if(inside(25,(height-23)))return 3;
        if(inside((width-25),(height-23)))return 6;
        return 0;
    }
    void paint(HDC dc){
        auto r=p.rt.Get();r->BeginDraw();r->SetTransform(p.transform());
        auto gold=p.accent;
        auto base=p.light?0xfafbfc:0x202126;
        r->Clear(ColorF(p.light?0xedeef1:0x191a1e));
        r->FillRectangle(RectF(0,book.pages.size()>1?72:40,width,(height-44)),p.color(ColorF(base)));
        tabs(gold);
        p.symbol(outline(L"Notes"),24,20,.81f,gold);
        const wchar_t* tips[]={L"",L"Minimize",L"Close",L"New note",L"Previous",L"Next",L"Delete",
            voice.mic?L"Stop":!attached()?L"Record":voice.playing?L"Pause":L"Play",
            voice.job?L"Cancel":L"Transcribe",L"Remove audio",L"Seek"};
        if(!renaming){
            wstring label=failed?L"Not saved":hot>0&&hot<11?tips[hot]:voice.mic?L"Recording":voice.job?L"Transcribing":
                book.title(hot>=20&&size_t(hot-20)<book.pages.size()?size_t(hot-20):book.index);
            int span=titleWidth()-(hot==13?20:0);
            p.font->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            p.label(label,46+span*.5f,20,failed?ColorF(0xf57971):hot==13?gold:p.ink,span);
            p.font->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            if(hot==13)p.symbol("M4 16L16 4L20 8L8 20L4 20Z M13 7L17 11",56+span,20,.72f,gold);
        }
        auto button=[&](int id,int x,int y,const char* path){
            if(p.look.highlight&&hot==id)r->FillEllipse(Ellipse(Point2F(x,y),14,14),p.color(p.ink,.10f));
            p.symbol(path,x,y,.83f,id==3?gold:id==6&&hot==6?ColorF(0xff8686):hot==id?gold:p.ink,hot==id||id==3?1:.8f);
        };
        voicePaint(gold);
        button(1,(width-55),20,"M5 12H19");button(2,(width-22),20,"M5 5L19 19 M5 19L19 5");
        if(confirm)drawPrompt();else{
        button(3,25,(height-23),"M3 12H21 M12 3V21");
        button(6,(width-25),(height-23),"M3 6H21 M9 6V3H15V6 M6 6L7 21H17L18 6 M10 10V17 M14 10V17");
        }
        if(p.end()==D2DERR_RECREATE_TARGET&&p.recovered)InvalidateRect(h,nullptr,FALSE);
        else BitBlt(dc,0,0,p.side,p.rows,p.dc,0,0,SRCCOPY);
    }
    static LRESULT CALLBACK input(HWND e,UINT msg,WPARAM w,LPARAM l){
        auto a=(Editor*)GetWindowLongPtrW(e,GWLP_USERDATA);
        if(msg==WM_NCHITTEST){
            POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(e,&pt);
            RECT rc{};GetClientRect(e,&rc);
            if(pt.x<a->px(5)||pt.x>=rc.right-a->px(5))return HTTRANSPARENT;
        }
        if(msg==WM_KEYDOWN&&w==VK_F2){a->renameNote();return 0;}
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
        ShortcutTip::event(hwnd,m);
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
        switch(m){
        case WM_NCCALCSIZE:return 0;
        case WM_NCACTIVATE:return DefWindowProcW(hwnd,m,w,-1);
        case WM_NCPAINT:return 0;
        case WM_GETMINMAXINFO:((MINMAXINFO*)l)->ptMinTrackSize={a->px(326),a->px(236)};return 0;
        case WM_ENTERSIZEMOVE:a->placement.start(hwnd);break;
        case WM_SIZING:a->sizing=true;break;
        case WM_EXITSIZEMOVE:{
            a->placement.save(hwnd);
            if(a->sizing){
                a->sizing=false;RECT r{};GetClientRect(hwnd,&r);
                if(r.right&&r.bottom)a->resizeSurface(r.right,r.bottom);
                InvalidateRect(hwnd,nullptr,FALSE);
            }
            break;}
        case WM_SIZE:if(w!=SIZE_MINIMIZED&&LOWORD(l)&&HIWORD(l)){
            a->width=int(LOWORD(l)/a->scale+.5f);a->height=int(HIWORD(l)/a->scale+.5f);
            a->resizeSurface(LOWORD(l),HIWORD(l));
            a->layoutTitle();
            if(a->edit)a->voiceLayout();
            InvalidateRect(hwnd,nullptr,FALSE);
        }return 0;
        case WM_SETTINGCHANGE:case WM_THEMECHANGED:case Protocol::RefreshTheme:
            a->p.theme();a->solidSurface();
            RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{PAINTSTRUCT ps;auto dc=BeginPaint(hwnd,&ps);a->paint(dc);EndPaint(hwnd,&ps);return 0;}
        case WM_SETFOCUS:if(a->edit)SetFocus(a->edit);return 0;
        case WM_CTLCOLOREDIT:{
            auto dc=(HDC)w;auto color=(HWND)l==a->titleEdit?(a->p.light?RGB(237,238,241):RGB(25,26,30)):
                (a->p.light?RGB(250,251,252):RGB(32,33,38));
            SetTextColor(dc,a->p.light?RGB(22,23,27):RGB(247,248,250));
            SetBkColor(dc,color);SetDCBrushColor(dc,color);return (LRESULT)GetStockObject(DC_BRUSH);}
        case WM_COMMAND:
        if((HWND)l==a->titleEdit&&a->titleEdit){
            if(HIWORD(w)==EN_KILLFOCUS)a->finishName(true);
            return 0;
        }
        if(!a->loading&&HIWORD(w)==EN_CHANGE){
            a->dirty=true;if(!SetTimer(hwnd,1,420,nullptr))a->flush();
        }return 0;
        case MM_WIM_DATA:
            if(a->voice.mic&&(HWAVEIN)w==a->voice.mic){
                if(!a->voice.packet((WAVEHDR*)l,true))a->stopVoice();
                InvalidateRect(hwnd,nullptr,FALSE);
            }return 0;
        case WM_QUERYENDSESSION:a->finishName(true);a->stopVoice();return a->flush();
        case WM_TIMER:
            if(w==4)a->retractTick();
            if(w==3)a->voiceTick();
            if(w==1)a->flush();
            if(w==2)a->step();
            return 0;
        case Protocol::NoteCommand:a->command(int(w));return 0;
        case WM_CONTEXTMENU:if((HWND)w==hwnd){OrynMenu::pinMenu(hwnd);return 0;}break;
        case WM_CLOSE:a->command(2);return 0;
        case WM_NCHITTEST:{
            POINT pt{x,y};ScreenToClient(hwnd,&pt);
            int edge=a->px(5);
            RECT client{};GetClientRect(hwnd,&client);
            int col=pt.x<edge?0:pt.x>=client.right-edge?2:1,row=pt.y<edge?0:pt.y>=client.bottom-edge?2:1;
            constexpr int edges[]={HTTOPLEFT,HTTOP,HTTOPRIGHT,HTLEFT,HTCLIENT,HTRIGHT,HTBOTTOMLEFT,HTBOTTOM,HTBOTTOMRIGHT};
            if(col!=1||row!=1)return edges[row*3+col];
            if(pt.y<a->px(40)&&!a->hit(pt.x,pt.y))return HTCAPTION;
            return HTCLIENT;}
        case WM_MOUSEMOVE:{
            if(a->pressed==13&&GetCapture()==hwnd&&(w&MK_LBUTTON)&&
               (abs(x-a->titleDown.x)>=GetSystemMetricsForDpi(SM_CXDRAG,GetDpiForWindow(hwnd))||
                abs(y-a->titleDown.y)>=GetSystemMetricsForDpi(SM_CYDRAG,GetDpiForWindow(hwnd)))){
                a->pressed=0;ReleaseCapture();
                POINT pt{x,y};ClientToScreen(hwnd,&pt);
                return SendMessageW(hwnd,WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(pt.x,pt.y));
            }
            int id=a->hit(x,y);
            if(id!=a->hot){
                ShortcutTip::hover(hwnd,id,[&]()->std::wstring{
                    if(a->confirm)return id==12?L"Cancel (Esc)":L"";
                    if(id==1)return L"Minimize (Esc)";
                    if(id==3)return L"New note (Ctrl+N)";
                    if(id==4)return L"Previous note (Ctrl+Shift+Tab)";
                    if(id==5)return L"Next note (Ctrl+Tab)";
                    if(id==13||id==20+int(a->book.index))return L"Rename note (F2)";
                    if(id>=20)return L"Switch notes (Ctrl+Tab)";
                    return {};
                });
                a->hot=id;InvalidateRect(hwnd,nullptr,FALSE);
                TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,hwnd,0};TrackMouseEvent(&t);
            }
            if(id)SetCursor(LoadCursor(nullptr,IDC_HAND));return 0;}
        case WM_MOUSEWHEEL:if(a->tabWheel(w,l))return 0;break;
        case WM_MOUSELEAVE:a->hot=-1;InvalidateRect(hwnd,nullptr,FALSE);return 0;
        case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE&&a->confirm)a->prompt(0);break;
        case WM_CAPTURECHANGED:a->pressed=0;break;
        case WM_LBUTTONDOWN:
            if(a->renaming)SetFocus(a->edit);
            a->pressed=a->hit(x,y);
            if(a->pressed==13){a->titleDown={x,y};SetCapture(hwnd);}
            return 0;
        case WM_LBUTTONUP:{int id=a->hit(x,y);
            int down=a->pressed;a->pressed=0;
            if(GetCapture()==hwnd)ReleaseCapture();
            if(!down||down!=id)return 0;
            if(id==10){
            if(a->confirm)a->prompt(0);
            auto& v=a->voice;v.pos=unsigned(std::clamp((x/a->scale-46)/(a->width-185.f),0.f,1.f)*(v.bytes/32));
            if(v.playing)v.play();InvalidateRect(hwnd,nullptr,FALSE);
        }else if(id>0)a->command(id);else SetFocus(a->edit);return 0;}
        case WM_DPICHANGED:{
            auto b=*(RECT*)l;a->layout(HIWORD(w));
            SetWindowPos(hwnd,nullptr,b.left,b.top,a->px(a->width),a->px(a->height),SWP_NOZORDER|SWP_NOACTIVATE);return 0;}
        case WM_NCDESTROY:
            DockMotion::end(hwnd,4);DockMotion::end(hwnd,2);
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);if(window==hwnd){window=nullptr;PostMessageW(host,Protocol::NotesClosed,0,0);}break;
        }
        return DefWindowProcW(hwnd,m,w,l);
    }
};
static std::unique_ptr<Editor> current;
static void flush(){if(window&&current){current->finishName(true);current->flush();}}
static void shutdown(){
    if(window)current->stopVoice();flush();if(window)DestroyWindow(window);
    current.reset();if(Countdown::noteTab)DestroyWindow(Countdown::noteTab->h);
}
static bool append(Book& book,const wstring& value){
    if(book.audio.count(book.index)||book.names.count(book.index)||!book.pages[book.index].empty()){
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
            e.finishName(true);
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
    HWND h=CreateWindowExW(WS_EX_TOOLWINDOW,cls.lpszClassName,L"Kitski Notes",WS_POPUP|WS_THICKFRAME|WS_CLIPCHILDREN,
        (work.left+work.right-a->p.side)/2,(work.top+work.bottom-a->p.rows)/2,a->p.side,a->p.rows,nullptr,nullptr,cls.hInstance,a.get());
    if(!h)return;
    a->flow.read();if(!a->placement.restore(h,monitorDpi,326,236))a->flow.place(h);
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
