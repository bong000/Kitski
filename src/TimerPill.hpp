#pragma once
// Included inside Countdown. The host owns the deadline; the dock only displays it.
static void schedule();
struct Pill {
    HWND h=nullptr;
    Painter p;
    bool notes=false;
    wstring preview;
    void (*onHide)()=nullptr;
    ComPtr<IDWriteTextFormat> font;
    RECT work{};
    POINT press{};
    bool right=true,down=false,drag=false,hover=false;
    int ratio=320;
    float scale=1;
    double start=0;
    std::chrono::steady_clock::time_point hoverStart{};
    float expand=0,from=0;
    static constexpr int sizeDip=36;
    int visibleWidth=0;
    static constexpr float tau=6.2831853f;
    static D2D1_POINT_2F handOffset(ULONGLONG duration,ULONGLONG left,unsigned period,float length){
        // Clockwise from twelve in screen coordinates. Only the rim counts down.
        auto elapsed=left<duration?(duration-left)/1000:0;
        float angle=tau*(elapsed%period)/period;
        return Point2F(length*sinf(angle),-length*cosf(angle));
    }
    void locate(HMONITOR mon){
        MONITORINFO mi{sizeof mi};GetMonitorInfoW(mon,&mi);work=mi.rcWork;
        scale=monitorDpi(mon)/96.f;
    }
    bool draw(){
        auto left=clock.remaining(GetTickCount64());
        int seconds=int((left+999)/1000);
        wchar_t time[12];
        if(seconds>=3600)swprintf(time,12,L"%d:%02d:%02d",seconds/3600,seconds/60%60,seconds%60);
        else swprintf(time,12,L"%02d:%02d",seconds/60,seconds%60);
        float compact=notes?162:seconds>=36000?96:seconds>=3600?86:68;
        // Crop the same small bitmap throughout hover, including both endpoints.
        float height=sizeDip;
        if(!p.surface(int((sizeDip+compact)*scale+.5f),int(height*scale+.5f)))return false;
        visibleWidth=int((sizeDip+compact*expand)*scale+.5f);
        float width=visibleWidth/scale;
        auto r=p.rt.Get();r->BeginDraw();r->SetTransform(Matrix3x2F::Scale(scale,scale));r->Clear(ColorF(0,0));
        auto body=RoundedRect(RectF(right?0:-20,0,right?width+20:width,height),15+expand,15+expand);
        r->FillRoundedRectangle(body,p.color(p.base,notes||p.opaque?1.f:.95f));
        if(notes){
            float x=right?18:width-18;
            ColorF gold(p.accent);
            if(expand)r->FillRoundedRectangle(body,p.color(gold,.055f*expand));
            p.scale=scale;
            p.symbol(outline(L"Notes"),x,18,.94f,gold);
            if(expand>.20f){
                float t=(expand-.20f)/.80f;
                float offset=right?36:width-sizeDip-compact+10;
                r->DrawText(preview.data(),UINT32(preview.size()),font.Get(),RectF(offset,0,offset+compact-11,height),
                    p.color(p.ink,t*t*(3-2*t)),D2D1_DRAW_TEXT_OPTIONS_CLIP);
            }
            return SUCCEEDED(p.end());
        }
        bool paused=clock.state==Clock::Paused,done=clock.state==Clock::Finished;
        ColorF accent=done?ColorF(p.light?0x006543:0x8fe6be):paused?ColorF(p.light?0x895200:0xffcf87):p.accent;
        if(expand>0)r->FillRoundedRectangle(body,p.color(accent,.064f*expand));
        float fraction=clock.duration?float(left)/clock.duration:0;
        float inset=height/2;
        float x=right?inset:width-inset;
        r->SetTransform(Matrix3x2F::Translation(0,height/2-20)*Matrix3x2F::Scale(scale,scale));
        auto circle=Ellipse(Point2F(x,20),9,9);
        r->DrawEllipse(circle,p.color(accent,.31f),2.2f);
        if(done||fraction>=.9999f)r->DrawEllipse(circle,p.color(accent),2.2f);
        else if(fraction>0){
            ComPtr<ID2D1PathGeometry> arc;ComPtr<ID2D1GeometrySink> sink;
            if(SUCCEEDED(p.factory->CreatePathGeometry(&arc))&&SUCCEEDED(arc->Open(&sink))){
                sink->BeginFigure(Point2F(x,11),D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddArc(ArcSegment(Point2F(x+9*sinf(tau*fraction),20-9*cosf(tau*fraction)),SizeF(9,9),0,
                    D2D1_SWEEP_DIRECTION_CLOCKWISE,fraction>.5f?D2D1_ARC_SIZE_LARGE:D2D1_ARC_SIZE_SMALL));
                sink->EndFigure(D2D1_FIGURE_END_OPEN);sink->Close();
                r->DrawGeometry(arc.Get(),p.color(accent),2.2f,p.stroke.Get());
            }
        }
        auto line=[&](float a,float b,float c,float d){r->DrawLine(Point2F(x+a,b),Point2F(x+c,d),p.color(accent),1.65f,p.stroke.Get());};
        if(paused){line(-2,17.5,-2,22.5);line(2,17.5,2,22.5);}
        if(done){line(-4,20,-1,23);line(-1,23,4,17);}
        if(!paused&&!done){
            auto hands=p.color(p.ink);
            auto hand=[&](unsigned period,float length){
                auto tip=handOffset(clock.duration,left,period,length);
                r->DrawLine(Point2F(x,20),Point2F(x+tip.x,20+tip.y),hands,1.55f,p.stroke.Get());
            };
            hand(3600,3.5f);
            hand(60,5.6f);
        }
        if(expand>.45f){
            float fade=(expand-.45f)/.55f;
            float cx=right?sizeDip+compact/2:width-sizeDip-compact/2;
            r->SetTransform(Matrix3x2F::Scale(scale,scale));
            r->DrawText(time,UINT32(wcslen(time)),font.Get(),RectF(cx-compact/2,0,cx+compact/2,height-1),p.color(done||paused?accent:p.ink,fade*fade*(3-2*fade)));
        }
        return SUCCEEDED(p.end());
    }
    bool present(){
        float f=1;
        if(start){
            float t=std::min(1.f,float((DockMotion::now()-start)/112.));
            f=1-(1-t)*(1-t)*(1-t);
            if(t>=1){DockMotion::end(h,1);start=0;}
        }
        int width=std::max(1,int(visibleWidth*f+.5f));
        POINT at{right?work.right-width:work.left,work.top+MulDiv(work.bottom-work.top-p.rows,ratio,1000)};
        POINT src{right?0:visibleWidth-width,0};SIZE size{width,p.rows};
        BLENDFUNCTION blend{AC_SRC_OVER,0,BYTE(255*f),AC_SRC_ALPHA};
        return UpdateLayeredWindow(h,nullptr,&at,&size,p.dc,&src,0,&blend,ULW_ALPHA);
    }
    void refresh(){if(draw()||(p.recovered&&draw()))present();}
    void setHover(bool value){
        if(value==hover)return;
        hover=value;from=expand;hoverStart=std::chrono::steady_clock::now();
        if(from==float(hover)){DockMotion::end(h,2);return;}
        if(!p.motion||!DockMotion::begin(h,2)){expand=hover?1.f:0.f;refresh();}
    }
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
        auto a=(Pill*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(!a)return DefWindowProcW(h,msg,w,l);
        POINT pt;GetCursorPos(&pt);
        switch(msg){
        case WM_TIMER:
            if(w==1)a->present();
            if(w==2){
                auto elapsed=std::chrono::steady_clock::now()-a->hoverStart;
                float distance=fabsf(float(a->hover)-a->from);
                float duration=(a->hover?.138f:.115f)*(.35f+.65f*distance);
                float t=std::min(1.f,std::chrono::duration<float>(elapsed).count()/duration);
                a->expand=a->from+((a->hover?1.f:0.f)-a->from)*t*(2-t);
                if(t>=1)DockMotion::end(h,2);
                a->refresh();
            }
            return 0;
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_MOUSEMOVE:
            if(a->down){
                if(!a->drag&&abs(pt.x-a->press.x)<5&&abs(pt.y-a->press.y)<5)return 0;
                a->drag=true;a->locate(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST));
                a->right=pt.x>(a->work.left+a->work.right)/2;
                int height=int(sizeDip*a->scale+.5f);
                a->ratio=std::clamp(MulDiv(pt.y-a->work.top-height/2,1000,a->work.bottom-a->work.top-height),0,1000);
                a->refresh();return 0;
            }
            if(!a->hover){a->setHover(true);TRACKMOUSEEVENT e{sizeof e,TME_LEAVE,h,0};TrackMouseEvent(&e);}
            return 0;
        case WM_MOUSELEAVE:a->setHover(false);return 0;
        case WM_LBUTTONDOWN:a->press=pt;a->down=true;a->drag=false;SetCapture(h);return 0;
        case WM_CAPTURECHANGED:a->down=false;return 0;
        case WM_LBUTTONUP:
            if(!a->down)return 0;
            a->down=false;ReleaseCapture();
            if(a->drag){
                DWORD pos=a->ratio+(a->right?1024:0);
                RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,a->notes?L"NotesDock":L"TimerDock",REG_DWORD,&pos,4);
            }else{
                if(a->notes)Flow::publish(host,pt);
                PostMessageW(host,CONTROL,a->notes?NOTES:COUNTDOWN,0);
            }
            return 0;
        case WM_RBUTTONUP:{
            HMENU menu=CreatePopupMenu();
            if(a->notes)AppendMenuW(menu,0,2,L"Open notes");
            else{
            AppendMenuW(menu,clock.duration?0:MF_GRAYED,1,clock.state==Clock::Running?L"Pause":clock.state==Clock::Paused?L"Resume":clock.state==Clock::Ready?L"Start":L"Start again");
            AppendMenuW(menu,0,2,L"Open timer");}AppendMenuW(menu,0,3,L"Hide pill");
            SetForegroundWindow(host);
            int id=OrynMenu::show(menu,host,pt);
            DestroyMenu(menu);
            if(!IsWindow(h)||GetWindowLongPtrW(h,GWLP_USERDATA)!=(LONG_PTR)a)return 0;
            if(id==1){clock.toggle(GetTickCount64());schedule();}
            if(id==2)PostMessageW(host,CONTROL,a->notes?NOTES:COUNTDOWN,0);
            if(id==3){if(a->onHide)a->onHide();DestroyWindow(h);}
            return 0;}
        case WM_DPICHANGED:case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:case WM_THEMECHANGED:{
            a->p.theme();
            a->locate(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST));a->refresh();return 0;}
        case WM_NCDESTROY:DockMotion::end(h,1);DockMotion::end(h,2);release(a);break;
        }
        return DefWindowProcW(h,msg,w,l);
    }
    static void release(Pill*);
};
static Pill *pill=nullptr,*noteTab=nullptr;
void Pill::release(Pill* a){
    SetWindowLongPtrW(a->h,GWLP_USERDATA,0);
    if(a->notes){noteTab=nullptr;delete a;return;}
    pill=nullptr;delete a;schedule();
}
static bool dock(HWND panel,const wchar_t* noteTitle=nullptr,void(*hide)()=nullptr){
    bool notes=noteTitle!=nullptr;
    auto& tab=notes?noteTab:pill;
    if(tab)return false;
    auto a=std::make_unique<Pill>();
    if(notes){a->notes=true;a->ratio=630;a->preview=noteTitle;a->onHide=hide;}
    if(!a->p.init()||FAILED(a->p.dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,
        DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,notes?14.f:17.f,L"en-us",&a->font)))return false;
    a->font->SetTextAlignment(notes?DWRITE_TEXT_ALIGNMENT_LEADING:DWRITE_TEXT_ALIGNMENT_CENTER);
    if(notes){DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};a->font->SetTrimming(&trim,a->p.ellipsis.Get());}
    a->font->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    a->font->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    DWORD pos=0,n=4;
    if(!RegGetValueW(HKEY_CURRENT_USER,Appearance::key,notes?L"NotesDock":L"TimerDock",RRF_RT_REG_DWORD,nullptr,&pos,&n)){
        a->right=(pos&1024)!=0;a->ratio=std::min<int>(pos&1023,1000);
    }
    POINT cursor;GetCursorPos(&cursor);
    a->locate(panel?MonitorFromWindow(panel,MONITOR_DEFAULTTONEAREST):MonitorFromPoint(cursor,MONITOR_DEFAULTTONEAREST));
    if(!a->draw())return false;
    WNDCLASSW wc{};wc.lpfnWndProc=Pill::proc;wc.hInstance=GetModuleHandleW(nullptr);
    wc.hCursor=LoadCursor(nullptr,IDC_HAND);wc.lpszClassName=notes?L"Oryn.NotesPill":L"Oryn.TimerPill";RegisterClassW(&wc);
    HWND h=CreateWindowExW(WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,
        notes?L"Oryn Notes":L"Oryn Timer",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
    if(!h)return false;
    tab=a.release();tab->h=h;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)tab);
    if(tab->p.motion&&DockMotion::begin(h,1))tab->start=DockMotion::now();
    if(!tab->present()){DestroyWindow(h);return false;}
    SetWindowPos(h,HWND_TOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    if(panel)DestroyWindow(panel);return true;
}
