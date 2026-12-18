// Exercise native sheet drawing and cleanup without showing any test window.
#define WinMain ToolsEntry
#include "Tools.cpp"
#undef WinMain
#include <iostream>
struct Probe:View{
    int picked=-1;
    void draw(Graphics& g) override{
        btn(g,7,L"Choose files",{12,12,180,40},true);
        text(g,L"English  \u2192  Arabic",{16,65,240,40},15);
    }
    void click(int i)override{picked=i;}
};
static int checksHidden(){
    Office::inspectPackage(fs::absolute(L"checks/hyperlink.docx"));
    try{Office::inspectPackage(fs::absolute(L"checks/image.docx"));return 12;}
    catch(const Str& e){if(e.find(L"external resources")==Str::npos)throw;}
    std::cout<<"Office relationship filtering OK\n";
    ToolTypography type;
    Probe v;v.create(L"Oryn probe",280,124);
    v.animating=true;
    for(int dpi:{96,120,144,192,96}){
        RECT r{};GetWindowRect(v.h,&r);v.changeDpi(dpi,r);
        if(v.W!=280||v.H!=124)return 1;
        HDC dc=GetDC(v.h);v.paintSheet(dc);ReleaseDC(v.h,dc);
        if(v.frameW!=MulDiv(280,dpi,96)||v.frameH!=MulDiv(154,dpi,96))return 2;
        v.picked=-1;SendMessageW(v.h,WM_LBUTTONUP,0,MAKELPARAM(v.px(174),v.px(30+36)));
        if(v.picked!=7)return 3;
        BITMAP bmp{};GetObjectW(v.frameBmp,sizeof bmp,&bmp);GdiFlush();
        if(!bmp.bmBits)return 4;
        ofstream("checks/dpi"+to_string(dpi)+".bgra",ios::binary).write((char*)bmp.bmBits,v.frameW*v.frameH*4);
    }
    std::cout<<"DPI render and hit targets OK\n";
    WNDCLASSW c{};c.hInstance=instance;c.lpszClassName=L"Oryn.TestInk";c.lpfnWndProc=Lecture::canvasProc;RegisterClassW(&c);
    auto resources=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    for(int i=0;i<30;i++){
        HWND overlay=nullptr;
        try{
            Lecture a;overlay=a.overlay=CreateWindowExW(WS_EX_TOOLWINDOW,c.lpszClassName,L"",WS_POPUP,0,0,2,2,nullptr,nullptr,instance,&a);
            if(!overlay)return 5;
            a.layer=CreateCompatibleDC(nullptr);a.bitmap=CreateBitmap(2,2,1,32,nullptr);a.old=(HBITMAP)SelectObject(a.layer,a.bitmap);
            throw 1;
        }catch(int){}
        if(IsWindow(overlay))return 6;
    }
    if(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)!=resources)return 7;
    std::cout<<"Live Ink exception cleanup OK\n";
    std::vector<BYTE> bytes{1,2,3,4,5};
    auto encrypted=protect(bytes,true,true);
    if(protect(encrypted,false,true)!=bytes)return 8;
    try{protect(encrypted,false);return 9;}catch(const Str&){}
    Temp t;auto file=t.root/L"sample.json";writeText(file,L"{\"ok\":true}");
    if(Child::quote(L"D:\\")!=L"\"D:\\\\\"")return 10;
    if(run(L"where",{L"cmd.exe"},t.root/L"out.txt")||!fs::file_size(t.root/L"out.txt"))return 11;
    std::cout<<"DPAPI separation, quoting and restricted subprocess output OK\n";
    return 0;
}
int main(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    instance=GetModuleHandleW(nullptr);home=fs::current_path();OleInitialize(nullptr);
    GdiplusStartupInput input;ULONG_PTR gd;GdiplusStartup(&gd,&input,nullptr);
    int code=90;
    try{code=checksHidden();}catch(const Str& e){std::wcerr<<e<<std::endl;}
    GdiplusShutdown(gd);OleUninitialize();return code;
}
