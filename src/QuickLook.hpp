#pragma once
struct Shelf;
static void park(Items paths);
static HWND previewWindow;
struct Look:ToolView{
    bool recorded=false;
    virtual void recordAction(int){}
    Path file;Pic pic;Str body,kind,description;int page=0,count=1,scroll=0;bool playing=false;
    unique_ptr<PDF::Doc> pdf;ComPtr<IMFPMediaPlayer> player;HWND media=nullptr;
    ~Look(){if(media)RemoveWindowSubclass(media,videoProc,1);if(player)player->Shutdown();if(previewWindow==h)previewWindow=nullptr;}
    double zoom=1,zoomTarget=1,zoomFrom=1;
    Clock::time_point zoomStart;
    bool zooming=false;
    int dx=0,dy=0;
    int maxTextScroll=0,layoutWidth=0;
    ComPtr<IDWriteTextLayout> bodyLayout;
    void applyZoom(double value){
        double factor=value/zoom;
        dx=int(round(dx*factor));dy=int(round(dy*factor));
        zoom=value;repaint();
    }
    void setZoom(double value){
        value=clamp(value,1.,6.);
        if(value==zoomTarget)return;
        zoomTarget=value;zoomFrom=zoom;zoomStart=Clock::now();
        zooming=motion&&!View::moving&&zoomTarget!=zoom;
        if(!zooming)applyZoom(value);
    }
    void repaintHover(int)override{
        if(!floating()){repaint();return;}
        RECT strip{0,px(H+header-54),px(W),px(H+header)};
        dirty=true;InvalidateRect(h,&strip,FALSE);
    }
    Point grab;
    bool panning=false;
    // Keep one display-sized copy for large photos. Bound it independently
    // of source resolution and zoom; exports always use the original.
    weak_ptr<Bitmap> displaySource;
    Pic displayCopy;
    float controls=1,fadeFrom=1,fadeTo=1;
    Clock::time_point fadeStart;
    bool floating()const{return !player&&(pic||!body.empty());}
    bool posterVisible()const{return media&&player&&kind==L"Video"&&pic&&!IsWindowVisible(media);}
    static LRESULT CALLBACK videoProc(HWND child,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data){
        auto self=reinterpret_cast<Look*>(data);
        if(msg==WM_LBUTTONUP){PostMessageW(self->h,WM_COMMAND,0x5a01,0);return 0;}
        if(msg==WM_SETCURSOR){SetCursor(LoadCursor(nullptr,IDC_HAND));return TRUE;}
        if(msg==WM_PAINT&&self->player){
            PAINTSTRUCT ps;BeginPaint(child,&ps);self->player->UpdateVideo();EndPaint(child,&ps);return 0;
        }
        return DefSubclassProc(child,msg,w,l);
    }
    void togglePlayback(){
        if(!player)return;
        if(playing){
            if(FAILED(player->Pause()))return;
        }else{
            if(FAILED(player->Play()))return;
            if(kind==L"Video")ShowWindow(media,SW_SHOWNOACTIVATE);
            SetTimer(h,33,350,nullptr);
        }
        playing=!playing;if(!playing)KillTimer(h,33);
        repaint();
    }
    void close()override{
        KillTimer(h,31);
        ToolView::close();
    }
    UINT animationMessage()const override{return floating()&&(controls!=fadeTo||zooming)?32:0;}
    void fade(float target){
        if(fadeTo==target)return;
        fadeFrom=controls;fadeTo=target;fadeStart=Clock::now();
        if(!motion){controls=target;repaint();}
    }
    Clock::time_point lastReveal{};
    void showControls(){
        auto now=Clock::now();
        if(fadeTo==1&&now-lastReveal<chrono::milliseconds(70))return;
        lastReveal=now;fade(1);SetTimer(h,31,1550,nullptr);
    }
    Str toolName(int id)override{
        switch(id){
            case 120:return L"Copy recording";case 121:return L"Trim";case 122:return L"Compress";
            case 123:return L"Export GIF";case 124:return L"Transcribe to Notes";case 125:return L"Save MP4 as";
            case 9:return L"Pin reference";case 10:return L"Copy text";case 11:return L"Scan QR";
            case 1:return L"Add to shelf";case 2:return L"Previous page (Left)";case 3:return L"Next page (Right)";
            case 4:return Str(playing?L"Pause":L"Play")+(recorded&&player?L" (Space)":L"");case 5:return L"Show in Explorer";
            case 6:return L"Zoom out";case 7:return L"Zoom in";case 8:return L"Fit";
        }
        return {};
    }
    void draw(Graphics& g)override{
        if(H<=48)return;
        Rect area(0,0,W,floating()?H:H-48);
        SolidBrush surface(light?bg:Color(255,18,19,22));g.FillRectangle(&surface,area);
        auto state=g.Save();g.SetClip(area);
        if(pic&&pic->GetWidth()&&pic->GetHeight()){
            double scale=zoom*min(double(W)/pic->GetWidth(),double(area.Height)/pic->GetHeight());
            int w=int(round(scale*pic->GetWidth())),height=int(round(scale*pic->GetHeight()));
            int mx=max(0,(w-W+1)/2),my=max(0,(height-area.Height+1)/2);
            dx=clamp(dx,-mx,mx);dy=clamp(dy,-my,my);
            if(displaySource.lock()!=pic)displayCopy.reset();
            int pw=max(1,px(w)),ph=max(1,px(height));
            bool interactive=panning||View::moving||zooming;
            bool downsample=pw<int(pic->GetWidth())&&uint64_t(pic->GetWidth())*pic->GetHeight()>1000000;
            if(!interactive&&(!downsample||int64_t(pw)*ph>2100000))displayCopy.reset();
            else if(downsample&&int64_t(pw)*ph<=2100000&&(!displayCopy||
                    (!interactive&&(int(displayCopy->GetWidth())!=pw||int(displayCopy->GetHeight())!=ph)))){
                displayCopy=resizePic(pic,pw,ph);displaySource=pic;
            }
            auto& image=displayCopy?displayCopy:pic;
            g.SetInterpolationMode(interactive||displayCopy?InterpolationModeBilinear:InterpolationModeHighQualityBicubic);
            Rect dest((W-w)/2+dx,(area.Height-height)/2+dy,w,height);
            if(!interactive||!fastPreview(g,*image,dest,area,light?bg:Color(255,18,19,22))){
                ImageAttributes edges;edges.SetWrapMode(WrapModeTileFlipXY);
                g.DrawImage(image.get(),dest,0,0,image->GetWidth(),image->GetHeight(),UnitPixel,
                            !interactive&&!displayCopy?&edges:nullptr);
            }
        }else{
            Rect box(20,16,W-40,50000);
            if(typography&&layoutWidth!=box.Width){
                layoutWidth=box.Width;
                bodyLayout=typography->layout(body,15,box.Width,box.Height,false,false,true,Typography::rightToLeft(body));
            }
            auto& line=bodyLayout;
            DWRITE_TEXT_METRICS metrics{};
            if(typography&&line&&SUCCEEDED(line->GetMetrics(&metrics))){
                maxTextScroll=max(0,int(ceil(metrics.height))+32+52-area.Height);
                scroll=clamp(scroll,0,maxTextScroll);
                box.Height=area.Height-16;
                typography->draw(g,line.Get(),box,ink,scroll);
            }else{
                maxTextScroll=50000;box.Y-=scroll;text(g,body,box,15,ink,false,false,true);
            }
        }
        g.Restore(state);
        if(posterVisible()){
            hits.emplace_back(area,4);
            int cx=W/2,cy=area.Height/2;
            SolidBrush shade(Color(175,9,12,18)),glyph(hover==4?tint:ink);
            g.FillEllipse(&shade,cx-27,cy-27,54,54);
            Point triangle[]={{cx-6,cy-10},{cx-6,cy+10},{cx+10,cy}};
            g.FillPolygon(&glyph,triangle,3);
        }
        if(controls<=0)return;
        if(controls>=1){
            if(floating()){
                SolidBrush backdrop(Color(236,19,21,26));g.FillRectangle(&backdrop,0,H-52,W,52);
            }
            PaintPalette stripPalette(!floating()&&light,look);drawControls(g);return;
        }
        Bitmap bar(px(W),px(54),PixelFormat32bppPARGB);
        {
            Graphics layer(&bar);layer.SetSmoothingMode(SmoothingModeAntiAlias);
            layer.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            layer.ScaleTransform(viewDpi/96.f,viewDpi/96.f);
            layer.TranslateTransform(0,float(54-H));
            if(floating()){
                SolidBrush backdrop(Color(236,19,21,26));layer.FillRectangle(&backdrop,0,H-52,W,52);
            }
            PaintPalette stripPalette(!floating()&&light,look);drawControls(layer);
        }
        ColorMatrix alpha{};for(int i=0;i<5;++i)alpha.m[i][i]=1;alpha.m[3][3]=controls;
        ImageAttributes attr;attr.SetColorMatrix(&alpha);
        g.DrawImage(&bar,Rect(0,H-54,W,54),0,0,px(W),px(54),UnitPixel,&attr);
    }
    void drawControls(Graphics& g){
        int y=floating()?H-43:H-41;
        auto icon=[&](int x,int action,int symbol,bool enabled=true){
            toolChip(*this,g,action,symbol,{x,y,32,34},false,3,false,true);
            if(!enabled){hits.pop_back();SolidBrush dim(Color(166,19,21,26));g.FillRectangle(&dim,x,y,32,34);}
        };
        if(recorded){
            if(player)icon(12,4,playing?37:84);
            icon(56,121,43);icon(96,122,117);icon(136,124,116);
            Rect gif(174,y,43,34);hits.emplace_back(gif,123);text(g,L"GIF",gif,13,hover==123?tint:ink,true,true);
            icon(W-132,120,22);icon(W-90,125,21);icon(W-48,5,82);return;
        }
        if(count>1){
            icon(8,2,80,page>0);
            text(g,to_wstring(page+1)+L" of "+to_wstring(count),{40,y,82,34},13,ink,false,true);
            icon(122,3,81,page+1<count);
        }else text(g,description,{14,y,W/2-94,34},13,muted);
        if(player)icon(W/2-16,4,playing?37:84);
        else if(pic){
            icon(W/2-54,6,85,zoom>1);
            icon(W/2-16,8,51);
            icon(W/2+22,7,86,zoom<6);
        }
        if(pic&&pic->GetWidth()&&pic->GetHeight()&&!player){icon(W-122,9,20);icon(W-160,10,90);if(W>=550)icon(W-198,11,91);}
        icon(W-84,1,83);icon(W-46,5,82);
    }
    void click(int id)override{
        if(recorded&&id>=120){recordAction(id);return;}
        if(id==9&&pic){auto ref=pic;close();pinHere(ref);return;}
        if(id==10&&pic){auto body=pdf?pdf->pageText(page):Str{};if(body.find_first_not_of(L" \r\n\t")==Str::npos)Vision::copyOCR(h,pic);else copyText(h,body);return;}
        if(id==11&&pic){copyText(h,Vision::scan(pic));return;}
        if(id==1)park({file});
        if((id==2||id==3)&&pdf){
            int next=clamp(page+(id==3?1:-1),0,count-1);
            if(next!=page){pic=pdf->render(next);page=next;dx=dy=0;repaint();}
        }
        if(id==4)togglePlayback();
        if(id==5)revealFile(file);
        if(id>=6&&id<=8&&pic){
            setZoom(id==8?1.:zoomTarget*(id==7?1.25:.8));
        }
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_GETMINMAXINFO){((MINMAXINFO*)l)->ptMinTrackSize={px(486),px(245)};return 0;}
        if(floating()&&!closing){
            if(m==WM_MOUSEMOVE||m==WM_MOUSEWHEEL||m==WM_KEYDOWN)showControls();
            if(m==WM_MOUSELEAVE){lastReveal={};SetTimer(h,31,900,nullptr);}
            if(m==WM_TIMER&&w==31){
                KillTimer(h,31);POINT pt;GetCursorPos(&pt);ScreenToClient(h,&pt);pt.x=logical(pt.x);pt.y=logical(pt.y);
                if(pt.x<0||pt.x>=W||pt.y<header+H-54||pt.y>=header+H)fade(0);
                else{TRACKMOUSEEVENT e{sizeof e,TME_LEAVE,h,0};TrackMouseEvent(&e);}
                return 0;
            }
            if(m==WM_TIMER&&w==32){
                if(zooming){
                    double t=min(1.,chrono::duration<double>(Clock::now()-zoomStart).count()/.125);
                    zooming=t<1;
                    applyZoom(zooming?zoomTarget+(zoomFrom-zoomTarget)*pow(1-t,3):zoomTarget);
                }
                if(controls==fadeTo)return 0;
                float t=min(1.f,chrono::duration<float>(Clock::now()-fadeStart).count()/.145f);
                controls=fadeFrom+(fadeTo-fadeFrom)*t*t*(3-2*t);
                if(t>=1)controls=fadeTo;
                RECT strip{0,px(H+header-54),px(W),px(H+header)};dirty=true;InvalidateRect(h,&strip,FALSE);return 0;
            }
        }
        if(m==WM_COMMAND&&w==0x5a01){if(!closing)click(4);return 0;}
        if(m==WM_TIMER&&w==33){
            MFP_MEDIAPLAYER_STATE state;
            if(!playing||(player&&SUCCEEDED(player->GetState(&state))&&state==MFP_MEDIAPLAYER_STATE_STOPPED)){
                KillTimer(h,33);playing=false;
                if(kind==L"Video"&&pic)ShowWindow(media,SW_HIDE);
                repaint();
            }
            return 0;
        }
        if(m==WM_SIZE&&media&&w!=SIZE_MINIMIZED){MoveWindow(media,0,px(header),px(LOWORD(l)),px(HIWORD(l)-48),TRUE);if(player)player->UpdateVideo();}
        if(m==WM_KEYDOWN&&w==VK_SPACE){if(recorded&&player){if(!(l&(1LL<<30)))click(4);}else close();return 0;}
        if(pdf&&m==WM_KEYDOWN&&(w==VK_LEFT||w==VK_RIGHT)){click(w==VK_LEFT?2:3);return 0;}
        if(m==WM_MOUSEWHEEL){
            int d=GET_WHEEL_DELTA_WPARAM(w);
            if(pdf&&count>1&&!(w&MK_CONTROL)&&zoomTarget==1&&!zooming){
                int steps=wheelSteps(w);
                if(steps)click(steps>0?2:3);
            }else if(pic&&!player)setZoom(zoomTarget*pow(1.25,d/double(WHEEL_DELTA)));
            else if(!player){
                int next=clamp(scroll-d/2,0,maxTextScroll);
                if(next!=scroll){scroll=next;repaint();}
            }
            return 0;
        }
        Point p(GET_X_LPARAM(l),GET_Y_LPARAM(l));
        if(pic&&!player&&p.Y<H-48&&m==WM_LBUTTONDBLCLK){click(zoomTarget==1?7:8);return 0;}
        if(m==WM_LBUTTONDOWN&&p.Y<H-48&&zoom>1){zooming=false;zoomTarget=zoom;panning=true;grab=p;SetCapture(h);return 0;}
        if(m==WM_CAPTURECHANGED&&panning){panning=false;repaint();}
        if(panning&&m==WM_MOUSEMOVE){
            if(p.X!=grab.X||p.Y!=grab.Y){dx+=p.X-grab.X;dy+=p.Y-grab.Y;grab=p;repaint();}
            return 0;
        }
        if(panning&&m==WM_LBUTTONUP){panning=false;ReleaseCapture();repaint();return 0;}
        track(m,l,w);
        return View::message(m,w,l);
    }
    void start(Path f){
        file=f;kind=matchesType(f);
        create(f.filename().wstring()+L" | Kitski",810,574,false,0,0,true,
               recorded?L"Window.Recording":L"Window.Preview",486,245);previewWindow=h;
        description=kind;
        if(kind!=L"Folders")description+=L"    "+sizeText(fs::file_size(file));
        if(kind==L"Images"){pic=load(file);require(pic&&pic->GetWidth()&&pic->GetHeight(),L"Image unavailable.");description+=L"    "+to_wstring(pic->GetWidth())+L" × "+to_wstring(pic->GetHeight());}
        else if(kind==L"PDF"){pdf=make_unique<PDF::Doc>(file);count=pdf->count();pic=pdf->render(0);}
        else if(kind==L"Code")body=readText(file,65536);
        else if(kind==L"Folders"){int n=0;for(auto& p:fs::directory_iterator(file)){body+=p.path().filename().wstring()+L"\n";if(++n>=300)break;}}
        else if(kind==L"Video"||kind==L"Audio"){
            media=CreateWindowW(L"STATIC",L"",WS_CHILD|SS_BLACKRECT,0,px(header),px(W),px(H-48),h,nullptr,instance,nullptr);
            if(SUCCEEDED(MFPCreateMediaPlayer(f.c_str(),FALSE,0,nullptr,media,&player))){
                if(kind==L"Video"){
                    SetWindowSubclass(media,videoProc,1,(DWORD_PTR)this);
                    if(!pic)ShowWindow(media,SW_SHOW);
                }else pic=sampleImage(file);
            }else{body=L"Playback codec unavailable.";pic=sampleImage(file);}
        }else body=file.wstring();
        if(!pic&&floating())showControls();
        if(pic&&pic->GetWidth()&&pic->GetHeight()&&!player){
            RECT r;GetWindowRect(h,&r);
            MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi);
            auto work=mi.rcWork;
            int maxH=max(220,int(logical(work.bottom-work.top)*.82)-48);
            double ratio=double(pic->GetWidth())/pic->GetHeight();
            int width=clamp(int(round(maxH*ratio)),480,min(980,max(480,int(logical(work.right-work.left)*.84))));
            int height=clamp(int(round(width/ratio)),195,maxH+48);
            showControls();
            int ww=px(width),hh=px(height+header);
            SetWindowPos(h,nullptr,(work.left+work.right-ww)/2,(work.top+work.bottom-hh)/2,ww,hh,SWP_NOZORDER|SWP_NOACTIVATE);
        }
        loop();
    }
};
