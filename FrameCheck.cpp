#include "Studio.hpp"
static void pumpFor(int ms){
    auto until=GetTickCount64()+ms;
    while(GetTickCount64()<until){
        MSG m;
        while(PeekMessageW(&m,0,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
        MsgWaitForMultipleObjects(0,nullptr,FALSE,8,QS_ALLINPUT);
    }
    DwmFlush();
}
int main(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    instance=GetModuleHandleW(nullptr);OleInitialize(nullptr);
    GdiplusStartupInput input;ULONG_PTR token;GdiplusStartup(&token,&input,nullptr);
    WNDCLASSW wc{};wc.lpfnWndProc=DefWindowProcW;wc.lpszClassName=L"Oryn.FrameCheck";wc.hInstance=instance;
    wc.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);RegisterClassW(&wc);
    HWND backing=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"",WS_POPUP|WS_VISIBLE,50,50,580,330,0,0,instance,nullptr);
    auto sample=canvas(470,6*44);
    ofstream log("checks/fade.log");
    for(int i=0;i<3;i++){
        struct Sample:View{void draw(Graphics& g)override{
            SolidBrush paper(Color::White);g.FillRectangle(&paper,22,0,W-44,H);
        }} v;
        v.create(L"Oryn frame check",470,170,false,0,0,i==2);
        if(!i)SetWindowLongW(v.h,GWL_STYLE,WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN);
        SetWindowPos(v.h,HWND_TOPMOST,100,100,470,200,SWP_FRAMECHANGED);
        v.show();ShowWindow(v.h,SW_SHOW);SetForegroundWindow(v.h);pumpFor(330);
        for(int j=0;j<2;j++){
            if(j){
                SendMessageW(v.h,WM_LBUTTONUP,0,MAKELPARAM(470-(i==2?83:51),15));pumpFor(305);
                if(!IsIconic(v.h))return 2;
                ShowWindow(v.h,SW_RESTORE);pumpFor(340);
            }
            RECT r;GetWindowRect(v.h,&r);
            POINT pt{r.left+220,r.top+11};if(WindowFromPoint(pt)!=v.h||IsIconic(v.h))return 30+2*i+j;
            HDC dc=GetDC(nullptr);
            {Graphics g(sample.get());auto target=g.GetHDC();
            BitBlt(target,0,(i*2+j)*44,470,44,dc,r.left,r.top,SRCCOPY|CAPTUREBLT);g.ReleaseHDC(target);}
            ReleaseDC(nullptr,dc);
        }
        v.close();
        for(int k=0;k<12;k++){
            pumpFor(8);
            HDC screen=GetDC(nullptr);
            auto read=[&](int x,int y){return int(GetRValue(GetPixel(screen,x+100,y+100)));};
            log<<i<<" "<<v.visibility<<" "<<read(235,125)<<" "<<read(40,125)<<" "<<read(20,12)<<" "<<read(6,125)<<endl;
            ReleaseDC(nullptr,screen);
        }
        pumpFor(180);if(!v.finished)return 4;
    }
    DestroyWindow(backing);
    savePic(sample,L"release/checks/Frames.png");
    return 0;
}
