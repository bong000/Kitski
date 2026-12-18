#define UNICODE
#define _UNICODE
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <cmath>
#include <algorithm>
#include <iostream>
#include <fstream>
#include <vector>
#include "OrynMenu.hpp"
int main(){
    OleInitialize(nullptr);
    HMENU m=CreatePopupMenu();
    for(auto str:{L"English  \u2192  Arabic",L"Arabic  \u2192  English",L"English  \u2192  Spanish\tDownload",L"Spanish  \u2192  English\tDownload",L"English  \u2192  French\tDownload",L"French  \u2192  English\tDownload",L"English  \u2192  German\tDownload",L"German  \u2192  English\tDownload"}){
        int n=GetMenuItemCount(m);AppendMenuW(m,n?0:MF_CHECKED,n+1,str);
    }
    for(int i=0;i<2;i++){
        OrynMenu::Popup p;p.scale=i?1.5f:1.f;p.light=i;p.look=Appearance{};
        if(!p.init(m,1024,1024)||!(p.items[0].state&MFS_CHECKED)||p.items[2].hint!=L"Download")return 1;
        p.move(1);p.move(1);p.move(1);
        if(p.selected!=2||p.hit(40,p.pad+2*p.row+1)!=2||!p.draw())return 2;
        GdiFlush();
        std::ofstream out(i?"checks/menu-light.bgra":"checks/menu-dark.bgra",std::ios::binary);
        out.write((const char*)p.bits,p.width*p.height*4);
        std::cout<<p.width<<"x"<<p.height<<std::endl;
    }
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_GRAYED,9,L"Disabled");
    for(int i=10;i<=28;i++)AppendMenuW(m,0,i,L"Open Oryn\tCtrl+Alt+Space");
    {
        OrynMenu::Popup p;
        if(!p.init(m,960,600))return 7;
        WNDCLASSW c{};c.hInstance=GetModuleHandleW(nullptr);c.lpfnWndProc=OrynMenu::Popup::proc;c.lpszClassName=L"Oryn.MenuProbe";
        RegisterClassW(&c);
        p.h=CreateWindowExW(WS_EX_TOOLWINDOW,c.lpszClassName,L"",WS_POPUP,0,0,p.width,p.height,nullptr,nullptr,c.hInstance,&p);
        if(!p.h)return 8;
        SendMessageW(p.h,WM_KEYDOWN,VK_END,0);
        SendMessageW(p.h,WM_KEYDOWN,VK_RETURN,0);
        if(!p.done||p.result!=28)return 9;
        p.done=false;p.result=0;
        SendMessageW(p.h,WM_KEYDOWN,VK_HOME,0);
        LPARAM xy=MAKELPARAM(44,p.pad+p.row+2);
        SendMessageW(p.h,WM_LBUTTONDOWN,0,xy);
        SendMessageW(p.h,WM_LBUTTONUP,0,xy);
        if(!p.done||p.result!=2)return 10;
        p.done=false;p.result=0;
        SendMessageW(p.h,WM_KEYDOWN,VK_ESCAPE,0);
        if(!p.done||p.result)return 11;
        std::cout<<"Hidden popup: keyboard, pointer and dismissal OK"<<std::endl;
    }
    DWORD gdi=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    for(int i=0;i<40;i++){
        OrynMenu::Popup p;
        if(!p.init(m,960,600)||p.limit()<=0)return 3;
        p.selected=7;p.move(1);if(p.items[p.selected].id!=10)return 4;
        p.selected=-1;p.move(-1);
        if(p.offset!=p.limit()||p.hit(20,p.height-p.pad-1)!=p.selected||!p.draw())return 5;
        p.move(1);if(p.offset||p.selected!=0)return 6;
    }
    std::cout<<"GDI delta "<<int(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS))-int(gdi)<<std::endl;
    DestroyMenu(m);OleUninitialize();
}
