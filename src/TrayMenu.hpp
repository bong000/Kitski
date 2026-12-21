#pragma once
#include "OfficeEngine.hpp"
#include "Feedback.hpp"
#include "Updates.hpp"
namespace TrayMenu {
static HMENU build(){
    auto menu=CreatePopupMenu();
    auto add=[&](int id,LPCWSTR label){AppendMenuW(menu,0,id,Keys::menu(id,label).c_str());};
    add(RING,L"Open Kitski");
    add(Protocol::Capture,L"Capture");
    add(Protocol::Clipboard,L"Clipboard");
    if(Peek::depth)add(Protocol::PinPeek,L"Restore Peek");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    if(Updates::latest>Updates::current)add(Updates::show,L"Update available");
    add(Protocol::Settings,L"Settings");
    add(QUIT,L"Quit Kitski");
    return menu;
}
static int choose(HWND owner,POINT pt){
    auto menu=build();
    if(!menu)return 0;
    int result=OrynMenu::show(menu,owner,pt);
    DestroyMenu(menu);
    return IsWindow(owner)?result:0;
}
}
