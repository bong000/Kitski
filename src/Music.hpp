#pragma once
#include "MediaSession.hpp"
#include "Spectrum.hpp"
#include <commdlg.h>
#include <filesystem>
namespace Music {
enum Mode {Tab,Pill,Card,Ball};
static DWORD pref(LPCWSTR name,DWORD def){
    DWORD v,size=4;return RegGetValueW(HKEY_CURRENT_USER,Appearance::key,name,RRF_RT_REG_DWORD,nullptr,&v,&size)?def:v;
}
static void store(LPCWSTR name,DWORD v){RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,name,REG_DWORD,&v,4);}
static constexpr wchar_t cls[]=L"Oryn.Music";
#include "AlbumPalette.hpp"
struct Player{
    std::thread worker;
    Painter p;
    HWND h=nullptr;
    std::shared_ptr<Feed> feed;
    Track track;
    Visualizer visualizer;
    ComPtr<ID2D1Bitmap> sky;
    bool albumDirty=true;
    std::map<int,ComPtr<IDWriteTextFormat>> fonts;
    ColorF accent=ColorF(0xffbd85),white=ColorF(0xffffff),shade=ColorF(0x10141e);
    Mode mode=Tab;
    bool dropped=false,landing=false;
    DockMotion::Snap snap;
    bool songPreview=pref(L"ShowSongPreview",0)!=0;
    bool right=pref(L"PlayerRight",0),down=false,seek=false,pin=false,loading=true;
    int hot=0,pressed=0;
    double rendered=-1;
    float lift=0;
    float hoverEase()const{return lift*lift*(3-2*lift);}
    float liftTarget()const{return hot==5||hot==9?1.f:0.f;}
    float tabSpan()const{return DockMotion::span(lift);}
    DockMotion::Position saved;
    float scale=1,ratio=std::min(1000UL,pref(L"PlayerY",500))/1000.f;
    float width=360,height=142,slide=1,from=1,goal=1;
    double start=0,fraction=0;
    RECT work{};POINT point{},origin{};
    void setBitmap(ComPtr<ID2D1Bitmap>& b,std::vector<DWORD>& data,int n){
        auto props=BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
        b.Reset();p.rt->CreateBitmap(SizeU(n,n),data.data(),n*4,props,&b);
    }
    // Reuse one GPU-facing bitmap. Interrupted blends restart from the visible colors.
    std::vector<DWORD> shownSky,fromSky,toSky;
    ColorF oldAccent=white,newAccent=white,oldShade=shade,newShade=shade;
    double blendStart=0;
    bool blending=false;
    void blendFrame(double now){
        float t=std::clamp(float((now-blendStart)/620.),0.f,1.f);
        t=t*t*(3-2*t);
        auto mix=[t](ColorF a,ColorF b){
            return ColorF(a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t);
        };
        accent=mix(oldAccent,newAccent);shade=mix(oldShade,newShade);
        if(t>=1){
            blending=false;shownSky.swap(toSky);
            accent=newAccent;shade=newShade;
        }else{
            unsigned f=unsigned(256*t+.5f);
            for(size_t i=0;i<shownSky.size();i++)
                shownSky[i]=0xff000000|Vinyl::lerpPixel(fromSky[i],toSky[i],f);
        }
        if(FAILED(sky->CopyFromMemory(nullptr,shownSky.data(),64*4)))setBitmap(sky,shownSky,64);
    }
    void album(bool animate=true){
        albumDirty=false;
        std::vector<DWORD> a(192*192),bg(64*64);
        unsigned seed=9;
        auto blend=[](ColorF x,ColorF y,float t){t=std::clamp(t,0.f,1.f);return ColorF(x.r+(y.r-x.r)*t,x.g+(y.g-x.g)*t,x.b+(y.b-x.b)*t);};
        auto pack=[](ColorF c,float alpha=1.f){
            auto byte=[&](float v){return DWORD(std::clamp(v*alpha,0.f,1.f)*255+.5f);};
            return byte(1)<<24|byte(c.r)<<16|byte(c.g)<<8|byte(c.b);
        };

        for(int y=0;y<192;y++)for(int x=0;x<192;x++){
            int i=y*192+x;float u=x/192.f,v=y/192.f;
            if(track.cover)a[i]=(*track.cover)[i]|0xff000000;
            else{
                ColorF c=blend(ColorF(0x222450),ColorF(0xec7e84),v*1.72f);
                c=blend(c,ColorF(0xffbf75),std::max(0.f,1-hypotf(u-.62f,v-.53f)*2));
                if(hypotf(u-.61f,v-.42f)<.156f)c=ColorF(0xffebad);
                for(int j=0;j<5;j++){
                    float z=v-.5f-.09f*j+.09f*sinf(u*5+j*2)+.024f*sinf(u*12+j);
                    if(z>0)c=blend(ColorF(0xa64b70),ColorF(0x0d1431),.18f+j*.2f+z*.42f);
                }
                seed=seed*1664525u+1013904223u;
                a[i]=pack(blend(c,ColorF(seed&1?0xffffff:0),float(seed>>24)/6200));
            }
        }
        if(!track.cover)vinyl.fallback=a;else std::vector<DWORD>().swap(vinyl.fallback);
        AlbumPalette colors(a);

        vinyl.prepare(a);
        for(int y=0;y<64;y++)for(int x=0;x<64;x++){
            float u=x/64.f,v=y/64.f;
            float d=(u-.28f)*(u-.28f)+(v-.25f)*(v-.25f);
            bg[y*64+x]=pack(blend(colors.dark,colors.body,.94f*expf(-3.6f*d)));
        }
        blending=animate&&p.motion&&sky&&!shownSky.empty();
        if(blending){
            oldAccent=accent;oldShade=shade;newAccent=colors.highlight;newShade=colors.body;
            fromSky=shownSky;toSky=std::move(bg);blendStart=nowMs();schedule();
        }else{
            shade=colors.body;accent=colors.highlight;
            shownSky=std::move(bg);setBitmap(sky,shownSky,64);
        }
    }
    void text(wstring s,float x,float y,float w,int size,float alpha=1,bool bold=false,const ColorF* color=nullptr){
        auto& f=fonts[size*2+bold];
        if(!f){
            if(FAILED(p.dw->CreateTextFormat(L"Segoe UI",nullptr,bold?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),L"en-us",&f)))return;
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};f->SetTrimming(&trim,p.ellipsis.Get());
        }
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        float d=size*.75f;
        p.rt->DrawText(s.data(),UINT32(s.size()),f.Get(),RectF(x,y-d,x+w,y+d),p.color(color?*color:white,alpha),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    void circle(float x,float y,float r,ColorF c,float a=1){
        p.rt->FillEllipse(Ellipse(Point2F(x,y),r,r),p.color(c,a));
    }
    void line(float x,float y,float u,float v,float thick,ColorF c,float a=1){
        p.rt->DrawLine(Point2F(x,y),Point2F(u,v),p.color(c,a),thick,p.stroke.Get());
    }
    void record(float x,float y,float r){
        vinyl.cx=x*scale;vinyl.cy=y*scale;vinyl.r=r*scale;
        // Soft contact shadow, with no unmoving artwork under the spinning rim.
        for(int i=5;i>=0;i--)circle(x,y+1,r+i*.7f,ColorF(0),.018f+(5-i)*.011f);
    }
    ComPtr<ID2D1PathGeometry> playShape;
    void triangle(float x,float y,float s,ColorF c,float a){
        // Reuse the same rounded play mark for both skip directions.
        if(!playShape){
            ComPtr<ID2D1GeometrySink> sink;
            if(FAILED(p.factory->CreatePathGeometry(&playShape)))return;
            if(FAILED(playShape->Open(&sink))){playShape.Reset();return;}
            sink->BeginFigure(Point2F(-.68f,-.66f),D2D1_FIGURE_BEGIN_FILLED);
            sink->AddQuadraticBezier(QuadraticBezierSegment(Point2F(-.68f,-1.06f),Point2F(-.34f,-.86f)));
            sink->AddLine(Point2F(.82f,-.19f));
            sink->AddQuadraticBezier(QuadraticBezierSegment(Point2F(1.13f,0),Point2F(.82f,.19f)));
            sink->AddLine(Point2F(-.34f,.86f));
            sink->AddQuadraticBezier(QuadraticBezierSegment(Point2F(-.68f,1.06f),Point2F(-.68f,.66f)));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            if(FAILED(sink->Close())){playShape.Reset();return;}
        }
        D2D1_MATRIX_3X2_F old;p.rt->GetTransform(&old);
        p.rt->SetTransform(Matrix3x2F::Scale(s,fabsf(s))*Matrix3x2F::Translation(x,y)*old);
        p.rt->FillGeometry(playShape.Get(),p.color(c,a));
        p.rt->SetTransform(old);
    }
    void preference(int i){
            if(i==7){
                songPreview=!songPreview;store(L"ShowSongPreview",songPreview);
                if(!songPreview&&mode==Pill)collapse();
            }
            if(i==6){
                autoHide=!autoHide;store(L"HideFullscreen",autoHide);
                watchFullscreen(autoHide);
                checkFullscreen();
            }
            if(i==1){feed->spotify=!feed->spotify;store(L"PreferSpotify",feed->spotify);SetEvent(feed->wake);}

            if(i==5){
                visualizer.enabled=!visualizer.enabled;store(L"ReactiveBars",visualizer.enabled);
                visualizer.update(track.playing&&p.motion);repaint();
            }
            if(i==3)store(L"StartMusic",!pref(L"StartMusic",0));
    }
    bool enabled(int id)const{return id==1?track.previous:id==2?track.toggle:id==3?track.next:id==4?track.seek:true;}
    void controls(float x,float y,float gap,float span){
        double now=seek?fraction*track.length:track.elapsed();
        float filled=track.length>0?float(now/track.length):0;
        line(x-span,y,x+span,y,3,white,.2f);
        if(filled>0)line(x-span,y,x-span+2*span*filled,y,3,accent);
        if((seek||hot==4)&&track.seek)circle(x-span+2*span*filled,y,4,accent);
        float cy=y+28;
        for(int i=1;i<4;i++){
            float xx=x+(i-2)*gap,opacity=enabled(i)?1.f:.37f;
            if(hot==i&&enabled(i))circle(xx,cy,17,white,.1f);
            if(i==2){
                if(track.playing){for(float t:{-4.f,4.f})line(xx+t,cy-6,xx+t,cy+6,4,white,opacity);}
                else triangle(xx,cy,8.5f,white,opacity);
            }else{
                float dir=i-2.f;
                triangle(xx-dir*2,cy,dir*6.2f,white,opacity);
                line(xx+dir*5,cy-5,xx+dir*5,cy+5,2.2f,white,opacity);
            }
        }
    }
    wstring title()const{return !track.title.empty()?track.title:loading?L"Music":track.failed?L"Media unavailable":track.available?L"Now playing":L"Nothing playing";}
    wstring artist()const{
        if(!track.artist.empty())return track.artist;
        if(StrStrIW(track.source.c_str(),L"spotify"))return L"Spotify";
        return track.available?L"Windows media":L"Kitski Music";
    }
    void card(){
        float x=right?128:22,cx=right?66:294;
        // Put the wall-side curves and outline outside the clipped DIB.
        float top=(floorf(13*scale)+.5f)/scale;
        auto box=RoundedRect(RectF(right?61:-26,top,right?386:299,height-top),22,22);
        ComPtr<ID2D1BitmapBrush> wash;
        if(sky&&SUCCEEDED(p.rt->CreateBitmapBrush(sky.Get(),&wash))){
            wash->SetTransform(Matrix3x2F::Scale(360.f/64,142.f/64));
            wash->SetOpacity(p.opaque?1:.9f);p.rt->FillRoundedRectangle(box,wash.Get());
        }else p.rt->FillRoundedRectangle(box,p.color(shade,p.opaque?1:.92f));
        p.rt->DrawRoundedRectangle(box,p.color(white,.20f),1/scale);
        text(title(),x,38,131,16,1,true);
        text(artist(),x,58,164,13,.72f);
        controls(x+104,79,78,103);
        p.symbol(right?"M9 5L16 12L9 19":"M15 5L8 12L15 19",x+147,37,.74f,white,hot==10?1:.68f);
        p.symbol(outline(L"Pin"),x+174,37,.7f,pin?accent:white,pin||hot==6?1:.6f);
        p.symbol("M5 5L19 19 M19 5L5 19",x+201,37,.64f,white,hot==7?1:.6f);
        record(cx,71,61+2*lift);
    }

    #include "Vinyl.hpp"
    #include "Waveform.hpp"
    void draw(){
        // Load artwork and gradients when the record becomes visible.
        if(mode!=Tab&&albumDirty)album(false);
        drawOnce();
        if(p.recovered){
            sky.Reset();blending=false;albumDirty=true;
            if(mode!=Tab)album(false);
            drawOnce();
        }
    }
    void drawOnce(){
        auto rt=p.rt.Get();rt->BeginDraw();rt->SetTransform(Matrix3x2F::Scale(scale,scale));
        rt->Clear(ColorF(0,0.f));
        if(mode==Card)card();
        if(mode==Ball)record(34,34,31);
        if(mode==Tab||mode==Pill){
            bool pill=mode==Pill;
            float hover=hoverEase(),span=pill?width:tabSpan();
            auto shape=pill?RoundedRect(RectF(right?1:-32,2,right?width+32:width-1,height-2),27,27):
                RoundedRect(RectF(right?width-span:-20,0,right?width+20:span,height),15,15);
            rt->FillRoundedRectangle(shape,p.color(pill?ColorF(shade.r*.56f,shade.g*.56f,shade.b*.56f):p.base,pill&&!p.opaque?.97f:1.f));
            if(hover>0)rt->FillRoundedRectangle(shape,p.color(pill?accent:p.accent,.064f*hover));
            if(!pill&&hover>.28f){
                float x=right?width-span+DockMotion::tab:10;
                text(title(),x,DockMotion::center,DockMotion::expanded-DockMotion::tab-11,14,DockMotion::labelOpacity(lift),true,&p.ink);
            }
            if(pill){
                record(29,30,19+.75f*hover);text(title(),60,21,128,14,1,true);text(artist(),60,39,128,12,.72f);
            }
        }
        if(FAILED(p.end()))return;
        GdiFlush();
        if(mode==Card||mode==Pill||mode==Ball){vinyl.capture(*this);vinyl.paint(*this,nowMs()*.001);}
        if(mode!=Ball){wave.capture(*this);wave.paint(*this,nowMs()*.001);}
        wave.schedule(*this);
        rendered=track.elapsed();
    }
    #include "MusicVisibility.hpp"
    double lastTick=0;
    int cadence=0;
    void schedule(){
        if(!h)return;
        bool transition=slide!=goal||lift!=liftTarget();
        int ms=parked()?0:(visibility!=(covered?0.f:1.f)||transition)?8:(wave.running||blending)?16:0;
        if(ms==cadence)return;
        cadence=ms;
        if(!ms){
            if(playerTimer)CancelWaitableTimer(playerTimer);
            KillTimer(h,4);playerWindow=nullptr;return;
        }
        playerWindow=h;
        if(!playerTimer)playerTimer=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);
        LARGE_INTEGER due;due.QuadPart=-10000LL*ms;
        if(!playerTimer||!SetWaitableTimer(playerTimer,&due,ms,nullptr,nullptr,FALSE)){
            if(playerTimer)CancelWaitableTimer(playerTimer);
            playerWindow=nullptr;
            SetTimer(h,4,ms,nullptr);
        }else KillTimer(h,4);
    }
    void pulse(){
        double now=nowMs();float dt=std::clamp(float(now-lastTick),0.f,30.f);lastTick=now;
        if(parked()||fadeStep(now))return;
        bool motion=slide!=goal;
        if(motion){
            float t=std::clamp(float((now-start)/(goal?216:162)),0.f,1.f);
            float u=goal?1-(1-t)*(1-t)*(1-t):t*t*(3-2*t);
            slide=t==1?goal:from+(goal-from)*u;
            if(t==1&&goal==0){switchTo(Tab,false);return;}
        }
        bool tinting=blending;
        if(tinting)blendFrame(now);
        float target=liftTarget();
        if(lift!=target){
            float step=dt/(mode==Tab?DockMotion::hoverMs(target>0):mode==Card?110.f:156.f);
            lift+=std::clamp(target-lift,-step,step);repaint();
        }else if(tinting)repaint();
        else if(motion)show();
        else if(wave.running)wave.tick(*this);
        schedule();
    }
    void show(){
        SIZE size{p.side,p.rows};POINT zero{},at=origin;
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        if(mode==Tab){
            // One fixed surface, cropped to the visible width, with the outer edge anchored.
            size.cx=std::min(LONG(p.side),LONG(tabSpan()*scale+.5f));
            if(right){zero.x=p.side-size.cx;at.x+=zero.x;}
        }
        if(mode==Card||mode==Pill){
            float f=.07f+.93f*slide;
            // Clip the reveal to the docked display.
            int clip=int(p.side*(1-f));size.cx-=clip;
            if(right)at.x+=clip;else zero.x+=clip;
            blend.SourceConstantAlpha=BYTE(255*(.58f+.42f*slide));
        }
        if(visibility<1){
            int cut=std::min(int(size.cx)-1,int(size.cx*(1-visibility)));
            size.cx-=cut;
            if(right)at.x+=cut;else zero.x+=cut;
            blend.SourceConstantAlpha=BYTE(blend.SourceConstantAlpha*visibility+.5f);
        }
        bool landed=landing&&!snap.apply(at,size,DockMotion::now());
        UpdateLayeredWindow(h,nullptr,&at,&size,p.dc,&zero,0,&blend,ULW_ALPHA);
        if(landed){landing=false;DockMotion::end(h,8);dropped=DockMotion::restingAfterDrop(h);}
    }
    void repaint(){if(parked())return;draw();if(h)show();}
    void locate(POINT pt){
        HMONITOR mon=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(mon,&mi);
        work=mi.rcWork;
        scale=monitorDpi(mon)/96.f;
    }
    void restoreMonitor(HMONITOR fallback){
        auto mon=saved.resolve(fallback);
        MONITORINFO mi{sizeof mi};if(GetMonitorInfoW(mon,&mi))work=mi.rcWork;
        if(saved.valid())right=saved.side!=0;
    }
    void switchTo(Mode m,bool animate=true,const POINT* release=nullptr){
        if(landing){DockMotion::end(h,8);landing=false;}
        if(!h||covered)return;
        KillTimer(h,1);KillTimer(h,2);KillTimer(h,3);
        mode=m;hot=0;lift=0;seek=down=false;
        if(mode==Tab&&blending){blending=false;albumDirty=true;}
        POINT pt{(work.left+work.right)/2,(work.top+work.bottom)/2};locate(pt);
        width=m==Tab?DockMotion::expanded:m==Pill?232:m==Ball?DockMotion::disc:360;
        height=m==Tab?DockMotion::tab:m==Pill?60:m==Ball?DockMotion::disc:142;
        int w=int(width*scale+.5f),v=int(height*scale+.5f);
        if(!p.surface(w,v)){PostMessageW(h,WM_CLOSE,0,0);return;}
        p.scale=scale;
        LONG center=saved.valid()?saved.y(work,scale)+LONG(DockMotion::tab*scale+.5f)/2:
            work.top+std::lround((work.bottom-work.top)*ratio);
        origin={right?work.right-w:work.left,std::clamp(center-v/2,work.top,std::max(work.top,work.bottom-v))};
        if(m==Tab)origin.y=DockMotion::place(DockMotion::Music,work,right,origin.y,scale,!saved.valid());
        if(release&&p.motion&&DockMotion::begin(h,8)){
            landing=true;
            snap.beginAt(*release,{right?work.right-v/2:work.left+v/2,origin.y+v/2},scale);
        }
        slide=1;goal=1;
        if(animate&&(m==Card||m==Pill)&&p.motion){slide=from=0;start=nowMs();}
        if(m==Pill||m==Card&&!pin)SetTimer(h,2,m==Pill?3300:5400,nullptr);
        if(m==Card)SetTimer(h,3,500,nullptr);
        if(!IsWindowVisible(h)&&fullscreen()){setCovered(true,true);return;}
        repaint();schedule();ShowWindow(h,SW_SHOWNOACTIVATE);
    }
    void finishDrop(){
        // Switch first: ReleaseCapture synchronously sends WM_CAPTURECHANGED.
        POINT pt{};GetCursorPos(&pt);
        switchTo(Tab,false,&pt);
        if(GetCapture()==h)ReleaseCapture();
        dropped=landing||DockMotion::restingAfterDrop(h);
    }
    void collapse(){
        if(!p.motion){switchTo(Tab);return;}
        KillTimer(h,2);start=nowMs();from=slide;goal=0;schedule();
    }
    int hit(float x,float y){
        if(mode==Tab)return 9;
        if(mode==Pill)return hypotf(x-29,y-30)<=20?5:9;
        if(mode==Ball)return 0;
        float left=right?128:22;
        float cx=left+104,cy=79;
        if(hypotf(x-(right?66:294),y-71)<62)return 5;
        if(abs(y-37)<14&&abs(x-left-201)<13)return 7;
        if(abs(y-37)<14&&abs(x-left-174)<13)return 6;
        if(abs(y-37)<14&&abs(x-left-147)<13)return 10;
        if(fabsf(x-cx)<107&&fabsf(y-cy)<10)return 4;
        if(fabsf(y-cy-28)<19)for(int i=1;i<=3;i++)
            if(fabsf(x-cx-(i-2)*78)<25)return i;
        return 0;
    }
    void activate(int id){
        if(id>=1&&id<=4&&enabled(id))feed->send({id,fraction,track.source});
        if(id==5)QuickPanel::open(false);
        if(id==6){pin=!pin;if(!pin)SetTimer(h,2,4200,nullptr);else KillTimer(h,2);repaint();}
        if(id==7){DestroyWindow(h);}
        if(id==10)collapse();
        if(id==9)switchTo(Card);
    }
    void receive(){
        if(covered)return;
        Track t;
        {std::lock_guard<std::mutex> guard(feed->lock);if(!feed->ready)return;t=feed->latest;feed->ready=false;}
        bool change=t.title!=track.title||t.artist!=track.artist||t.source!=track.source;
        bool image=t.cover!=track.cover;
        change=change||t.available!=track.available||loading||t.failed!=track.failed;
        bool playback=t.playing!=track.playing||t.toggle!=track.toggle||t.seek!=track.seek||t.length!=track.length||fabs(t.elapsed()-track.elapsed())>.6;
        bool first=loading||refreshing;refreshing=false;
        track=std::move(t);loading=false;
        visualizer.update(track.playing&&p.motion);
        if(change){vinyl.phase=0;}
        if(image){if(mode==Tab)albumDirty=true;else album();}
        if(songPreview&&!landing&&!dropped&&!first&&change&&track.available&&!track.title.empty()&&mode==Tab&&!down&&goal>0)switchTo(Pill);
        else if(change&&mode==Pill&&!down&&goal>0){SetTimer(h,2,3300,nullptr);repaint();}
        else if((change||image||playback&&mode==Card)&&mode!=Ball)repaint();
    }

    LRESULT message(UINT m,WPARAM w,LPARAM l){
        ShortcutTip::event(h,m);
        float x=GET_X_LPARAM(l)/scale,y=GET_Y_LPARAM(l)/scale;
        if(!right&&(mode==Card||mode==Pill))x+=width*.93f*(1-slide);
        int id=hit(x,y);
        switch(m){
        case WM_SETTINGCHANGE:case WM_THEMECHANGED:case Protocol::RefreshTheme:
            // Preserve the album palette, but track accessibility changes live.
            p.theme();visualizer.update(track.playing&&p.motion);
            if(m==WM_SETTINGCHANGE&&w==SPI_SETWORKAREA&&mode!=Ball){
                restoreMonitor(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST));
                if(!covered)switchTo(mode,false);
            }else repaint();
            schedule();return 0;
        case fresh:receive();return 0;
        case Protocol::MediaPulse:pulse();return 0;
        case WM_TIMER:
            if(w==8){
                if(covered||!landing){landing=false;DockMotion::end(h,8);}
                else show();
                return 0;
            }
            if(w==5||w==10){
                if(w==10){KillTimer(h,10);visibilityPending=false;}
                if(focusHook)watchForeground();
                checkFullscreen();return 0;
            }
            if(covered&&w!=4)return 0;
            if(w==4){pulse();return 0;}
            if(w==2&&!down&&!menuOpen){
                POINT pt;GetCursorPos(&pt);
                if(WindowFromPoint(pt)!=h)collapse();
            }else if(w==3&&!seek){
                if(track.playing&&fabs(track.elapsed()-rendered)>=.45)repaint();
            }
            return 0;
        case WM_KEYDOWN:
            if(w==VK_ESCAPE){if(mode==Tab)DestroyWindow(h);else collapse();}
            if(w==VK_SPACE)activate(2);
            if(w==VK_LEFT||w==VK_RIGHT)activate(w==VK_LEFT?1:3);
            return 0;
        case WM_MOUSEWHEEL:Mixer::step(GET_WHEEL_DELTA_WPARAM(w));return 0;
        case WM_RBUTTONUP:
            if(GetKeyState(VK_SHIFT)>=0){QuickPanel::open(false);return 0;}
            [[fallthrough]];
        case Protocol::MusicSettings:{
            menuOpen=true;HMENU menu=CreatePopupMenu();POINT pt;GetCursorPos(&pt);
            AppendMenuW(menu,autoHide?MF_CHECKED:0,6,L"Hide during full screen");
            AppendMenuW(menu,songPreview?MF_CHECKED:0,7,L"Expand on song change");
            AppendMenuW(menu,visualizer.enabled?MF_CHECKED:0,5,L"Audio-reactive bars");
            if(visualizer.enabled&&track.playing&&visualizer.tap&&!visualizer.tap->connected)
                AppendMenuW(menu,MF_GRAYED,0,L"Using decorative bars");
            bool startMusic=pref(L"StartMusic",0)!=0;
            AppendMenuW(menu,startMusic?MF_CHECKED:0,3,L"Start Music with Kitski");
            AppendMenuW(menu,feed->spotify?MF_CHECKED:0,1,L"Prefer Spotify");
            AppendMenuW(menu,0,4,L"Close player");
            SetForegroundWindow(h);
            HWND owner=h;
            int i=OrynMenu::show(menu,owner,pt);
            DestroyMenu(menu);
            if(!IsWindow(owner)||GetWindowLongPtrW(owner,GWLP_USERDATA)!=(LONG_PTR)this)return 0;
            menuOpen=false;
            preference(i);
            if(i==4)DestroyWindow(h);return 0;}
        case WM_LBUTTONDOWN:
            dropped=false;down=true;pressed=id;GetCursorPos(&point);SetCapture(h);
            seek=id==4&&enabled(4);
            if(!seek)return 0;
            [[fallthrough]];
        case WM_MOUSEMOVE:{
            if(seek){
                float start=right?129:23;
                fraction=std::clamp((x-start)/206.f,0.f,1.f);repaint();return 0;
            }
            POINT pt;GetCursorPos(&pt);
            if(down&&(pressed==0||pressed==5||pressed==9)&&
                (mode==Ball||abs(pt.x-point.x)+abs(pt.y-point.y)>6)){
                if(mode!=Ball){switchTo(Ball,false);down=true;}
                origin={pt.x-p.side/2,pt.y-p.rows/2};show();return 0;
            }
            if((landing||dropped)&&mode==Tab)return 0;
            if(id!=hot){
                ShortcutTip::hover(h,id,[&]()->wstring{
                    if(mode!=Card||!enabled(id))return {};
                    if(id==1)return L"Previous track (Left)";
                    if(id==2)return track.playing?L"Pause (Space)":L"Play (Space)";
                    if(id==3)return L"Next track (Right)";
                    if(id==10)return L"Collapse (Esc)";
                    if(id==5){auto key=Keys::hint(Protocol::Mixer);return key.empty()?L"Audio mixer":L"Audio mixer ("+key+L")";}
                    return {};
                });
                if(mode==Tab)lastTick=nowMs();
                hot=id;if(!p.motion)lift=liftTarget();repaint();schedule();TRACKMOUSEEVENT e{sizeof e,TME_LEAVE,h,0};TrackMouseEvent(&e);
            }
            if(id&&enabled(id))SetCursor(LoadCursor(nullptr,IDC_HAND));
            return 0;}
        case WM_MOUSELEAVE:dropped=false;if(mode==Tab)lastTick=nowMs();hot=0;if(!p.motion)lift=0;repaint();schedule();return 0;
        case WM_CAPTURECHANGED:
            down=seek=false;if(mode==Ball)switchTo(Tab);return 0;
        case WM_LBUTTONUP:{
            if(!down)return 0;
            bool scrub=seek,ball=mode==Ball;down=seek=false;
            if(ball){
                POINT pt;GetCursorPos(&pt);locate(pt);
                right=pt.x>(work.left+work.right)/2;
                ratio=std::clamp((pt.y-work.top)/float(work.bottom-work.top),0.f,1.f);
                saved={};finishDrop();
                if(!saved.save(DockMotion::Music,work,scale,right,origin.y))note(L"Could not save the Music position.");
                return 0;
            }
            ReleaseCapture();
            if(scrub)activate(4);
            else if(id==pressed)activate(id);
            return 0;}
        case WM_DPICHANGED:
            if(!landing&&!covered&&mode!=Ball&&fabsf(HIWORD(w)/96.f-scale)>.01f){
                RECT r=*(RECT*)l;locate({(r.left+r.right)/2,(r.top+r.bottom)/2});switchTo(mode,false);
            }
            return 0;
        case WM_DISPLAYCHANGE:
            if(mode!=Ball){
                restoreMonitor(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST));
                if(!covered)switchTo(mode==Card?Card:Tab,false);
            }
            return 0;
        case WM_DESTROY:
            watchFullscreen(false);
            DockMotion::end(h,8);
            DockMotion::anchors[DockMotion::Music]={};
            playerWindow=nullptr;if(playerTimer){CloseHandle(playerTimer);playerTimer=nullptr;}
            {std::lock_guard<std::mutex> guard(feed->lock);feed->closed=true;feed->hwnd=nullptr;}
            SetEvent(feed->wake);
            if(worker.joinable()){
                // Normal completion is signalled by the monitor. Do not block the UI on a stuck media provider.
                if(WaitForSingleObject(feed->finished,120)==WAIT_OBJECT_0)worker.join();
                else worker.detach();
            }
            return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
        auto a=(Player*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(!a)return DefWindowProcW(h,m,w,l);
        if(m==WM_NCDESTROY){SetWindowLongPtrW(h,GWLP_USERDATA,0);delete a;return DefWindowProcW(h,m,w,l);}
        return a->message(m,w,l);
    }
};
#ifdef ORYN_ENABLE_TESTS
static int test(HINSTANCE inst){
    testing=true;if(!initRing(inst))return 11;
    std::ofstream report("checks/music.log");
    auto mem=[&](const char* phase){
        PROCESS_MEMORY_COUNTERS_EX m{};
        GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&m,sizeof m);
        report<<phase<<" ws "<<m.WorkingSetSize/1048576.<<" commit "<<m.PrivateUsage/1048576.<<std::endl;
    };
    drain(300);mem("baseline");
    {
        Player a;if(!a.p.init())return 2;
        a.right=false;a.album();a.track.title=L"After the Rain";a.track.artist=L"Kitski Sessions";a.track.length=225;
        a.track.pos=93;a.track.playing=a.track.next=a.track.previous=a.track.toggle=true;
        a.track.stamp=GetTickCount64();a.loading=false;
        for(int i=0;i<4;i++){
            a.mode=Mode(i);int w[]={DockMotion::expanded,232,360,68},h[]={DockMotion::tab,60,142,68};
            a.width=w[i];a.height=h[i];a.scale=2;
            a.p.surface(w[i]*2,h[i]*2);a.p.scale=2;
            a.wave.gain=1;a.draw();GdiFlush();
            if(a.mode==Card||a.mode==Tab||a.mode==Pill){
                for(bool wall:{false,true}){
                    a.right=wall;a.draw();GdiFlush();
                    int inset=a.mode==Card?14:3;
                    for(int row=2*inset;row<a.p.rows-2*inset;row++)
                        if((((DWORD*)a.p.bits)[row*a.p.side+(wall?a.p.side-1:0)]>>24)<210)return 15;
                }
                a.right=false;a.draw();GdiFlush();
            }
            if(a.mode==Card){
                std::ofstream demo("checks/Wave.bgra",std::ios::binary);
                a.vinyl.phase=a.vinyl.last=0;a.vinyl.speed=1;
                for(int j=0;j<200;j++){a.wave.paint(a,j*.04);a.vinyl.paint(a,j*.04);demo.write((char*)a.p.bits,a.p.side*a.p.rows*4);}
                a.track.playing=false;
                for(int j=0;j<20;j++){a.wave.paint(a,8+j*.04);a.vinyl.paint(a,8+j*.04);}
                if(a.vinyl.speed!=0)return 14;
                if(a.wave.gain!=0)return 10;
                a.track.playing=true;
            }
            std::ofstream img("checks/music"+std::to_string(i)+".bgra",std::ios::binary);img.write((char*)a.p.bits,w[i]*h[i]*16);
        }
        // The silhouette must be antialiased and invariant as the artwork rotates.
        a.mode=Card;
        for(float dpi:{1.f,1.25f,1.5f,2.f}){
            a.width=360;a.height=142;a.scale=dpi;a.p.scale=dpi;
            a.p.surface(int(360*dpi+.5f),int(142*dpi+.5f));a.p.scale=dpi;
            a.draw();GdiFlush();
            auto data=(DWORD*)a.p.bits;
            std::vector<DWORD> original(data,data+a.p.side*a.p.rows);
            a.vinyl.phase+=.65;a.vinyl.paint(a,nowMs()*.001);
            int feather=0;
            for(int y=0;y<a.p.rows;y++)for(int x=int(310*dpi);x<a.p.side;x++){
                int k=y*a.p.side+x;
                unsigned alpha=data[k]>>24;
                if(alpha!=(original[k]>>24))return 19;
                if(alpha>48&&alpha<235)feather++;
                if((data[k]&255)>alpha||((data[k]>>8)&255)>alpha||((data[k]>>16)&255)>alpha)return 20;
            }
            if(feather<50)return 21;
        }
        a.mode=Tab;a.width=DockMotion::expanded;a.height=DockMotion::tab;a.p.surface(int(a.width*2),int(a.height*2));a.p.scale=a.scale=2;
        for(bool dock:{false,true}){
            a.right=dock;a.lift=1;a.draw();GdiFlush();
            if(a.tabSpan()!=DockMotion::expanded||a.hit(12,25)!=9)return 22;
            std::ofstream frame(dock?"checks/right-hover.bgra":"checks/left-hover.bgra",std::ios::binary);
            frame.write((char*)a.p.bits,a.p.side*a.p.rows*4);
        }
        a.lift=0;a.right=false;if(a.tabSpan()!=DockMotion::tab)return 23;
        a.mode=Card;if(a.hit(126,107)!=2||a.hit(294,71)!=5||a.hit(46,79)!=4)return 4;
        if(a.hit(169,37)!=10)return 12;
        a.right=true;if(a.hit(66,71)!=5)return 24;
        a.right=false;a.mode=Pill;
        if(a.hit(29,30)!=5||a.hit(106,30)!=9)return 25;
        {
            auto initial=a.shownSky;
            a.p.motion=true;
            a.track.cover=std::make_shared<std::vector<DWORD>>(192*192,0xff229966);
            a.album();a.blendFrame(a.blendStart+310);
            if(!a.blending||a.shownSky==initial||a.shownSky==a.toSky)return 16;
            auto midway=a.shownSky;
            a.track.cover.reset();a.album();a.blendFrame(a.blendStart);
            if(a.shownSky!=midway)return 17;
            a.blendFrame(a.blendStart+620);
            if(a.shownSky!=initial||a.blending)return 18;
        }
        a.feed=std::make_shared<Feed>();a.feed->hwnd=nullptr;
        std::thread worker(monitor,a.feed);
        drain(2350);mem("player");
        a.feed->closed=true;SetEvent(a.feed->wake);worker.join();
        report<<"WinRT "<<a.feed->ready<<" error "<<a.feed->latest.failed<<" session "<<a.feed->latest.available<<" title "<<!a.feed->latest.title.empty()<<" art "<<bool(a.feed->latest.cover)<<std::endl;
    }
    drain(200);mem("closed");return 0;
}
#endif
}
static void musicPlayer(bool tucked){
    using namespace Music;
    if(HWND existing=FindWindowW(cls,nullptr)){
        if(GetWindowThreadProcessId(existing,nullptr)==GetCurrentThreadId()){
            auto a=(Player*)GetWindowLongPtrW(existing,GWLP_USERDATA);if(a)a->switchTo(Card);
        }
        return;
    }
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=Player::proc;wc.lpszClassName=cls;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=orbitIcon();RegisterClassW(&wc);
    auto a=new Player;
    if(!a->p.init()){delete a;return;}
    a->visualizer.enabled=pref(L"ReactiveBars",0)!=0;
    a->feed=std::make_shared<Feed>();a->feed->spotify=pref(L"PreferSpotify",0)!=0;
    HWND hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED|WS_EX_TOPMOST,cls,L"Kitski Music",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
    if(!hwnd){delete a;return;}
    a->h=a->feed->hwnd=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)a);
    POINT pt;GetCursorPos(&pt);
    a->saved.load(DockMotion::Music);
    a->restoreMonitor(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST));
    if(a->autoHide)a->watchFullscreen(true);
    a->switchTo(tucked?Tab:Card);
    if(!testing&&!a->saved.valid()){
        LONG top=std::clamp(a->origin.y+a->p.rows/2-LONG(DockMotion::tab*a->scale+.5f)/2,
            a->work.top,a->work.top+DockMotion::Position::range(a->work,a->scale));
        a->saved.save(DockMotion::Music,a->work,a->scale,a->right,top);
    }
    a->worker=std::thread(monitor,a->feed);
}
