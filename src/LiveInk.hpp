#pragma once
#include "Capture.hpp"
#include <deque>
#include <chrono>
struct Lecture:ToolView {
    static constexpr int barWidth=420,barHeight=46;
    int section=0;bool presenter=false,lens=false;
    Str shortcut;Point cursor{0,0};float magnification=2;
    void highlight(Graphics& g){
        if(lens&&still){
            int side=min(230,min(sw,sh)),source=int(side/magnification);
            int x=clamp(cursor.X-side/2,0,sw-side),y=clamp(cursor.Y-side/2,0,sh-side);
            auto state=g.Save();GraphicsPath circle;circle.AddEllipse(x,y,side,side);g.SetClip(&circle);
            g.DrawImage(still.get(),Rect(x,y,side,side),clamp(cursor.X-source/2,0,sw-source),clamp(cursor.Y-source/2,0,sh-source),source,source,UnitPixel);
            g.Restore(state);Pen outline(tint,2);g.DrawEllipse(&outline,x,y,side,side);
        }
        if(presenter){
            SolidBrush glow(Color(52,255,215,52));Pen edge(Color(200,255,218,58),2);
            g.FillEllipse(&glow,cursor.X-18,cursor.Y-18,36,36);g.DrawEllipse(&edge,cursor.X-18,cursor.Y-18,36,36);
            if(!shortcut.empty()){
                POINT p{cursor.X+ox,cursor.Y+oy};MONITORINFO mi{sizeof mi};
                GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
                Rect box(mi.rcWork.left-ox+30,mi.rcWork.bottom-oy-86,166,48);
                roundBox(g,box,9,bg);text(g,shortcut,box,18,ink,true,true);
            }
        }
    }
    const int widths[4]={2,4,7,12};
    Str toolName(int id)override{
        if(id>=20&&id<26)return hexColor(swatches[id-20]);
        if(id>=70&&id<74)return to_wstring(widths[id-70])+L" px";
        switch(id){
            case 38:return L"Presenter highlights   K";
            case 39:return L"Magnifier   M";
            case 60:return L"Back";case 61:return L"Tools";case 62:return L"Colour and stroke";
            case 10:return L"Whiteboard   B";case 11:return L"End   Esc";
            case 30:return to_wstring(weight)+L" px";case 31:return L"Undo   Z";case 32:return L"Redo   Y";
            case 33:return L"Clear";case 34:return L"Copy screen";case 35:return L"Save";
            case 36:return L"Fading ink   F";case 37:return L"Freeze   D";
        }
        return id<20?symbolName(id):Str{};
    }
    HWND overlay=nullptr;int ox,oy,sw,sh;
    HDC layer=nullptr;HBITMAP bitmap=nullptr,old=nullptr;void* pixels=nullptr;
    int mode=PenTool,weight=4,hue=0;
    bool paper=false,pass=false,drawing=false,invalid=true;
    Color swatches[6]={Color(255,251,68,82),Color(255,30,135,255),Color(255,81,221,164),Color(255,254,202,42),Color::White,Color(255,28,32,42)};
    vector<Mark> slides[2],undone[2];Mark current{};
    Point spot{0,0};int radius=155;bool temporary=false;
    struct Vanishing{Mark mark;ULONGLONG time;};deque<Vanishing> transient;
    Pic still;
    struct Dot{Point p;ULONGLONG time;};deque<Dot> trail;
    void stroke(Graphics& g,const Mark& item){
        if(item.tool!=PenTool&&item.tool!=Marker){item.paint(g);return;}
        const auto& pts=item.points;
        Color c=item.color;
        if(item.tool==Marker)c=Color(94,c.GetR(),c.GetG(),c.GetB());
        float thick=item.tool==Marker?float(12+item.width*3):float(item.width);
        Pen pen(c,thick);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);pen.SetLineJoin(LineJoinRound);
        if(pts.size()>2)g.DrawCurve(&pen,pts.data(),int(pts.size()),.35f);
        else if(pts.size()==2)g.DrawLine(&pen,pts[0],pts[1]);
        else{SolidBrush b(c);g.FillEllipse(&b,item.a.X-thick/2,item.a.Y-thick/2,thick,thick);}
    }
    void present(){
        if(!invalid&&trail.empty()&&transient.empty())return;
        invalid=false;
        Bitmap b(sw,sh,sw*4,PixelFormat32bppPARGB,(BYTE*)pixels);
        {
            Graphics g(&b);g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.Clear(paper?Color(255,248,248,246):Color(1,0,0,0));
            if(!paper&&still)g.DrawImage(still.get(),0,0,sw,sh);
            for(auto& s:slides[paper])stroke(g,s);
            if(drawing)stroke(g,current);
            if(mode==12&&!pass){
                GraphicsPath cut(FillModeAlternate);cut.AddRectangle(Rect(0,0,sw,sh));cut.AddEllipse(spot.X-radius,spot.Y-radius,2*radius,2*radius);
                SolidBrush dim(Color(170,4,7,13));g.FillPath(&dim,&cut);Pen edge(Color(190,255,255,255),2);
                g.DrawEllipse(&edge,spot.X-radius,spot.Y-radius,2*radius,2*radius);
            }
            highlight(g);
            auto now=GetTickCount64();
            while(!transient.empty()&&now-transient.front().time>2500)transient.pop_front();
            for(auto& item:transient){
                auto copy=item.mark;float fade=std::min(1.f,float(2500-(now-item.time))/600);
                copy.color=Color(BYTE(fade*255),copy.color.GetR(),copy.color.GetG(),copy.color.GetB());stroke(g,copy);
            }
            while(!trail.empty()&&now-trail.front().time>525)trail.pop_front();
            for(size_t i=1;i<trail.size();i++){
                auto t=trail[i];float amount=1-float(now-t.time)/525;
                auto c=swatches[hue];Pen p(Color(BYTE(amount*240),c.GetR(),c.GetG(),c.GetB()),1+amount*5);
                p.SetStartCap(LineCapRound);p.SetEndCap(LineCapRound);g.DrawLine(&p,trail[i-1].p,t.p);
            }
            if(!trail.empty()){
                auto t=trail.back();float a=1-float(now-t.time)/525;
                auto c=swatches[hue];SolidBrush dot(Color(BYTE(255*a),c.GetR(),c.GetG(),c.GetB())),core(Color(BYTE(255*a),255,255,255));
                g.FillEllipse(&dot,t.p.X-7,t.p.Y-7,14,14);g.FillEllipse(&core,t.p.X-3,t.p.Y-3,6,6);
            }
        }
        POINT origin{ox,oy},zero{};SIZE size{sw,sh};BLENDFUNCTION alpha{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        UpdateLayeredWindow(overlay,nullptr,&origin,&size,layer,&zero,0,&alpha,ULW_ALPHA);
        if(trail.empty()&&transient.empty()&&!invalid)KillTimer(h,5);
    }
    void exitFrame(BYTE opacity)override{
        if(closing){
            // Reuse the last ink surface; no stroke rasterization during the exit.
            POINT origin{ox,oy},zero{};SIZE size{sw,sh};
            BLENDFUNCTION blend{AC_SRC_OVER,0,opacity,AC_SRC_ALPHA};
            UpdateLayeredWindow(overlay,nullptr,&origin,&size,layer,&zero,0,&blend,ULW_ALPHA);
        }
    }
    void close()override{
        if(closing)return;
        if(!motion){View::close();return;}
        if(drawing){drawing=false;ReleaseCapture();}
        hideTip();
        KillTimer(h,5);
        SetWindowLongPtrW(overlay,GWL_EXSTYLE,GetWindowLongPtrW(overlay,GWL_EXSTYLE)|WS_EX_TRANSPARENT);
        transition(true);
    }
    void schedule(){if(!invalid&&trail.empty())SetTimer(h,5,12,nullptr);invalid=true;}
    void draw(Graphics& g)override{
        Strip row{*this,g,12,6};
        if(section==62){
            row.icon(60);row.divider();row.palette(swatches,hue,20);row.divider();
            for(int i=0;i<4;i++)row.icon(70+i,widths[i]==weight,62,min(widths[i],10));
            row.divider();row.icon(36,temporary);row.icon(38,presenter,97);
            return;
        }
        if(section==61){
            row.icon(60);row.divider();
            for(int id:{int(Box),int(CircleTool),int(Step),12})row.icon(id,!pass&&mode==id);
            row.icon(10,paper);row.icon(37,!!still);row.divider();
            row.icon(32,false,42);row.icon(34,false,22);row.icon(35,false,21);row.icon(39,lens,98);
            return;
        }
        const int tools[]={0,PenTool,Marker,8,Arrow,9};
        for(int id:tools)row.icon(id,pass?id==0:mode==id);
        hits.emplace_back(Rect(row.x,6,32,34),62);
        roundBox(g,{row.x+5,12,22,22},6,hover==62?ink:muted);
        roundBox(g,{row.x+6,13,20,20},5,swatches[hue]);row.x+=34;
        row.divider();row.icon(31,false,41);row.icon(33);row.divider();
        row.icon(61,paper||still||(!pass&&(mode==Box||mode==CircleTool||mode==Step||mode==12)));
        row.icon(11,false,44);
    }
    void switchStrip(int next){
        section=next;hover=-1;hits.clear();repaint();
    }
    void interaction(bool cursor){
        pass=cursor;if(cursor){paper=false;still.reset();lens=false;presenter=false;shortcut.clear();}if(drawing){drawing=false;ReleaseCapture();}
        LONG_PTR bits=GetWindowLongPtrW(overlay,GWL_EXSTYLE);
        SetWindowLongPtrW(overlay,GWL_EXSTYLE,cursor?bits|WS_EX_TRANSPARENT:bits&~LONG_PTR(WS_EX_TRANSPARENT));
        if(!cursor){SetForegroundWindow(overlay);SetFocus(overlay);}
        SetWindowPos(h,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);
        invalid=true;present();repaint();
    }
    void click(int id)override{
        if(id>=60&&id<=62){switchStrip(id==60?0:id);return;}
        if(id>=70&&id<74){weight=widths[id-70];switchStrip(0);interaction(false);return;}
        if(section)switchStrip(0);
        if(id==11){close();return;}
        if(id==38||id==39){
            POINT p;GetCursorPos(&p);cursor={p.x-ox,p.y-oy};
            if(id==38){presenter=!presenter;shortcut.clear();}
            else{
                if(!still)click(37);
                lens=still&&!lens;paper=false;
            }
            interaction(false);return;
        }
        if(id==37){
            lens=false;
            if(still)still.reset();
            else{
                ShowWindow(h,SW_HIDE);ShowWindow(overlay,SW_HIDE);DwmFlush();
                safe([&]{still=freeze(ox,oy,sw,sh);});
                ShowWindow(overlay,SW_SHOWNOACTIVATE);ShowWindow(h,SW_SHOWNOACTIVATE);
            }
            paper=false;interaction(false);return;
        }
        if(id==12){POINT where;GetCursorPos(&where);spot={where.x-ox,where.y-oy};mode=12;interaction(false);return;}
        if(id==36){temporary=!temporary;mode=PenTool;interaction(false);return;}
        if(id==0){interaction(true);return;}
        if(id==10){lens=false;paper=!paper;if(paper&&hue==4)hue=1;interaction(false);return;}
        if((id>0&&id<10)||id==CircleTool){mode=id;interaction(false);return;}
        if(id>=20&&id<26){hue=id-20;interaction(false);}
        if(id==30)weight=weight==4?7:weight==7?12:weight==12?2:4;
        auto& marks=slides[paper];auto& undo=undone[paper];
        if(id==31&&!marks.empty()){undo.push_back(std::move(marks.back()));marks.pop_back();}
        if(id==32&&!undo.empty()){marks.push_back(std::move(undo.back()));undo.pop_back();}
        if(id==33){transient.clear();trail.clear();while(!marks.empty()){undo.push_back(std::move(marks.back()));marks.pop_back();}}
        if(id==34||id==35){
            ShowWindow(h,SW_HIDE);DwmFlush();
            safe([&]{auto shot=freeze(ox,oy,sw,sh);if(id==34)copyPic(overlay,shot);else exportPNG(overlay,shot);});
            ShowWindow(h,SW_SHOWNOACTIVATE);interaction(pass);
        }
        invalid=true;present();repaint();
    }
    void erase(Point p){
        auto& marks=slides[paper];
        for(int i=int(marks.size())-1;i>=0;i--){
            auto& mark=marks[i];bool hit=false;
            if(mark.tool==PenTool||mark.tool==Marker){
                for(auto& dot:mark.points)if(hypot(dot.X-p.X,dot.Y-p.Y)<=14+mark.width){hit=true;break;}
            }else{Rect r=bounds(mark.a,mark.b);r.Inflate(14,14);hit=r.Contains(p);}
            if(hit){undone[paper].push_back(std::move(mark));marks.erase(marks.begin()+i);schedule();break;}
        }
    }
    static LRESULT CALLBACK canvasProc(HWND wnd,UINT msg,WPARAM wp,LPARAM lp){
        if(msg==WM_NCCREATE)SetWindowLongPtrW(wnd,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCT*)lp)->lpCreateParams);
        auto self=(Lecture*)GetWindowLongPtrW(wnd,GWLP_USERDATA);
        if(msg==WM_NCDESTROY){
            SetWindowLongPtrW(wnd,GWLP_USERDATA,0);
            if(self)self->overlay=nullptr;
        }else if(self)return self->input(wnd,msg,wp,lp);
        return DefWindowProcW(wnd,msg,wp,lp);
    }
    LRESULT input(HWND wnd,UINT msg,WPARAM wp,LPARAM lp){
        if(closing&&msg==WM_CLOSE)return 0;
        if(closing)return DefWindowProcW(wnd,msg,wp,lp);
        if(section&&(msg==WM_LBUTTONDOWN||msg==Protocol::ToggleInk))switchStrip(0);
        if(msg==Protocol::ToggleInk){interaction(!pass);return 0;}
        if(msg==WM_CLOSE){close();return 0;}
        if(msg==WM_MOUSEWHEEL&&lens){magnification=clamp(magnification+(GET_WHEEL_DELTA_WPARAM(wp)>0?.25f:-.25f),1.25f,6.f);schedule();return 0;}
        if(msg==WM_MOUSEWHEEL&&mode==12){radius=clamp(radius+(GET_WHEEL_DELTA_WPARAM(wp)>0?16:-16),44,640);schedule();return 0;}
        if(msg==WM_RBUTTONUP){click(31);return 0;}
        if(msg==WM_MOUSEMOVE||msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP){
            Point p(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
            if(presenter||lens){cursor=p;schedule();}
            if(mode==12){spot=p;schedule();return 0;}
            if(mode==8){
                if(trail.empty())SetTimer(h,5,12,nullptr);
                trail.push_back({p,GetTickCount64()});return 0;
            }
            if(mode==9){if(wp&MK_LBUTTON)erase(p);return 0;}
            if(msg==WM_LBUTTONDOWN){
                SetCapture(wnd);drawing=true;
                current={mode,p,p,swatches[hue],weight,{p},L""};
                if(mode==Step)current.label=to_wstring(1+count_if(slides[paper].begin(),slides[paper].end(),[](auto& m){return m.tool==Step;}));
            }
            if(drawing){
                current.b=p;
                if(wp&MK_SHIFT){
                    int dx=p.X-current.a.X,dy=p.Y-current.a.Y;
                    if(mode==Arrow){double angle=round(atan2(dy,dx)/.7853981634)*.7853981634;
                        current.b={current.a.X+int(hypot(dx,dy)*cos(angle)),current.a.Y+int(hypot(dx,dy)*sin(angle))};}
                    if(mode==Box||mode==CircleTool){int n=max(abs(dx),abs(dy));current.b={current.a.X+(dx<0?-n:n),current.a.Y+(dy<0?-n:n)};}
                }
                if((mode==Marker||mode==PenTool)&&hypot(p.X-current.points.back().X,p.Y-current.points.back().Y)>1.5)current.points.push_back(p);
                if(msg==WM_LBUTTONUP){
                    ReleaseCapture();drawing=false;
                    if(temporary&&mode==PenTool){transient.push_back({std::move(current),GetTickCount64()});SetTimer(h,5,16,nullptr);}
                    else{slides[paper].push_back(std::move(current));undone[paper].clear();}
                }
                schedule();
            }
            return 0;
        }
        return DefWindowProcW(wnd,msg,wp,lp);
    }
    bool pre(MSG& m)override{
        if(closing&&m.message==WM_KEYDOWN)return true;
        if(m.message!=WM_KEYDOWN)return false;
        if(presenter&&(m.hwnd==h||m.hwnd==overlay)){
            wchar_t key[64]={};GetKeyNameTextW(LONG(m.lParam),key,64);
            shortcut=Str(GetKeyState(VK_CONTROL)<0?L"Ctrl + ":L"")+(GetKeyState(VK_SHIFT)<0?L"Shift + ":L"")+key;
            SetTimer(h,8,900,nullptr);schedule();
        }
        switch(m.wParam){
            case 'K':click(38);break;case 'M':click(39);break;
            case VK_ESCAPE:if(section)switchStrip(0);else close();break;case 'P':click(PenTool);break;case 'L':click(8);break;case 'H':click(Marker);break;
            case 'B':click(10);break;case 'E':click(9);break;case 'Z':click(31);break;case 'Y':click(32);break;
            case 'R':click(Arrow);break;case 'C':click(CircleTool);break;case 'D':click(37);break;case 'S':click(12);break;case 'F':click(36);break;case VK_SPACE:click(0);break;default:return false;
        }return true;
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_TIMER&&w==8){KillTimer(h,8);shortcut.clear();schedule();return 0;}
        if(m==WM_TIMER&&w==5){if(!closing)present();return 0;}
        if(closing&&m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST)return 0;
        track(m,l,w);
        if(m==WM_LBUTTONDOWN&&hit(GET_X_LPARAM(l),GET_Y_LPARAM(l))<0){ReleaseCapture();SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,l);return 0;}
        return View::message(m,w,l);
    }
    void start(bool verify=false,int initialMode=0){
        ox=GetSystemMetrics(SM_XVIRTUALSCREEN);oy=GetSystemMetrics(SM_YVIRTUALSCREEN);sw=GetSystemMetrics(SM_CXVIRTUALSCREEN);sh=GetSystemMetrics(SM_CYVIRTUALSCREEN);
        WNDCLASSW c={};c.hInstance=instance;c.lpszClassName=L"Oryn.LiveInk";c.lpfnWndProc=canvasProc;c.hCursor=LoadCursor(nullptr,IDC_CROSS);RegisterClassW(&c);
        overlay=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_TOOLWINDOW,c.lpszClassName,L"Live Ink",WS_POPUP,ox,oy,sw,sh,nullptr,nullptr,instance,this);
        layer=CreateCompatibleDC(nullptr);BITMAPINFO bi{};bi.bmiHeader={sizeof(BITMAPINFOHEADER),sw,-sh,1,32,BI_RGB};
        bitmap=CreateDIBSection(layer,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);require(overlay&&layer&&bitmap,L"Couldn't create the annotation layer.");
        old=(HBITMAP)SelectObject(layer,bitmap);require(old!=nullptr,L"Annotation surface unavailable.");
        POINT p;GetCursorPos(&p);MONITORINFO mi={sizeof mi};GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
        create(L"Oryn Live Ink",barWidth,barHeight,true,(mi.rcWork.left+mi.rcWork.right-barWidth)/2,mi.rcWork.top+20);
        SetWindowLongPtrW(h,GWLP_HWNDPARENT,(LONG_PTR)overlay);
        SetWindowDisplayAffinity(h,0x11);

        forceMotion=verify;travel=8;
        present();ShowWindow(overlay,SW_SHOWNOACTIVATE);
        if(initialMode)click(initialMode);
        if(!verify)loop();
#ifdef ORYN_ENABLE_TESTS
        else{
            show();
            auto checkAnimation=[&](BYTE expected){
                auto limit=Clock::now()+std::chrono::seconds(2);
                while(animating&&Clock::now()<limit){
                    MSG m;
                    if(PeekMessageW(&m,nullptr,0,0,PM_REMOVE))DispatchMessageW(&m);
                    else MsgWaitForMultipleObjects(0,nullptr,FALSE,20,QS_ALLINPUT);
                }
                BYTE opacity=0;
                require(!animating&&sheet&&BYTE(visibility*255+.5f)==expected,L"Toolbar animation");
            };
            checkAnimation(255);
            click(61);UpdateWindow(h);require(hit(75,20)==Box,L"Shape strip");click(Box);
            click(62);UpdateWindow(h);require(hit(70,20)==20,L"Colour strip");click(71);
            require(section==0&&weight==4,L"Stroke width");click(PenTool);
            auto drawTest=[&]{
                input(overlay,WM_LBUTTONDOWN,0,MAKELPARAM(80,110));
                input(overlay,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(100,110));
                input(overlay,WM_LBUTTONUP,0,MAKELPARAM(120,110));present();
            };
            drawTest();require(!slides[0].empty()&&(((DWORD*)pixels)[110*sw+100]>>24)>30,L"Stroke");
            click(31);require(slides[0].empty(),L"Undo");click(32);require(!slides[0].empty(),L"Redo");
            click(0);require(GetWindowLongPtrW(overlay,GWL_EXSTYLE)&WS_EX_TRANSPARENT,L"Cursor");
            click(12);click(36);drawTest();require(!transient.empty(),L"Fading pen");
            transient.front().time-=3000;present();require(transient.empty(),L"Expiry");
            click(10);require(paper&&slides[1].empty(),L"Board");close();checkAnimation(0);require(finished,L"Exit");
        }
#endif
    }
    ~Lecture() override{
        if(overlay)DestroyWindow(overlay);
        if(layer&&old)SelectObject(layer,old);
        if(bitmap)DeleteObject(bitmap);
        if(layer)DeleteDC(layer);
    }
};
