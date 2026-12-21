#pragma once
#include <uiautomation.h>
// Ask the foreground control only on explicit invocation. No clipboard changes.
static Str highlightedText(HWND target,bool* password){
    if(!target||GetForegroundWindow()!=target)return {};
    GUITHREADINFO focus{sizeof focus};
    if(GetGUIThreadInfo(GetWindowThreadProcessId(target,nullptr),&focus)&&focus.hwndFocus){
        HWND edit=focus.hwndFocus;wchar_t cls[64]{};
        GetClassNameW(edit,cls,64);
        if(!_wcsicmp(cls,L"Edit")||!_wcsnicmp(cls,L"RichEdit",8)){
            if(GetWindowLongPtrW(edit,GWL_STYLE)&ES_PASSWORD){*password=true;return {};}
            DWORD_PTR result=0;
            if(!_wcsicmp(cls,L"Edit")&&SendMessageTimeoutW(edit,EM_GETSEL,0,0,SMTO_ABORTIFHUNG,180,&result)&&result!=DWORD(-1)){
                int first=LOWORD(result),last=HIWORD(result);
                if(first==last)return {};
                if(last>first&&last<65535){
                    Str content(last+1,0);
                    if(SendMessageTimeoutW(edit,WM_GETTEXT,content.size(),(LPARAM)content.data(),SMTO_ABORTIFHUNG,180,&result)&&
                       result>=DWORD(last)&&GetForegroundWindow()==target){
                        Str part=content.substr(first,last-first);SecureZeroMemory(content.data(),content.size()*sizeof(wchar_t));
                        return part;
                    }
                }
            }
        }
    }
    ComPtr<IUIAutomation> client;
    if(FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&client))))return {};
    ComPtr<IUIAutomationElement> el;
    if(FAILED(client->GetFocusedElement(&el))||!el)return {};
    BOOL secret=FALSE;
    if(FAILED(el->get_CurrentIsPassword(&secret)))return {};
    if(secret){*password=true;return {};}
    ComPtr<IUIAutomationTextPattern> pattern;
    ComPtr<IUIAutomationTreeWalker> walker;
    client->get_ControlViewWalker(&walker);
    for(int i=0;i<6;i++){
        if(SUCCEEDED(el->GetCurrentPatternAs(UIA_TextPatternId,IID_PPV_ARGS(&pattern)))&&pattern)break;
        ComPtr<IUIAutomationElement> parent;
        if(!walker||FAILED(walker->GetParentElement(el.Get(),&parent))||!parent)break;
        UIA_HWND root=nullptr;
        if(SUCCEEDED(parent->get_CurrentNativeWindowHandle(&root))&&root&&root!=target&&!IsChild(target,(HWND)root))break;
        if(FAILED(parent->get_CurrentIsPassword(&secret))||secret)break;
        el=parent;
    }
    if(!pattern)return {};
    ComPtr<IUIAutomationTextRangeArray> ranges;int count=0;
    if(FAILED(pattern->GetSelection(&ranges))||!ranges||FAILED(ranges->get_Length(&count)))return {};
    Str text;
    for(int i=0;i<min(count,32);i++){
        ComPtr<IUIAutomationTextRange> range;
        if(FAILED(ranges->GetElement(i,&range))||!range)continue;
        BSTR value=nullptr;
        if(SUCCEEDED(range->GetText(5001,&value))&&value){
            if(!text.empty())text+=L"\n";
            text.append(value,SysStringLen(value));SysFreeString(value);
        }
        if(text.size()>5000)break;
    }
    if(GetForegroundWindow()!=target||text.find_first_not_of(L" \t\r\n")==Str::npos)return {};
    return text;
}
struct TranslateHint:ToolView{
    HWND source=nullptr;
    bool accepted=false;
    Str toolName(int)override{return L"Translate";}
    void draw(Graphics& g)override{toolChip(*this,g,1,99,{2,2,34,34},true,3);}
    void click(int id)override{accepted=true;finish();}
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
        if(m==WM_TIMER&&w==10){finish();return 0;}
        if(m==WM_TIMER&&w==11&&((GetAsyncKeyState(VK_LBUTTON)<0&&GetCapture()!=h)||GetForegroundWindow()!=source)){
            POINT p;GetCursorPos(&p);RECT r;GetWindowRect(h,&r);
            if(!PtInRect(&r,p)||GetForegroundWindow()!=source)finish();
            return 0;
        }
        track(m,l,w);return View::message(m,w,l);
    }
    bool prompt(HWND target,POINT pt){
        source=target;MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi);
        create(L"Kitski Translate selection",38,38,true,clamp(int(pt.x)+10,int(mi.rcWork.left),int(mi.rcWork.right)-38),
            pt.y>=mi.rcWork.top+52?pt.y-48:pt.y+12);
        SetWindowLongPtrW(h,GWL_EXSTYLE,GetWindowLongPtrW(h,GWL_EXSTYLE)|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW);
        ownedRegion(h,CreateRoundRectRgn(0,0,39,39,13,13),FALSE);
        SetTimer(h,10,4100,nullptr);SetTimer(h,11,100,nullptr);
        ShowWindow(h,SW_SHOWNOACTIVATE);
        MSG m;while(!finished&&nestedMessage(m)){TranslateMessage(&m);DispatchMessageW(&m);}
        return accepted;
    }
};
static void translateSelection(HWND target,bool suggest=false){
    if(!target||!IsWindow(target)){if(!suggest)Translation().start({},nullptr);return;}
    POINT cursor;GetCursorPos(&cursor);
    if(!suggest&&GetForegroundWindow()!=target)SetForegroundWindow(target);
    auto secret=std::make_shared<bool>(false);
    std::packaged_task<Str()> readSelection([target,secret]{
        if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return Str();
        struct Finish{~Finish(){CoUninitialize();}} finish;
        return highlightedText(target,secret.get());
    });
    auto task=readSelection.get_future();
    std::thread(std::move(readSelection)).detach();
    if(task.wait_for(std::chrono::milliseconds(suggest?850:300))!=std::future_status::ready){
        if(!suggest&&GetForegroundWindow()==target)Translation().start({},nullptr);
        return;
    }
    auto selected=task.get();
    if(*secret||GetForegroundWindow()!=target)return;
    if(suggest){
        if(selected.size()>5000||!arabicText(selected)||!TranslateHint().prompt(target,cursor))return;
        SetForegroundWindow(target);
    }
    require(selected.size()<=5000,L"Select a shorter passage.");
    if(!selected.empty()){Translation().start({selected},target);return;}
    Translation().start({},target);
}
