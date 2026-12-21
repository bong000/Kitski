#pragma once
#include <dwrite.h>
#include <d2d1.h>

// Store glyph coverage in alpha. Each UI thread reuses a small scratch surface.
class Typography {
    ComPtr<IDWriteFactory> dw;
    ComPtr<ID2D1Factory> d2;
    ComPtr<ID2D1DCRenderTarget> rt;
    ComPtr<ID2D1SolidColorBrush> brush;
    map<int,ComPtr<IDWriteTextFormat>> formats;
    HDC dc=nullptr;
    HBITMAP bmp=nullptr,old=nullptr;
    BYTE* bits=nullptr;
    int width=0,height=0,capacityW=0,capacityH=0;
    bool prepare(int w,int h){
        if(!rt){
            if(!d2&&FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,d2.GetAddressOf())))return false;
            auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
            if(FAILED(d2->CreateDCRenderTarget(&props,&rt)))return false;
            rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            if(FAILED(rt->CreateSolidColorBrush(D2D1::ColorF(0xffffff),&brush))){rt.Reset();return false;}
        }
        if(!dc)dc=CreateCompatibleDC(nullptr);
        if(!dc)return false;
        if(w>capacityW||h>capacityH){
            int cx=max(w,capacityW),cy=max(h,capacityH);
            BITMAPINFO bi{};bi.bmiHeader={sizeof(BITMAPINFOHEADER),cx,-cy,1,32,BI_RGB};
            void* data=nullptr;
            auto next=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&data,nullptr,0);
            if(!next)return false;
            auto previous=(HBITMAP)SelectObject(dc,next);
            if(!previous){DeleteObject(next);return false;}
            if(!old)old=previous;else DeleteObject(bmp);
            bmp=next;bits=(BYTE*)data;capacityW=cx;capacityH=cy;width=height=0;
        }
        if(width!=w||height!=h){
            width=w;height=h;
            RECT box{0,0,w,h};
            if(FAILED(rt->BindDC(dc,&box))){width=height=0;return false;}
        }
        return true;
    }
public:
    ~Typography(){
        brush.Reset();rt.Reset();
        if(dc){if(old)SelectObject(dc,old);if(bmp)DeleteObject(bmp);DeleteDC(dc);}
    }
    static bool rightToLeft(const Str& s){
        // The first strong character sets the paragraph direction. DirectWrite orders the runs.
        WORD types[64];
        for(size_t offset=0;offset<s.size();offset+=64){
            int n=int(min<size_t>(64,s.size()-offset));
            if(!GetStringTypeW(CT_CTYPE2,s.data()+offset,n,types))break;
            for(int i=0;i<n;++i){
                if(types[i]==C2_RIGHTTOLEFT)return true;
                if(types[i]==C2_LEFTTORIGHT)return false;
            }
        }
        return false;
    }
    ComPtr<IDWriteTextLayout> layout(const Str& s,float size,int w,int h,bool bold=false,bool center=false,bool wrap=false,bool rtl=false){
        if(s.empty()||w<=0||h<=0)return {};
        if(!dw&&FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)dw.GetAddressOf())))return {};
        int key=int(size*16+.5f)*16+bold+2*center+4*wrap+8*rtl;
        if(formats.size()>=40&&!formats.count(key))formats.erase(formats.begin());
        auto& f=formats[key];
        if(!f){
            if(FAILED(dw->CreateTextFormat(L"Segoe UI",nullptr,bold?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,rtl?L"ar-SA":L"en-US",&f)))return {};
            if(rtl)f->SetReadingDirection(DWRITE_READING_DIRECTION_RIGHT_TO_LEFT);
            if(center)f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            if(!wrap){
                f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
                ComPtr<IDWriteInlineObject> dots;
                DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
                if(SUCCEEDED(dw->CreateEllipsisTrimmingSign(f.Get(),&dots)))f->SetTrimming(&trim,dots.Get());
            }
        }
        ComPtr<IDWriteTextLayout> result;
        if(FAILED(dw->CreateTextLayout(s.data(),UINT32(s.size()),f.Get(),float(w),float(h),&result)))return {};
        return result;
    }
    int widthOf(const Str& s,float size,bool bold=false){
        auto line=layout(s,size,100000,1000,bold);
        DWRITE_TEXT_METRICS m{};
        return line&&SUCCEEDED(line->GetMetrics(&m))?int(ceil(m.widthIncludingTrailingWhitespace)):0;
    }
    bool draw(Graphics& g,IDWriteTextLayout* line,Rect box,Color c,int scroll=0){
        if(!line)return false;
        Rect visible;g.GetVisibleClipBounds(&visible);
        visible.Intersect(box);
        if(visible.Width<=0||visible.Height<=0)return true;
        // Short tiles cap allocations even for long, scrollable documents.
        Matrix transform;g.GetTransform(&transform);REAL matrix[6];transform.GetElements(matrix);
        const float scale=clamp(fabsf(matrix[0]),1.f,5.f);
        const int w=min(int(1024/scale),(visible.Width+63)&~63),h=min(int(192/scale),(visible.Height+15)&~15);
        const int tw=int(ceil(w*scale)),th=int(ceil(h*scale));
        // Keep adjacent short labels on the same DC binding even when their
        // text lengths differ. DrawImage still copies only the glyph area.
        const bool label=tw<=int(320*scale)&&th<=int(32*scale);
        if(!prepare(label?int(ceil(320*scale)):tw,label?int(ceil(32*scale)):th))return false;
        brush->SetColor(D2D1::ColorF(c.GetR()/255.f,c.GetG()/255.f,c.GetB()/255.f,c.GetA()/255.f));
        auto save=g.Save();
        g.SetInterpolationMode(InterpolationModeNearestNeighbor);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        for(int y=visible.Y;y<visible.GetBottom();y+=h)for(int x=visible.X;x<visible.GetRight();x+=w){
            rt->BeginDraw();rt->SetTransform(D2D1::Matrix3x2F::Scale(scale,scale));rt->Clear(D2D1::ColorF(0,0.f));
            rt->DrawTextLayout(D2D1::Point2F(float(box.X-x),float(box.Y-y-scroll)),line,brush.Get());
            if(FAILED(rt->EndDraw())){
                g.Restore(save);brush.Reset();rt.Reset();width=height=0;return false;
            }
            GdiFlush();
            Bitmap tile(width,height,capacityW*4,PixelFormat32bppPARGB,bits);
            Rect target(x,y,min(w,visible.GetRight()-x),min(h,visible.GetBottom()-y));
            g.DrawImage(&tile,target,0,0,int(round(target.Width*scale)),int(round(target.Height*scale)),UnitPixel);
        }
        g.Restore(save);return true;
    }
};
static thread_local Typography* typography=nullptr;
struct ToolTypography {
    Typography renderer;
    ToolTypography(){typography=&renderer;}
    ~ToolTypography(){typography=nullptr;}
};
