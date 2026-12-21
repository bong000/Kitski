#define WinMain TrayMain
#include "Orbit.cpp"
#undef WinMain
int main(int argc,char** argv){
 OleInitialize(nullptr);
 if(argc==3&&!strcmp(argv[1],"--shell-job"))return shellEntry(argv[2]);
 ComPtr<IShellWindows> windows;ComPtr<IFolderView2> view;
 if(FAILED(CoCreateInstance(CLSID_ShellWindows,nullptr,CLSCTX_ALL,IID_PPV_ARGS(&windows)))||!desktopView(windows.Get(),view.GetAddressOf()))return 1;
 HWND desktop=GetShellWindow();if(!selectionSource(desktop))return 2;
 // Default mode is read-only, even on an empty desktop.
 if(argc!=2||strcmp(argv[1],"--interactive")){
    auto folder=explorerFiles(desktop,true);
    if(folder.size()!=1||!PathIsDirectoryW(folder.front().c_str()))return 5;
    return classify({L"example.pdf"})==L"PDF"?0:6;
 }
 int count=0,focus=-1;view->GetFocusedItem(&focus);view->ItemCount(SVGIO_ALLVIEW,&count);
 std::vector<int> old,targets;
 for(int i=-1,next;view->GetSelectedItem(i,&next)==S_OK && next>i;i=next)old.push_back(next);
 for(int i=0;i<count;i++){

    ComPtr<IShellItem> item;PWSTR path=nullptr;
    if(SUCCEEDED(view->GetItem(i,IID_PPV_ARGS(&item)))&&SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&path))){
        if(ext(path,L"*.pdf"))targets.push_back(i);
        CoTaskMemFree(path);
    }
 }
 if(targets.empty())return 3;
 auto check=[&](int n){
    Lookup job{1,desktop,{},Task::Selection};
    bool ok=runShell(job)&&int(job.paths.size())==n&&(n==0||classify(job.paths)==L"PDF");
    printf("Selected %d, received %zu: %s\n",n,job.paths.size(),ok?"OK":"FAIL");
    return ok;
 };
 view->SelectItem(targets[0],SVSI_SELECT|SVSI_DESELECTOTHERS);
 bool ok=check(1);
 if(argc==2&&!strcmp(argv[1],"--live")){
    auto tray=FindWindowW(L"Oryn.Native.Tray",nullptr),wheel=FindWindowW(L"Oryn.Ring",nullptr);
    auto prev=GetForegroundWindow();
    if(tray&&wheel&&!IsWindowVisible(wheel)&&!FindWindowW(nullptr,L"Kitski Convert")&&SetForegroundWindow(desktop)){
        DWORD pid=0;GetWindowThreadProcessId(tray,&pid);AllowSetForegroundWindow(pid);
        Sleep(80);
        if(desktopSource(GetForegroundWindow())){
            SendMessageW(tray,WM_HOTKEY,1,0);
            if(IsWindowVisible(wheel))PostMessageW(wheel,WM_KEYDOWN,'1',0);
            HWND panel=nullptr;
            for(int i=0;i<100&&!panel;i++){Sleep(50);panel=FindWindowW(L"Oryn.Studio",L"Kitski Convert");}
            printf("Immediate Convert: %s\n",panel?"format panel opened":"not found");
            if(panel)PostMessageW(panel,WM_CLOSE,0,0);else ok=false;
        }else ok=false;
        SetForegroundWindow(prev);
    }else{puts("No desktop focus");ok=false;}
 }
 if(targets.size()>1){view->SelectItem(targets[1],SVSI_SELECT);ok=check(2)&&ok;}
 view->SelectItem(-1,SVSI_DESELECTOTHERS);ok=check(0)&&ok;
 for(int i:old)view->SelectItem(i,SVSI_SELECT);
 if(focus>=0)view->SelectItem(focus,SVSI_FOCUSED|(std::find(old.begin(),old.end(),focus)!=old.end()?SVSI_SELECT:0));
 return ok?0:4;
}

