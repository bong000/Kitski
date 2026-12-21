#pragma once
#include "Flow.hpp"
#include <dwrite.h>
#include <d2d1.h>
#include <wrl/client.h>
#include <cwctype>

// Flat, transient menus. The same command list feeds the native high-contrast fallback.
namespace OrynMenu {
using Microsoft::WRL::ComPtr;
struct Item{
    UINT id,state;
    bool separator;
    std::wstring name,hint;
    int y=0,height=0;
    bool enabled()const{return !separator&&id&&!(state&MFS_DISABLED);}
};
struct Popup{
    HWND h=nullptr;
    Appearance look=Appearance::read();
    bool light=Flow::light(look),glass=false,done=false;
    static constexpr UINT back=600;
    int selected=-1,pressed=-1,result=0,offset=0,total=0,width=0,height=0,pad=6,row=30,wheel=0;
    float scale=1;
    std::vector<Item> items;
    ComPtr<IDWriteFactory> dw;
    ComPtr<IDWriteTextFormat> normal,small;
    ComPtr<ID2D1Factory> factory;
    ComPtr<ID2D1StrokeStyle> rounded;
    enum Mark {Tick,Arrow,Download};
    ComPtr<ID2D1PathGeometry> marks[3];
    void mark(Mark type,float x,float y,ID2D1Brush* brush,float weight){
        using namespace D2D1;
        auto& path=marks[type];
        if(!path){
            ComPtr<ID2D1GeometrySink> sink;
            if(FAILED(factory->CreatePathGeometry(&path)))return;
            if(FAILED(path->Open(&sink))){path.Reset();return;}
            auto start=[&](float u,float v){sink->BeginFigure(Point2F(u,v),D2D1_FIGURE_BEGIN_HOLLOW);};
            auto line=[&](float u,float v){sink->AddLine(Point2F(u,v));};
            auto bend=[&](float a,float b,float u,float v){sink->AddQuadraticBezier(QuadraticBezierSegment(Point2F(a,b),Point2F(u,v)));};
            auto end=[&]{sink->EndFigure(D2D1_FIGURE_END_OPEN);};
            if(type==Tick){start(-5,-1);line(-2,2);bend(-1,3,0,2);line(5,-4);}
            else if(type==Arrow){start(-2,-4);line(1,-1);bend(2,0,1,1);line(-2,4);}
            else{
                start(0,-6);line(0,2);end();
                start(-4,-1);line(-1,2);bend(0,3,1,2);line(4,-1);end();
                start(-6,3);line(-6,4);bend(-6,6,-4,6);line(4,6);bend(6,6,6,4);line(6,3);
            }
            end();
            if(FAILED(sink->Close())){path.Reset();return;}
        }
        rt->SetTransform(Matrix3x2F::Scale(scale,scale)*Matrix3x2F::Translation(x,y));
        rt->DrawGeometry(path.Get(),brush,weight,rounded.Get());
        rt->SetTransform(Matrix3x2F::Identity());
    }
    ComPtr<ID2D1DCRenderTarget> rt;
    ComPtr<ID2D1SolidColorBrush> brush;
    HDC dc=nullptr;
    HBITMAP bitmap=nullptr,old=nullptr;
    void* bits=nullptr;
    ~Popup(){
        if(h)DestroyWindow(h);
        rt.Reset();
        if(old)SelectObject(dc,old);
        if(bitmap)DeleteObject(bitmap);
        if(dc)DeleteDC(dc);
    }
    int px(float v)const{return int(v*scale+.5f);}
    int measure(const std::wstring& s,IDWriteTextFormat* font){
        if(s.empty())return 0;
        ComPtr<IDWriteTextLayout> layout;DWRITE_TEXT_METRICS m{};
        if(SUCCEEDED(dw->CreateTextLayout(s.data(),UINT(s.size()),font,2048,100,&layout)))layout->GetMetrics(&m);
        return int(ceilf(m.width));
    }
    bool init(HMENU menu,int maxW,int maxH){
        if(FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)dw.GetAddressOf())))return false;
        auto font=[&](ComPtr<IDWriteTextFormat>& f,float size){
            if(FAILED(dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,size*scale,L"en-us",&f)))return false;
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            return true;
        };
        if(!font(normal,13.5f)||!font(small,12.f))return false;
        int n=GetMenuItemCount(menu),wide=0,lines=0;
        pad=px(6);
        for(int i=0;i<n;i++){
            WCHAR buf[512]{};MENUITEMINFOW info{sizeof info};
            info.fMask=MIIM_STRING|MIIM_STATE|MIIM_ID|MIIM_FTYPE;
            info.dwTypeData=buf;info.cch=511;
            if(!GetMenuItemInfoW(menu,i,TRUE,&info))return false;
            Item a{info.wID,info.fState,bool(info.fType&MFT_SEPARATOR),buf,{}};
            auto tab=a.name.find(L'\t');
            if(tab!=std::wstring::npos){a.hint=a.name.substr(tab+1);a.name.resize(tab);}
            if(!a.separator)lines++;
            wide=std::max(wide,measure(a.name,normal.Get())+(a.hint.empty()?0:px(24)+(a.hint==L"Download"?px(26):measure(a.hint,small.Get()))));
            items.push_back(std::move(a));
        }
        if(!lines)return false;
        row=std::clamp((maxH-2*pad-(n-lines)*px(9))/lines,px(26),px(n>15?29:32));
        width=std::min(maxW,std::max(px(174),wide+px(51)));
        for(auto& a:items){a.y=total;a.height=a.separator?px(9):row;total+=a.height;}
        height=std::min(maxH,total+2*pad);
        if(FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf())))return false;
        auto style=D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);
        factory->CreateStrokeStyle(style,nullptr,0,&rounded);
        auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        if(FAILED(factory->CreateDCRenderTarget(&props,&rt)))return false;
        BITMAPINFO bi{};bi.bmiHeader={sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB};
        dc=CreateCompatibleDC(nullptr);if(!dc)return false;
        bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);if(!bitmap)return false;
        old=(HBITMAP)SelectObject(dc,bitmap);
        RECT all{0,0,width,height};
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        return SUCCEEDED(rt->BindDC(dc,&all))&&SUCCEEDED(rt->CreateSolidColorBrush(D2D1::ColorF(0xffffff),&brush));
    }
    int limit()const{return std::max(0,total+2*pad-height);}
    bool draw(){
        using namespace D2D1;
        unsigned ink=light?0x151b24:0xf6f7fa,muted=light?0x505967:0xb3bac7;
        unsigned bg=look.surfaceRGB(light);
        unsigned accent=look.accent(light);
        auto color=[&](unsigned rgb,float alpha=1.f){brush->SetColor(ColorF(rgb,alpha));return brush.Get();};
        auto label=[&](const std::wstring& s,IDWriteTextFormat* f,float x,float y,float right,unsigned c,float alpha){
            rt->DrawText(s.data(),UINT(s.size()),f,D2D1::RectF(x,y,right,y+row),color(c,alpha),D2D1_DRAW_TEXT_OPTIONS_CLIP);
        };
        rt->BeginDraw();
        rt->Clear(ColorF(bg,look.surfaceAlpha(light,glass)));
        rt->PushAxisAlignedClip(D2D1::RectF(0,pad,width,height-pad),D2D1_ANTIALIAS_MODE_ALIASED);
        small->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
        for(int i=0;i<int(items.size());++i){
            auto& a=items[i];float y=float(pad+a.y-offset),cy=y+a.height*.5f;
            if(y>=height-pad||y+a.height<=pad)continue;
            if(a.separator){
                rt->FillRectangle(D2D1::RectF(px(14),int(cy),width-px(14),int(cy)+1),color(ink,.13f));continue;
            }
            bool over=i==selected,checked=a.state&MFS_CHECKED;
            if(over&&look.highlight)rt->FillRoundedRectangle(RoundedRect(D2D1::RectF(pad,y+1,width-pad,y+row-1),px(5),px(5)),color(accent,pressed==i?.22f:.13f));
            if(checked)mark(Tick,px(20),cy,color(accent),1.7f);
            float right=float(width-px(17));
            label(a.name,normal.Get(),px(34),y,right,over?accent:ink,a.enabled()?1.f:.5f);
            if(a.hint==L"Download"){
                mark(Download,right-px(7),cy,color(over?accent:muted),1.35f);
            }else if(a.hint==L"\u203a"){
                mark(Arrow,right-4*scale,cy,color(over?accent:muted),1.4f);
            }else if(!a.hint.empty())label(a.hint,small.Get(),px(34),y,right,over?accent:muted,.95f);
        }
        rt->PopAxisAlignedClip();
        if(limit()){
            float space=float(height-2*pad),length=space*space/total,top=pad+(space-length)*offset/limit();
            rt->FillRoundedRectangle(RoundedRect(D2D1::RectF(width-px(5),top,width-px(3),top+length),scale,scale),color(ink,.38f));
        }
        return SUCCEEDED(rt->EndDraw());
    }
    int hit(int x,int y)const{
        if(x<0||x>=width||y<pad||y>=height-pad)return -1;
        y+=offset-pad;
        for(int i=0;i<int(items.size());i++){
            auto& a=items[i];if(a.enabled()&&y>=a.y&&y<a.y+a.height)return i;
        }
        return -1;
    }
    void move(int direction,wchar_t initial=0){
        int n=int(items.size()),i=selected<0?(direction>0?n-1:0):selected;
        for(int j=0;j<n;j++){
            i=(i+n+direction)%n;auto& a=items[i];
            if(!a.enabled()||(initial&&(a.name.empty()||towlower(a.name[0])!=towlower(initial))))continue;
            selected=i;
            offset=std::clamp(offset,std::max(0,a.y+a.height-height+2*pad),a.y);
            if(h)InvalidateRect(h,nullptr,FALSE);break;
        }
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
        Popup* p=(Popup*)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
        if(msg==WM_NCCREATE){
            p=(Popup*)((CREATESTRUCTW*)l)->lpCreateParams;
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)p);
        }
        if(!p)return DefWindowProcW(hwnd,msg,w,l);
        switch(msg){
        case WM_NCDESTROY:p->done=true;p->h=nullptr;break;
        case WM_CLOSE:case WM_CANCELMODE:case WM_CAPTURECHANGED:p->done=true;PostMessageW(hwnd,WM_NULL,0,0);return 0;
        case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE){p->done=true;PostMessageW(hwnd,WM_NULL,0,0);}return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps;HDC dest=BeginPaint(hwnd,&ps);
            if(p->rt&&p->draw())BitBlt(dest,0,0,p->width,p->height,p->dc,0,0,SRCCOPY);
            EndPaint(hwnd,&ps);return 0;}
        case WM_KEYDOWN:
            if(w==VK_ESCAPE||w==VK_TAB||w==VK_LEFT){
                if(w!=VK_TAB&&!p->items.empty()&&p->items.front().id==back)p->result=back;
                if(w!=VK_LEFT||p->result)p->done=true;
                return 0;
            }
            if(w==VK_RIGHT&&p->selected>=0&&p->items[p->selected].hint==L"\u203a"){
                p->result=p->items[p->selected].id;p->done=true;return 0;
            }
            if(w==VK_PRIOR||w==VK_NEXT){
                for(int i=0;i<(p->height-2*p->pad)/p->row;i++){
                    int next=p->selected+(w==VK_PRIOR?-1:1);
                    if(next<0||next>=int(p->items.size()))break;
                    p->move(w==VK_PRIOR?-1:1);
                }
            }
            if(w==VK_HOME||w==VK_END)p->selected=-1;
            if(w==VK_DOWN||w==VK_HOME)p->move(1);
            if(w==VK_UP||w==VK_END)p->move(-1);
            if((w==VK_RETURN||w==VK_SPACE)&&p->selected>=0){
                p->result=p->items[p->selected].id;p->done=true;
            }
            return 0;
        case WM_CHAR:if(w>32)p->move(1,wchar_t(w));return 0;
        case WM_SYSKEYDOWN:p->done=true;return 0;
        case WM_MOUSEWHEEL:
            p->wheel+=GET_WHEEL_DELTA_WPARAM(w);
            {
                int next=std::clamp(p->offset-p->wheel/120*3*p->row,0,p->limit());p->wheel%=120;
                if(p->offset!=next){
                    p->offset=next;
                    POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(hwnd,&pt);
                    p->selected=p->hit(pt.x,pt.y);InvalidateRect(hwnd,nullptr,FALSE);
                }
                return 0;
            }
        case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:case WM_LBUTTONUP:case WM_RBUTTONUP:{
            int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l),i=p->hit(x,y);
            if(msg==WM_MOUSEMOVE&&p->selected==i)return 0;
            p->selected=i;
            if(msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN){
                if(x<0||y<0||x>=p->width||y>=p->height)p->done=true;
                p->pressed=i;
            }
            if(msg==WM_LBUTTONUP||msg==WM_RBUTTONUP){
                if(i>=0&&p->pressed==i){p->result=p->items[i].id;p->done=true;}
                p->pressed=-1;
            }
            InvalidateRect(hwnd,nullptr,FALSE);return 0;}
        }
        return DefWindowProcW(hwnd,msg,w,l);
    }
};
static int show(HMENU menu,HWND owner,POINT pt,int anchorHeight=0,int initial=0){
    auto native=[&]{return int(TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,owner,nullptr));};
    HIGHCONTRASTW hc{sizeof hc};SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof hc,&hc,0);
    BOOL reader=FALSE;SystemParametersInfoW(SPI_GETSCREENREADER,0,&reader,0);
    if(reader||(hc.dwFlags&HCF_HIGHCONTRASTON))return native();
    Popup p;
    MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi);
    auto a=mi.rcWork;
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"Oryn.Menu";
    wc.lpfnWndProc=Popup::proc;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);RegisterClassW(&wc);
    p.h=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"Kitski",WS_POPUP,pt.x,pt.y,1,1,owner,nullptr,wc.hInstance,&p);
    if(!p.h)return native();
    p.scale=GetDpiForWindow(p.h)/96.f;
    int margin=p.px(5);
    if(!p.init(menu,a.right-a.left-margin*2,a.bottom-a.top-margin*2))return native();
    if(initial)for(int i=0;i<int(p.items.size());++i)if(p.items[i].id==UINT(initial))p.selected=i;
    int x=pt.x,y=pt.y;
    if(!anchorHeight&&x+p.width>a.right-margin)x-=p.width;
    if(y+p.height>a.bottom-margin)y-=p.height+anchorHeight;
    x=std::clamp<int>(x,a.left+margin,a.right-p.width-margin);
    y=std::clamp<int>(y,a.top+margin,a.bottom-p.height-margin);
    SetWindowPos(p.h,HWND_TOPMOST,x,y,p.width,p.height,SWP_NOACTIVATE);
    p.glass=Flow::material(p.h,p.look);
    ShowWindow(p.h,SW_SHOW);SetForegroundWindow(p.h);SetCapture(p.h);
    UpdateWindow(p.h);
    MSG msg{};
    while(!p.done){
        int status=GetMessageW(&msg,nullptr,0,0);
        if(status<=0){if(!status)PostQuitMessage(int(msg.wParam));break;}
        if(p.done){if(msg.hwnd!=p.h){TranslateMessage(&msg);DispatchMessageW(&msg);}break;}
        if(msg.message==WM_HOTKEY||(msg.hwnd!=p.h&&msg.message==WM_CLOSE)){
            PostMessageW(msg.hwnd,msg.message,msg.wParam,msg.lParam);break;
        }
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    if(p.h&&GetCapture()==p.h)ReleaseCapture();
    return p.result;
}
static bool onTop(HWND h){return (GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_TOPMOST)!=0;}
static void setOnTop(HWND h,bool enabled){
    SetWindowPos(h,enabled?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
}
static void pinMenu(HWND owner){
    auto menu=CreatePopupMenu();if(!menu)return;
    bool pinned=onTop(owner);
    AppendMenuW(menu,MF_STRING|(pinned?MF_CHECKED:0),1,L"Always on top");
    POINT pt{};GetCursorPos(&pt);
    SetPropW(owner,L"Oryn.PinMenu",(HANDLE)1);
    int choice=show(menu,owner,pt);
    DestroyMenu(menu);
    if(IsWindow(owner)){
        RemovePropW(owner,L"Oryn.PinMenu");
        if(choice==1)setOnTop(owner,!pinned);
    }
}
}

