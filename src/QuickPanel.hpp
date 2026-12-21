#pragma once
#include "Mixer.hpp"
#include <wincodec.h>
namespace Keys {
static void updateTip(){
    wstring tip=L"Kitski";
    if(get(1).active)tip+=L"  "+hint(1);
    lstrcpynW(icon.szTip,tip.c_str(),_countof(icon.szTip));
    NOTIFYICONDATAW copy=icon;copy.uFlags=NIF_TIP;Shell_NotifyIconW(NIM_MODIFY,&copy);
}
static wstring menu(int id,LPCWSTR title){
    if(get(id).id!=id)return title;
    auto keys=hint(id);return keys.empty()?wstring(title):wstring(title)+L"\t"+keys;
}
static void start(){
    // Existing profiles keep their established shortcuts. New profiles start with only the ring enabled.
    DWORD old=0,n=4;
    bool upgrading=RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"Appearance",RRF_RT_REG_DWORD,nullptr,&old,&n)==ERROR_SUCCESS;
    bool conflict=false;
    for(auto& e:list){
        e.value=read(e);
        n=4;
        if(RegGetValueW(HKEY_CURRENT_USER,Appearance::key,name(e.id).c_str(),RRF_RT_REG_DWORD,nullptr,&old,&n)!=ERROR_SUCCESS){
            if(!upgrading)e.value=freshValue(e);
            RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,name(e.id).c_str(),REG_DWORD,&e.value,sizeof e.value);
        }
        if(e.value&disabled)continue;
        e.active=e.id==Protocol::StopRecording||bind(host,e.id,e.value);
        if(!e.active)conflict=true;
    }
    updateTip();
    if(conflict)note(L"Shortcut in use. Check Shortcuts in the Kitski menu.");
}
static wstring change(Entry& e,DWORD value){
    bool enable=!(value&disabled);
    if(enable){
        for(auto& other:list)if(&other!=&e&&other.active&&value==other.value)
            return wstring(L"Used by ")+other.title;
        if(e.active&&value==e.value)return {};
        if(!bind(host,88,value))return L"Shortcut already in use";
        UnregisterHotKey(host,88);
    }
    auto old=e.value;bool active=e.active;
    if(e.id==Protocol::Peek||e.id==Protocol::PinPeek)Peek::reset();
    if(active&&e.id!=40)UnregisterHotKey(host,e.id);
    bool bound=enable&&(e.id==Protocol::StopRecording||bind(host,e.id,value));
    if((enable&&!bound)||RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,name(e.id).c_str(),REG_DWORD,&value,4)!=ERROR_SUCCESS){
        if(bound&&e.id!=40)UnregisterHotKey(host,e.id);
        e.active=active&&(e.id==Protocol::StopRecording||bind(host,e.id,old));
        return enable&&!bound?L"Shortcut already in use":L"Could not save shortcut";
    }
    e.active=bound;e.value=value;updateTip();return {};
}
}
namespace QuickPanel {
constexpr int pitch=38;
static HWND active=nullptr;
struct Panel {
    bool owned=false;
    HWND h=nullptr;Painter p;Mixer::Audio sound;
    bool keys=false,outputs=false,closing=false,shown=false;
    int hot=-1,drag=-1,listen=-1,scroll=0,rows=5,height=0,refresh=0,carry=0;
    int pendingX=0;
    bool volumeQueued=false;
    wstring warning;
    double since=0;
    static constexpr int top=57;
    #include "CompactMixer.hpp"
    int count()const{return keys?int(_countof(Keys::list)):std::min(100,int(outputs?sound.outputs.size():sound.rows.size()));}
    int rowHeight()const{return keys?pitch:outputs?36:34;}
    int limit()const{return std::max(0,count()-rows);}
    bool dirty=true;
    void invalidate(){dirty=true;if(h)InvalidateRect(h,nullptr,FALSE);}
    int hit(int x,int y)const{
        if(x<0||x>=width()||y<0||y>=height)return -1;
        if(y<firstY()){
            if(keys)return x>313?1:-1;
            if(outputs)return x<44?3:x>204?1:-1;
            return -1;
        }
        int j=(y-firstY())/rowHeight(),i=(!keys&&!outputs&&!j)?0:j+scroll;
        if(j>=rows||i>=count())return -1;
        if(keys)return (x>=299?200:100)+i;
        if(outputs)return 300+i;
        if(x<volumeLeft(i)-6)return 400+i;
        if(!i&&x>=214)return 2;
        return 500+i;
    }
    void draw(){
        drawOnce();if(p.recovered){icons.clear();drawOnce();}
    }
    void drawOnce(){
        auto rt=p.rt.Get();
        rt->BeginDraw();rt->SetTransform(p.transform());
        auto surface=p.base;
        surface.a=p.look.surfaceAlpha(p.light,!p.opaque,!keys);
        rt->Clear(surface);
        if(!keys&&!p.opaque){
            auto bounds=RectF(0,0,width(),height);
            if(p.look.style==Appearance::Liquid)p.panelEdge(bounds,9);
            else if(p.finish)rt->DrawBitmap(p.finish.Get(),bounds,1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,RectF(62,62,298,298));
        }
        if(!keys){drawMixer();p.end();return;}
        auto ink=p.ink,sub=ColorF(p.light?0x545967:0xa5abba),accent=p.accent;
        auto dot=[&](float x,float y,float r,ColorF c,float a=1){rt->FillEllipse(Ellipse(Point2F(x,y),r,r),p.color(c,a));};
        auto pill=[&](float x,float y,float w,float h,float r,ColorF c,float a=1){rt->FillRoundedRectangle(RoundedRect(RectF(x,y,x+w,y+h),r,r),p.color(c,a));};
        auto text=[&](wstring s,float x,float y,float w,ColorF c){
            p.font->SetTextAlignment(keys&&x==165?DWRITE_TEXT_ALIGNMENT_CENTER:x==301?DWRITE_TEXT_ALIGNMENT_TRAILING:DWRITE_TEXT_ALIGNMENT_LEADING);
            rt->DrawText(s.c_str(),UINT(s.size()),p.font.Get(),RectF(x,y-12,x+w,y+12),p.color(c),D2D1_DRAW_TEXT_OPTIONS_CLIP);
        };
        constexpr auto close="M5 5L19 19M19 5L5 19";
        p.symbol(outline(L"Keys"),28,29,.92f,accent);
        text(L"Shortcuts",50,29,210,ink);
        if(p.look.highlight&&hot==1)dot(332,29,14,ink,.1f);
        p.symbol(close,332,29,.72f,hot==1?accent:sub);
        pill(18,52,324,1,0,ink,.12f);
        int n=count();
        for(int j=0;j<rows&&j+scroll<n;j++){
            int i=scroll+j;float y=top+rowHeight()*(j+.5f);
            auto& e=Keys::list[i];
            if(p.look.highlight&&(i==listen||hot==100+i||hot==200+i))pill(10,y-17,340,34,7,ink,.06f);
            text(e.title,21,y,131,ink);
            bool failed=!e.active&&!(e.value&Keys::disabled);
            auto c=i==listen||hot==100+i||hot==200+i?accent:failed?ColorF(0xff877e):sub;
            if(p.look.highlight)pill(156,y-13,139,26,6,i==listen?accent:ink,i==listen?.16f:.055f);
            text(i==listen?L"Press shortcut":Keys::label(e.value),165,y,127,c);
            pill(307,y-9,34,18,9,e.active?accent:sub,e.active?1.f:.52f);
            dot(e.active?332:316,y,6,e.active?p.base:ink);
        }
        if(limit()){
            float length=float(rows*rowHeight());
            pill(351,top+length*scroll/n,3,length*rows/n,1.5f,sub,.55f);
        }
        if(!warning.empty())text(warning,21,height-21,323,ColorF(p.light?0xad302a:0xff9989));
        else if(keys)text(listen>=0?L"Esc cancels":L"Select a shortcut to change it",21,height-21,325,sub);
        p.end();
    }
    void layout(){
        scroll=0;hot=-1;
        int previous=height;
        rows=std::min(keys?12:7,std::max(1,count()));
        MONITORINFO mi{sizeof mi};
        GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi);
        auto r=mi.rcWork;
        while(rows>1&&(firstY()+rows*rowHeight()+footer())*p.scale>r.bottom-r.top-10)--rows;
        height=firstY()+rows*rowHeight()+footer();
        float scale=p.scale;int width=int(this->width()*scale+.5f),pixels=int(height*p.scale+.5f);
        RECT b{};GetWindowRect(h,&b);
        int y=std::max(int(r.top),std::min(int(b.top)-(previous?0:pixels/2),int(r.bottom)-pixels));
        if(!p.surface(width,pixels)){DestroyWindow(h);return;}
        p.scale=scale;
        SetWindowPos(h,nullptr,b.left,y,width,pixels,SWP_NOZORDER|SWP_NOACTIVATE);
        invalidate();
    }
    void close(){
        if(closing)return;
        closing=true;KillTimer(h,1);
        if(!p.motion||!Flow::beginFade(h)||!DockMotion::begin(h,84)){DestroyWindow(h);return;}
        since=DockMotion::now();
    }
    void assign(DWORD combo,bool toggle=false){
        if(listen<0)return;
        auto& entry=Keys::list[listen];
        if(!toggle&&!entry.active)combo|=Keys::disabled;
        warning=Keys::change(entry,combo);
        if(warning.empty())listen=-1;
        invalidate();
    }
    void key(UINT vk){
        if(closing)return;
        if(vk==VK_ESCAPE){
            if(listen>=0){listen=-1;warning.clear();invalidate();}
            else if(outputs){outputs=false;layout();}
            else close();
            return;
        }
        if(listen<0)return;
        if(vk==VK_CONTROL||vk==VK_SHIFT||vk==VK_MENU||vk==VK_LWIN||vk==VK_RWIN)return;
        UINT mods=(GetKeyState(VK_CONTROL)<0?MOD_CONTROL:0)|(GetKeyState(VK_MENU)<0?MOD_ALT:0)
            |(GetKeyState(VK_SHIFT)<0?MOD_SHIFT:0)|((GetKeyState(VK_LWIN)<0||GetKeyState(VK_RWIN)<0)?MOD_WIN:0);
        if((!(mods&(MOD_CONTROL|MOD_ALT|MOD_WIN))&&(vk<VK_F1||vk>VK_F24))||(vk==VK_F4&&(mods&MOD_ALT))||vk==VK_PROCESSKEY){
            warning=L"Use Ctrl, Alt, Win or a function key";invalidate();return;
        }
        assign(Keys::chord(vk,mods));
    }
    void set(int i,float v){
        if(i<0||i>=int(sound.rows.size()))return;
        v=std::clamp(v,0.f,1.f);if(sound.rows[i].volume==v)return;
        if(!sound.rows[i].set(v))note(L"Volume control unavailable");
        invalidate();
    }
    void flushVolume(){
        if(!volumeQueued)return;
        DockMotion::end(h,85);volumeQueued=false;
        if(drag>=0)set(drag,slider(drag,pendingX));
    }
    void click(int id,int x){
        warning.clear();
        if(id==1){close();return;}
        if(keys){
            listen=-1;
            if(id>=200){listen=id-200;auto& e=Keys::list[listen];assign(e.active?e.value|Keys::disabled:e.value&~Keys::disabled,true);listen=-1;}
            else if(id>=100)listen=id-100;
        }else if(id==2||id==3){
            outputs=!outputs;if(outputs)sound.enumerate();else sound.scan();layout();return;
        }else if(id==4){
            HWND music=FindWindowW(L"Oryn.Music",nullptr);
            if(!music){musicPlayer();music=FindWindowW(L"Oryn.Music",nullptr);}
            close();if(music)PostMessageW(music,Protocol::MusicSettings,0,0);return;
        }else if(id>=500){drag=id-500;SetCapture(h);set(drag,slider(drag,x));}
        else if(id>=400){if(!sound.rows[id-400].toggle())note(L"Could not change mute");}
        else if(id>=300){
            auto idText=sound.outputs[id-300].first;
            if(idText!=sound.current&&!Mixer::selectOutput(idText))note(L"Windows couldn't switch this output");
            outputs=false;sound.scan();layout();return;
        }
        invalidate();
    }
    void update(){
        if(keys||drag>=0||outputs||closing)return;
        bool change=false;
        if(++refresh%5==0){
            auto old=std::move(sound.rows);sound.scan();
            if(old.size()!=sound.rows.size()){icons.clear();layout();return;}
            for(size_t i=0;i<old.size();i++){
                auto& a=old[i];auto& b=sound.rows[i];
                if(a.path!=b.path){icons.clear();change=true;break;}
                if(a.label!=b.label||a.volume!=b.volume||a.muted!=b.muted)change=true;
            }
        }else for(auto& row:sound.rows)change|=row.read();
        if(change)invalidate();
    }
    void material(){
        if(!Flow::material(h,p.look))p.opaque=true;
        if(keys||p.opaque)return;
        if(!shown&&p.look.style==Appearance::Liquid){
            RECT b{};GetWindowRect(h,&b);p.refract({b.left,b.top},.54f,true);
        }else if(p.look.style!=Appearance::Liquid)p.prepare();
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l){
        ShortcutTip::event(h,m);
        if(shown&&!closing&&(m==Protocol::RefreshTheme||m==WM_SETTINGCHANGE||m==WM_THEMECHANGED)){
            p.theme();material();invalidate();return 0;
        }
        if(m==WM_TIMER&&w==84){
            float t=std::min(1.f,float(DockMotion::now()-since)/(closing?116.f:145.f));
            if(t>=1){
                DockMotion::end(h,84);
                if(closing){DestroyWindow(h);return 0;}
            }
            if(closing)SetLayeredWindowAttributes(h,0,BYTE(255*Flow::exitCurve(t)),LWA_ALPHA);
            else {Flow f;f.clip(h,{},1-(1-t)*(1-t)*(1-t));}
            return 0;
        }
        if(m==WM_PAINT){
            PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
            if(!closing&&dirty){draw();dirty=false;}
            BitBlt(dc,0,0,p.side,p.rows,p.dc,0,0,SRCCOPY);EndPaint(h,&ps);return 0;
        }
        if(m==WM_ERASEBKGND)return 1;
        if(m==WM_CLOSE||(m==WM_ACTIVATE&&LOWORD(w)==WA_INACTIVE&&shown&&GetWindow((HWND)l,GW_OWNER)!=h)){close();return 0;}
        if(closing)return DefWindowProcW(h,m,w,l);
        if(m==WM_TIMER&&w==1){update();return 0;}
        if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN){if(!(l&(1LL<<30)))key(UINT(w));return 0;}
        if(m==WM_RBUTTONUP&&!keys){mixerMenu();return 0;}
        if(m==WM_TIMER&&w==85){flushVolume();return 0;}
        if(m==WM_CAPTURECHANGED){flushVolume();drag=-1;}
        if(m==WM_MOUSELEAVE){hot=-1;invalidate();return 0;}
        if(m==WM_MOUSEWHEEL){
            POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);
            carry+=GET_WHEEL_DELTA_WPARAM(w);int d=carry/120;carry%=120;
            if(!d)return 0;
            int id=hit(int(pt.x/p.scale),int(pt.y/p.scale));
            if(!keys&&!outputs&&id>=400&&(!limit()||(w&MK_CONTROL))){
                int i=id%100;set(i,sound.rows[i].volume+d*.02f);
            }else{
                int next=std::clamp(scroll-d,0,limit());
                if(next!=scroll){scroll=next;hot=hit(int(pt.x/p.scale),int(pt.y/p.scale));invalidate();}
            }
            return 0;
        }
        if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN||m==WM_LBUTTONUP){
            int x=int(GET_X_LPARAM(l)/p.scale),y=int(GET_Y_LPARAM(l)/p.scale);
            int id=hit(x,y);
            if(m==WM_LBUTTONDOWN){
                if(id>=500&&id-500>=int(sound.rows.size()))return 0;
                click(id,x);return 0;
            }
            if(m==WM_LBUTTONUP&&drag>=0){
                pendingX=x;flushVolume();set(drag,slider(drag,x));
                drag=-1;ReleaseCapture();invalidate();return 0;
            }
            if(drag>=0){
                pendingX=x;
                if(!volumeQueued&&!(volumeQueued=DockMotion::begin(h,85)))set(drag,slider(drag,x));
                return 0;
            }
            if(hot!=id){hot=id;invalidate();
                ShortcutTip::hover(h,id,[&]()->wstring{
                    if(keys&&id==1&&listen<0)return L"Close (Esc)";
                    return {};
                });
                TRACKMOUSEEVENT track{sizeof track,TME_LEAVE,h,0};TrackMouseEvent(&track);
            }
            SetCursor(LoadCursorW(nullptr,id>=0?IDC_HAND:IDC_ARROW));return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT m,WPARAM w,LPARAM l){
        auto a=(Panel*)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
        if(m==WM_NCCREATE){
            a=(Panel*)((CREATESTRUCTW*)l)->lpCreateParams;a->h=hwnd;
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)a);
        }
        if(!a)return DefWindowProcW(hwnd,m,w,l);
        if(m==WM_NCDESTROY){
            DockMotion::end(hwnd,84);DockMotion::end(hwnd,85);if(active==hwnd)active=nullptr;
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);if(a->owned)delete a;
            return DefWindowProcW(hwnd,m,w,l);
        }
        return a->message(m,w,l);
    }
};
static bool captureHotkey(int id){
    if(!active)return false;
    auto a=(Panel*)GetWindowLongPtrW(active,GWLP_USERDATA);
    if(!a||a->closing||a->listen<0)return false;
    a->assign(Keys::get(id).value&~Keys::disabled);return true;
}
static void open(bool keys){
    if(active)DestroyWindow(active);
    auto a=new Panel;a->keys=keys;
    if(!a->p.init()){delete a;return;}
    if(!keys){
        DWORD v=0,n=4;
        RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"MixerNames",RRF_RT_REG_DWORD,nullptr,&v,&n);
        a->names=v!=0;a->sound.scan();
    }
    POINT pt;GetCursorPos(&pt);auto monitor=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof mi};GetMonitorInfoW(monitor,&mi);
    auto r=mi.rcWork;float scale=monitorDpi(monitor)/96.f;
    int width=int(a->width()*scale+.5f);
    int x=std::max(int(r.left),std::min(int(pt.x)-width/2,int(r.right)-width));
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"Oryn.Flyout";wc.lpfnWndProc=Panel::proc;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);RegisterClassW(&wc);
    HWND h=CreateWindowExW(WS_EX_TOOLWINDOW|(keys?0:WS_EX_TOPMOST),wc.lpszClassName,keys?L"Kitski Shortcuts":L"Kitski Audio mixer",
        WS_POPUP,x,pt.y,width,1,nullptr,nullptr,wc.hInstance,a);
    if(!h){delete a;return;}
    a->owned=true;
    active=h;a->p.scale=scale;a->layout();if(!IsWindow(h))return;
    a->material();a->draw();a->dirty=false;
    if(a->p.motion&&DockMotion::begin(h,84)){
        a->since=DockMotion::now();SendMessageW(h,WM_TIMER,84,0);
    }
    if(!keys)SetTimer(h,1,400,nullptr);
    Flow::showPanel(h);SetForegroundWindow(h);a->shown=true;
}
}
