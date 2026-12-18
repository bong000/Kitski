// No test windows by default. Pass --visual explicitly to exercise PDF closing.
#define WinMain OrynToolEntry
#include "Tools.cpp"
#undef WinMain
#include "PreviewCheck.hpp"
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR cmd,int){
    instance=inst;SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    home=fs::current_path()/L"release";OleInitialize(nullptr);
    GdiplusStartupInput startup;ULONG_PTR token;GdiplusStartup(&token,&startup,nullptr);
    auto typeEngine=make_unique<ToolTypography>();
    int result=1;
    if(!strcmp(cmd,"--visual"))result=previewCheck();
    else try{
        Temp tmp;auto file=tmp.root/L"test.png";
        auto src=canvas(960,540);
        {Graphics g(src.get());g.Clear(Color(255,35,89,214));}
        savePic(src,file);
        Conversion job;job.files={file};job.op=L"WebP";job.process();
        require(job.outputs.size()==1,L"No output");
        auto dst=job.outputs[0].temp;
        ifstream f(dst,ios::binary);char data[12]{};
        require(f.read(data,12)&&!memcmp(data,"RIFF",4)&&!memcmp(data+8,"WEBP",4),L"WebP missing");
        auto decoded=load(dst);
        require(decoded->GetWidth()==960&&decoded->GetHeight()==540,L"Size mismatch");
        result=0;
    }catch(...){result=2;}
    typeEngine.reset();GdiplusShutdown(token);OleUninitialize();return result;
}
