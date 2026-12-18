#pragma once
static Files pathsFrom(IShellItemArray* items){
    Files paths;DWORD n=0;items->GetCount(&n);
    for(DWORD j=0;j<n;j++){
        ComPtr<IShellItem> item;PWSTR path=nullptr;
        if(SUCCEEDED(items->GetItemAt(j,&item))&&SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&path))){
            paths.emplace_back(path);CoTaskMemFree(path);
        }
    }
    return paths;
}
static bool desktopSource(HWND fg){
    if(!fg)return false;
    wchar_t cls[64]={};GetClassNameW(fg,cls,64);
    return fg==GetShellWindow()||!wcscmp(cls,L"Progman")||!wcscmp(cls,L"WorkerW");
}
static bool selectionSource(HWND fg){
    wchar_t cls[64]={};GetClassNameW(fg,cls,64);
    return desktopSource(fg)||!wcscmp(cls,L"CabinetWClass")||!wcscmp(cls,L"ExploreWClass");
}
static bool desktopView(IShellWindows* windows,IFolderView2** out){
    VARIANT location={},root={};location.vt=VT_I4;location.lVal=CSIDL_DESKTOP;
    long hwnd=0;ComPtr<IDispatch> disp;ComPtr<IServiceProvider> sp;
    ComPtr<IShellBrowser> browser;ComPtr<IShellView> view;
    return windows->FindWindowSW(&location,&root,SWC_DESKTOP,&hwnd,SWFO_NEEDDISPATCH,&disp)==S_OK&&disp&&
        SUCCEEDED(disp.As(&sp))&&SUCCEEDED(sp->QueryService(SID_STopLevelBrowser,IID_PPV_ARGS(&browser)))&&
        SUCCEEDED(browser->QueryActiveShellView(&view))&&SUCCEEDED(view->QueryInterface(IID_PPV_ARGS(out)));
}
static Files explorerFiles(HWND fg,bool directory=false){
    if(!selectionSource(fg))return {};
    if(directory&&desktopSource(fg)){
        PWSTR dir=nullptr;
        if(FAILED(SHGetKnownFolderPath(FOLDERID_Desktop,0,nullptr,&dir)))return {};
        Files result{dir};CoTaskMemFree(dir);return result;
    }
    ComPtr<IShellWindows> windows;
    if(FAILED(CoCreateInstance(CLSID_ShellWindows,nullptr,CLSCTX_ALL,IID_PPV_ARGS(&windows))))return {};
    if(desktopSource(fg)){
        ComPtr<IFolderView2> folder;ComPtr<IShellItemArray> selected;
        if(!directory&&desktopView(windows.Get(),folder.GetAddressOf())&&
           SUCCEEDED(folder->GetSelection(FALSE,&selected))&&selected)return pathsFrom(selected.Get());
        return {};
    }
    long count=0;windows->get_Count(&count);
    for(long i=0;i<count;i++){
        VARIANT v={};v.vt=VT_I4;v.lVal=i;
        ComPtr<IDispatch> disp;ComPtr<IWebBrowserApp> app;SHANDLE_PTR hwnd=0;
        if(windows->Item(v,&disp)!=S_OK||!disp||FAILED(disp.As(&app))||FAILED(app->get_HWND(&hwnd))||(HWND)hwnd!=fg)continue;
        ComPtr<IServiceProvider> sp;ComPtr<IShellBrowser> browser;ComPtr<IShellView> view;ComPtr<IFolderView2> folder;
        ComPtr<IShellItemArray> selected;HWND viewWindow=nullptr;
        if(SUCCEEDED(disp.As(&sp))&&SUCCEEDED(sp->QueryService(SID_STopLevelBrowser,IID_PPV_ARGS(&browser)))&&
           SUCCEEDED(browser->QueryActiveShellView(&view))&&SUCCEEDED(view->GetWindow(&viewWindow))&&IsWindowVisible(viewWindow)&&
           SUCCEEDED(view.As(&folder))){
            if(directory){
                ComPtr<IShellItem> here;PWSTR path=nullptr;
                if(SUCCEEDED(folder->GetFolder(IID_PPV_ARGS(&here)))&&SUCCEEDED(here->GetDisplayName(SIGDN_FILESYSPATH,&path))){
                    Files result={path};CoTaskMemFree(path);return result;
                }
            }else if(SUCCEEDED(folder->GetSelection(FALSE,&selected))&&selected)return pathsFrom(selected.Get());
        }
    }
    return {};
}
