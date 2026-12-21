// Render the actual view without sampling the desktop or opening a browser.
#include "BenchmarkUI.cpp"
int main(){
    instance=GetModuleHandleW(nullptr);OleInitialize(nullptr);
    GdiplusStartupInput setup;ULONG_PTR token;GdiplusStartup(&token,&setup,nullptr);
    {
        ToolTypography type;
        using B=BenchUI::Window;
        B ui;ui.W=456;ui.H=554;ui.extra=true;
        auto draw=[&](B::Page page,Str name){
            ui.hits.clear();ui.page=page;PaintPalette palette(ui.light,ui.look);
            auto image=canvas(ui.W,ui.H);
            {Graphics g(image.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);
             g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);ui.draw(g);}
            savePic(image,Path(L"checks/bench")/(name+L".png"));
        };
        fs::create_directories(L"checks/bench");
        draw(B::Welcome,L"start");
        if(ui.hit(221,425)!=B::Start||ui.hit(378,330)!=B::Extra)return 1;
        Temp fixture;auto root=fixture.root;fs::create_directory(root/L"results");
        Path samples=L"checks/bench/native";
        if(fs::exists(samples/L"report.txt"))fs::copy_file(samples/L"report.txt",root/L"core.txt");
        else ofstream(root/L"core.txt")<<"Windows build 22631 | Sample CPU | 8 logical CPUs\nRAM MiB total/free: 8192/3000 | AC | 1920x1080 at 96 DPI\n"
            "Idle CPU ms per second: 0.000\nBubble sync, 20, 15, 19, 30\nBubble settle, 20, 140, 144, 152\n"
            "Recovered: 38.250 MiB resident, 15 MiB private commit\n";
        if(fs::exists(samples/L"operations.csv"))fs::copy_file(samples/L"operations.csv",root/L"results/operations.csv");
        else ofstream(root/L"results/operations.csv")<<"OCR English,400,0,0\n";
        ui.results.parse(root);ui.results.appendTools(root);
        if(!ui.results.tools||ui.results.summary(false).find(L"Windows build")!=Str::npos)return 2;
        draw(B::ResultsPage,L"summary");
        if(ui.hit(320,419)!=B::Share||ui.hit(100,419)!=B::Save)return 3;
        draw(B::Preview,L"review");
        if(!ui.specs||ui.hit(395,109)!=B::Specs||ui.hit(44,175)!=B::Specs)return 6;
        ui.click(B::Specs);if(ui.specs||ui.results.summary(ui.specs).find(L"Windows build")!=Str::npos)return 7;
        draw(B::Preview,L"review-off");
        ui.click(B::Specs);if(!ui.specs)return 8;
        auto url=Feedback::draft(true,L"Kitski Benchmark 1.2.0",ui.results.summary(true));
        if(url.find(L"Windows%20build")==Str::npos||url.size()>=2000||url.find(L' ')!=Str::npos)return 4;
        if(Feedback::encode(L"& #+?")!=L"%26%20%23%2B%3F")return 5;
        ui.light=true;draw(B::Details,L"timings");
    }
    GdiplusShutdown(token);OleUninitialize();return 0;
}
