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
        add(Protocol::Capture,L"Capture");
        if(Peek::depth)add(Protocol::PinPeek,L"Restore Peek");
        divider();
        group(Tools,L"Tools");
        group(Files,L"Files");
        group(Clipboard,L"Clipboard");
        group(Settings,L"Settings");
        divider();
        AppendMenuW(m,0,QUIT,L"Quit Oryn");
        break;
    case Tools:
        add(Protocol::LiveInk,L"Live Ink");add(NOTES,L"Notes");add(Protocol::Music,L"Music player");add(Protocol::Mixer,L"Audio mixer");
        add(Protocol::Workspace,L"Workspace");add(Protocol::Ruler,L"Ruler");
        divider();
        toggle(COUNTDOWN,L"Timer",Countdown::clock.state==Countdown::Clock::Running);
        toggle(AWAKE,L"Keep awake",awake);
        break;
    case Files:
        add(SHELF,L"File shelf");add(LOOK,L"Quick Look");add(Protocol::Convert,L"Convert files\u2026");
        add(Protocol::Compress,L"Compress");add(Protocol::Portal,L"File Portal");add(BROWSE,L"Choose files\u2026");
        break;
    case Clipboard:
        add(Protocol::Clipboard,L"Open clipboard");add(Protocol::Smart,L"Smart Paste");divider();
        toggle(Protocol::CleanLinks,L"Auto-clean links",History::autoClean.load());
        toggle(Protocol::History,L"Background clipboard history",History::enabled);
        add(Protocol::ClearHistory,L"Clear clipboard history");
        break;
    case Settings:
        add(Protocol::Customize,L"Customize home ring");add(Protocol::Appearance,L"Appearance");add(Protocol::Shortcuts,L"Shortcuts");
        add(Protocol::Packs,L"Languages and components");divider();
        toggle(Protocol::SelectionHints,L"Translate on Arabic selection",selectionHints!=0);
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

