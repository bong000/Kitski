#pragma once
struct AppearancePanel {
    // Display order is independent of the style IDs stored in user profiles.
    static constexpr int materials[]={Appearance::Liquid,Appearance::Smoke,Appearance::Frost,Appearance::Acrylic,Appearance::Solid};
    static int slotFor(int material){
        return int(std::find(std::begin(materials),std::end(materials),material)-std::begin(materials));
    }
    bool owned=false;
    static constexpr int w=880,h=514;
    HWND window=nullptr;
    Flow flow;
    POINT anchor{};
    bool acrylic=false,exiting=false,moving=false;
    double start=0;
    float visibility=0;
    bool cached=false;
    void invalidate(){cached=false;if(window)InvalidateRect(window,nullptr,FALSE);}
    static constexpr DWORD style=Flow::frameStyle;
    void transition(bool close){
        if(railTime)railFrame(true);
        if(close&&IsIconic(window)){DestroyWindow(window);return;}
        if(exiting)return;
        BOOL enabled=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0);
        if(!enabled||!DockMotion::begin(window,71)){
            if(close)DestroyWindow(window);
            else {visibility=1;SetWindowRgn(window,nullptr,TRUE);}
            return;
        }
        RECT r;GetWindowRect(window,&r);anchor={r.left,r.top};
        exiting=close;
        if(close&&!Flow::beginFade(window)){DestroyWindow(window);return;}
        moving=true;start=nowMs();step();
    }
    void step(){
        if(!moving)return;
        float t=std::min(1.f,float(nowMs()-start)/(exiting?142.f:172.f));
        if(t>=1){
            DockMotion::end(window,71);moving=false;
            if(exiting){DestroyWindow(window);return;}
        }
        visibility=exiting?Flow::exitCurve(t):1-(1-t)*(1-t)*(1-t);
        if(exiting)SetLayeredWindowAttributes(window,0,BYTE(visibility*255+.5f),LWA_ALPHA);
        else flow.clip(window,anchor,visibility);
    }
    Appearance prefs=Appearance::read();
    Painter canvas,preview;
    ComPtr<IDWriteTextFormat> body,heading,small;
    ComPtr<ID2D1Bitmap> scene,examples[Appearance::Solid],overlay;
    std::vector<DWORD> wave;
    float dpi=1;
    int hot=-1,focusId=-1;
    bool drag=false,disabled=false,previewDirty=false;
    int wheelCarry=0;
    void requestPreview(){
        // Coalesce pointer samples. Store the value immediately, render it at paint time.
        previewDirty=true;invalidate();
    }
    #include "AccentEditor.hpp"
    #include "HomeEditor.hpp"
    #include "Settings.hpp"
    // Generate the full-resolution backdrop once per panel. The two waves share
    // column and row factors so each pixel can interpolate the falloff.
    struct BackdropRows {
        float sx[456],cx[456],weights[1025];
        BackdropRows(){
            for(int i=0;i<456;i++){sx[i]=sinf(i*5.f/456);cx[i]=cosf(i*5.f/456);}
            for(int i=0;i<=1024;i++){float x=i/256.f;weights[i]=expf(-x*x);}
        }
        float band(float x)const{
            float pos=fabsf(x)*256;
            if(pos>=1024)return 0;
            int i=int(pos);return weights[i]+(weights[i+1]-weights[i])*(pos-i);
        }
        void row(DWORD* dest,int y)const{
            float v=y/514.f,sy=sinf(v*2),cy=cosf(v*2);
            for(int x=0;x<456;x++){
                float u=x/456.f,a=v+.4f*u+.16f*(sx[x]*cy+cx[x]*sy);
                float b=v-.28f*u+.15f*(sx[x]*cy-cx[x]*sy);
                float glow=band((a-.58f)*6),violet=band((b-.58f)*5),edge=band((a-.6f)*29);
                auto ch=[](float f){return DWORD(std::clamp(f,0.f,255.f));};
                dest[x]=0xff000000|ch(10+28*glow+102*violet+48*edge)<<16|
                    ch(19+91*glow+44*violet+99*edge)<<8|ch(49+173*glow+145*violet+79*edge);
            }
        }
    };
    bool bitmap(ComPtr<ID2D1Bitmap>& b,const void* data,int width,int height){
        auto props=BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
        b.Reset();return SUCCEEDED(canvas.rt->CreateBitmap(SizeU(width,height),data,width*4,props,&b));
    }
    bool init(UINT resolution,int requested=Look){
        page=requested; editing=page==HomePage;if(editing)filterTools();
        dpi=resolution/96.f;
        if(!canvas.init()||!canvas.surface(MulDiv(total,resolution,96),MulDiv(h,resolution,96)))return false;
        auto font=[&](ComPtr<IDWriteTextFormat>& f,float size,DWRITE_FONT_WEIGHT weight){
            if(FAILED(canvas.dw->CreateTextFormat(L"Segoe UI",nullptr,weight,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"en-us",&f)))return false;
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);return true;
        };
        if(!font(body,15,DWRITE_FONT_WEIGHT_NORMAL)||!font(heading,21,DWRITE_FONT_WEIGHT_SEMI_BOLD))return false;
        if(!font(small,13.5f,DWRITE_FONT_WEIGHT_NORMAL))return false;
        canvas.originX=rail;
        preview.theme(prefs);
        readOptions();
        return !hasPreview()||loadPreview();
    }
    bool loadPreview(){
        if(!preview.rt&&!preview.init())return false;
        return preview.resize(UINT(dpi*96+.5f))&&assets();
    }
    bool assets(){
        std::vector<DWORD> pixels(456*h);wave.resize(360*360);
        BackdropRows gradient;
        for(int y=0;y<h;y++){
            auto row=pixels.data()+y*456;gradient.row(row,y);
            if(y>=77&&y<437)std::copy_n(row+48,360,wave.data()+(y-77)*360);
        }
        if(!bitmap(scene,pixels.data(),456,h))return false;
        return update(true);
    }
    bool update(bool samples){
        previewDirty=false;
        // Solid is drawn directly. Defer the glass samples until Appearance opens.
        if(samples&&editing)for(auto& sample:examples)sample.Reset();
        if(!editing&&(samples||!examples[Appearance::Solid-1]))for(int i=0;i<Appearance::Solid;i++){
            Appearance choice=prefs;choice.style=i;choice.transparency=33;choice.reduced=false;
            preview.theme(choice);preview.prepare(wave.data());preview.begin(true);preview.end();GdiFlush();
            DWORD pixels[64*64];
            for(int y=0;y<64;y++)for(int x=0;x<64;x++){
                // Sample inside the rim: the thumbnail applies its own round mask.
                int u=12+(2*x+1)*336/128,v=12+(2*y+1)*336/128;
                DWORD f=((DWORD*)preview.bits)[(v*preview.side/360)*preview.side+u*preview.side/360];
                DWORD b=wave[v*360+u],a=255-(f>>24);
                auto ch=[&](int n){return ((((f>>n)&255)+((b>>n)&255)*a/255)&255)<<n;};
                float edge=std::clamp(30.9f-hypotf(x-31.5f,y-31.5f),0.f,1.f);
                auto mask=[&](int n){return DWORD(((ch(n)>>n)&255)*edge+.5f)<<n;};
                pixels[y*64+x]=DWORD(255*edge+.5f)<<24|mask(16)|mask(8)|mask(0);
            }
            if(!bitmap(examples[i],pixels,64,64))return false;
        }
        preview.theme(prefs);
        disabled=preview.systemOpaque||prefs.reduced||prefs.style==Appearance::Solid;
        preview.prepare(wave.data());return drawRing();
    }
    bool drawRing(){
        preview.begin(true);
        for(int i=0;i<8;i++){
            auto& tool=Home::catalog[ringLayout()[i]];
            // Show the hover accent on the top slot in the material preview.
            preview.item(i,8,tool.icon,tool.title,i==(editing?chosen:0)||(editing&&hot==10+i)?1.f:0.f);
        }
        if(editing&&section)preview.center(L"Back",L"Back");else preview.center(L"",L"");GdiFlush();
        return bitmap(overlay,preview.bits,preview.side,preview.side);
    }
    void draw(){
        drawOnce();if(canvas.recovered){scene.Reset();overlay.Reset();for(auto& im:examples)im.Reset();if(!hasPreview()||assets())drawOnce();}
    }
    void drawOnce(){
        auto rt=canvas.rt.Get();
        ColorF fg(0xf7f8fc),muted(0xbabcc7),accent(0x86cfff),dim(0x878998);
        if(preview.light){fg=ColorF(0x101923);muted=ColorF(0x445063);accent=ColorF(0x00539f);dim=ColorF(0x586577);}
        accent=preview.accent;
        canvas.scale=dpi;
        rt->BeginDraw();rt->SetTransform(canvas.transform());
        rt->Clear(preview.contrast?preview.base:ColorF(prefs.surfaceRGB(preview.light),prefs.surfaceAlpha(preview.light,acrylic)));
        if(preview.contrast){fg=preview.ink;muted=fg;}
        drawSettings(fg,muted,accent);
        if(!hasPreview()){canvas.end();return;}
        auto text=[&](wstring s,float x,float y,ColorF c,bool big=false){
            rt->DrawText(s.data(),UINT32(s.size()),big?heading.Get():body.Get(),RectF(x,y-17,410,y+17),canvas.color(c));
        };
        auto disc=[&](float x,float y,float r,ColorF c){rt->FillEllipse(Ellipse(Point2F(x,y),r,r),canvas.color(c));};
        auto line=[&](float x,float end,float y,ColorF c,float size){rt->DrawLine(Point2F(x,y),Point2F(end,y),canvas.color(c),size,canvas.stroke.Get());};
        rt->DrawBitmap(scene.Get(),RectF(424,0,880,h));
        rt->DrawBitmap(overlay.Get(),RectF(472,77,832,437));
        for(int i=0;i<2;++i){
            float x=856-i*38.f;

            canvas.symbol(i?"M5 12L19 12":"M5 5L19 19M19 5L5 19",x,21,.72f,hot==90+i?accent:ColorF(0xffffff));
        }
        if(editing){drawEditor();canvas.end();return;}
        text(L"Rings",326,40,hot==9||focusId==9?fg:accent);
        canvas.symbol("M9 5L16 12L9 19",388,40,.63f,accent);
        text(L"Appearance",30,39,fg,true);
        for(int i=0;i<5;i++){
            int material=materials[i];
            float x=64+74*i;
            if(material==Appearance::Solid)disc(x,107,25.65f,ColorF(Appearance{Appearance::Solid}.surfaceRGB(prefs.follow&&preview.light)));
            else if(examples[material])rt->DrawBitmap(examples[material].Get(),RectF(x-27,80,x+27,134));
            if(material==prefs.style||hot==i||focusId==i)rt->DrawEllipse(Ellipse(Point2F(x,107),30,30),canvas.color(material==prefs.style?accent:muted),2);
            const wchar_t* labels[]={L"Smoke",L"Bubble",L"Frost",L"Acrylic",L"Solid"};
            canvas.label(labels[material],x,155,prefs.style==material?accent:muted,62);
        }
        text(L"Transparency",30,204,disabled?dim:fg);
        text(disabled?L"Off":std::to_wstring(prefs.transparency)+L"%",353,204,disabled?dim:muted);
        float end=35+(disabled?0:prefs.transparency)*3.54f;
        line(35,389,233,ColorF(preview.light?0xc2c7d0:0x484b55),4);
        if(!disabled)line(35,end,233,accent,4);
        disc(end,233,hot==5||focusId==5?9:8,disabled?dim:accent);
        disc(end,233,4,ColorF(0x1b1c20));
        const wchar_t* hues[]={L"Sky",L"Iris",L"Rose",L"Coral",L"Honey",L"Leaf",L"Mint",L"Silver",L"Custom"};
        text(L"Accent",30,281,fg);
        canvas.label(hues[hot>=10&&hot<=18?hot-10:prefs.hue],369,281,muted,60);
        for(int i=0;i<8;i++){
            float x=44+i*42.f;
            auto c=ColorF(Appearance::colors[preview.light][i]);
            disc(x,317,hot==10+i?13:12,c);
            if(i==prefs.hue||focusId==10+i)
                rt->DrawEllipse(Ellipse(Point2F(x,317),15,15),canvas.color(i==prefs.hue?c:muted),1.6f);
        }
        for(int i=0;i<60;i++){
            float a=i*.10471976f;
            disc(380+11*cosf(a),317+11*sinf(a),1.9f,ColorF(hsv(i/60.f,.64f,1)));
        }
        if(prefs.hue==8)disc(380,317,8,ColorF(prefs.custom));
        else canvas.symbol("M6 12H18 M12 6V18",380,317,.86f,fg);
        if(hot==18||focusId==18||prefs.hue==8)
            rt->DrawEllipse(Ellipse(Point2F(380,317),15,15),canvas.color(muted),1.4f);
        if(picking){drawColor(fg,muted);canvas.end();return;}
        line(30,394,354,ColorF(preview.light?0xd4d6df:0x373942),1);
        const wchar_t* options[]={L"Adaptive contrast",L"Follow system appearance",L"Reduce transparency",L"Highlight background"};
        bool on[]={prefs.adaptive,prefs.follow,prefs.reduced,prefs.highlight};
        for(int i=0;i<4;i++){
            float y=376+37*i;
            int id=i==3?19:6+i;
            bool over=hot==id||focusId==id;
            text(options[i],30,y,fg);
            line(362,383,y,on[i]?accent:over?dim:ColorF(0x636570),20);
            disc(on[i]?383:362,y,over?8:7,on[i]?ColorF(preview.light?0xffffff:0x19222d):ColorF(0xfafafa));
        }
        canvas.end();
    }
    int hit(float x,float y){
        if(y<38&&x>=799)return x<837?91:90;
        if(x<0||!hasPreview())return settingsHit(x,y);
        if(editing)return editorHit(x,y);
        if(y>=16&&y<63&&x>=292&&x<404)return 9;
        if(x<22||x>402)return -1;
        if(y>=71&&y<=171)return std::clamp(int((x-27)/74),0,4);
        if(y>=216&&y<=252&&!disabled)return 5;
        if(y>=296&&y<339&&x>=23&&x<401)return 10+int((x-23)/42);
        if(picking&&y>=340){
            if(y<=431)return 70;
            if(y<=457)return 71;
            return x<151?72:x<192?73:x<312?-1:x<356?74:75;
        }
        if(y>=358&&y<506)return y>=469?19:6+int((y-358)/37);
        return -1;
    }
    void commit(){
        if(!prefs.store()){note(L"Could not save appearance.");prefs=Appearance::read();update(true);}
        else {
            applyAppearance();
            for(auto tab:{Countdown::pill,Countdown::noteTab})if(tab){tab->p.theme(prefs);tab->refresh();}
            if(Countdown::window)PostMessageW(Countdown::window,Protocol::RefreshTheme,0,0);
            acrylic=Flow::material(window,prefs);
            EnumWindows([](HWND h,LPARAM)->BOOL{
                wchar_t cls[64]{};GetClassNameW(h,cls,64);
                if(!wcscmp(cls,L"Oryn.Studio")||!wcscmp(cls,L"Oryn.Notes")||!wcscmp(cls,L"Oryn.Flyout")||!wcscmp(cls,L"Oryn.Notice")||!wcscmp(cls,L"Oryn.Music"))PostMessageW(h,Protocol::RefreshTheme,0,0);
                return TRUE;
            },0);
        }
        invalidate();
    }
    void activate(int id){
        if(picking){
            if(id==72){replaceHex=true;invalidate();return;}
            if(id==73){
                if(digits.size()==6&&OpenClipboard(window)){
                    auto mem=GlobalAlloc(GMEM_MOVEABLE,8*sizeof(wchar_t));
                    if(mem){
                        auto data=GlobalLock(mem);
                        if(data){
                            memcpy(data,(L"#"+digits).c_str(),8*sizeof(wchar_t));GlobalUnlock(mem);
                            if(EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,mem))mem=nullptr;
                        }
                        if(mem)GlobalFree(mem);
                    }
                    CloseClipboard();
                }
                return;
            }
            endColor(id==75);if(id==74||id==75||id==18)return;
        }
        if(id==18){startColor();return;}
        if(id==9){editor(true);return;}
        if(id<0||id==5)return;
        if(id>=10&&id<=17)prefs.hue=id-10;
        if(id<5)prefs.style=materials[id];
        if(id==6)prefs.adaptive=!prefs.adaptive;
        if(id==7)prefs.follow=!prefs.follow;
        if(id==8)prefs.reduced=!prefs.reduced;
        if(id==19)prefs.highlight=!prefs.highlight;
        update(id==7);commit();
    }
    void slide(int value){
        value=std::clamp(value,0,100);
        if(prefs.transparency!=value){
            prefs.transparency=value;requestPreview();
        }
    }

    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wParam,LPARAM l){
        auto p=(AppearancePanel*)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
        if(msg==WM_NCCREATE){
            p=(AppearancePanel*)((CREATESTRUCTW*)l)->lpCreateParams;
            p->window=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)p);
        }
        if(!p)return DefWindowProcW(hwnd,msg,wParam,l);
        ShortcutTip::event(hwnd,msg);
        if(p->exiting&&(msg==WM_KEYDOWN||(msg>=WM_MOUSEFIRST&&msg<=WM_MOUSELAST)))return 0;
        if(msg==WM_DPICHANGED){
            RECT bounds=*(RECT*)l;
            UINT next=HIWORD(wParam);
            if(p->canvas.surface(MulDiv(total,next,96),MulDiv(h,next,96))&&(!p->scene||p->preview.resize(next))){
                p->dpi=next/96.f;if(p->scene)p->update(true);
                RECT r{0,0,MulDiv(w+p->rail,next,96),MulDiv(h,next,96)};
                SetWindowPos(hwnd,nullptr,bounds.left,bounds.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
                p->invalidate();
            }
            return 0;
        }
        float x=GET_X_LPARAM(l)/p->dpi-p->rail,y=GET_Y_LPARAM(l)/p->dpi;
        int id=p->hit(x,y);
        switch(msg){
        // DWM needs a standard top-level frame for taskbar minimization.
        // Keep the window region stable throughout the transition.
        case WM_NCCALCSIZE:return 0;
        case WM_NCACTIVATE:return DefWindowProcW(hwnd,msg,wParam,-1);
        case WM_SYSCOMMAND:
            if((wParam&0xfff0)==SC_SIZE)return 0;
            if((wParam&0xfff0)==SC_MINIMIZE){
                if(p->exiting)return 0;
                if(p->railTime)p->railFrame(true);
                p->hot=-1;
                if(p->moving){
                    DockMotion::end(hwnd,71);p->moving=false;p->visibility=1;
                    SetWindowRgn(hwnd,nullptr,TRUE);
                }
                p->invalidate();UpdateWindow(hwnd);
            }
            break;
        case WM_ENTERSIZEMOVE:if(p->railTime)p->railFrame(true);p->flow.linked=false;break;
        case WM_EXITSIZEMOVE:p->rememberPosition();break;
        case WM_CLOSE:p->transition(true);return 0;
        case WM_TIMER:if(wParam==72){if(p->railTime)p->railFrame();return 0;}if(wParam==71){p->step();return 0;}break;
        case WM_NCHITTEST:{
            POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(hwnd,&pt);
            float px=pt.x/p->dpi-p->rail,py=pt.y/p->dpi;
            return (py<58||(p->hasPreview()&&px>=424))&&p->hit(px,py)<0?HTCAPTION:HTCLIENT;
        }
        case WM_ACTIVATE:
            if(LOWORD(wParam)==WA_INACTIVE)p->listening=-1;
            else p->readOptions();
            p->invalidate();break;
        case Updates::done:p->invalidate();return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);
            if(p->previewDirty)p->update(false);
            if(!p->cached){p->draw();p->cached=true;}
            auto r=ps.rcPaint;BitBlt(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,p->canvas.dc,r.left,r.top,SRCCOPY);
            EndPaint(hwnd,&ps);return 0;
        }
        case WM_CHAR:
            if(p->editing&&wParam>=32&&wParam!=127&&GetKeyState(VK_CONTROL)>=0){
                if(p->toolQuery.empty()&&wParam>='1'&&wParam<='8'){p->editAction(10+int(wParam-'1'));return 0;}
                if(p->selectText)p->toolQuery.clear();
                p->selectText=false;
                if(p->toolQuery.size()<96)p->toolQuery+=wchar_t(wParam);
                p->filterTools();return 0;
            }
            break;
        case WM_MOUSEMOVE:
            if(p->grab==8){p->dragScroll(y);return 0;}
            if(p->colorDrag){p->sampleColor(x,y);return 0;}
            if(p->drag)p->slide(int(roundf((x-35)/3.54f)));
            if(p->hot!=id){
                ShortcutTip::hover(hwnd,id,[&]()->std::wstring{
                    if(id==1010)return L"Toggle sidebar (Ctrl+B)";
                    if(id>=1000&&id<1007)return std::wstring(names[id-1000])+L" (Ctrl+Tab to cycle)";
                    if(p->picking){
                        if(id==72)return L"Paste hex (Ctrl+V)";
                        if(id==74)return L"Cancel (Esc)";
                        if(id==75)return L"Apply (Enter)";
                        return {};
                    }
                    if(p->editing){
                        if(id==9)return L"Back (Esc)";
                        if(id==53||id==54)return L"Switch rings (Tab)";
                        if(id==19)return L"Clear search (Esc)";
                        return {};
                    }
                    if(id==90)return L"Close (Esc)";
                    if(!p->hasPreview())return {};
                    if(id==5&&!p->disabled)return L"Transparency (Left/Right)";
                    if(id>=0&&id<5)return L"Appearance (Left/Right)";
                    if(id>=10&&id<=18)return L"Accent (Left/Right)";
                    return {};
                });
                bool refresh=p->editing&&((id>=10&&id<18)||(p->hot>=10&&p->hot<18));
                p->hot=id;if(refresh)p->drawRing();p->invalidate();
                TRACKMOUSEEVENT e{sizeof(e),TME_LEAVE,hwnd,0};TrackMouseEvent(&e);
            }
            if(id>=0)SetCursor(LoadCursor(nullptr,IDC_HAND));
            return 0;
        case WM_MOUSELEAVE:p->hot=-1;if(p->editing)p->drawRing();p->invalidate();return 0;
        case WM_LBUTTONDOWN:
            if(id==90){p->transition(true);return 0;}
            if(id==91){PostMessageW(hwnd,WM_SYSCOMMAND,SC_MINIMIZE,0);return 0;}
            p->focusId=-1;
            if(id>=1000||!p->hasPreview()){p->settingsAction(id);return 0;}
            if(p->editing){
                if(id==8){
                    float offset=y-p->thumbTop();
                    p->thumbOffset=offset>=0&&offset<p->thumbHeight()?offset:p->thumbHeight()/2;
                    p->grab=8;SetCapture(hwnd);p->dragScroll(y);return 0;
                }
                if(id>=10&&id<18){p->grab=id;SetCapture(hwnd);}
                p->editAction(id);return 0;
            }
            if(id==70||id==71){p->colorDrag=id;SetCapture(hwnd);p->sampleColor(x,y);return 0;}
            if(id==5){if(p->picking)p->endColor(false);p->drag=true;SetCapture(hwnd);p->slide(int(roundf((x-35)/3.54f)));}
            else p->activate(id);
            return 0;
        case WM_MOUSEWHEEL:
            if(p->editing){
                p->wheelCarry+=GET_WHEEL_DELTA_WPARAM(wParam);
                int steps=p->wheelCarry/WHEEL_DELTA;p->wheelCarry%=WHEEL_DELTA;
                if(steps)p->scrollTools(p->scrollRow-steps*3);
            }
            return 0;
        case WM_LBUTTONUP:
            if(p->colorDrag){p->sampleColor(x,y);ReleaseCapture();return 0;}
            if(p->grab==8){ReleaseCapture();return 0;}
            if(p->grab>=10){
                int from=p->grab-10;ReleaseCapture();
                if(id>=10&&id<18&&id-10!=from){
                    auto next=p->ringLayout();std::swap(next[from],next[id-10]);
                    p->change(next);p->editAction(id);
                }
            }else if(p->drag){p->slide(int(roundf((x-35)/3.54f)));ReleaseCapture();}
            return 0;
        case WM_CAPTURECHANGED:p->colorDrag=0;p->grab=-1;if(p->drag){p->drag=false;p->commit();}return 0;
        case WM_SYSKEYDOWN:case WM_KEYDOWN:{
            if(p->listening>=0){if(!(l&(1LL<<30)))p->bindKey(UINT(wParam));return 0;}
            if(msg==WM_SYSKEYDOWN){if(wParam==VK_F4)PostMessageW(hwnd,WM_CLOSE,0,0);else break;return 0;}
            if(wParam=='B'&&GetKeyState(VK_CONTROL)<0){if(!(l&(1LL<<30)))p->toggleRail();return 0;}
            if(wParam==VK_TAB&&GetKeyState(VK_CONTROL)<0){
                p->navigate((p->page+(GetKeyState(VK_SHIFT)<0?6:1))%7);return 0;
            }
            if(!p->hasPreview()){
                if(wParam==VK_ESCAPE){p->transition(true);return 0;}
                if(wParam==VK_TAB||wParam==VK_DOWN||wParam==VK_UP){
                    auto& list=p->controls;int count=int(list.size());if(!count)return 0;
                    bool back=wParam==VK_UP||(wParam==VK_TAB&&GetKeyState(VK_SHIFT)<0);
                    int i=back?0:-1;for(int j=0;j<count;j++)if(list[j].id==p->focusId)i=j;
                    p->focusId=list[(i+(back?count-1:1))%count].id;p->invalidate();
                }else if((wParam==VK_RETURN||wParam==VK_SPACE)&&p->focusId>=0&&!(l&(1LL<<30)))p->settingsAction(p->focusId);
                return 0;
            }
            if(p->picking){p->colorKey(wParam);return 0;}
            if(p->editing){p->editKey(wParam);return 0;}
            auto& f=p->focusId;
            if(wParam==VK_ESCAPE){p->transition(true);return 0;}
            if(wParam==VK_TAB){
                constexpr int order[]={0,1,2,3,4,5,10,11,12,13,14,15,16,17,18,6,7,8,19,9};
                auto pos=std::find(std::begin(order),std::end(order),f)-std::begin(order);
                f=order[(pos+(GetKeyState(VK_SHIFT)<0?19:pos==20?0:1))%20];
                p->invalidate();
            }
            if(wParam==VK_RETURN||wParam==VK_SPACE)p->activate(f);
            if(wParam==VK_LEFT||wParam==VK_RIGHT){
                int step=wParam==VK_LEFT?-1:1;
                if(f==5&&!p->disabled){p->slide(p->prefs.transparency+step);p->commit();}
                else if(f>=10&&f<=18)p->activate(f=10+(f-10+9+step)%9);
                else if(f>=0&&f<5)p->activate(f=(slotFor(p->prefs.style)+5+step)%5);
            }
            return 0;
        }
        case WM_THEMECHANGED:case WM_SETTINGCHANGE:p->acrylic=Flow::material(hwnd,p->prefs);if(p->scene)p->update(true);else p->preview.theme(p->prefs);p->invalidate();return 0;
        case WM_NCDESTROY:DockMotion::end(hwnd,72);DockMotion::end(hwnd,71);SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);if(p->owned)delete p;break;
        }
        return DefWindowProcW(hwnd,msg,wParam,l);
    }
};
static bool settingsCapture(int id){
    HWND h=GetForegroundWindow();
    if(!h||GetWindowThreadProcessId(h,nullptr)!=GetCurrentThreadId()||
       (WNDPROC)GetClassLongPtrW(h,GCLP_WNDPROC)!=AppearancePanel::proc)return false;
    auto p=(AppearancePanel*)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(!p||p->listening<0)return false;
    auto& entry=Keys::list[p->listening];
    p->warning=Keys::change(entry,(Keys::get(id).value&~Keys::disabled)|(entry.value&Keys::disabled));
    if(p->warning.empty())p->listening=-1;
    p->invalidate();return true;
}
static void settingsWindow(int section,int feature){
    constexpr auto cls=L"Oryn.Appearance";
    if(HWND current=FindWindowW(cls,nullptr)){
        auto panel=GetWindowThreadProcessId(current,nullptr)==GetCurrentThreadId()?
            (AppearancePanel*)GetWindowLongPtrW(current,GWLP_USERDATA):nullptr;
        if(panel&&panel->exiting)DestroyWindow(current);
        else{
            if(panel){
                if(feature>=0&&section==4)panel->group=feature;
                panel->navigate(section);
                if(section==2&&panel->editing)panel->editAction(feature==1?54:53);
            }
            ShowWindow(current,SW_RESTORE);SetForegroundWindow(current);return;
        }
    }
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=cls;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=orbitIcon();wc.lpfnWndProc=AppearancePanel::proc;
    RegisterClassW(&wc);
    POINT pt;GetCursorPos(&pt);auto monitor=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
    AppearancePanel::Placement pos{};
    auto saved=pos.read()?pos.screen.resolve(nullptr):nullptr;
    if(saved)monitor=saved;
    MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(monitor,&mi);auto work=mi.rcWork;
    UINT dpi=std::min<UINT>(monitorDpi(monitor),std::max(72L,std::min((work.right-work.left-18)*96/AppearancePanel::total,(work.bottom-work.top-18)*96/514)));
    auto p=new AppearancePanel();
    if(feature>=0&&section==4)p->group=feature;
    DWORD compact=0,n=sizeof compact;
    if(!RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"SettingsCompact",RRF_RT_REG_DWORD,nullptr,&compact,&n)&&compact)
        p->rail=p->targetRail=p->narrow;
    if(!p->init(dpi,section)){delete p;note(L"Appearance preview unavailable.");return;}
    if(section==2&&feature==1)p->editAction(54);
    DWORD style=AppearancePanel::style;
    RECT r{0,0,MulDiv(p->w+p->rail,dpi,96),MulDiv(p->h,dpi,96)};
    int width=r.right-r.left,height=r.bottom-r.top;
    HWND hwnd=CreateWindowExW(WS_EX_APPWINDOW,cls,L"Kitski Settings",style,(work.left+work.right-width)/2,(work.top+work.bottom-height)/2,width,height,nullptr,nullptr,wc.hInstance,p);
    if(!hwnd){delete p;return;}
    p->owned=true;
    p->acrylic=Flow::material(hwnd,p->prefs);
    p->flow.read();
    if(saved){
        p->flow.linked=false;
        LONG x=std::max(work.left,std::min(work.left+pos.left,work.right-width));
        LONG y=std::max(work.top,std::min(work.top+pos.screen.offset,work.bottom-height));
        SetWindowPos(hwnd,nullptr,x,y,0,0,SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOSIZE);
    }else p->flow.place(hwnd);
    p->draw();p->cached=true;
    p->transition(false);
    Flow::showPanel(hwnd);SetForegroundWindow(hwnd);
}

#ifdef ORYN_ENABLE_TESTS
static int testAppearance(){
    CreateDirectoryW(L"checks",nullptr);
    for(auto& entry:Keys::list){entry.value=Keys::freshValue(entry);entry.active=!(entry.value&Keys::disabled);}
    if(Updates::parse(L"https://github.com/bong000/Kitski/releases/tag/v0.10.1")!=10001||
        Updates::parse(L"https://github.com/bong000/Kitski/releases/tag/v1.0.0-rc")||
        Updates::parse(L"https://other.example/v1.0.0"))return 48;
    AppearancePanel p;
    if(!p.init(96,AppearancePanel::General)||p.scene||p.preview.rt)return 1;
    for(int i:{0,3,4,5,6,1,2}){
        p.navigate(i);p.draw();GdiFlush();
        if(p.hit(33-p.rail,i==6?476:96+i*45)!=1000+i)return 30+i;
        std::ofstream out("checks/settings"+std::to_string(i)+".bgra",std::ios::binary);
        out.write((char*)p.canvas.bits,p.total*p.h*4);
    }
    p.hot=1010;p.draw();GdiFlush();
    {std::ofstream out("checks/settings8.bgra",std::ios::binary);
     out.write((char*)p.canvas.bits,p.total*p.h*4);}
    p.hot=-1;p.settingsAction(1010);p.draw();GdiFlush();
    {std::ofstream out("checks/settingsCompact.bgra",std::ios::binary);
     for(int y=0;y<p.h;y++)out.write((char*)p.canvas.bits+y*p.total*4,(p.w+p.rail)*4);}
    if(p.rail!=p.narrow||p.hit(33-p.rail,39)!=1010||p.hit(33-p.rail,141)!=1001)return 46;
    p.settingsAction(1010);p.draw();if(p.rail!=p.wide)return 47;
    p.navigate(AppearancePanel::Features);
    for(int group=0;group<7;group++){
        p.settingsAction(1100+group);p.draw();
        if(p.group!=group||p.hit(45,150)<0)return 43;
    }
    for(int tab=0;tab<3;tab++){
        p.settingsAction(290+tab);p.draw();GdiFlush();
        auto aligned=[&](const auto& spans,int first,int y,int base){
            float edge=first,gap=spans[1].x-spans[0].x-spans[0].width;
            if(gap<22)return false;
            for(auto s:spans){
                if(fabsf(s.x-edge)>.1f||p.hit(s.x+s.width/2,y)!=base++)return false;
                edge=s.x+s.width+gap;
            }
            return fabsf(edge-gap-831)<.1f;
        };
        if(!aligned(p.featureSpans,41,87,1100)||!aligned(p.behaviorSpans,405,144,290))return 54;
        if(p.hit(45,150)!=260||p.hit(310,315)!=280||p.hit(812,191)<260)return 51;
        if(p.hit(313,457)!=260+Companion::HoldFiles)return 52;
        for(int i=0;i<Companion::choices[Companion::Coat].count;i++)
            if(p.hit(52+30*i,281)!=1500+i)return 53;
        std::ofstream out("checks/fox-settings"+std::to_string(tab)+".bgra",std::ios::binary);
        out.write((char*)p.canvas.bits,p.total*p.h*4);
    }
    p.navigate(AppearancePanel::Bindings);p.draw();
    if(p.hit(200,132)!=1200||p.hit(395,132)!=1300)return 44;
    // Hover changes the label, leaving the padding at the edge of the hit area untouched.
    auto checkHover=[&](int id,int x,int y,int sample){
        p.hot=-1;p.draw();GdiFlush();
        auto pixel=[&](){return ((DWORD*)p.canvas.bits)[y*p.total+p.rail+x];};
        auto before=pixel();
        p.hot=id;p.draw();GdiFlush();
        std::ofstream out("checks/settings"+std::to_string(sample)+".bgra",std::ios::binary);
        out.write((char*)p.canvas.bits,p.total*p.h*4);
        return pixel()==before;
    };
    auto highlight=p.prefs.highlight;p.prefs.highlight=false;
    if(!checkHover(1201,190,188,9))return 49;
    p.navigate(AppearancePanel::Features);p.settingsAction(1103);
    if(!checkHover(1103,int(p.featureSpans[3].x)-6,87,10))return 50;
    p.prefs.highlight=highlight;p.navigate(AppearancePanel::Bindings);
    p.settingsAction(1200);p.bindKey(VK_ESCAPE);if(p.listening!=-1)return 45;
    p.navigate(AppearancePanel::General);p.prefs.style=Appearance::Frost;
    p.preview.theme(p.prefs);p.draw();GdiFlush();
    {std::ofstream out("checks/settings7.bgra",std::ios::binary);
     out.write((char*)p.canvas.bits,p.total*p.h*4);}
    p.prefs=Appearance::read();p.editor(true);
    if(p.hit(652,141)!=10||p.hit(768,257)!=12||p.hit(652,257)!=-1)return 11;
    p.layout=Home::defaults;
    p.editAction(21);if(p.layout[0]!=1||p.layout[1]!=Home::defaults[0])return 12;
    p.editAction(28);if(p.layout[0]!=8||!Home::valid(p.layout))return 13;
    p.editAction(55);if(p.layout[0]!=32||p.hit(50,173)!=p.choiceId(0))return 15;
    if(p.hit(260,173)!=p.choiceId(1))return 16;
    p.editAction(63);if(p.layout[0]!=40||!Home::valid(p.layout))return 17;
    p.editAction(52);if(p.layout!=Home::defaults)return 14;
    p.draw();GdiFlush();
    {std::ofstream f("checks/home.bgra",std::ios::binary);
    for(int y=0;y<p.h;y++)f.write((char*)p.canvas.bits+(y*p.canvas.side+p.rail)*4,p.w*4);}
    p.editAction(54);if(p.section!=1||p.ringLayout()!=Home::toolDefaults)return 61;
    p.toolQuery=L"make my video smaller";p.filterTools();
    if(p.choices.empty()||p.choices.front()!=8)return 62;
    p.toolQuery=L"remove the background";p.filterTools();
    if(p.choices.empty()||p.choices.front()!=33)return 63;
    p.editKey(VK_RETURN);if(p.secondary[0]!=33||p.layout!=Home::defaults)return 64;
    p.editAction(27);if(p.secondary[0]!=33)return 65;
    p.editAction(19);p.scrollTools(99);
    if(!p.maxScroll()||p.scrollRow!=p.maxScroll())return 66;
    p.scrollTools(0);p.draw();GdiFlush();
    {std::ofstream f("checks/tools.bgra",std::ios::binary);
    for(int y=0;y<p.h;y++)f.write((char*)p.canvas.bits+(y*p.canvas.side+p.rail)*4,p.w*4);}
    p.editAction(52);if(p.secondary!=Home::toolDefaults)return 67;
    p.editor(false);
    for(int hue=0;hue<8;hue++){
        p.prefs.hue=hue;
        if(p.hit(44+42*hue,317)!=10+hue||Appearance::decode(p.prefs.encode()).hue!=hue)return 17;
    }
    if(p.hit(380,317)!=18)return 18;
    p.startColor();
    for(DWORD rgb:{0u,0xffffffu,0x128cffu,0x52f472u,0xf12367u,0x7a7a7au}){
        p.setRGB(rgb);
        if(p.prefs.accent(false)!=rgb||p.prefs.accent(true)!=rgb||AppearancePanel::hsv(p.huePos,p.saturation,p.value)!=rgb||Appearance::decode(p.prefs.encode()).hue!=8)return 19;
    }
    p.setRGB(0xcc55fa);p.formatHex();p.update(false);p.draw();GdiFlush();
    {std::ofstream f("checks/accent.bgra",std::ios::binary);
    for(int y=0;y<p.h;y++)f.write((char*)p.canvas.bits+(y*p.canvas.side+p.rail)*4,p.w*4);}
    p.endColor(false);if(p.prefs.hue!=7)return 20;
    if(p.materials[0]!=Appearance::Liquid||p.materials[1]!=Appearance::Smoke||p.hit(138,107)!=1)return 24;
    for(int i=0;i<5;i++)if(p.slotFor(p.materials[i])!=i)return 25;
    if(p.hit(64,107)!=0||p.hit(360,107)!=4||p.hit(375,450)!=8||p.hit(375,487)!=19)return 2;
    for(int i=0;i<=4;i++){
        p.prefs=Appearance{};p.prefs.style=i;
        if(Appearance::decode(p.prefs.encode()).encode()!=p.prefs.encode())return 3;
        if(!p.update(true))return 4;
        p.draw();GdiFlush();
        std::ofstream f("checks/look"+std::to_string(i)+".bgra",std::ios::binary);
        for(int y=0;y<p.h;y++)f.write((char*)p.canvas.bits+(y*p.canvas.side+p.rail)*4,p.w*4);
        if(!f)return 5;
        if((i==0||i==4)&&p.preview.finish)return 6;
        for(int percent:{0,33,100})for(int flags=0;flags<16;flags++){
            Appearance choice{i,percent,bool(flags&1),bool(flags&2),bool(flags&4)};
            choice.highlight=bool(flags&8);
            auto decoded=Appearance::decode(choice.encode());
            if(decoded.encode()!=choice.encode())return 7;
            p.preview.theme(decoded);p.preview.prepare(p.wave.data());
            bool solid=p.preview.systemOpaque||i==4||!percent||choice.reduced;
            if(p.preview.opaque!=solid||(solid&&p.preview.finish))return 8;
            if(i==Appearance::Smoke&&p.preview.finish)return 21;
            p.preview.begin(!solid);p.preview.center(L"",L"");GdiFlush();
            auto bits=(DWORD*)p.preview.bits;
            if(!solid&&choice.adaptive&&i==Appearance::Liquid){
                // Measure between the search glyph and the specular edge.
                for(int x=202;x<345;x++){
                    auto row=bits+180*360;
                    if(abs(int(row[x]>>24)-int(row[x-1]>>24))>3)return 22;
                }
            }
            if(bits[0]||bits[359]||bits[359*360]||bits[360*360-1])return 9;
            if(solid&&(bits[180*360+180]>>24)!=255)return 10;
        }
    }
    for(int style=0;style<=Appearance::Solid;style++)for(bool light:{false,true}){
        Appearance a{style,85};
        if(a.surfaceAlpha(light,false)!=1||a.surfaceAlpha(light,true,true)>a.surfaceAlpha(light,true))return 25;
        a.reduced=true;
        if(a.surfaceAlpha(light,true,true)!=1)return 26;
    }
    // Sample the backdrop for the bevel tint.
    auto& lens=p.preview;
    if(!lens.systemOpaque){
        std::vector<DWORD> scene(360*360);
        auto sample=[&](DWORD rgb,bool adaptive){
            std::fill(scene.begin(),scene.end(),rgb);
            lens.theme(Appearance{Appearance::Liquid,100,adaptive});
            lens.prepare(scene.data());lens.begin(true);lens.end();GdiFlush();
            return (DWORD*)lens.bits;
        };
        auto pixels=sample(0,false);
        DWORD middle=pixels[180*360+180],rim=pixels[180*360+344];
        pixels=sample(0xffffff,false);
        // Both centre and edge transmit scene colour, with a stronger rim.
        int centreDelta=int(pixels[180*360+180]&255)-int(middle&255);
        int rimDelta=int(pixels[180*360+344]&255)-int(rim&255);
        if(centreDelta<55||centreDelta>120||rimDelta<centreDelta+15)return 23;
        lens.begin(true,1,332);lens.end();GdiFlush();
        if(!lens.bevelMap||pixels[10*360+10]||(pixels[90*360+180]>>24)>=245)return 27;
        auto edge=lens.bevelMap.Get();
        lens.begin(true,1,112);lens.end();GdiFlush();
        if(lens.bevelMap.Get()!=edge||pixels[200*360+180])return 28;
        sample(0,true);
        if(lens.bevelMap)return 29;
        float dark=lens.alpha;
        sample(0xffffff,true);
        if(lens.alpha<dark+.3f)return 24;
    }
    return 0;
}

#endif
