// Minimal Windows.UI.Composition ABI projection for the interfaces absent from
// MinGW's headers. Indices include IUnknown and IInspectable (WinMetadata).
#pragma once
#include <roapi.h>
#include <winstring.h>
#include <dwmapi.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
class Backdrop {
    struct Options { DWORD size,thread,apartment; };
    using Object=ComPtr<IUnknown>;
    inline static HMODULE dll=nullptr;
    inline static Object queue; // One dispatcher queue per UI thread, separate targets.
    Object compositor,target,visual,shape;
    HWND win=nullptr;
    int pixels=0;
    static void check(HRESULT hr){ if(FAILED(hr))throw hr; }
    static Object query(const Object& source,LPCWSTR guid){
        GUID id;check(CLSIDFromString(guid,&id));
        Object result;check(source->QueryInterface(id,(void**)result.GetAddressOf()));
        return result;
    }
    template<class... A> static void invoke(const Object& o,int slot,A... args){
        using Fn=HRESULT (STDMETHODCALLTYPE *)(IUnknown*,A...);
        auto table=*reinterpret_cast<void***>(o.Get());
        check(reinterpret_cast<Fn>(table[slot])(o.Get(),args...));
    }
public:
    HRESULT status=E_FAIL;
    bool attempted=false;
    void release(){
        shape.Reset();visual.Reset();target.Reset();compositor.Reset();
        if(win)DestroyWindow(win);
        win=nullptr;
    }
    static void shutdown(){
        queue.Reset();if(dll)FreeLibrary(dll);dll=nullptr;
    }
    void init(){
        if(attempted)return;
        attempted=true;
        try {
            if(!dll)dll=LoadLibraryExW(L"CoreMessaging.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
            if(!dll)return;
            auto create=(HRESULT(WINAPI*)(Options,IUnknown**))GetProcAddress(dll,"CreateDispatcherQueueController");
            if(!create)return;
            if(!queue)check(create({sizeof(Options),2,2},queue.GetAddressOf()));
            win=CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST|WS_EX_TRANSPARENT,
                L"Oryn.Glass",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandle(NULL),nullptr);
            if(!win)return;
            BOOL enable=TRUE;
            check(DwmSetWindowAttribute(win,17,&enable,sizeof enable));
            constexpr wchar_t cls[]=L"Windows.UI.Composition.Compositor";
            HSTRING name;HSTRING_HEADER header;
            check(WindowsCreateStringReference(cls,_countof(cls)-1,&header,&name));
            ComPtr<IInspectable> comp;
            check(RoActivateInstance(name,&comp));
            compositor=comp;
            Object desktop, sprite, clip, brush;
            invoke(query(compositor,L"{29e691fa-4567-4dca-b319-d0f207eb6807}"),3,win,TRUE,desktop.GetAddressOf());
            target=query(desktop,L"{a1bea8ba-d726-4663-8129-6b5e7927ffa6}");
            invoke(query(compositor,L"{b403ca50-7f8c-4e83-985f-cc45060036d8}"),22,sprite.GetAddressOf());
            visual=query(sprite,L"{117e202d-a859-4c89-873b-c2aa566788e3}");
            invoke(query(compositor,L"{48ea31ad-7fcd-4076-a79c-90cc4b852c9b}"),20,shape.GetAddressOf());
            // ICompositor5::CreateRoundedRectangleGeometry. A circle is the
            // maximum-radius case, so Search never needs a second blur window.
            shape=query(shape,L"{8770c822-1d50-4b8b-b013-7c9a0e46935f}");
            auto geometry=query(shape,L"{e985217c-6a17-4207-abd8-5fd3dd612a9d}");
            invoke(query(compositor,L"{7a38b2bd-cec8-4eeb-830f-d8d07aedebc3}"),7,geometry.Get(),clip.GetAddressOf());
            invoke(visual,15,query(clip,L"{1ccd2a52-cfc7-4ace-9983-146bb8eb6a3c}").Get());
            invoke(query(compositor,L"{c9dd8ef0-6eb1-4e3c-a658-675d9c64d4ab}"),6,brush.GetAddressOf());
            invoke(query(sprite,L"{08e05581-1ad1-4f97-9757-402d76e4233b}"),7,query(brush,L"{ab0d7608-30c0-40e9-b568-b60a6bd1fb46}").Get());
            invoke(target,7,visual.Get());
            status=S_OK;
        }catch(HRESULT hr){status=hr;}
    }
    void fade(float alpha){
        if(FAILED(status))return;
        try{invoke(visual,23,alpha);}catch(HRESULT hr){status=hr;hide();}
    }
    void reveal(float scale,float alpha,float mix=0,float height=343){
        if(FAILED(status))return;
        try {
            float unit=pixels*scale/343.f, inset=pixels*(1-scale)*.5f;
            float radius=((1-mix)*height*.5f+16*mix)*unit;
            invoke(shape,7,D2D1::Point2F(radius,radius));
            invoke(shape,9,D2D1::Point2F(inset,inset+5.5f*mix*unit));
            invoke(shape,11,D2D1::Point2F(343*unit,height*unit));
            invoke(visual,23,alpha);
        }catch(HRESULT hr){status=hr;hide();}
    }
    void hide(){if(win)ShowWindow(win,SW_HIDE);}
    bool showPair(HWND front,int x,int y,int inset){
        if(!win||FAILED(status))return false;
        constexpr UINT flags=SWP_SHOWWINDOW|SWP_NOACTIVATE;
        auto pair=BeginDeferWindowPos(2);
        if(pair)pair=DeferWindowPos(pair,front,HWND_TOPMOST,x,y,0,0,flags|SWP_NOSIZE);
        if(pair)pair=DeferWindowPos(pair,win,front,x+inset,y+inset,pixels,pixels,flags);
        return pair&&EndDeferWindowPos(pair);
    }
    bool resize(int size){
        if(FAILED(status))return false;
        if(size==pixels)return true;
        try {
            invoke(visual,36,D2D1::Point2F(float(size),float(size)));
            pixels=size;
            reveal(1,1);
            return SUCCEEDED(status);
        }catch(HRESULT hr){status=hr;return false;}
    }
    void show(HWND above,int x,int y){SetWindowPos(win,above,x,y,pixels,pixels,SWP_SHOWWINDOW|SWP_NOACTIVATE);}
};
