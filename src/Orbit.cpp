#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include <chrono>
#include <windows.h>
#include <shellapi.h>
#include <wchar.h>
#include <math.h>

#include "Protocol.hpp"
enum { TRAY=Protocol::Tray, READY=Protocol::Ready, REQUEST=Protocol::Request, STATE=Protocol::State, CONTROL=Protocol::Control };
enum { RING=Protocol::Ring,SHELF=Protocol::Shelf,LOOK=Protocol::Look,DRAG=Protocol::Drag,BROWSE=Protocol::Browse,
    TOOLS=Protocol::Tools,QUIT=Protocol::Quit,PAUSE=Protocol::Pause,COUNTDOWN=Protocol::Timer,AWAKE=Protocol::Awake,NOTES=Protocol::Notes };
static HWND host,ui;
static PROCESS_INFORMATION child;
static NOTIFYICONDATAW icon;
static UINT restart;
static BOOL awake,paused,latch,held;
static DWORD selectionHints=0,browserRingEnabled=1;
static HWND dragSource=nullptr;
static POINT dragStart{};
static HANDLE hintProcess=nullptr;
static wchar_t exe[MAX_PATH];
#include "Notice.hpp"
static void note(const wchar_t *text){Notice::show(text);}
static void addIcon(void){
    icon.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
    Shell_NotifyIconW(NIM_ADD,&icon);
}
static HICON orbitIcon(){
    int n=GetSystemMetrics(SM_CXSMICON);
    return (HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,n,n,LR_SHARED);
}
#include "Painter.hpp"
#include "Backdrop.hpp"
#include <windowsx.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <exdisp.h>
#include <mutex>
#include <memory>
#include <sstream>
#include <fstream>
#include <psapi.h>
static bool settingsCapture(int);
static void settingsWindow(int section=0,int feature=-1);
static void musicPlayer(bool tucked=false);
static UINT monitorDpi(HMONITOR);
#include "Flow.hpp"
#include "OrynMenu.hpp"
#include "DockMotion.hpp"
#include "DockPosition.hpp"
#include "ShortcutConfig.hpp"
#include "ShortcutTip.hpp"
#include "ComponentOffer.hpp"
#include "Peek.hpp"
#include "QuickPanel.hpp"
namespace Companion { static void stop(); static void notify(); static void ringChanged(); }
namespace Companion { static bool delivery(const COPYDATASTRUCT&); }
namespace Companion { static void compression(bool); }
#include "Countdown.hpp"
#include "Notes.hpp"
static void action(int);
static void openRing(int);
static void openFromShell(HWND);
static void dismiss();
static void quitFromTray();
static void releaseWindows();
static void browse();
static void pump();
static wstring pending;
static bool delivered;

static void launch(int command);
static void retireHelper(){
    if(child.hProcess)CloseHandle(child.hProcess);
    child={};ui=nullptr;
}
static void deliver(){
    if(!ui||pending.empty())return;
    DWORD pid=0;GetWindowThreadProcessId(ui,&pid);
    if(!child.hProcess||pid!=child.dwProcessId||WaitForSingleObject(child.hProcess,0)!=WAIT_TIMEOUT){
        retireHelper();launch(Protocol::Dispatch);return;
    }
    COPYDATASTRUCT packet={0x4F524254,(DWORD)(pending.size()*sizeof(wchar_t)),pending.data()};
    DWORD_PTR result=0;
    auto sent=SendMessageTimeoutW(ui,WM_COPYDATA,(WPARAM)host,(LPARAM)&packet,SMTO_ABORTIFHUNG,500,&result);
    // Retry only an explicit refusal during shutdown or a dead receiver.
    // A slow receiver may already own the request.
    if((sent&&result==2)||(!sent&&!IsWindow(ui))){
        retireHelper();launch(Protocol::Dispatch);return;
    }
    delivered=sent&&result==1;
    if(!delivered)note(L"Kitski is busy. Finish the current action first.");
    wstring().swap(pending);
}
#include "HistoryWatcher.hpp"
static void launch(int command){
    if(command==LOOK||command==SHELF){
        pending=command==LOOK?L"OpenLook\n0":L"Shelf\n0";
        command=Protocol::Dispatch;
    }
    if(child.hProcess&&(WaitForSingleObject(child.hProcess,0)==WAIT_OBJECT_0||(ui&&!IsWindow(ui))))retireHelper();
    if(child.hProcess){
        if(ui && IsWindow(ui)){AllowSetForegroundWindow(child.dwProcessId);if(command==Protocol::Dispatch)deliver();else PostMessageW(ui,REQUEST,command,0);}
        return;
    }
    STARTUPINFOW si={0};si.cb=sizeof(si);
    wchar_t args[MAX_PATH+128];
    swprintf(args,_countof(args),L"\"%ls\" %d %llu %llu %llu",exe,command,(unsigned long long)(uintptr_t)host,
        (unsigned long long)(uintptr_t)History::store.section,(unsigned long long)(uintptr_t)History::store.mutex);
    if(History::startHelper(si,args)){
        CloseHandle(child.hThread);AllowSetForegroundWindow(child.dwProcessId);
    }else{pending.clear();note(L"Cannot start Oryn.UI.exe. Keep the files together.");}
}
static void standalone(int id,HWND target=nullptr){
    if(id==Protocol::SelectionHints&&hintProcess){
        if(WaitForSingleObject(hintProcess,0)==WAIT_TIMEOUT)return;
        CloseHandle(hintProcess);hintProcess=nullptr;
    }
    if(id==Protocol::LiveInk){
        auto prior=FindWindowW(L"Oryn.LiveInk",L"Live Ink");
        if(prior){DWORD pid=0;GetWindowThreadProcessId(prior,&pid);if(pid)AllowSetForegroundWindow(pid);PostMessageW(prior,Protocol::ToggleInk,0,0);return;}
    }
    STARTUPINFOW si={};si.cb=sizeof(si);PROCESS_INFORMATION pi={};
    wstring args=L"\""+wstring(exe)+L"\" "+std::to_wstring(id);
    if(target)args+=L" "+std::to_wstring((uintptr_t)target);
    if(CreateProcessW(exe,args.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){
        CloseHandle(pi.hThread);
        if(id==Protocol::SelectionHints)hintProcess=pi.hProcess;
        else{AllowSetForegroundWindow(pi.dwProcessId);CloseHandle(pi.hProcess);}
    }else note(L"Cannot start Oryn.UI.exe.");
}
// Follow Windows drag notifications without subscribing to raw mouse movement.
// The fallback also covers apps that never announce a drag. Text selection
// needs the original cadence to remember the initial cursor position.
static HWINEVENTHOOK dragEvents=nullptr;
static UINT dragInterval=0;
static void scheduleDrag(){
    UINT next=0;
    if(!paused||selectionHints){
        LASTINPUTINFO input{sizeof input};
        bool idle=!selectionHints&&!held&&GetLastInputInfo(&input)&&GetTickCount()-input.dwTime>=3000;
        next=held?23:idle?180:75;
    }
    if(next==dragInterval)return;
    if(!next){KillTimer(host,1);held=latch=FALSE;dragSource=nullptr;}
    // Let Windows align idle fallback polls with other wakeups. Active drags
    // and text selection keep their original deadlines.
    else if(!(next==180&&SetCoalescableTimer(host,1,next,nullptr,30))&&!SetTimer(host,1,next,nullptr))return;
    dragInterval=next;
}
static bool shellDrag=false,blockDrag=false;
static HWND pressWindow=nullptr;
static bool dragTravel(POINT start,POINT pt){
    return abs(pt.x-start.x)>=std::max(5,GetSystemMetrics(SM_CXDRAG))||
           abs(pt.y-start.y)>=std::max(5,GetSystemMetrics(SM_CYDRAG));
}
static bool taskSwitcher(HWND fg){
    wchar_t cls[80]{};GetClassNameW(fg,cls,80);
    return !wcscmp(cls,L"MultitaskingViewFrame")||!wcscmp(cls,L"TaskSwitcherWnd")||!wcscmp(cls,L"XamlExplorerHostIslandWindow");
}
static void CALLBACK dragEvent(HWINEVENTHOOK,DWORD event,HWND,LONG,LONG,DWORD,DWORD){
    shellDrag=event==EVENT_SYSTEM_DRAGDROPSTART;
    if(host&&!paused&&dragInterval)PostMessageW(host,WM_TIMER,1,0);
}
static void action(int id){
    switch(id){
    case Protocol::Music:dismiss();musicPlayer();break;
    case Protocol::Peek:Peek::begin(GetForegroundWindow(),true);break;
    case Protocol::PinPeek:Peek::begin(GetForegroundWindow(),false);break;
    case Protocol::Mixer:dismiss();QuickPanel::open(false);break;
    case Protocol::Settings:dismiss();settingsWindow();break;
    case Protocol::Shortcuts:dismiss();settingsWindow(3);break;
    case Protocol::Customize:dismiss();settingsWindow(2);break;
    case Protocol::Appearance:dismiss();settingsWindow(1);break;
    case Protocol::BaseCurrency:dismiss();pending=L"BaseCurrency\n0";launch(Protocol::Dispatch);break;
    case Protocol::Smart:case Protocol::Compress:{
        auto target=GetForegroundWindow();dismiss();
        pending=wstring(id==Protocol::Smart?L"Smart\n":L"Compress\n")+std::to_wstring((uintptr_t)target);launch(Protocol::Dispatch);break;
    }
    case Protocol::Ruler:case Protocol::Capture:case Protocol::LiveInk:dismiss();standalone(id);break;
    case Protocol::BrowserRing:
        browserRingEnabled=!browserRingEnabled;
        RegSetKeyValueW(HKEY_CURRENT_USER,History::pref,L"BrowserRing",REG_DWORD,&browserRingEnabled,sizeof browserRingEnabled);
        break;
    case Protocol::SelectionHints:{
        selectionHints=!selectionHints;dragSource=nullptr;
        RegSetKeyValueW(HKEY_CURRENT_USER,History::pref,L"ArabicSelection",REG_DWORD,&selectionHints,sizeof selectionHints);
        scheduleDrag();
        break;
    }
    case Protocol::Translate:{auto source=GetForegroundWindow();dismiss();standalone(Protocol::Translate,source);break;}
    case Protocol::Packs:{
        auto program=std::wstring(exe);
        program.resize(program.find_last_of(L"\\/")+1);program+=L"Oryn.Packs.exe";
        if((INT_PTR)ShellExecuteW(nullptr,L"open",program.c_str(),L"--manage",nullptr,SW_SHOWNORMAL)<=32)note(L"Language manager unavailable.");
        break;
    }
    case Protocol::CleanLinks:History::setAutoClean(!History::autoClean.load(),true);break;
    case Protocol::History:History::configure(!History::enabled,true);break;
    case Protocol::ClearHistory:History::store.clear();PostMessageW(host,History::changed,0,0);break;
    case Protocol::Clipboard:dismiss();pending=L"Clipboard\n0";launch(Protocol::Dispatch);break;
    case Protocol::Convert:dismiss();pending=L"Universal\n0";launch(Protocol::Dispatch);break;
    case RING:case TOOLS:case DRAG:openRing(id);break;
    case BROWSE:browse();break;
    case QUIT:quitFromTray();break;
    case PAUSE:{paused=!paused;DWORD v=!paused;RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"DragEnabled",REG_DWORD,&v,4);scheduleDrag();break;}
    case NOTES:dismiss();Notes::open();break;
    case COUNTDOWN:dismiss();Countdown::open();break;
    case AWAKE:
        awake=!awake;SetThreadExecutionState(ES_CONTINUOUS|(awake?(ES_DISPLAY_REQUIRED|ES_SYSTEM_REQUIRED):0));
        note(awake?L"Keeping this PC awake":L"Normal sleep restored");break;
    default:if(id>=RING&&id<=TOOLS)launch(id);
    }
}
#include "TrayMenu.hpp"
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(msg==restart && restart){addIcon();return 0;}
    switch(msg){
    case Updates::done:Updates::finish(h,DWORD(w));return 0;
    case WM_COPYDATA:{
        auto packet=reinterpret_cast<COPYDATASTRUCT*>(l);
        if(packet&&packet->dwData==0x4B464F58){
            DWORD pid=0;GetWindowThreadProcessId((HWND)w,&pid);
            return ui&&ui==(HWND)w&&child.hProcess&&pid==child.dwProcessId&&
                WaitForSingleObject(child.hProcess,0)==WAIT_TIMEOUT&&Companion::delivery(*packet);
        }
        return Notes::receive((HWND)w,packet);
    }
    case Protocol::ImportNote:Notes::importNote();return 0;
    case WM_CLIPBOARDUPDATE:History::notify();return 0;
    case History::changed:if(w)History::store.trimIfEmpty();if(ui)PostMessageW(ui,History::changed,0,0);return 0;
    case History::toggle:if(ui&&(HWND)w==ui)action(Protocol::History);return 0;
    case Protocol::Deliver:deliver();return 0;
    case Protocol::ShellResult:pump();return 0;
    case READY:{
        DWORD pid=0;GetWindowThreadProcessId((HWND)w,&pid);
        if(child.hProcess&&pid==child.dwProcessId&&WaitForSingleObject(child.hProcess,0)==WAIT_TIMEOUT){ui=(HWND)w;PostMessageW(h,Protocol::Deliver,0,0);}return 0;}
    case Protocol::NotesClosed:if(!Notes::window)Notes::current.reset();return 0;
    case STATE:return awake+2*(Countdown::clock.state==Countdown::Clock::Running);
    case CONTROL:if(w==COUNTDOWN||w==AWAKE||w==NOTES)action((int)w);return 0;
    case Peek::wheelMsg:Peek::scroll(int(w),bool(l));return 0;
    case WM_HOTKEY:
        if(settingsCapture(int(w))||QuickPanel::captureHotkey(int(w)))return 0;
        if(w>=51&&w<=53){action(int(w));return 0;}
        if((w>=RING&&w<=LOOK)||w==Protocol::Capture||w==Protocol::LiveInk||(w==Protocol::Ruler||w==Protocol::Smart)||w==Protocol::Compress||w==Protocol::Translate)action((int)w);return 0;
    case WM_TIMECHANGE:case WM_POWERBROADCAST:Countdown::syncTime();break;
    case WM_TIMER:
        if(w==Updates::timer){if(Updates::enabled)Updates::check(h,true);return 0;}
        if(w==Peek::motionId){Peek::tick();return 0;}
        if(w==Peek::releaseId){Peek::poll();return 0;}
        if(w==99){KillTimer(h,99);DestroyWindow(h);return 0;}
        if(w==2){Countdown::tick();return 0;}
        if(w==1&&(!paused||selectionHints)){
            BOOL down=GetAsyncKeyState(VK_LBUTTON)<0;
            if(held!=down){
                held=down;
                if(down){
                    GetCursorPos(&dragStart);pressWindow=GetForegroundWindow();
                    blockDrag=taskSwitcher(pressWindow)||GetAsyncKeyState(VK_TAB)<0;
                }
                if(selectionHints&&down){
                    dragSource=pressWindow;
                    wchar_t cls[96]{};GetClassNameW(dragSource,cls,96);
                    if(!wcsncmp(cls,L"Oryn.",5)||!wcscmp(cls,L"CabinetWClass")||!wcscmp(cls,L"Progman")||!wcscmp(cls,L"WorkerW"))dragSource=nullptr;
                }else if(selectionHints&&dragSource&&!latch&&GetForegroundWindow()==dragSource){
                    POINT end;GetCursorPos(&end);
                    if(abs(end.x-dragStart.x)>5||abs(end.y-dragStart.y)>5)standalone(Protocol::SelectionHints,dragSource);
                    dragSource=nullptr;
                }
            }
            scheduleDrag();
            if(!down){latch=FALSE;shellDrag=false;}
            else if(!paused&&!latch&&!blockDrag&&GetAsyncKeyState(VK_MENU)<0){
                POINT cursor{};GetCursorPos(&cursor);auto fg=GetForegroundWindow();
                if(GetAsyncKeyState(VK_TAB)<0||taskSwitcher(fg))blockDrag=true;
                else if(shellDrag||(fg==pressWindow&&dragTravel(dragStart,cursor))){
                    latch=TRUE;openRing(DRAG);
                }
            }
        }return 0;
    case Protocol::DownloadFinished:Companion::notify();return 0;
    case Protocol::CompressionState:if(ui&&ui==(HWND)w)Companion::compression(l!=0);return 0;
    case TRAY:
        if(l==NIN_BALLOONUSERCLICK){dismiss();settingsWindow(6);return 0;}
        if(l==WM_LBUTTONUP)openFromShell(GetForegroundWindow());
        if(l==WM_RBUTTONUP){
            HWND source=GetForegroundWindow();
            POINT p;GetCursorPos(&p);SetForegroundWindow(h);
            int id=TrayMenu::choose(h,p);
            if(!id)return 0;
            PostMessageW(h,WM_NULL,0,0);
            if(id==Updates::show)settingsWindow(6);
            else if(id==RING)openFromShell(source);
            else if(id==Protocol::Convert){dismiss();pending=L"Universal\n"+std::to_wstring((uintptr_t)source);launch(Protocol::Dispatch);}
            else action(id);
        }return 0;
    case WM_QUERYENDSESSION:Peek::reset();Notes::flush();return TRUE;
    case WM_DESTROY:
        if(dragEvents){UnhookWinEvent(dragEvents);dragEvents=nullptr;}
        Peek::reset();if(QuickPanel::active)DestroyWindow(QuickPanel::active);
        Companion::stop();
        Notes::shutdown();
        if(Countdown::window)DestroyWindow(Countdown::window);
        if(Countdown::pill)DestroyWindow(Countdown::pill->h);
        History::stop();dismiss();releaseWindows();
        if(DockMotion::timer){CloseHandle(DockMotion::timer);DockMotion::timer=nullptr;}
        if(ui&&child.hProcess&&WaitForSingleObject(child.hProcess,0)==WAIT_TIMEOUT)PostMessageW(ui,REQUEST,QUIT,0);
        if(child.hProcess){CloseHandle(child.hProcess);child.hProcess=nullptr;}
        if(hintProcess){CloseHandle(hintProcess);hintProcess=nullptr;}
        Shell_NotifyIconW(NIM_DELETE,&icon);
        SetThreadExecutionState(ES_CONTINUOUS);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
#include "Ring.hpp"
#include "Music.hpp"
#include "Companion.hpp"
#include "Appearance.hpp"
#ifdef ORYN_ENABLE_TESTS
#include "MaterialBench.hpp"
#include "MusicVisibilityTest.hpp"
#include "SpectrumCheck.hpp"
#endif
static void releaseWindows(){
    HWND music=FindWindowW(Music::cls,nullptr);
    if(music&&GetWindowThreadProcessId(music,nullptr)==GetCurrentThreadId())DestroyWindow(music);
    LocalSearch::Index::cancel();
    LocalSearch::expire();
    if(ring){RevokeDragDrop(ring);DestroyWindow(ring);ring=nullptr;}
    if(frameTimer){CloseHandle(frameTimer);frameTimer=nullptr;}
    glass.release();Countdown::timerGlass.release();Backdrop::shutdown();
}
static void quitFromTray(){
    // Only user-initiated Quit waits for visible transitions. Keep shutdown immediate.
    bool animate=visible&&paint.motion;
    dismissSmooth();
    EnumThreadWindows(GetCurrentThreadId(),[](HWND h,LPARAM param)->BOOL{
        if(!IsWindowVisible(h)||IsIconic(h))return TRUE;
        wchar_t cls[64]{};GetClassNameW(h,cls,64);
        if(!wcscmp(cls,Music::cls)){
            auto player=(Music::Player*)GetWindowLongPtrW(h,GWLP_USERDATA);
            if(player){
                KillTimer(h,5);player->setCovered(true);
                if(player->p.motion)*(bool*)param=true;
            }
        }else if(!wcscmp(cls,L"Oryn.Appearance")){
            SendMessageW(h,WM_CLOSE,0,0);
            if(IsWindow(h))*(bool*)param=true;
        }
        return TRUE;
    },(LPARAM)&animate);
    if(!animate||!SetTimer(host,99,175,nullptr))DestroyWindow(host);
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE prev,LPSTR cmd,int show){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    OleInitialize(nullptr);
    if(!strncmp(cmd,"--shell-job ",12))return shellEntry(cmd+12);
    if(!GetModuleFileNameW(NULL,exe,MAX_PATH)||wcslen(exe)>=MAX_PATH-12)return 1;
    wcscpy(wcsrchr(exe,L'\\')+1,L"Oryn.UI.exe");
#ifdef ORYN_ENABLE_TESTS
    if(!strncmp(cmd,"--bench-style ",14))return materialBench(inst,atoi(cmd+14));
    if(strstr(cmd,"--test-spectrum")||strstr(cmd,"--bench-spectrum"))return Music::checkSpectrum(strstr(cmd,"--bench-spectrum")!=nullptr);
    if(strstr(cmd,"--test-hide"))return Music::visibilityTest(inst);
    if(strstr(cmd,"--test-media"))return Music::test(inst);
    if(strstr(cmd,"--test-update"))return Updates::request()?0:1;
    if(strstr(cmd,"--test-look"))return testAppearance();
    if(strstr(cmd,"--test")||strstr(cmd,"--bench")||strstr(cmd,"--smoke"))
        return testRing(inst,strstr(cmd,"--bench")!=nullptr,strstr(cmd,"--smoke")!=nullptr);
#endif
    HANDLE mutex=CreateMutexW(NULL,TRUE,L"Local\\OrynTray_v2");
    if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS){
        PostMessageW(FindWindowW(L"Oryn.Native.Tray",NULL),TRAY,0,WM_LBUTTONUP);return 0;
    }

    WNDCLASSW cls={0};cls.lpfnWndProc=proc;cls.hInstance=inst;cls.lpszClassName=L"Oryn.Native.Tray";
    RegisterClassW(&cls);host=CreateWindowW(cls.lpszClassName,L"Oryn",WS_POPUP,0,0,0,0,NULL,NULL,inst,NULL);
    if(!host)return 1;
    ShowWindow(host,SW_HIDE);
    if(!AppPaths::migrate()){note(L"Profile migration failed. Your original data is unchanged.");return 1;}
    if(!initRing(inst))return 1;
    restart=RegisterWindowMessageW(L"TaskbarCreated");
    icon.cbSize=sizeof(icon);icon.hWnd=host;icon.uID=1;icon.uCallbackMessage=TRAY;icon.hIcon=orbitIcon();
    wcscpy(icon.szTip,L"Kitski");addIcon();
    SearchUsage::load();
    SetTimer(ring,LocalSearch::warmTimer,3000,nullptr);
    Updates::start(host);
    History::begin(host);
    loadBrowsers();
    DWORD browserSize=sizeof browserRingEnabled;
    RegGetValueW(HKEY_CURRENT_USER,History::pref,L"BrowserRing",RRF_RT_REG_DWORD,nullptr,&browserRingEnabled,&browserSize);
    DWORD prefSize=sizeof selectionHints;
    RegGetValueW(HKEY_CURRENT_USER,History::pref,L"ArabicSelection",RRF_RT_REG_DWORD,nullptr,&selectionHints,&prefSize);
    DWORD dragEnabled=1,dragBytes=4;
    if(!RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"DragEnabled",RRF_RT_REG_DWORD,nullptr,&dragEnabled,&dragBytes))paused=!dragEnabled;
    Keys::start();
    Countdown::restore();
    Companion::restore();
    dragEvents=SetWinEventHook(EVENT_SYSTEM_DRAGDROPSTART,EVENT_SYSTEM_DRAGDROPEND,nullptr,
                              dragEvent,0,0,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
    scheduleDrag();
    if(strstr(cmd,"--notes-pill")||(Music::pref(L"RestoreNotes",1)&&Notes::pinned()))Notes::dock(nullptr);
    if(!strstr(cmd,"--no-player")&&!strstr(cmd,"--music")&&Music::pref(L"StartMusic",0))musicPlayer(true);
    if(strstr(cmd,"--music"))musicPlayer();
    else if(strstr(cmd,"--settings"))settingsWindow();
    else if(strstr(cmd,"--home"))settingsWindow(2);
    else if(strstr(cmd,"--appearance"))settingsWindow(1);
    else if(!strstr(cmd,"--quiet"))openRing(TOOLS);
    for(;;){
        MSG msg;
        // Bound each input batch. dispatchWait returns immediately if more
        // messages are queued, but gives a due animation a turn first.
        for(int i=0;i<32&&PeekMessageW(&msg,NULL,0,0,PM_REMOVE);++i){
            if(msg.message==WM_QUIT)return 0;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        dispatchWait();
    }
    return 0;
}
