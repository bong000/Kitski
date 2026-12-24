#define ORYN_NOTES_TEST
#define WinMain TrayEntry
#include "Orbit.cpp"
#undef WinMain
#define check(x) if(!(x))return __LINE__
static void pumpNotes(int ms){
    auto end=DockMotion::now()+ms;MSG m;int frames=0;
    while(DockMotion::now()<end){
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
        if(DockMotion::count){dispatchWait();frames++;}else Sleep(1);
    }
    auto a=Countdown::noteTab;
    std::ofstream("checks/notes-motion.log",std::ios::app)<<ms<<" ms, "<<frames<<" pulses, active "<<DockMotion::count<<" width "<<(a?a->expand:0)<<" hover "<<(a?a->hover:0)<<"\n";
}
static int exercise(){
    menu(kind=L"Quick tools");check(actions[0]==L"Notes");
    menu(L"Tools");check(actions[2]==L"Universal"&&slots==8&&actions[7]==L"Pick:Sign");
    palette.query=L"notes";palette.collect();check(!palette.rows.empty()&&palette.rows[0].op==L"Notes");
    Notes::open();pumpNotes(260);
    check(Notes::window&&Notes::current->p.opaque);
    check(!OrynMenu::onTop(Notes::window));
    OrynMenu::setOnTop(Notes::window,true);check(OrynMenu::onTop(Notes::window));
    OrynMenu::setOnTop(Notes::window,false);check(!OrynMenu::onTop(Notes::window));
    auto& e=*Notes::current;
    e.placement.key=nullptr;
    auto clickTitle=[&]{
        auto xy=MAKELPARAM(e.px(76),e.px(20));
        SendMessageW(e.h,WM_LBUTTONDOWN,MK_LBUTTON,xy);SendMessageW(e.h,WM_LBUTTONUP,0,xy);
    };
    Notes::Book named;
    clickTitle();check(e.renaming);
    SetWindowTextW(e.titleEdit,L"  Film roll  ");SendMessageW(e.titleEdit,WM_KEYDOWN,VK_RETURN,0);
    check(!e.renaming&&named.load()&&named.title()==L"Film roll"&&named.pages.front().empty());
    SendMessageW(e.edit,WM_KEYDOWN,VK_F2,0);check(e.renaming);
    SetWindowTextW(e.titleEdit,L"Cancelled");SendMessageW(e.titleEdit,WM_KEYDOWN,VK_ESCAPE,0);
    check(e.book.title()==L"Film roll");
    clickTitle();SetWindowTextW(e.titleEdit,L"");SetFocus(e.edit);
    check(!e.renaming&&named.load()&&named.names.empty());
    SendMessageW(e.h,WM_NCACTIVATE,FALSE,0);SendMessageW(e.h,WM_NCACTIVATE,TRUE,0);
    RECT client{},window{},body{};
    GetWindowRect(e.h,&window);GetClientRect(e.h,&client);GetWindowRect(e.edit,&body);
    check(client.right==window.right-window.left&&client.bottom==window.bottom-window.top);
    check(body.left==window.left&&body.right==window.right);
    check(!(GetWindowLongPtrW(e.edit,GWL_STYLE)&(WS_VSCROLL|WS_HSCROLL|WS_BORDER)));
    SendMessageW(e.edit,EM_REPLACESEL,TRUE,(LPARAM)L"Saturday shoot\r\n\r\nPick up film at 5\r\nPack the 35mm lens\r\nMeet at the pier by sunset");
    pumpNotes(700);Notes::Book b;
    check(b.load());
    std::ofstream("checks/notes-motion.log",std::ios::app)<<"dirty "<<e.dirty<<" failed "<<e.failed<<" len "<<GetWindowTextLengthW(e.edit)<<" loaded "<<b.pages[0].size()<<"\n";
    check(b.title()==L"Saturday shoot");
    e.command(3);SendMessageW(e.edit,EM_REPLACESEL,TRUE,(LPARAM)L"\u0645\u0631\u062d\u0628\u0627");e.command(4);
    // Content must survive immediately. Navigation saves after its 420 ms debounce.
    check(e.book.index==0&&b.load()&&b.pages.size()==2&&b.pages[1]==L"\u0645\u0631\u062d\u0628\u0627");
    pumpNotes(520);check(b.load()&&b.index==0&&!e.indexPending);
    check(e.hit(220,54)==21);e.command(21);check(e.book.index==1);
    e.command(3);e.command(3);check(e.book.pages.size()==4&&e.firstTab==1);
    check(e.hit(15,56)==4&&e.hit(311,56)==5);e.command(6);e.command(6);e.command(20);
    check(e.book.index==0&&e.book.pages.size()==2);
    e.command(20);check(e.renaming);
    SetWindowTextW(e.titleEdit,L"Location scouting");e.command(21);
    e.command(20);check(b.load()&&b.title()==L"Location scouting"&&b.pages[0].find(L"Saturday shoot")==0);
    pumpNotes(100);
    check(PrintWindow(e.h,e.p.dc,2));GdiFlush();
    std::ofstream("checks/NoteEditor.bgra",std::ios::binary).write((char*)e.p.bits,e.p.side*e.p.rows*4);
    SendMessageW(e.edit,WM_KEYDOWN,VK_ESCAPE,0);pumpNotes(250);
    auto a=Countdown::noteTab;check(a&&!Notes::window&&Notes::pinned()&&a->preview==b.title());
    check(!DockMotion::count);
    a->setHover(true);pumpNotes(170);check(a->expand==1&&!DockMotion::count);
    check(a->draw());GdiFlush();
    std::ofstream("checks/NotePill.bgra",std::ios::binary).write((char*)a->p.bits,a->p.side*a->p.rows*4);
    a->setHover(false);pumpNotes(140);check(a->expand==0&&!DockMotion::count);
    Notes::open();pumpNotes(240);check(Notes::window&&!Countdown::noteTab&&Notes::current->book.pages==b.pages&&Notes::current->book.title()==b.title());
    Notes::current->command(3);Notes::current->command(6);check(Notes::current->book.pages==b.pages);
    Notes::incoming=L"Recording transcript";Notes::importNote();check(Notes::current->book.pages.size()==3);
    auto& editor=*Notes::current;GUID guid{};CoCreateGuid(&guid);wchar_t id[40];StringFromGUID2(guid,id,40);
    auto wav=Notes::voicePath(id);std::filesystem::copy_file(L"checks/fixture.wav",wav);
    editor.book.audio[2]=id;check(editor.book.save());editor.page();
    check(b.load()&&b.audio.at(2)==id&&editor.voice.bytes>32000);
    editor.voiceControls=0;editor.retractStart=DockMotion::now()-80;
    editor.retractTick();
    check(editor.voiceControls>0&&editor.voiceControls<1);
    check(editor.hit(editor.width-58,editor.height-65)!=8);
    editor.retractStart=DockMotion::now()-200;editor.retractTick();
    check(editor.voiceControls==1&&editor.hit(editor.width-58,editor.height-65)==8);
    editor.hot=-1;check(PrintWindow(editor.h,editor.p.dc,2));GdiFlush();
    std::ofstream("checks/VoiceEditor.bgra",std::ios::binary).write((char*)editor.p.bits,editor.p.side*editor.p.rows*4);
    editor.command(9);check(editor.confirm==9&&editor.attached());
    check(PrintWindow(editor.h,editor.p.dc,2));GdiFlush();
    std::ofstream("checks/RemoveAudio.bgra",std::ios::binary).write((char*)editor.p.bits,editor.p.side*editor.p.rows*4);
    SendMessageW(editor.edit,WM_KEYDOWN,VK_ESCAPE,0);check(!editor.confirm&&editor.attached());
    editor.command(6);check(editor.confirm==6);editor.command(12);check(editor.attached());
    editor.voiceAction(8);check(editor.voice.job);
    for(int i=0;i<120&&editor.voice.job;i++)pumpNotes(150);
    editor.command(9);editor.command(11);
    check(!editor.attached()&&!std::filesystem::exists(wav));
    Notice::show(L"128 words, 745 characters");auto card=Notice::card.h;
    check(card&&GetForegroundWindow()!=card);SendMessageW(card,WM_LBUTTONUP,0,0);check(!Notice::card.h);
    check(!editor.voice.job&&b.load()&&b.pages[2].find(L"camera")!=wstring::npos);
    Notes::current->command(2);pumpNotes(180);check(!Notes::window&&!Notes::pinned());
    Notes::incoming=L"New clip";Notes::importNote();
    check(Notes::window&&Notes::current->book.pages.back()==L"New clip");
    pumpNotes(175);check(!DockMotion::count&&Notes::current->opacity==1);
    Notes::current->command(2);pumpNotes(180);check(!Notes::window&&!DockMotion::count);
    return 0;
}
int main(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    OleInitialize(nullptr);
    wstring path=L"Software\\OrynNotesTest-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    Notes::key=path.c_str();HKEY k;DWORD mode;
    check(!RegCreateKeyExW(HKEY_CURRENT_USER,Notes::key,0,nullptr,REG_OPTION_VOLATILE,KEY_ALL_ACCESS,nullptr,&k,&mode)&&mode==REG_CREATED_NEW_KEY);
    RegCloseKey(k);host=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,1,1,nullptr,nullptr,nullptr,nullptr);
    ShowWindow(host,SW_HIDE);
    int code=exercise();Notes::shutdown();DestroyWindow(host);
    RegDeleteKeyW(HKEY_CURRENT_USER,Notes::key);return code;
}
