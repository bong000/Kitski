#pragma once
// Reuse one popup on the UI thread. No polling while the pointer rests.
namespace ShortcutTip {
static HWND owner=nullptr,tip=nullptr;
static constexpr UINT_PTR timer=0x4f52;
static int target;
static std::wstring label;
static HFONT font=nullptr;
static COLORREF surface,ink;
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_NCHITTEST)return HTTRANSPARENT;
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_PAINT){
        PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);
        SetDCBrushColor(dc,surface);FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
        auto old=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,ink);
        DrawTextW(dc,label.c_str(),-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
        SelectObject(dc,old);EndPaint(h,&ps);return 0;
    }
    if(m==WM_NCDESTROY){
        tip=nullptr;
        if(font){DeleteObject(font);font=nullptr;}
    }
    return DefWindowProcW(h,m,w,l);
}
static void clear(){
    if(owner)KillTimer(owner,timer);
    owner=nullptr;
    if(tip&&IsWindowVisible(tip))ShowWindow(tip,SW_HIDE);
}
static void event(HWND h,UINT m){
    if(owner==h&&(m==WM_MOUSELEAVE||m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN||m==WM_NCMOUSEMOVE||
        m==WM_MOUSEWHEEL||m==WM_KEYDOWN||m==WM_SYSKEYDOWN||m==WM_SHOWWINDOW||
        m==WM_NCDESTROY||m==WM_CANCELMODE||m==WM_ENTERSIZEMOVE||m==WM_CLOSE))clear();
}
static void CALLBACK show(HWND h,UINT,UINT_PTR,DWORD){
    if(h!=owner||(tip&&IsWindowVisible(tip)))return;
    KillTimer(h,timer);
    POINT pt;GetCursorPos(&pt);
    if(!IsWindowVisible(h)||GetCapture()||WindowFromPoint(pt)!=h){clear();return;}
    static const ATOM cls=[]{
        WNDCLASSW c{};c.hInstance=GetModuleHandle(nullptr);c.lpfnWndProc=proc;
        c.lpszClassName=L"Oryn.ShortcutHint";return RegisterClassW(&c);
    }();
    if(!cls){clear();return;}
    const auto look=Appearance::read();bool light=Flow::light(look);
    auto rgb=look.surfaceRGB(light);surface=RGB(rgb>>16,rgb>>8,rgb);ink=light?RGB(22,23,27):RGB(247,248,250);
    int dpi=GetDpiForWindow(h);
    auto px=[&](int n){return MulDiv(n,dpi,96);};
    if(tip&&GetWindow(tip,GW_OWNER)!=h)DestroyWindow(tip);
    static int fontDpi;
    if(!font||dpi!=fontDpi){
        if(font)DeleteObject(font);
        font=CreateFontW(-px(13),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        fontDpi=dpi;
    }
    HDC dc=GetDC(h);auto old=SelectObject(dc,font);SIZE size{};
    GetTextExtentPoint32W(dc,label.c_str(),int(label.size()),&size);SelectObject(dc,old);ReleaseDC(h,dc);
    MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi);
    auto r=mi.rcWork;int width=std::min(px(350),int(size.cx)+px(20)),height=px(28);
    int x=std::max(int(r.left),std::min(int(pt.x)-width/2,int(r.right)-width));
    int y=pt.y+px(22);if(y+height>r.bottom)y=pt.y-height-px(10);
    static int lastWidth,lastHeight;
    if(!tip){
        tip=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT,
            MAKEINTATOM(cls),L"",WS_POPUP,x,y,width,height,h,nullptr,GetModuleHandle(nullptr),nullptr);
        if(!tip){DeleteObject(font);font=nullptr;clear();return;}
        SetWindowDisplayAffinity(tip,0x11);lastWidth=0;
    }
    if(lastWidth!=width||lastHeight!=height){
        auto region=CreateRoundRectRgn(0,0,width+1,height+1,px(10),px(10));
        if(!SetWindowRgn(tip,region,FALSE))DeleteObject(region);
        lastWidth=width;lastHeight=height;
    }
    SetWindowPos(tip,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    InvalidateRect(tip,nullptr,FALSE);
}
template<class F> static void hover(HWND h,int id,F makeLabel){
    if(owner==h&&id==target)return;
    if(owner)clear();
    if(id<0||GetCapture())return;
    label=makeLabel();if(label.empty())return;
    owner=h;target=id;
    TRACKMOUSEEVENT track{sizeof track,TME_LEAVE,h,0};TrackMouseEvent(&track);
    if(!SetTimer(h,timer,420,show))clear();
}
}
