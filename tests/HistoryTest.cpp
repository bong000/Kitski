// Console-only integration test. Never write to the interactive clipboard.
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include <windows.h>
#include <map>
static std::map<UINT,HANDLE> sample;
static DWORD sequence=1;
static HWND listener=nullptr;
static bool fakeListen(HWND h){listener=h;return true;}
static bool fakeEmpty(){
    for(auto& e:sample)if(e.first==CF_BITMAP)DeleteObject(e.second);else GlobalFree(e.second);
    sample.clear();return true;
}
static bool fakeClose(){
    if(listener)PostMessageW(listener,WM_CLIPBOARDUPDATE,0,0);
    sequence++;return true;
}
static HANDLE fakeGet(UINT id){auto it=sample.find(id);return it==sample.end()?nullptr:it->second;}
#define GetClipboardSequenceNumber() sequenceNumber()
static DWORD sequenceNumber(){return sequence;}
#define AddClipboardFormatListener(h) fakeListen(h)
#define RemoveClipboardFormatListener(h) fakeListen(nullptr)
#define GetClipboardData(id) fakeGet(id)
#define IsClipboardFormatAvailable(id) (fakeGet(id)!=nullptr)
#define OpenClipboard(h) true
#define CloseClipboard() true
#define EmptyClipboard() fakeEmpty()
#define SetClipboardData(id,p) (sample[id]=p)
#undef NOMINMAX
#define WinMain OrbitMain
#include "Orbit.cpp"
#undef WinMain
#include <iostream>
using namespace History;
static void check(bool ok,const char* label){
    if(!ok){auto err=GetLastError();std::cerr<<"Failed: "<<label<<" error "<<err<<std::endl;ExitProcess(1);}
}
static void put(UINT format,const void* data,size_t n){
    auto mem=GlobalAlloc(GMEM_MOVEABLE,n);check(mem,"allocate");
    memcpy(GlobalLock(mem),data,n);GlobalUnlock(mem);
    check(SetClipboardData(format,mem)!=nullptr,"set format");
}
static void waitUpdates(){
    auto end=GetTickCount64()+100;
    do{
        MSG m;
        while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
        Sleep(3);
    }while(GetTickCount64()<end||running);
}
static void setText(const wchar_t* text,bool secret=false){
    check(OpenClipboard(host)&&EmptyClipboard(),"open test clipboard");
    if(secret){DWORD no=0;put(RegisterClipboardFormatW(L"CanIncludeInClipboardHistory"),&no,sizeof no);}
    put(CF_UNICODETEXT,text,(wcslen(text)+1)*2);
    fakeClose();waitUpdates();
}
int main(){
    WNDCLASSW c={};c.hInstance=GetModuleHandleW(nullptr);c.lpfnWndProc=proc;c.lpszClassName=L"OrbitHistoryCheck";RegisterClassW(&c);
    host=CreateWindowW(c.lpszClassName,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,c.hInstance,nullptr);
    check(host&&store.create(),"store");tray=host;
    setText(L"pre-launch OCR");configure(true,false);waitUpdates();
    check(!store.state->count,"skip pre-launch clipboard");
    auto matches=[](const wchar_t* expected){
        auto mem=fakeGet(CF_UNICODETEXT);auto ptr=(wchar_t*)GlobalLock(mem);
        bool same=ptr&&!wcscmp(ptr,expected);if(ptr)GlobalUnlock(mem);return same;
    };
    auto link=L"https://open.spotify.com/track/example?si=123";
    auto clean=L"https://open.spotify.com/track/example";
    setText(link);check(!autoClean&&matches(link),"default off");store.clear();
    setAutoClean(true,false);setText(link);
    check(matches(clean)&&store.state->count==1&&!memcmp(store.data()+sizeof(Record),clean,wcslen(clean)*2),"clean before recording");
    auto rev=store.state->revision;notify();waitUpdates();check(store.state->revision==rev,"no self loop");
    setText(link,true);check(matches(link),"excluded");
    configure(false,false);store.clear();setText(link);
    check(matches(clean)&&!store.state->count,"clean without history");
    auto message=L"See https://example.com/?utm_source=x";setText(message);check(matches(message),"embedded URL");
    auto signedLink=L"https://example.com/?utm_source=test&sig=1";setText(signedLink);check(matches(signedLink),"signed URL");
    setAutoClean(false,false);check(!listener,"stop listening");setText(link);check(matches(link),"disabled");
    configure(true,false);
    std::cout<<"Auto-clean default, toggle, privacy, recording, no feedback loop passed."<<std::endl;
    setText(L"one");setText(L"two");setText(L"one");
    check(store.state->count==2,"background text and deduplication");
    setText(L"private",true);check(store.state->count==2,"exclusions");
    configure(false,false);setText(L"paused");check(store.state->count==2,"pause");
    configure(true,false);waitUpdates();check(store.state->count==2,"skip paused clipboard on resume");
    check(OpenClipboard(host)&&EmptyClipboard(),"open DIB");
    BITMAPINFO info={};info.bmiHeader={sizeof(BITMAPINFOHEADER),64,-64,1,32,BI_RGB};
    void* pixels=nullptr;auto image=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    check(image!=nullptr,"test bitmap");
    for(int i=0;i<4096;i++)((DWORD*)pixels)[i]=0xff2299aa;
    sample[CF_BITMAP]=image;fakeClose();waitUpdates();
    check(store.state->count==3,"DIB to PNG");
    std::cout<<"Isolated clipboard: text, duplicates, exclusions, pause, screenshot passed. Bytes "<<store.state->used<<std::endl;
    GetModuleFileNameW(nullptr,exe,MAX_PATH);
    wcscpy(wcsrchr(exe,L'\\')+1,L"Oryn.TestUI.exe");
    launch(Protocol::HistoryTest);
    DWORD code=1;check(child.hProcess&&WaitForSingleObject(child.hProcess,8000)==WAIT_OBJECT_0&&
         GetExitCodeProcess(child.hProcess,&code)&&!code,"tools process reopens image and text history");
    CloseHandle(child.hProcess);child={};
    std::cout<<"Helper inheritance and reopen passed."<<std::endl;
    auto mirror=MapViewOfFile(store.section,FILE_MAP_READ,0,0,0);
    check(mirror&&((State*)mirror)->count==3,"mapped history");
    UnmapViewOfFile(mirror);fakeEmpty();
    auto token=store.epoch();store.clear();
    check(!store.add(false,L"old",6,token)&&!store.state->count,"clear during encode");
    for(int i=0;i<90;i++){auto s=std::to_wstring(i);check(store.add(false,s.data(),2*s.size()),"insert");}
    check(store.state->count==40&&store.valid(),"40 entries");
    std::vector<BYTE> fake(1024*1024,0);
    for(int i=0;i<12;i++){fake[0]=BYTE(i);check(store.add(true,fake.data(),fake.size()),"eviction");}
    check(store.valid()&&store.state->count==7&&store.state->used<=limit,"byte limit");
    Store peer;
    auto duplicate=[](HANDLE h){HANDLE copy=nullptr;auto p=GetCurrentProcess();
        check(DuplicateHandle(p,h,p,&copy,0,FALSE,DUPLICATE_SAME_ACCESS),"duplicate");return copy;};
    check(peer.attach(duplicate(store.section),duplicate(store.mutex)),"helper view");
    store.clear();check(peer.valid()&&!peer.state->count,"clear across views");
    fake.resize(200000);
    for(int i=0;i<40;++i){fake[0]=BYTE(i);check(peer.add(true,fake.data(),fake.size()),"fill");}
    fake.resize(6000000);
    check(store.add(true,fake.data(),fake.size())&&store.valid()&&store.state->count==12&&
          store.data()[sizeof(Record)]==29,"bulk eviction");
    fake.resize(200000);fake[0]=30;
    check(peer.add(true,fake.data(),fake.size())&&peer.valid()&&peer.state->count==12,"move duplicate");
    peer.clear();store.trimIfEmpty();
    check(store.add(false,L"ok",4)&&peer.valid()&&peer.state->count==1,"reuse after remap");
    stop();check(!store.state->used,"quit");
    std::cout<<"Clear, eviction, shutdown passed."<<std::endl;
}
