// Headless integration tests. No visible windows, real user files or clipboard.
#define WinMain OrynToolEntry
#include "Tools.cpp"
#undef WinMain
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR,int){
    instance=inst;SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    home=fs::current_path()/L"release";OleInitialize(nullptr);
    GdiplusStartupInput startup;ULONG_PTR token;GdiplusStartup(&token,&startup,nullptr);
    auto typeEngine=make_unique<ToolTypography>();
    int result=1;ofstream log("checks/shield.log");
    try{
        Temp tmp;
        Items files;
        for(int i=0;i<9;++i){
            files.push_back(tmp.root/(L"photo"+to_wstring(i)+L".txt"));writeText(files.back(),L"test");
        }
        Batch b;b.prepare(files);
        require(b.dest==files,L"Default names changed");
        SetWindowTextW(b.edits[4],L"Custom");
        require(b.dest[1].filename()==L"Custom.txt"&&b.dest[0]==files[0],L"Individual names");
        SetWindowTextW(b.edits[0],L"Album-{n}");
        require(b.dest[1].filename()==L"Custom.txt"&&b.dest[0].filename()==L"Album-01.txt",L"Mixed names");
        b.scrollTo(2);SetWindowTextW(b.edits[9],L"Last");b.scrollTo(0);
        require(b.field(4)==L"Custom"&&b.dest.back().filename()==L"Last.txt",L"Scroll");
        SetWindowTextW(b.edits[4],L"Last");require(!b.error.empty(),L"Conflict not caught");
        b.click(11);require(b.error.empty()&&b.dest[1].filename()==L"Album-02.txt",L"Reset name");
        b.click(1);require(b.applied&&fs::exists(tmp.root/L"Last.txt"),L"Apply failed");
        b.click(1);require(!b.applied&&fs::exists(files.back()),L"Undo failed");
        Batch one;one.prepare({files[0]});SetWindowTextW(one.edits[3],L"Single");
        one.click(1);require(fs::exists(tmp.root/L"Single.txt"),L"Single file");one.click(1);
        log<<"Individual, mixed pattern, scrolling, duplicate, reset, apply, undo passed"<<endl;
        auto slide=canvas(750,320);
        {Graphics g(slide.get());g.Clear(Color::White);text(g,L"ORBIT TEST 123456789",{10,10,730,145},46,Color::Black);
          text(g,L"Public information",{10,180,730,120},40,Color::Black);}
        auto png=tmp.root/L"Example.png",pdf=tmp.root/L"Example.pdf";savePic(slide,png);
        {PDF::Doc doc;doc.insert(slide);doc.insert(slide);doc.save(pdf);}
        ConvertPanel p;p.W=688;p.H=512;p.job.files={png,pdf};p.job.op=L"Shield";p.done=true;
        auto& j=p.job;
        j.process();require(j.outputs.size()==2&&j.outputs[1].pages==2,L"Shield baseline");
        p.preview();
        require(p.after&&!p.before,L"Unexpected image preview");
        auto source=load(png);Color expected,actual;
        for(int y=0;y<320;y+=3)for(int x=0;x<750;x+=3){
            source->GetPixel(x,y,&expected);p.after->GetPixel(x,y,&actual);
            require(expected.GetValue()==actual.GetValue(),L"Image content changed");
        }
        auto view=canvas(p.W,p.H);{Graphics g(view.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);p.draw(g);}
        savePic(view,home/L"checks/Shield.png");
        p.click(4);p.click(11);require(j.outputs[1].page==1&&p.after,L"PDF navigation");
        PDF::Doc out(j.outputs[1].temp);require(out.count()==2,L"PDF page count");
        j.save();require(fs::exists(j.outputs[1].dest)&&fs::exists(png)&&fs::exists(pdf),L"Save failed");
        log<<"PNG pixels preserved, PDF flatten, page preview and save passed"<<endl;result=0;
    }catch(Str& e){log<<utf8(e)<<endl;}catch(exception& e){log<<e.what()<<endl;}
    typeEngine.reset();GdiplusShutdown(token);OleUninitialize();return result;
}
