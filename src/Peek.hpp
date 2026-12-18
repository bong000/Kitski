#pragma once
// No screen captures or focus changes. Only a held peek listens for wheel input.
namespace Peek {
constexpr UINT motionId=81,releaseId=82,wheelMsg=Protocol::PeekWheel;
struct Layer{
    HWND h=nullptr;DWORD pid=0,tid=0,flags=0;
    COLORREF key=0;BYTE original=255,shown=255;
    bool added=false;
    bool same()const{
        DWORD owner=0;return h&&GetWindowThreadProcessId(h,&owner)==tid&&owner==pid;
    }
    bool set(BYTE a){
        if(!same()||!(GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_LAYERED))return false;
        if(!SetLayeredWindowAttributes(h,key,a,flags|LWA_ALPHA))return false;
        shown=a;return true;
    }
    void restore(){
        if(!same())return;
        auto style=GetWindowLongPtrW(h,GWL_EXSTYLE);
        if(!(style&WS_EX_LAYERED))return;
        if(added){
            SetLayeredWindowAttributes(h,0,255,LWA_ALPHA);
            SetWindowLongPtrW(h,GWL_EXSTYLE,style&~WS_EX_LAYERED);
            RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME|RDW_ALLCHILDREN);
        }else SetLayeredWindowAttributes(h,key,original,flags);
    }
    bool attach(HWND target){
        h=target;tid=GetWindowThreadProcessId(h,&pid);
        if(!tid)return false;
        auto style=GetWindowLongPtrW(h,GWL_EXSTYLE);
        added=!(style&WS_EX_LAYERED);
        if(added){
            SetLastError(0);
            if(!SetWindowLongPtrW(h,GWL_EXSTYLE,style|WS_EX_LAYERED)&&GetLastError())return false;
        }else{
            // Per-pixel layered windows cannot safely accept constant alpha.
            if(!GetLayeredWindowAttributes(h,&key,&original,&flags))return false;
            if(!(flags&LWA_ALPHA))original=255;
        }
        if(!set(original)){restore();return false;}
        return true;
    }
    float from=1;
};
static std::vector<Layer> stack;
static bool held=false,motion=true;
static int depth=0,delta=0;
static float amount=.15f;
static double start=0;
static HHOOK wheelHook=nullptr;
static bool eligible(HWND h){
    if(!h||!IsWindowVisible(h)||IsIconic(h)||h==GetDesktopWindow()||h==GetShellWindow())return false;
    DWORD pid=0;GetWindowThreadProcessId(h,&pid);
    if(pid==GetCurrentProcessId())return false;
    DWORD cloak=0;DwmGetWindowAttribute(h,DWMWA_CLOAKED,&cloak,sizeof cloak);
    wchar_t cls[128]{};GetClassNameW(h,cls,128);
    return !cloak&&!(GetWindowLongPtrW(h,GWL_EXSTYLE)&(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_NOREDIRECTIONBITMAP))
        &&wcscmp(cls,L"Shell_TrayWnd")&&wcscmp(cls,L"Shell_SecondaryTrayWnd")&&wcscmp(cls,L"WorkerW")
        &&wcscmp(cls,L"Progman")&&wcscmp(cls,L"Windows.UI.Core.CoreWindow")&&wcsncmp(cls,L"Oryn.",5);
}
static void stopInput(){
    if(wheelHook)UnhookWindowsHookEx(wheelHook);
    wheelHook=nullptr;held=false;KillTimer(host,releaseId);
}
static void reset(){
    stopInput();DockMotion::end(host,motionId);
    for(auto& a:stack)a.restore();
    stack.clear();depth=0;delta=0;
}
static void tick(){
    double t=motion?std::min(1.,(DockMotion::now()-start)/124.):1.;
    float blend=float(t*t*(3-2*t));
    for(int i=0;i<int(stack.size());i++){
        auto& a=stack[i];
        float target=i<depth?amount*a.original:a.original;
        BYTE next=BYTE(std::round(a.from+(target-a.from)*blend));
        if(next!=a.shown&&!a.set(next)){reset();return;}
    }
    if(t>=1){
        DockMotion::end(host,motionId);
        while(int(stack.size())>depth){stack.back().restore();stack.pop_back();}
    }
}
static void animate(){
    start=DockMotion::now();
    for(auto& a:stack)a.from=a.shown;
    if(!motion||!DockMotion::begin(host,motionId)){start-=130;tick();}
}
static void release(){
    stopInput();depth=0;animate();
}
static LRESULT CALLBACK wheel(int code,WPARAM msg,LPARAM data){
    if(code==HC_ACTION&&held&&msg==WM_MOUSEWHEEL&&(GetAsyncKeyState(Keys::get(Protocol::Peek).value&255)&0x8000)){
        auto e=reinterpret_cast<MSLLHOOKSTRUCT*>(data);
        PostMessageW(host,wheelMsg,WPARAM(short(HIWORD(e->mouseData))),GetAsyncKeyState(Keys::get(Protocol::Peek).value&(MOD_SHIFT<<8)?VK_CONTROL:VK_SHIFT)<0);
        return 1;
    }
    return CallNextHookEx(nullptr,code,msg,data);
}
static void scroll(int d,bool deep){
    if(!held||depth==0)return;
    delta+=d;int steps=delta/WHEEL_DELTA;delta%=WHEEL_DELTA;if(!steps)return;
    if(!deep)amount=std::clamp(amount+steps*.05f,.05f,.95f);
    else if(steps>0)depth=std::max(1,depth-1);
    else if(depth<int(stack.size()))++depth;
    else if(depth<8){
        RECT r{};GetWindowRect(stack.front().h,&r);
        POINT anchor{(r.left+r.right)/2,(r.top+r.bottom)/2};
        int limit=256;
        for(HWND next=GetWindow(stack.back().h,GW_HWNDNEXT);next&&limit--;next=GetWindow(next,GW_HWNDNEXT)){
            RECT b{};
            if(!eligible(next)||!GetWindowRect(next,&b)||!PtInRect(&b,anchor))continue;
            if(std::any_of(stack.begin(),stack.end(),[&](auto& a){return a.h==next;}))continue;
            Layer a;if(a.attach(next)){stack.push_back(a);++depth;break;}
        }
    }
    animate();
}
static void begin(HWND target,bool hold){
    if(depth){release();return;}
    reset();
    Layer a;
    if(!eligible(target)||!a.attach(target)){note(L"Peek isn't available for this window.");return;}
    stack.push_back(a);depth=1;held=hold;amount=.15f;
    BOOL enabled=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0);motion=enabled;
    if(hold){
        if(!SetTimer(host,releaseId,16,nullptr)){reset();return;}
        wheelHook=SetWindowsHookExW(WH_MOUSE_LL,wheel,GetModuleHandleW(nullptr),0);
    }
    animate();
}
static void poll(){
    if(held&&(!(GetAsyncKeyState(Keys::get(Protocol::Peek).value&255)&0x8000)||stack.empty()||stack.front().h!=GetForegroundWindow()||
        IsIconic(stack.front().h)))release();
}
}
