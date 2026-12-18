#pragma once
#include <string>
#include <algorithm>
#include <dwmapi.h>
#include "Flow.hpp"
// One transient, non-activating notice per UI thread. It owns no resources between messages.
namespace Notice {
struct Card {
    HWND h=nullptr;
    HFONT font=nullptr;
    std::wstring value;
    int dpi=96,width=0,height=0,scroll=0,overflow=0;
    bool hover=false,light=false,glass=false;
    Appearance look;
    void theme(){
        look=Appearance::read();light=Flow::light(look);glass=Flow::material(h,look);
    }
    static COLORREF rgb(unsigned c){return RGB(c>>16,(c>>8)&255,c&255);}
    int px(int n)const{return MulDiv(n,dpi,96);}
    static constexpr UINT flags=DT_NOPREFIX|DT_WORDBREAK|DT_EDITCONTROL;
    void draw(HDC screen){
        // GDI text clears alpha. Restore coverage on a small premultiplied
        // surface before passing the notice to the compositor.
        BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB};
        DWORD* pixels=nullptr;
        auto buffer=CreateCompatibleDC(screen);
        HBITMAP bitmap=buffer?CreateDIBSection(screen,&info,DIB_RGB_COLORS,(void**)&pixels,nullptr,0):nullptr;
        auto dc=bitmap?buffer:screen;
        auto prior=bitmap?SelectObject(dc,bitmap):nullptr;
        auto background=look.surfaceRGB(light);
        auto fg=light?RGB(22,23,27):RGB(245,246,250);
        RECT box{0,0,width,height};
        SetDCBrushColor(dc,rgb(background));FillRect(dc,&box,(HBRUSH)GetStockObject(DC_BRUSH));
        int size=px(20),y=(height-size)/2;
        auto icon=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,size,size,LR_SHARED);
        if(icon)DrawIconEx(dc,px(15),y,icon,size,size,0,nullptr,DI_NORMAL);
        auto old=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,fg);
        int state=SaveDC(dc);
        IntersectClipRect(dc,px(46),px(9),width-px(40),height-px(9));
        RECT body{px(46),0,width-px(40),0};
        DrawTextW(dc,value.c_str(),-1,&body,flags|DT_CALCRECT);
        body.right=width-px(40);OffsetRect(&body,0,std::max(px(9),(height-int(body.bottom))/2)-scroll);
        DrawTextW(dc,value.c_str(),-1,&body,flags);
        RestoreDC(dc,state);
        SetTextColor(dc,hover?rgb(look.accent(light)):light?RGB(65,72,84):RGB(173,177,187));
        RECT x{width-px(36),0,width-px(8),height};
        DrawTextW(dc,L"\u00d7",1,&x,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        SelectObject(dc,old);
        if(bitmap){
            GdiFlush();
            DWORD a=DWORD(look.surfaceAlpha(light,glass)*255+.5f);
            DWORD fill=(a<<24)|((a*(background>>16)/255)<<16)|((a*((background>>8)&255)/255)<<8)|(a*(background&255)/255);
            for(int i=0;i<height*width;i++)
                pixels[i]=(pixels[i]&0xffffff)==background?fill:pixels[i]|0xff000000;
            BitBlt(screen,0,0,width,height,dc,0,0,SRCCOPY);
            SelectObject(dc,prior);DeleteObject(bitmap);
        }
        if(buffer)DeleteDC(buffer);
    }
    void expire(){SetTimer(h,1,std::clamp<int>(3000+int(value.size())*48,4000,16000),nullptr);}
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
        auto a=(Card*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(!a)return DefWindowProcW(h,m,w,l);
        switch(m){
        case WM_SETTINGCHANGE:case WM_THEMECHANGED:case Protocol::RefreshTheme:a->theme();InvalidateRect(h,nullptr,FALSE);return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);a->draw(dc);EndPaint(h,&ps);return 0;}
        case WM_PRINTCLIENT:a->draw((HDC)w);return 0;
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_MOUSEMOVE:
            if(!a->hover){
                a->hover=true;KillTimer(h,1);TRACKMOUSEEVENT e{sizeof e,TME_LEAVE,h,0};TrackMouseEvent(&e);
                InvalidateRect(h,nullptr,FALSE);
            }return 0;
        case WM_MOUSELEAVE:a->hover=false;a->expire();InvalidateRect(h,nullptr,FALSE);return 0;
        case WM_MOUSEWHEEL:
            a->scroll=std::clamp(a->scroll+(GET_WHEEL_DELTA_WPARAM(w)>0?-1:1)*a->px(40),0,a->overflow);
            InvalidateRect(h,nullptr,FALSE);return 0;
        case WM_LBUTTONUP:case WM_TIMER:DestroyWindow(h);return 0;
        case WM_NCDESTROY:
            SetWindowLongPtrW(h,GWLP_USERDATA,0);
            DeleteObject(a->font);a->font=nullptr;a->h=nullptr;a->value.clear();break;
        }
        return DefWindowProcW(h,m,w,l);
    }
    void show(const std::wstring& s){
        if(s.empty())return;
        if(h)DestroyWindow(h);
        WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"Oryn.Notice";
        wc.lpfnWndProc=proc;wc.hCursor=LoadCursor(nullptr,IDC_HAND);RegisterClassW(&wc);
        POINT pt{};GetCursorPos(&pt);MONITORINFO mi{sizeof mi};
        GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi);auto r=mi.rcWork;
        value=s;hover=false;scroll=0;
        h=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,wc.lpszClassName,s.c_str(),WS_POPUP,
            pt.x,pt.y,1,1,nullptr,nullptr,wc.hInstance,nullptr);
        if(!h)return;
        dpi=GetDpiForWindow(h);SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)this);
        font=CreateFontW(-px(14),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        auto dc=GetDC(h);auto old=SelectObject(dc,font);
        RECT measured{0,0,0,0};DrawTextW(dc,s.c_str(),-1,&measured,DT_NOPREFIX|DT_CALCRECT);
        width=std::min<int>(std::clamp<int>(measured.right+px(90),px(206),px(410)),r.right-r.left-px(20));
        measured={0,0,width-px(86),0};DrawTextW(dc,s.c_str(),-1,&measured,flags|DT_CALCRECT);
        SelectObject(dc,old);ReleaseDC(h,dc);
        height=std::clamp<int>(measured.bottom+px(26),px(50),px(240));
        overflow=std::max(0,int(measured.bottom)+px(18)-height);
        theme();
        SetWindowDisplayAffinity(h,0x11);
        SetWindowPos(h,HWND_TOPMOST,(r.left+r.right-width)/2,r.bottom-height-px(32),width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
        expire();
    }
};
static thread_local Card card;
static void show(const std::wstring& s){card.show(s);}
static void drain(){
    MSG m{};
    while(card.h&&GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
    if(card.h)DestroyWindow(card.h);
}
}

