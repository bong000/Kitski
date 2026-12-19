// Build using Oryn.UI link command with ToolBench.cpp instead of Tools.cpp.
#define WinMain OrynToolEntry
#include "Tools.cpp"
#undef WinMain
#include <psapi.h>
#include "BenchLimits.hpp"
static Path reportDir;
static int measure(){
    auto dir=reportDir;
    for(auto name:{L"skipped.txt",L"operations-error.txt",L"cutout-bench.log"})
        if(fs::is_regular_file(dir/name))fs::remove(dir/name);
    ofstream out(dir/L"operations.csv");
    if(!out)return 2;
    out<<"operation,ms,ws_MiB,private_MiB\n";
    auto time=[&](Str name,auto fn,int n=1){
        for(int i=0;i<n;i++){
            auto start=Record::seconds();fn();GdiFlush();double elapsed=1000*(Record::seconds()-start);
            PROCESS_MEMORY_COUNTERS_EX m{};GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&m,sizeof m);
            out<<utf8(name)<<","<<elapsed<<","<<m.WorkingSetSize/1048576.<<","<<m.PrivateUsage/1048576.<<endl;
        }
    };
    try{
        Temp work;auto root=work.root;
        auto scene=canvas(1080,640);
        {Graphics g(scene.get());g.Clear(Color(255,222,234,246));SolidBrush c(Color(255,33,55,87));g.FillEllipse(&c,340,100,400,400);
         text(g,L"Oryn meeting 123456789",{100,525,850,84},40,Color::Black,true,true);}
        Path src=root/L"art.png";savePic(scene,src);
        auto optional=[&](Str label,auto fn){
            try{time(label,fn);}catch(...){ofstream(dir/L"skipped.txt",ios::app)<<utf8(label)<<endl;}
        };
        optional(L"OCR English",[&]{
            DWORD rc=99;auto result=Vision::paddle(scene,&rc);
            require(!rc&&!result.body.empty(),L"OCR failed");
        });
        optional(L"Translate EN to AR",[&]{
            atomic<bool> stop{false};runTranslation(L"The next meeting starts at five.",L"en-ar",stop);
        });
        auto batch=[&](Str group,Items files,Str op,Str arg=L"",Pic sig=nullptr){
            time(group+op,[&]{Conversion job;job.files=files;job.arg=arg;job.op=op;job.signature=sig;job.process();},3);
        };
        time(L"Clean link",[&]{cleanURL(L"https://open.spotify.com/track/ex?si=example&utm_source=app");},100);
        time(L"Smart paste",[&]{uniqueLines(L"Sunday\nMonday\nSunday\nMonday");parseColour(L"hsl(120,100%,50%)");},100);
        Items names={root/L"a.txt",root/L"b.txt"};for(auto& p:names)writeText(p,L"test");
        auto plan=renamePlan(names,L"New-{n}",L"",L"",2);
        time(L"Rename 2 and undo",[&]{moveBatch(names,plan);moveBatch(plan,names);},5);
        time(L"QR encode and scan",[&]{Vision::scan(Vision::qr(L"https://example.org/oryn"));},5);
        time(L"SHA256",[&]{hashFile(src);},10);
        time(L"Clipboard PNG encode",[&]{ClipEntry e;e.encode(scene);},5);
        ClipEntry item;item.encode(scene);
        time(L"Clipboard PNG decode",[&]{item.decode();},5);
        time(L"Clipboard shrink",[&]{fitClipboardPNG(item,item.png.size()/2);},3);
        Shelf shelf;shelf.paths={src,names[0],names[1]};shelf.W=Shelf::shelfWidth;shelf.H=shelf.preferredHeight();
        auto view=canvas(shelf.W,shelf.H);
        time(L"Shelf 3 files paint",[&]{Graphics g(view.get());g.SetSmoothingMode(SmoothingModeAntiAlias);shelf.hits.clear();shelf.draw(g);},15);
        Lecture lecture;auto bar=canvas(lecture.barWidth,lecture.barHeight);
        time(L"Annotate toolbar paint",[&]{Graphics g(bar.get());g.SetSmoothingMode(SmoothingModeAntiAlias);lecture.hits.clear();lecture.draw(g);},20);
        Capture c;c.desktop=scene;c.W=1080;c.H=640;c.monitor={0,0,1080,640};c.select({55,50,960,520});
        time(L"Capture crop",[&]{auto image=c.flatten();},12);
        auto screen=canvas(1080,640);
        time(L"Capture full paint",[&]{Graphics g(screen.get());g.SetSmoothingMode(SmoothingModeAntiAlias);c.hits.clear();c.draw(g);},12);
        time(L"Capture record controls",[&]{c.video=true;Graphics g(screen.get());c.hits.clear();c.toolbar(g);},12);
        for(Str op:{L"PNG",L"JPG",L"TIFF",L"BMP",L"WebP",L"AVIF",L"Resize",L"Rotate",L"Mirror",L"Mono",L"Compress",L"Collage",L"PDF",L"ZIP"})
            batch(L"Image ",op==L"Collage"||op==L"PDF"?Items{src,src}:Items{src},op,op==L"Resize"?L"480":L"0.013");
        try{batch(L"Image ",{src},L"Cutout");}catch(const Str& e){writeText(dir/L"cutout-bench.log",e);}
        Conversion pdf;pdf.files={src,src};pdf.op=L"PDF";pdf.process();auto file=pdf.outputs.front().temp;
        time(L"Quick Look PDF first page",[&]{PDF::Doc doc(file);doc.render(0);},5);
        for(Str op:{L"Merge",L"Pages",L"Sign",L"Text",L"Split",L"Images",L"PNG",L"JPG",L"Contact",L"Rotate"})
            batch(L"PDF ",op==L"Merge"?Items{file,file}:Items{file},op,L"2,1",scene);
        auto json=root/L"input.json";writeText(json,L"{\"task\":\"Oryn\"}");
        for(Str op:{L"Format",L"Minify"})batch(L"JSON ",{json},op);
        optional(L"Record 60 synthetic 1080p frames",[&]{
            Record::Surface dib;dib.init(1920,1080,true);
            Record::Encoder encoder;
            memset(dib.pixels,0,1920*1080*4);
            encoder.open(root/L"recording.mp4",1920,1080,30,dib.pixels);
            for(int n=0;n<60;n++){
                memset(static_cast<void*>((BYTE*)dib.pixels+n*16*1920*4),n*4,16*1920*4);
                encoder.send(dib.pixels,1920*1080*4);
            }
            require(encoder.finish(),L"Encoder failed");
        });
        auto clip=root/L"clip.mp4";
        require(!run(L"ffmpeg",{L"-v",L"error",L"-f",L"lavfi",L"-i",L"testsrc2=s=640x480:d=3",L"-f",L"lavfi",L"-i",L"sine=duration=3",clip}),L"Generate clip");
        for(Str op:{L"MP4",L"MOV",L"GIF",L"MP3",L"WAV",L"M4A",L"Compress",L"Speed",L"Trim",L"Silent",L"Reverse",L"Mirror",L"Rotate"})
            batch(L"Video ",{clip},op,op==L"Compress"?L"0.10":op==L"Trim"?L"0,1":L"1.25");
        auto wav=root/L"tone.wav";ff(clip,{L"-vn"},wav);
        for(Str op:{L"MP3",L"M4A",L"FLAC",L"Level",L"Compress",L"Trim",L"Speed",L"Reverse"})batch(L"Audio ",{wav},op,op==L"Compress"?L"0.022":op==L"Trim"?L"0,1":L"1.25");
        return 0;
    }catch(const Str& e){writeText(dir/L"operations-error.txt",e);}catch(const exception& e){writeText(dir/L"operations-error.txt",wide(e.what()));}
    return 1;
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR,int){
    int argc=0;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);
    Str profile=argc==2?args[1]:L"native";LocalFree(args);
    if(argc>2||!BenchLimits::apply(profile))return 3;
    reportDir=fs::current_path()/L"checks"/L"bench"/profile;
    fs::create_directories(reportDir);
    instance=inst;SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    home=fs::current_path()/L"release";OleInitialize(nullptr);
    GdiplusStartupInput startup;ULONG_PTR token;GdiplusStartup(&token,&startup,nullptr);
    auto typeEngine=make_unique<ToolTypography>();
    int result=measure();typeEngine.reset();GdiplusShutdown(token);OleUninitialize();return result;
}
