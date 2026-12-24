#pragma once
#include "IconCorners.hpp"
#include <vector>
#include <d2d1.h>
#include <dwrite.h>
#include <map>
#include <array>
#include <string>
#include <vector>
#include <algorithm>
#include <wrl/client.h>
#include "Icons.hpp"
using Microsoft::WRL::ComPtr;
using std::wstring;
using Files=std::vector<wstring>;
using namespace D2D1;
#include "Material.hpp"
struct Painter {
    Appearance look;
    ComPtr<ID2D1Bitmap> finish;
    ComPtr<ID2D1RadialGradientBrush> glint;
    float liquidTint=1;
    bool systemOpaque=false;
    float alpha=1;
    ComPtr<ID2D1Factory> factory;
    ComPtr<ID2D1DCRenderTarget> rt;
    ComPtr<ID2D1SolidColorBrush> brush;
    ComPtr<ID2D1StrokeStyle> stroke;
    ComPtr<IDWriteFactory> dw;
    ComPtr<IDWriteTextFormat> font;
    ComPtr<IDWriteInlineObject> ellipsis;
    ComPtr<ID2D1Bitmap> thumb;
    std::map<const char*,ComPtr<ID2D1PathGeometry>> paths;
    HDC dc=nullptr;
    HBITMAP bmp=nullptr,prev=nullptr;
    void* bits=nullptr;
    int side=0;
    float scale=1,zoom=1,opacity=1,originX=0;
    Matrix3x2F transform() const{
        return Matrix3x2F::Scale(zoom,zoom,Point2F(180,180))*Matrix3x2F::Translation(originX,0)*Matrix3x2F::Scale(scale,scale);
    }
    bool light=false,opaque=false,motion=true,contrast=false;
    ColorF ink=ColorF(ColorF::White),accent=ColorF(0x50c2ff),base=ColorF(0x222225);
    ~Painter(){if(dc){SelectObject(dc,prev);DeleteObject(bmp);DeleteDC(dc);}}
    static ColorF rgb(COLORREF c){return ColorF(GetRValue(c)/255.f,GetGValue(c)/255.f,GetBValue(c)/255.f);}
    void theme(Appearance setting=Appearance::read()){
        look=setting;finish.Reset();glint.Reset();clearLens();
        auto pref=[](LPCWSTR name,DWORD value){
            DWORD size=sizeof(value),v;
            return RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",name,RRF_RT_REG_DWORD,NULL,&v,&size)==0?v:value;
        };
        light=look.follow?pref(L"AppsUseLightTheme",1):look.style==Appearance::Frost;
        HIGHCONTRASTW hc={sizeof(hc)};SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0);
        contrast=(hc.dwFlags&HCF_HIGHCONTRASTON)!=0;
        systemOpaque=contrast||!pref(L"EnableTransparency",1);
        opaque=systemOpaque||look.reduced||look.style==Appearance::Solid||!look.transparency;
        alpha=opaque?1.f:1-look.transparency*.01f;
        // Bubble uses a cubic opacity curve.
        if(!opaque&&look.style==Appearance::Liquid){
            liquidTint=alpha=.06f+.94f*alpha*alpha*alpha;
        }
        // Apply the contrast adjustment uniformly across the ring.
        if(!opaque&&look.adaptive&&look.style!=Appearance::Liquid){
            float knee=light?.69f:look.style==Appearance::Frost?.92f:look.style==Appearance::Smoke?.74f:.81f;
            float floor=light?.55f:look.style==Appearance::Frost?.83f:look.style==Appearance::Smoke?.62f:.66f;
            if(alpha<knee)alpha=floor+(knee-floor)*(knee-floor)/(2*knee-floor-alpha);
        }
        BOOL animations=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animations,0);motion=animations;
        accent=ColorF(look.accent(light));
        base=ColorF(look.surfaceRGB(light));ink=ColorF(light?0x191919:0xfafafa);
        if(contrast){base=rgb(GetSysColor(COLOR_WINDOW));ink=rgb(GetSysColor(COLOR_WINDOWTEXT));accent=rgb(GetSysColor(COLOR_HOTLIGHT));}
    }
    bool recovered=false;
    bool recover(){
        ComPtr<ID2D1DCRenderTarget> fresh;
        ComPtr<ID2D1SolidColorBrush> pen;
        auto props=RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        RECT rect{0,0,side,rows};
        if(FAILED(factory->CreateDCRenderTarget(&props,&fresh))||FAILED(fresh->BindDC(dc,&rect))||
           FAILED(fresh->CreateSolidColorBrush(ink,&pen)))return false;
        fresh->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        rt=fresh;brush=pen;finish.Reset();glint.Reset();clearLens();thumb.Reset();return true;
    }
    HRESULT end(){
        HRESULT result=rt->EndDraw();
        recovered=result==D2DERR_RECREATE_TARGET&&recover();
        return result;
    }
    bool init(){
        theme();
        dc=CreateCompatibleDC(NULL);
        auto props=RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        auto style=StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);
        if(!dc||FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()))||
            FAILED(factory->CreateDCRenderTarget(&props,&rt))||FAILED(rt->CreateSolidColorBrush(ink,&brush))||
            FAILED(factory->CreateStrokeStyle(style,nullptr,0,&stroke))||
            FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)dw.GetAddressOf()))||
            FAILED(dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,12.5f,L"en-us",&font)))return false;
        font->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        font->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        font->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        DWRITE_TRIMMING trim={DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
        dw->CreateEllipsisTrimmingSign(font.Get(),&ellipsis);font->SetTrimming(&trim,ellipsis.Get());
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        return true;
    }
    int rows=0;
    bool resize(UINT dpi){int n=MulDiv(360,dpi,96);return surface(n,n);}
    bool surface(int n,int height){
        if(side==n&&rows==height)return true;
        BITMAPINFO info={};auto& h=info.bmiHeader;h.biSize=sizeof h;h.biWidth=n;h.biHeight=-height;h.biPlanes=1;h.biBitCount=32;
        auto next=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!next)return false;
        auto old=(HBITMAP)SelectObject(dc,next);
        if(!bmp)prev=old;else DeleteObject(old);
        bmp=next;side=n;rows=height;scale=n/360.f;
        RECT rect={0,0,n,height};return SUCCEEDED(rt->BindDC(dc,&rect));
    }
    ID2D1PathGeometry* geometry(const char* str){
        auto& path=paths[str];if(path)return path.Get();
        ComPtr<ID2D1GeometrySink> sink;
        if(FAILED(factory->CreatePathGeometry(&path))||FAILED(path->Open(&sink)))return nullptr;
        auto number=[&](){char* end;float f=strtof(str,&end);str=end;return f;};
        auto point=[&](){float x=number();return Point2F(x,number());};
        // Build each outline once, preserving authored arcs and Beziers.
        struct Part {char op;D2D1_POINT_2F p,control{};D2D1_ARC_SEGMENT arc{};};
        std::vector<Part> parts;
        auto flush=[&](bool closed){
            if(parts.empty())return;
            size_t n=parts.size();
            for(size_t i=0;i<n;i++){
                auto& seg=parts[i];
                IconCorners::Turn<D2D1_POINT_2F> turn{seg.p,seg.p};
                if(n>=3&&(i?seg.op=='L':closed)&&(i+1<n?parts[i+1].op=='L':closed))
                    turn=IconCorners::bend(parts[(i+n-1)%n].p,seg.p,parts[(i+1)%n].p);
                if(!i)sink->BeginFigure(turn.in,D2D1_FIGURE_BEGIN_HOLLOW);
                else if(seg.op=='Q')sink->AddQuadraticBezier(QuadraticBezierSegment(seg.control,seg.p));
                else if(seg.op=='A')sink->AddArc(seg.arc);
                else sink->AddLine(turn.in);
                if(turn.in.x!=turn.out.x||turn.in.y!=turn.out.y)
                    sink->AddQuadraticBezier(QuadraticBezierSegment(seg.p,turn.out));
            }
            sink->EndFigure(closed?D2D1_FIGURE_END_CLOSED:D2D1_FIGURE_END_OPEN);
            parts.clear();
        };
        D2D1_POINT_2F p={};
        while(*str){
            char op=*str++;
            if(op=='M'){flush(false);parts.push_back({'M',p=point()});}
            else if(op=='L')parts.push_back({'L',p=point()});
            else if(op=='H'){p.x=number();parts.push_back({'L',p});}
            else if(op=='V'){p.y=number();parts.push_back({'L',p});}
            else if(op=='Q'){auto c=point();parts.push_back({'Q',p=point(),c});}
            else if(op=='A'){
                float a=number(),b=number(),rot=number(),large=number(),cw=number();
                p=point();
                parts.push_back({'A',p,{},ArcSegment(p,SizeF(a,b),rot,cw?D2D1_SWEEP_DIRECTION_CLOCKWISE:D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,large?D2D1_ARC_SIZE_LARGE:D2D1_ARC_SIZE_SMALL)});
            }else if(op=='Z')flush(true);
        }
        flush(false);
        sink->Close();return path.Get();
    }
    ID2D1Brush* color(ColorF c,float a=1){c.a=a*opacity;brush->SetColor(c);return brush.Get();}
    void symbol(const char* str,float x,float y,float zoom,ColorF c,float a=1){
        auto g=geometry(str);if(!g)return;
        rt->SetTransform(Matrix3x2F::Scale(zoom,zoom)*Matrix3x2F::Translation(x-12*zoom,y-12*zoom)*transform());
        rt->DrawGeometry(g,color(c,a),1.65f,stroke.Get());
        if(str==captureOutline)rt->FillEllipse(Ellipse(Point2F(12,12),2.7f,2.7f),color(ColorF(light?0xd32940:0xff6069),a));
        rt->SetTransform(transform());
    }
    void label(const wstring& text,float x,float y,ColorF c,float width=90,float a=1){
        rt->DrawText(text.c_str(),(UINT32)text.size(),font.Get(),RectF(x-width/2,y-11,x+width/2,y+11),color(c,a),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    // Only cache the eight fixed ring captions, never search results or user text.
    struct Caption {
        wstring text;
        float width=0;
        ComPtr<IDWriteTextLayout> layout;
    };
    std::vector<Caption> captions;
    void ringLabel(int i,const wstring& text,float x,float y,ColorF c,float width){
        if(i<0||i>=8){label(text,x,y,c,width);return;}
        if(captions.empty())captions.resize(8);
        auto& slot=captions[i];
        if(!slot.layout||slot.text!=text||slot.width!=width){
            slot.text=text;slot.width=width;slot.layout.Reset();
            dw->CreateTextLayout(text.c_str(),UINT32(text.size()),font.Get(),width,22,&slot.layout);
        }
        if(slot.layout)rt->DrawTextLayout(Point2F(x-width/2,y-11),slot.layout.Get(),color(c,1),D2D1_DRAW_TEXT_OPTIONS_CLIP);
        else label(text,x,y,c,width);
    }
    void thumbnail(UINT n,UINT h,std::vector<DWORD>& data){
        for(auto& px:data)px|=0xff000000;
        auto props=BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE));
        thumb.Reset();rt->CreateBitmap(SizeU(n,h),data.data(),4*n,props,&thumb);
    }
    #include "Finish.hpp"
    void begin(bool glass,float morph=0,float height=343){
        rt->BeginDraw();rt->SetTransform(transform());rt->Clear(ColorF(0,0.f));
        if(morph>0){
            float radius=(1-morph)*height*.5f+16*morph;
            float top=8.5f+5.5f*morph;
            auto shape=RoundedRect(RectF(8.5f,top,351.5f,top+height),radius,radius);
            float start=glass?alpha:1.f;
            float end=std::max(start,look.surfaceAlpha(light,glass,true));
            rt->FillRoundedRectangle(shape,color(base,start+(end-start)*morph));
            if(glass&&finish){
                if(look.style==Appearance::Liquid){
                    // Crossfade only the rim. The compositor blur stays live throughout.
                    if(morph<.35f)rt->DrawBitmap(finish.Get(),RectF(0,0,360,360),1-morph/.35f);
                    if(morph>.92f)panelEdge(shape.rect,16,(morph-.92f)/.08f,332);
                }else if(morph>.98f){
                    rt->DrawBitmap(finish.Get(),RectF(16,top+7,344,top+height-7),std::min(1.f,(morph-.98f)*50),
                        D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,RectF(62,62,298,298));
                }
            }
            bool bubble=glass&&look.style==Appearance::Liquid;
            rt->DrawRoundedRectangle(shape,color(bubble?ColorF(0xffffff):ink,contrast?1:bubble?.21f:.18f),1);
            return;
        }
        auto circle=Ellipse(Point2F(180,180),171.5f,171.5f);
        rt->FillEllipse(circle,color(base,glass?alpha:std::max(.86f,alpha)));
        if(finish&&glass)rt->DrawBitmap(finish.Get(),RectF(0,0,360,360));
        if(glass&&look.style==Appearance::Liquid&&!opaque){
            rt->DrawEllipse(circle,color(ColorF(0xffffff),.18f),.85f);
        }else rt->DrawEllipse(circle,color(ink,contrast?1:.16f),1);
    }
    void item(int i,int count,const wstring& key,const wstring& title,float v,float press=0,float spread=1){
        float angle=i*6.2831853f/count,r=(count<6?110:116)*spread;
        v=std::max(v,press);
        float x=180+r*sinf(angle),y=180-r*cosf(angle);
        if(v>0&&(look.highlight||contrast)){
            auto box=RoundedRect(RectF(x-43,y-33,x+43,y+33),18,18);
            if(contrast)rt->DrawRoundedRectangle(box,color(ink,v),2);
            else rt->FillRoundedRectangle(box,color(ink,v*(light?.065f:.095f)));
        }
        ColorF c(ink.r+(accent.r-ink.r)*v,ink.g+(accent.g-ink.g)*v,ink.b+(accent.b-ink.b)*v);
        if(v>0&&glint&&motion){
            // A reflection travels with the existing hover curve. No new clock or readback.
            auto spot=Point2F(180+170*sinf(angle),180-170*cosf(angle));
            glint->SetCenter(spot);
            rt->PushAxisAlignedClip(RectF(spot.x-63,spot.y-63,spot.x+63,spot.y+63),D2D1_ANTIALIAS_MODE_ALIASED);
            glint->SetOpacity(v*opacity);
            rt->DrawEllipse(Ellipse(Point2F(180,180),170.55f,170.55f),glint.Get(),1.55f);
            glint->SetOpacity(v*opacity*.19f);
            rt->DrawEllipse(Ellipse(Point2F(180,180),168.f,168.f),glint.Get(),4.f);
            rt->PopAxisAlignedClip();
        }
        symbol(outline(key),x,y-10,.92f*(1-.19f*press),c);
        ringLabel(i,title,x,y+15,c,key==L"SmartCapture"?104.f:90.f);
    }
    void center(const wstring& key,const wstring& title,float hover=0){
        if(key.empty()){
            float v=hover*hover*(3-2*hover);
            bool lens=!opaque&&look.style==Appearance::Liquid;
            if(lens&&v>0){
                auto button=Ellipse(Point2F(180,180-v),28+v,28+v);
                rt->FillEllipse(button,color(ink,.22f*v));
                rt->DrawEllipse(button,color(ink,.4f*v),1);
            }else if(v>0){
                float r=21+3*v;
                auto circle=Ellipse(Point2F(180,180-v),r,r);
                rt->FillEllipse(circle,color(ink,(light?.068f:.095f)*v));
                rt->DrawEllipse(circle,color(ink,(contrast?1.f:.105f)*v),1);
            }
            symbol(outline(L"Reveal"),179.5f,179.5f-v,1.08f+.09f*v,lens?ink:accent,.96f+.04f*v);
        }else{
            if(thumb&&key==L"Images"){
                auto dim=thumb->GetSize();float f=std::min(54/dim.width,40/dim.height);
                float w=dim.width*f/2,h=dim.height*f/2;
                rt->DrawBitmap(thumb.Get(),RectF(180-w,163-h,180+w,163+h),opacity);
            }else symbol(outline(key),180,168,1,accent);
            label(title,180,197,ink,112,.8f);
        }
        end();
    }
    BOOL present(HWND window,POINT pos,BYTE alpha=255){
        SIZE size={side,side};POINT zero={};BLENDFUNCTION blend={AC_SRC_OVER,0,alpha,AC_SRC_ALPHA};
        return UpdateLayeredWindow(window,nullptr,&pos,&size,dc,&zero,0,&blend,ULW_ALPHA);
    }
};
