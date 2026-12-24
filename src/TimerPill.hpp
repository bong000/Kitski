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
    POINT press{},pointer{};
    HMONITOR dragMonitor=nullptr;
    float dragScale=1;
    static constexpr float disc=DockMotion::disc;
    DockMotion::Snap snap;
    bool landing=false;
    bool right=true,down=false,drag=false,hover=false,dropped=false;
    int ratio=320;
    float scale=1;
    double start=0;
    std::chrono::steady_clock::time_point hoverStart{};
    float expand=0,from=0;
    static constexpr int sizeDip=DockMotion::tab;
    LONG top=0;
    DockMotion::Position saved;
    void place(){
        int available=std::max(0,int(work.bottom-work.top)-int(sizeDip*scale+.5f));
        bool exact=saved.valid();
        if(exact)right=saved.side!=0;
        LONG desired=exact?saved.y(work,scale):work.top+MulDiv(available,ratio,1000);
        top=DockMotion::place(notes?DockMotion::Notes:DockMotion::Timer,work,right,desired,scale,!exact);
    }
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
    ULONGLONG ringing=0;
    bool finished()const{return !notes&&clock.state==Clock::Finished;}
    void alert(){
        dropped=false;setHover(true);
        if(p.motion){ringing=GetTickCount64();SetTimer(h,3,16,nullptr);}
        refresh();
    }
    bool draw(){
        auto left=displayLeft();
        int seconds=int((left+999)/1000);
        wchar_t time[12];
        if(seconds>=3600)swprintf(time,12,L"%d:%02d:%02d",seconds/3600,seconds/60%60,seconds%60);
        else swprintf(time,12,L"%02d:%02d",seconds/60,seconds%60);
        bool wide=!notes&&(finished()||!alarm.label.empty());
        float full=wide?254:DockMotion::expanded;
        float compact=full-sizeDip;
        // Crop the same small bitmap throughout hover, including both endpoints.
        float height=sizeDip;
        float dpi=drag?dragScale:scale;
        int side=int((drag?disc:full)*dpi+.5f);
        if(!p.surface(side,drag?side:int(height*dpi+.5f)))return false;
        visibleWidth=drag?side:int((sizeDip+compact*DockMotion::ease(expand))*dpi+.5f);
        float width=visibleWidth/dpi;
        auto r=p.rt.Get();r->BeginDraw();r->SetTransform(Matrix3x2F::Scale(dpi,dpi));r->Clear(ColorF(0,0));
        auto body=RoundedRect(RectF(right?0:-20,0,right?width+20:width,height),15,15);
        float lift=1;
        if(drag){
            if(start){
                float t=std::clamp(float((DockMotion::now()-start)/115.),0.f,1.f);
                lift=1-(1-t)*(1-t)*(1-t);
                if(t>=1){DockMotion::end(h,1);start=0;}
            }
            float radius=18+13*lift;
            auto disk=Ellipse(Point2F(disc/2,disc/2),radius,radius);
            r->FillEllipse(Ellipse(Point2F(disc/2,disc/2+1),radius+2,radius+2),p.color(ColorF(0),.15f));
            r->FillEllipse(disk,p.color(p.base));
            r->DrawEllipse(disk,p.color(p.ink,.16f),1);
        }else r->FillRoundedRectangle(body,p.color(p.base));
        if(notes){
            float x=drag?disc/2:right?DockMotion::center:width-DockMotion::center;
            ColorF gold(p.accent);
            if(expand)r->FillRoundedRectangle(body,p.color(gold,.064f*DockMotion::ease(expand)));
            p.scale=dpi;
            p.symbol(outline(L"Notes"),x,drag?disc/2:DockMotion::center,.94f*(drag?1+.32f*lift:1),gold);
            if(expand>.20f){
                float t=DockMotion::labelOpacity(expand);
                float offset=right?sizeDip:width-sizeDip-compact+10;
                r->DrawText(preview.data(),UINT32(preview.size()),font.Get(),RectF(offset,0,offset+compact-11,height),
                    p.color(p.ink,t),D2D1_DRAW_TEXT_OPTIONS_CLIP);
            }
            return SUCCEEDED(p.end());
        }
        bool paused=clock.state==Clock::Paused,done=clock.state==Clock::Finished;
        ColorF accent=done?ColorF(p.light?0x006543:0x8fe6be):paused?ColorF(p.light?0x895200:0xffcf87):p.accent;
        if(expand>0)r->FillRoundedRectangle(body,p.color(accent,.064f*DockMotion::ease(expand)));
        float fraction=clock.duration?float(left)/clock.duration:0;
        float inset=height/2;
        float x=right?inset:width-inset;
        if(drag){
            float k=1+.32f*lift;
            r->SetTransform(Matrix3x2F::Translation(-x,-20)*Matrix3x2F::Scale(k,k)*
                Matrix3x2F::Translation(disc/2,disc/2)*Matrix3x2F::Scale(dpi,dpi));
        }else r->SetTransform(Matrix3x2F::Translation(0,height/2-20)*Matrix3x2F::Scale(scale,scale));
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
        if(alarm.mode||done){
            float swing=ringing?float(GetTickCount64()-ringing)/1150:1;
            float angle=swing<1?24*sinf(swing*26)*(1-swing):0;
            D2D1_MATRIX_3X2_F savedTransform;r->GetTransform(&savedTransform);
            r->SetTransform(Matrix3x2F::Rotation(angle,Point2F(x,17))*savedTransform);
            line(-4,22,4,22);line(-4,22,-3,20);line(4,22,3,20);
            line(-3,20,-3,18);line(3,20,3,18);
            line(-3,18,-1,16);line(3,18,1,16);line(-1,16,1,16);line(-.6f,24,.6f,24);
            r->SetTransform(savedTransform);
        }else if(paused){line(-2,17.5,-2,22.5);line(2,17.5,2,22.5);}
        if(!paused&&!done&&!alarm.mode){
            auto hands=p.color(p.ink);
            auto hand=[&](unsigned period,float length){
                auto tip=handOffset(clock.duration,left,period,length);
                r->DrawLine(Point2F(x,20),Point2F(x+tip.x,20+tip.y),hands,1.55f,p.stroke.Get());
            };
            hand(3600,3.5f);
            hand(60,5.6f);
        }
        if(expand>.20f){
            float fade=DockMotion::labelOpacity(expand);
            float offset=right?sizeDip:width-sizeDip-compact+10;
            r->SetTransform(Matrix3x2F::Scale(scale,scale));
            wstring label=alarm.mode?alarm.timeText():wstring(time);
            if(done)label=alarm.label.empty()?L"Time\u2019s up":alarm.label;
            else if(!alarm.label.empty())label+=L"   "+alarm.label;
            r->DrawText(label.data(),UINT32(label.size()),font.Get(),RectF(offset,0,offset+compact-(done?92:11),height),p.color(done||paused?accent:p.ink,fade),D2D1_DRAW_TEXT_OPTIONS_CLIP);
            if(done){
                p.scale=scale;
                p.symbol(snoozeIcon,offset+compact-70,18,.81f,p.ink,fade);
                p.symbol(checkMark,offset+compact-32,18,.84f,accent,fade);
            }
        }
        return SUCCEEDED(p.end());
    }
    bool present(){
        float f=1;
        if(start&&!drag&&!landing){
            float t=std::min(1.f,float((DockMotion::now()-start)/112.));
            f=1-(1-t)*(1-t)*(1-t);
            if(t>=1){DockMotion::end(h,1);start=0;}
        }
        // Keep the full hit area while settling, including under a resting pointer.
        int width=landing?visibleWidth:std::max(1,int(visibleWidth*f+.5f));

        POINT at{right?work.right-width:work.left,top};
        if(drag)at={pointer.x-width/2,pointer.y-p.rows/2};
        POINT src{right?0:visibleWidth-width,0};SIZE size{width,p.rows};
        bool landed=landing&&!snap.apply(at,size,DockMotion::now());
        if(landed){DockMotion::end(h,1);start=0;landing=false;}
        BLENDFUNCTION blend{AC_SRC_OVER,0,BYTE(255*f),AC_SRC_ALPHA};
        bool ok=UpdateLayeredWindow(h,nullptr,&at,&size,p.dc,&src,0,&blend,ULW_ALPHA);
        if(landed)dropped=DockMotion::restingAfterDrop(h);
        return ok;
    }
    void refresh(){if(draw()||(p.recovered&&draw()))present();}
    void carry(POINT pt){
        if(drag&&pt.x==pointer.x&&pt.y==pointer.y)return;
        pointer=pt;
        auto mon=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
        if(!drag){
            DockMotion::end(h,1);DockMotion::end(h,2);
            drag=true;hover=landing=false;expand=from=0;
            start=p.motion&&DockMotion::begin(h,1)?DockMotion::now():0;
        }
        if(mon!=dragMonitor){
            dragMonitor=mon;dragScale=monitorDpi(mon)/96.f;refresh();
        }else{
            // Move the cached disc. Pointer frequency never drives rasterization.
            SetWindowPos(h,nullptr,pt.x-p.side/2,pt.y-p.rows/2,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOZORDER);
        }
    }
    void land(POINT pt,bool commit){
        down=drag=false;dragMonitor=nullptr;DockMotion::end(h,1);
        if(commit){
            locate(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST));
            right=pt.x>(work.left+work.right)/2;
            int height=int(sizeDip*scale+.5f);
            ratio=std::clamp(MulDiv(pt.y-work.top-height/2,1000,std::max(1,int(work.bottom-work.top)-height)),0,1000);
            auto slot=notes?DockMotion::Notes:DockMotion::Timer;
            top=DockMotion::place(slot,work,right,pt.y-height/2,scale);
            // Persist before refresh can synchronously trigger WM_DPICHANGED.
#ifndef ORYN_ENABLE_TESTS
            if(!saved.save(slot,work,scale,right,top))note(L"Could not save the tab position.");
#endif
        }else place();
        landing=p.motion&&DockMotion::begin(h,1);
        if(landing){
            LONG half=LONG(sizeDip*scale*.5f+.5f);
            snap.beginAt(pt,{right?work.right-half:work.left+half,top+half},scale);
        }
        start=landing?snap.start:0;
        refresh();
        dropped=landing||DockMotion::restingAfterDrop(h);
    }
    void setHover(bool value){
        if(value==hover)return;
        hover=value;from=expand;hoverStart=std::chrono::steady_clock::now();
        if(from==float(hover)){DockMotion::end(h,2);return;}
        if(!p.motion||!DockMotion::begin(h,2)){expand=hover?1.f:0.f;refresh();}
    }
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
        auto a=(Pill*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(!a)return DefWindowProcW(h,msg,w,l);
        POINT pt{};
        if((msg==WM_TIMER&&w==4)||msg==WM_CAPTURECHANGED||msg==WM_LBUTTONDOWN||
           msg==WM_LBUTTONUP||msg==WM_RBUTTONUP||(msg==WM_MOUSEMOVE&&a->down))
            GetCursorPos(&pt);
        switch(msg){
        case WM_TIMER:
            if(w==3){
                if(!a->finished()||GetTickCount64()-a->ringing>=1150){KillTimer(h,3);a->ringing=0;}
                a->refresh();return 0;
            }
            if(w==4){
                KillTimer(h,4);RECT rect{};GetWindowRect(h,&rect);
                if(!a->finished()&&!PtInRect(&rect,pt))a->setHover(false);
                else{TRACKMOUSEEVENT ev{sizeof ev,TME_LEAVE,h,0};TrackMouseEvent(&ev);}
                return 0;
            }
            if(w==1){if(a->drag)a->refresh();else a->present();}
            if(w==2){
                auto elapsed=std::chrono::steady_clock::now()-a->hoverStart;
                float step=std::chrono::duration<float,std::milli>(elapsed).count()/DockMotion::hoverMs(a->hover);
                a->expand=std::clamp(a->from+(a->hover?step:-step),0.f,1.f);
                if(a->expand==float(a->hover))DockMotion::end(h,2);
                a->refresh();
            }
            return 0;
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_MOUSEMOVE:
            if(a->down){
                if(!a->drag&&abs(pt.x-a->press.x)<5&&abs(pt.y-a->press.y)<5)return 0;
                a->carry(pt);return 0;
            }
            if(!a->landing&&!a->dropped&&!a->hover){a->setHover(true);TRACKMOUSEEVENT e{sizeof e,TME_LEAVE,h,0};TrackMouseEvent(&e);}
            return 0;
        case WM_MOUSELEAVE:a->dropped=false;if(!a->finished())a->setHover(false);return 0;
        case WM_LBUTTONDOWN:a->dropped=false;a->press=pt;a->down=true;a->drag=false;SetCapture(h);return 0;
        case WM_CAPTURECHANGED:
            if(a->drag)a->land(pt,false);
            a->down=false;return 0;
        case WM_LBUTTONUP:
            if(!a->down)return 0;
            if(a->drag){
                a->land(pt,true);ReleaseCapture();
            }else{
                a->down=false;ReleaseCapture();
                if(a->finished()&&a->expand>.9f){
                    int x=int(GET_X_LPARAM(l)/a->scale)-(a->right?0:10);
                    if(x>=164&&x<241){
                        resolve(x<203);
                        if(clock.state==Clock::Ready){DestroyWindow(h);return 0;}
                        a->setHover(false);schedule();return 0;
                    }
                }
                if(a->notes)Flow::publish(host,pt);
                PostMessageW(host,CONTROL,a->notes?NOTES:COUNTDOWN,0);
            }
            return 0;
        case WM_RBUTTONUP:{
            HMENU menu=CreatePopupMenu();
            if(a->notes)AppendMenuW(menu,0,2,L"Open notes");
            else{
            if(a->finished()){
                AppendMenuW(menu,0,5,L"Snooze 5 minutes");AppendMenuW(menu,0,6,L"Dismiss");
            }else if(alarm.mode)AppendMenuW(menu,0,7,alarm.due?L"Cancel alarm":L"Set alarm");
            else AppendMenuW(menu,clock.duration?0:MF_GRAYED,1,clock.state==Clock::Running?L"Pause":clock.state==Clock::Paused?L"Resume":clock.state==Clock::Ready?L"Start":L"Start again");
            AppendMenuW(menu,0,2,L"Open timer");}AppendMenuW(menu,0,3,L"Hide pill");
            SetForegroundWindow(host);
            int id=OrynMenu::show(menu,host,pt);
            DestroyMenu(menu);
            if(!IsWindow(h)||GetWindowLongPtrW(h,GWLP_USERDATA)!=(LONG_PTR)a)return 0;
            if(id==5||id==6||id==7){
                if(id==7){if(alarm.due)clear();else arm(alarm.next(time(nullptr)));}
                else resolve(id==5);
                if(clock.state==Clock::Ready){DestroyWindow(h);return 0;}
                a->setHover(false);schedule();return 0;
            }
            if(id==1){clock.toggle(GetTickCount64());schedule();}
            if(id==2)PostMessageW(host,CONTROL,a->notes?NOTES:COUNTDOWN,0);
            if(id==3){if(a->finished())resolve(false);if(a->onHide)a->onHide();DestroyWindow(h);}
            return 0;}
        case WM_DPICHANGED:case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:case WM_THEMECHANGED:{
            if(a->drag||a->landing&&msg==WM_DPICHANGED)return 0;
            a->p.theme();
            a->locate(a->saved.resolve(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST)));a->place();a->refresh();return 0;}
        case WM_NCDESTROY:DockMotion::end(h,1);DockMotion::end(h,2);release(a);break;
        }
        return DefWindowProcW(h,msg,w,l);
    }
    static void release(Pill*);
};
static Pill *pill=nullptr,*noteTab=nullptr;
void Pill::release(Pill* a){
    SetWindowLongPtrW(a->h,GWLP_USERDATA,0);
    DockMotion::anchors[a->notes?DockMotion::Notes:DockMotion::Timer]={};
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
        DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,14.f,L"en-us",&a->font)))return false;
    a->font->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    {DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};a->font->SetTrimming(&trim,a->p.ellipsis.Get());}
    a->font->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    a->font->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    DWORD pos=0,n=4;
    if(!RegGetValueW(HKEY_CURRENT_USER,Appearance::key,notes?L"NotesDock":L"TimerDock",RRF_RT_REG_DWORD,nullptr,&pos,&n)){
        a->right=(pos&1024)!=0;a->ratio=std::min<int>(pos&1023,1000);
    }
    POINT cursor;GetCursorPos(&cursor);
    auto fallback=panel?MonitorFromWindow(panel,MONITOR_DEFAULTTONEAREST):MonitorFromPoint(cursor,MONITOR_DEFAULTTONEAREST);
    a->saved.load(notes?DockMotion::Notes:DockMotion::Timer);
    a->locate(a->saved.resolve(fallback));
    if(!a->draw())return false;
    WNDCLASSW wc{};wc.lpfnWndProc=Pill::proc;wc.hInstance=GetModuleHandleW(nullptr);
    wc.hCursor=LoadCursor(nullptr,IDC_HAND);wc.lpszClassName=notes?L"Oryn.NotesPill":L"Oryn.TimerPill";RegisterClassW(&wc);
    HWND h=CreateWindowExW(WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,
        notes?L"Kitski Notes":L"Kitski Timer",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
    if(!h)return false;
    tab=a.release();tab->h=h;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)tab);
    tab->place();
#ifndef ORYN_ENABLE_TESTS
    if(!tab->saved.valid())tab->saved.save(notes?DockMotion::Notes:DockMotion::Timer,tab->work,tab->scale,tab->right,tab->top);
#endif
    if(tab->p.motion&&DockMotion::begin(h,1))tab->start=DockMotion::now();
    if(!tab->present()){DestroyWindow(h);return false;}
    SetWindowPos(h,HWND_TOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    if(!notes){
        if(panel)GetWindowRect(panel,&lastPanel);
        else lastPanel={};
    }
    if(panel)DestroyWindow(panel);
    if(!notes&&tab->finished())tab->alert();return true;
}
