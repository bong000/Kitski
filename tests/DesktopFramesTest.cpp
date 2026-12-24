// Interactive Windows test: show a colour patch and verify the cropped GPU
// readback. No desktop images are written to disk.
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <dwmapi.h>
#include <cstdio>
#include "DesktopFrames.hpp"

int main(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Record::DesktopFrames frames;
    // An odd row pitch exercises padding in mapped textures.
    constexpr int width=62,height=46;
    if(!frames.open(51,49,width,height)){
        puts("GPU capture unavailable on this display.");
        return 77;
    }
    HWND patch=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOPMOST|WS_EX_TOOLWINDOW,
        L"STATIC",L"",WS_POPUP,40,40,96,96,nullptr,nullptr,nullptr,nullptr);
    if(!patch)return 1;
    ShowWindow(patch,SW_SHOWNOACTIVATE);
    HDC dc=GetDC(patch);
    RECT area{0,0,96,96};
    DWORD pixels[width*height]{};
    int seen=0;
    for(int i=0;i<6;i++){
        int blue=i%2?180:80;
        SetDCBrushColor(dc,RGB(45,90,blue));
        FillRect(dc,&area,(HBRUSH)GetStockObject(DC_BRUSH));
        GdiFlush();
        for(int attempt=0;attempt<12;attempt++){
            DwmFlush();
            bool changed=false;
            if(!frames.read(pixels,changed))return 2;
            int count=0;
            for(auto pixel:pixels)if(abs(int(pixel&255)-blue)<12)++count;
            if(changed&&count>width*height*3/4){++seen;break;}
        }
    }
    ReleaseDC(patch,dc);DestroyWindow(patch);
    printf("%d/6 colour transitions captured\n",seen);
    return seen==6?0:3;
}
