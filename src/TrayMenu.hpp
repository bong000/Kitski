#pragma once
namespace TrayMenu {
enum Page {Main=OrynMenu::Popup::back,Tools,Files,Clipboard,Settings};
static HMENU build(int page){
    HMENU m=CreatePopupMenu();
    auto add=[&](int id,LPCWSTR text){AppendMenuW(m,0,id,Keys::menu(id,text).c_str());};
    auto toggle=[&](int id,LPCWSTR text,bool on){AppendMenuW(m,on?MF_CHECKED:0,id,text);};
    auto divider=[&]{AppendMenuW(m,MF_SEPARATOR,0,nullptr);};
    auto group=[&](int id,LPCWSTR text){AppendMenuW(m,0,id,(wstring(text)+L"\t\u203a").c_str());};
    if(page!=Main){
        AppendMenuW(m,0,Main,L"\u2039  Back");divider();
    }
    switch(page){
    case Main:
        add(RING,L"Open Oryn");
        add(12,L"Capture");
        if(Peek::depth)add(53,L"Restore Peek");
        divider();
        group(Tools,L"Tools");
        group(Files,L"Files");
        group(Clipboard,L"Clipboard");
        group(Settings,L"Settings");
        divider();
        AppendMenuW(m,0,QUIT,L"Quit Oryn");
        break;
    case Tools:
        add(14,L"Live Ink");add(NOTES,L"Notes");add(49,L"Music player");add(52,L"Audio mixer");
        add(22,L"Workspace");add(19,L"Ruler");
        divider();
        toggle(COUNTDOWN,L"Timer",Countdown::clock.state==Countdown::Clock::Running);
        toggle(AWAKE,L"Keep awake",awake);
        break;
    case Files:
        add(SHELF,L"File shelf");add(LOOK,L"Quick Look");add(15,L"Convert files\u2026");
        add(24,L"Compress");add(21,L"File Portal");add(BROWSE,L"Choose files\u2026");
        break;
    case Clipboard:
        add(18,L"Open clipboard");add(20,L"Smart Paste");divider();
        toggle(23,L"Auto-clean links",History::autoClean.load());
        toggle(16,L"Background clipboard history",History::enabled);
        add(17,L"Clear clipboard history");
        break;
    case Settings:
        add(29,L"Customize home ring");add(28,L"Appearance");add(54,L"Shortcuts");
        add(25,L"Languages and components");divider();
        toggle(27,L"Translate on Arabic selection",selectionHints!=0);
        toggle(PAUSE,L"Alt while dragging",!paused);
        break;
    }
    return m;
}
static int choose(HWND owner,POINT pt){
    int page=Main,focus=0;
    for(;;){
        HMENU menu=build(page);
        if(!menu)return 0;
        int id=OrynMenu::show(menu,owner,pt,0,focus);
        DestroyMenu(menu);
        if(!IsWindow(owner))return 0;
        if(id<Main||id>Settings)return id;
        focus=id==Main?page:Main;
        page=id;
    }
}
}

