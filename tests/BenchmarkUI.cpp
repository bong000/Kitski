#define ORYN_PORTABLE_BENCH
#include "ToolBench.cpp"
#include "Glacier.hpp"
#include "Feedback.hpp"
#include <commdlg.h>
int WINAPI runBenchmark(HINSTANCE);

// Exercise the production frame scheduler with synthetic ink. Do not load a saved signature.
int benchmarkSheets(HINSTANCE inst,bool quick,ostream& report){
    instance=inst;
    GdiplusStartupInput startup;ULONG_PTR token{};
    if(GdiplusStartup(&token,&startup,nullptr)!=Ok)return 4;
    int result=0;
    try{
        ToolTypography type;
        vector<double> start,opening,closing,resize,settled;
        struct Sheet:SignPad{
            double began=0,last=0;
            bool previousClose=false,cancel=false;
            vector<double> open,exit;
            double activation=0;
            void exitFrame(BYTE alpha)override{
                double now=frameTime();
                if(!closing&&!alpha)return;
                if(!last)activation=now-began;
                else if(previousClose==closing)(closing?exit:open).push_back(now-last);
                last=now;previousClose=closing;
            }
            LRESULT message(UINT m,WPARAM w,LPARAM l)override{
                if(m==WM_CLOSE||(m==WM_KEYDOWN&&w==VK_ESCAPE)){cancel=true;finish();return 0;}
                if(m==WM_TIMER&&w==97){
                    if(!animating){KillTimer(h,97);View::close();}
                    return 0;
                }
                return View::message(m,w,l);
            }
        };
        for(int n=0;n<(quick?1:3);++n){
            Sheet v;v.create(L"Kitski Benchmark",470,268,false,0,0,true);
            v.flow.linked=false;
            v.sig=canvas(860,280);v.marked=true;
            {Graphics g(v.sig.get());Pen pen(Color(255,33,83,132),5);
             g.DrawBezier(&pen,110,180,360,-110,380,340,730,110);}
            if(!n)report<<"Tool display: "<<v.refreshHz(v.h)<<" Hz, "<<GetDpiForWindow(v.h)<<" DPI\r\n";
            v.began=v.frameTime();v.show();
            require(SetTimer(v.h,97,180,nullptr)!=0,L"Window timer");
            v.loop();
            if(v.cancel||!v.finished){result=5;break;}
            if(v.activation)start.push_back(v.activation);
            opening.insert(opening.end(),v.open.begin(),v.open.end());
            closing.insert(closing.end(),v.exit.begin(),v.exit.end());
            // Use the same DPI-scaled DIB and preview path as a real resize.
            // Calling draw() alone bypasses fastPreview and times the final
            // bicubic pass on every intermediate size.
            v.moving=true;
            HDC dc=CreateCompatibleDC(nullptr);
            BITMAPINFO info{};
            info.bmiHeader={sizeof(BITMAPINFOHEADER),v.px(590),-v.px(388+v.header),1,32,BI_RGB};
            void* bits=nullptr;
            HBITMAP target=dc?CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0):nullptr;
            if(!target){if(dc)DeleteDC(dc);result=4;break;}
            auto old=SelectObject(dc,target);
            if(!old){DeleteObject(target);DeleteDC(dc);result=4;break;}
            for(int i=0;i<24;++i){
                int d=min(i,24-i)*10;v.W=470+d;v.H=268+d;v.hits.clear();
                double t=v.frameTime();v.paintSheet(dc);GdiFlush();
                resize.push_back(v.frameTime()-t);
            }
            v.moving=false;v.View::dirty=true;
            double t=v.frameTime();v.paintSheet(dc);GdiFlush();
            settled.push_back(v.frameTime()-t);
            SelectObject(dc,old);DeleteObject(target);DeleteDC(dc);
        }
        auto record=[&](const char* name,vector<double>& values){
            if(values.empty())return;
            sort(values.begin(),values.end());size_t count=values.size();
            report<<name<<", "<<count<<", "<<values[(count-1)/2]<<", "<<values[size_t(ceil(.95*count))-1]<<", "<<values.back()<<"\r\n";
        };
        record("Tool first visible update",start);record("Tool opening gap",opening);
        record("Tool closing gap",closing);record("Signature resize draw",resize);
        record("Signature final redraw",settled);
    }catch(...){result=4;}
    GdiplusShutdown(token);return result;
}

namespace BenchUI {
static Path self;
static string read(const Path& p){
    ifstream file(p,ios::binary);return {istreambuf_iterator<char>(file),{}};
}
static string number(double value){
    ostringstream s;s<<fixed<<setprecision(value<1?3:value<10?2:1)<<value;return s.str();
}
struct Results {
    string raw,cpu,display,skipped;
    vector<pair<string,string>> rows;
    map<string,string> values;
    unsigned tools=0;
    static string label(string name){
        for(auto pair:vector<pair<string,string>>{{" busy animation gap"," frame gap under load"},
            {" busy sync"," response under load"},{" busy settle"," opening under load"},
            {" busy submit"," draw under load"},{" submit"," first draw"},{" sync"," response"},
            {" settle"," opening"},{" animation gap"," frame gap"}}){
            if(name.size()>=pair.first.size()&&name.compare(name.size()-pair.first.size(),pair.first.size(),pair.first)==0)
                return name.substr(0,name.size()-pair.first.size())+pair.second;
        }
        return name;
    }
    void add(string label,string value){
        rows.emplace_back(label,value);values[label]=value;
    }
    void parse(Path root){
        raw=read(root/L"core.txt");
        double idleMs=0;
        istringstream input(raw);string line;
        while(getline(input,line)){
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            if(line.find("Windows build ")==0)cpu=line;
            if(line.find("RAM MiB")==0){
                auto divider=line.find(" | ");
                display="RAM: "+line.substr(20,line.find('/',20)-20)+" MiB";
                if(divider!=string::npos)display+=line.substr(divider);
            }
            if(line.find("Tool display: ")==0)display+="\n"+line;
            if(line.find("Recovered: ")==0)add("Memory after test",number(stod(line.substr(11)))+" MiB");
            if(line.find("Idle CPU")==0)idleMs=stod(line.substr(line.find(": ")+2));
            auto pos=line.find(", ");if(pos==string::npos)continue;
            auto tail=line.substr(pos);replace(tail.begin(),tail.end(),',',' ');
            int count;double median,p95,peak;istringstream data(tail);
            if(data>>count>>median>>p95>>peak){
                auto key=line.substr(0,pos);
                add(key,number(median)+" ms");values[key+" p95"]=number(p95)+" ms";
                if(key=="Tool opening gap"||key=="Tool closing gap"||key=="Signature resize draw"||key=="Bubble animation gap"||key=="Bubble busy animation gap"){
                    rows.emplace_back(key+" p95",values[key+" p95"]);add(key+" max",number(peak)+" ms");
                }
            }
        }
        ostringstream idleText;
        idleText<<fixed<<setprecision(2)<<idleMs/(10*max<DWORD>(1,GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)))<<"%";
        add("Idle CPU",idleText.str());
        require(values.count("Bubble sync")&&values.count("Bubble settle"),L"Incomplete test");
    }
    void appendTools(Path root){
        auto data=read(root/L"results/operations.csv");
        skipped=read(root/L"results/skipped.txt");
        raw+="\r\nTool samples\r\n"+data;
        if(!skipped.empty())raw+="\r\nSkipped or failed\r\n"+skipped;
        istringstream input(data);string line;map<string,vector<double>> samples;
        while(getline(input,line)){
            auto comma=line.find(',');double ms;
            if(comma!=string::npos&&istringstream(line.substr(comma+1))>>ms)
                samples[line.substr(0,comma)].push_back(ms);
        }
        for(auto& [label,list]:samples){
            sort(list.begin(),list.end());add(label,number(list[(list.size()-1)/2])+" ms");
        }
        tools=unsigned(samples.size());
        istringstream missing(skipped);
        while(getline(missing,line))if(!line.empty())add(line,"Skipped");
    }
    Str summary(bool specs){
        string s="Kitski Benchmark 1.2.0\n";
        for(auto key:{"Bubble sync","Bubble sync p95","Bubble settle","Bubble busy animation gap p95","Tool opening gap max","Tool closing gap max","Signature resize draw p95","Memory after test","Idle CPU","Capture full paint","Image Cutout","OCR English","Video GIF"})
            if(values.count(key)){
                string k=key;
                if(k.size()>4&&k.substr(k.size()-4)==" p95")k=label(k.substr(0,k.size()-4))+" p95";
                else k=label(k);
                s+=k+": "+values[key]+"\n";
            }
        if(specs)s+=cpu+"\n"+display+"\n";
        return wide(s);
    }
};
struct Window:View {
    Glacier::Mark foxMark;
    enum Page {Welcome,Core,Extended,ResultsPage,Details,Preview,Error} page=Welcome;
    enum Action {Start=101,Extra,Cancel,Save,Share,Issue,More,Back,Prev,Next,Send,Specs,Retry};
    Results results;
    bool extra=false,specs=true;
    Str status;
    int offset=0,focus=-1;
    float entrance=1;
    ULONGLONG began=0,entered=0;
    unique_ptr<Temp> scratch;
    HANDLE child=nullptr,job=nullptr;
    void stop(){
        if(h)KillTimer(h,4);
        if(job){CloseHandle(job);job=nullptr;}
        if(child){WaitForSingleObject(child,1000);CloseHandle(child);child=nullptr;}
    }
    ~Window(){stop();}
    void go(Page next){
        page=next;hover=focus=-1;status.clear();entered=GetTickCount64();
        entrance=motion&&next!=Details&&next!=Preview&&next!=Core&&SetTimer(h,2,15,nullptr)?0.f:1.f;repaint();
    }
    void start(bool tools){
        if(!tools){results={};scratch=make_unique<Temp>();specs=true;}
        job=CreateJobObjectW(nullptr,nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        require(job&&SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof limits),L"Job");
        Str cmd=L"\""+self.wstring()+L"\" "+(tools?L"--extended":L"--run native core.txt");
        STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};
        require(CreateProcessW(self.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED|CREATE_NO_WINDOW,
                nullptr,scratch->root.c_str(),&si,&pi),L"Worker");
        child=pi.hProcess;
        bool ok=AssignProcessToJobObject(job,child)&&ResumeThread(pi.hThread)!=DWORD(-1);
        CloseHandle(pi.hThread);
        if(!ok)TerminateProcess(child,1);
        require(ok&&SetTimer(h,4,100,nullptr),L"Worker start");
        began=GetTickCount64();go(tools?Extended:Core);
        if(!tools)ShowWindow(h,SW_HIDE);
    }
    void restore(){ShowWindow(h,SW_SHOW);SetForegroundWindow(h);repaint();}
    void fail(){stop();scratch.reset();go(Error);restore();}
    void poll(){
        if(!child)return;
        if(GetTickCount64()-began>360000){fail();return;}
        if(WaitForSingleObject(child,0)!=WAIT_OBJECT_0){
            if(page==Extended)repaint();
            return;
        }
        DWORD code=1;GetExitCodeProcess(child,&code);stop();
        if(page==Core){
            if(code==5){scratch.reset();go(Welcome);restore();return;}
            if(code){fail();return;}
            results.parse(scratch->root);
            if(extra){start(true);restore();return;}
        }else results.appendTools(scratch->root);
        scratch.reset();go(ResultsPage);
        if(code)status=L"Tool test interrupted. Showing partial results.";
        restore();
    }
    void save(){
        wchar_t path[MAX_PATH]=L"Kitski-benchmark.txt";
        OPENFILENAMEW d{sizeof d};d.hwndOwner=h;d.lpstrFile=path;d.nMaxFile=MAX_PATH;d.lpstrDefExt=L"txt";
        d.lpstrFilter=L"Text report\0*.txt\0";d.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
        if(!GetSaveFileNameW(&d))return;
        ofstream file(Path(path),ios::binary);file<<results.raw;file.close();
        status=file?L"Report saved":L"Could not save. Choose another folder.";
    }
    void click(int id)override{
        try{
            switch(id){
            case Start:start(false);break;
            case Extra:extra=!extra;break;
            case Specs:specs=!specs;break;
            case Cancel:stop();scratch.reset();go(Welcome);break;
            case Retry:go(Welcome);break;
            case More:offset=0;go(Details);break;
            case Prev:offset=max(0,offset-10);break;
            case Next:if(offset+10<int(results.rows.size()))offset+=10;break;
            case Back:go(ResultsPage);break;
            case Share:go(Preview);break;
            case Save:save();break;
            case Send:case Issue:
                status=Feedback::open(h,id==Send,L"Kitski Benchmark 1.2.0",id==Send?results.summary(specs):L"")?
                    L"Draft opened in your browser":L"Could not open GitHub. Save the report instead.";
                break;
            }
        }catch(...){fail();}
        repaint();
    }
    void draw(Graphics& g)override{
        tint=light?Color(255,53,61,161):Color(255,131,208,255);
        auto center=[&](Str s,int y,int size,Color c,bool bold=false){
            text(g,s,{16,y,W-32,size+14},float(size),c,bold,true);
        };
        auto link=[&](int id,Str s,int x,int y,int width){
            Rect r(x,y,width,34);hits.emplace_back(r,id);
            text(g,s,r,14,hover==id?tint:ink,false,true);
        };
        auto toggle=[&](int id,Str s,int y,bool on){
            hits.emplace_back(Rect(40,y,W-80,40),id);
            text(g,s,{46,y,W-140,40},15,hover==id?tint:ink);
            roundBox(g,{W-88,y+9,42,22},11,on?tint:muted);
            SolidBrush fill(bg);g.FillEllipse(&fill,W-85+(on?20:0),y+12,16,16);
        };
        auto primary=[&](int id,Str label,int y){btn(g,id,label,{W/2-146,y,292,44},true);};
        if(page==Welcome||page==Extended||page==Error){
            float phase=Glacier::entranceMark(foxMark,g,W,motion,entrance);
            center(page==Welcome?L"Kitski Benchmark":page==Extended?L"Testing tools":L"Test interrupted",209+int((1-phase)*10),30,ink,true);
            if(page==Welcome){
                center(L"Test the ring, animations, tools and Music.",261,15,muted);
                toggle(Extra,L"Include file and media tools",315,extra);
                center(extra?L"Uses sample files and available components.":L"The standard test takes about a minute.",355,13,muted);
                primary(Start,L"Start benchmark",409);
                link(Issue,L"Report a problem",W/2-92,462,184);
                center(L"Results stay on this PC until you share them.",513,13,muted);
            }else if(page==Extended){
                center(L"Processing sample files",269,16,muted);
                center(to_wstring((GetTickCount64()-began)/1000)+L" seconds",319,15,tint);
                primary(Cancel,L"Cancel",415);
            }else{
                center(L"Keep the desktop visible and try again.",269,15,muted);
                primary(Retry,L"Start over",405);link(Issue,L"Report a problem",W/2-90,461,180);
            }
        }else if(page==ResultsPage){
            Glacier::symbol(foxMark,g,W,48,47,1-powf(1-entrance,3));
            center(L"Results",85,26,ink,true);
            center(extra?to_wstring(results.tools)+L" tool tests completed":L"Standard test complete",128,14,muted);
            int y=175;
            for(auto [title,key]:vector<pair<Str,string>>{{L"Ring response","Bubble sync"},{L"Opening animation","Bubble settle"},
                    {L"Memory after test","Memory after test"},{L"Idle CPU","Idle CPU"}}){
                text(g,title,{44,y,217,39},15,muted);
                text(g,wide(results.values[key]),{268,y,164,39},16,ink,true);y+=40;
            }
            link(More,L"View details",W/2-88,343,176);
            btn(g,Save,L"Save report",{42,398,172,44});
            btn(g,Share,L"Share results",{224,398,W-266,44},true);
            link(Retry,L"Run again",45,454,150);link(Issue,L"Report a problem",219,454,190);
            if(!results.skipped.empty()&&status.empty())center(L"Some tools were skipped. See details.",509,13,muted);
        }else if(page==Details){
            text(g,L"Test details",{36,12,W-72,42},23,ink,true);
            for(int i=0;i<10&&offset+i<int(results.rows.size());++i){
                auto& row=results.rows[offset+i];int y=68+36*i;
                text(g,wide(Results::label(row.first)),{36,y,270,35},14,muted);
                text(g,wide(row.second),{310,y,132,35},14,ink,true);
            }
            if(offset)link(Prev,L"Previous",28,439,120);
            center(to_wstring(offset/10+1)+L" of "+to_wstring((results.rows.size()+9)/10),442,14,muted);
            if(offset+10<int(results.rows.size()))link(Next,L"Next",W-148,439,120);
            link(Back,L"Back to results",W/2-90,495,180);
        }else if(page==Preview){
            text(g,L"Share on GitHub",{36,12,W-72,44},23,ink,true);
            text(g,L"Review your results before opening the issue draft.",{36,54,W-72,26},14,muted);
            hits.emplace_back(Rect(28,92,W-56,112),Specs);
            text(g,L"Include hardware details",{36,96,W-145,30},18,hover==Specs?tint:ink,true);
            const int x=W-92;
            roundBox(g,{x,96,56,30},15,specs?tint:muted);
            SolidBrush knob(bg);g.FillEllipse(&knob,x+(specs?29:3),99,24,24);
            Str info=specs?wide(results.cpu+"\n"+results.display):
                L"CPU, RAM, Windows build, display settings and power source help others compare results across PCs.";
            text(g,info,{36,134,W-72,68},13,muted,false,false,true);
            Pen rule(Color(52,muted.GetR(),muted.GetG(),muted.GetB()),1);
            g.DrawLine(&rule,36,205,W-36,205);
            auto body=results.summary(false);
            text(g,body.substr(body.find(L'\n')+1),{36,212,W-72,207},11,ink,false,false,true);
            primary(Send,L"Open GitHub draft",425);
            link(Back,L"Back",W/2-68,475,136);
        }
        if(!status.empty())center(status,516,13,tint);
        if(focus>=0)for(auto& item:hits)if(item.second==focus){
            Pen pen(tint,1.5f);auto r=item.first;g.DrawRectangle(&pen,r.X-2,r.Y-2,r.Width+4,r.Height+4);
        }
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_TIMER&&w==2){
            entrance=min(1.f,(GetTickCount64()-entered)/650.f);if(entrance>=1)KillTimer(h,2);repaint();return 0;
        }
        if(m==WM_TIMER&&w==4){try{poll();}catch(...){fail();}return 0;}
        if(m==WM_KEYDOWN){
            if(w==VK_ESCAPE&&(page==Preview||page==Details)){go(ResultsPage);return 0;}
            if(w==VK_ESCAPE&&page==Extended){click(Cancel);return 0;}
            if(w==VK_TAB&&!hits.empty()){
                int n=int(hits.size()),i=0;while(i<n&&hits[i].second!=focus)++i;
                focus=hits[(i==n?0:(i+n+(GetKeyState(VK_SHIFT)<0?-1:1))%n)].second;repaint();return 0;
            }
            if(w==VK_RETURN||w==VK_SPACE){
                if(focus>=0)click(focus);else if(page==Welcome)click(Start);
                return 0;
            }
        }
        if(m==WM_MOUSEWHEEL&&page==Details){click(GET_WHEEL_DELTA_WPARAM(w)>0?Prev:Next);return 0;}
        return View::message(m,w,l);
    }
};
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR cmd,int){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(!strncmp(cmd,"--run ",6))return runBenchmark(inst);
    instance=inst;OleInitialize(nullptr);
    GdiplusStartupInput startup;ULONG_PTR token;GdiplusStartup(&token,&startup,nullptr);
    int code=0;
    try{
        auto typeEngine=make_unique<ToolTypography>();
        wchar_t path[MAX_PATH];auto len=GetModuleFileNameW(nullptr,path,MAX_PATH);
        require(len&&len<MAX_PATH,L"Path");BenchUI::self=path;
        require(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,path)),L"Local folder");
        home=Path(path)/L"Programs"/L"Oryn";
        if(!strcmp(cmd,"--extended")){
            reportDir=fs::current_path()/L"results";
            require(fs::create_directory(reportDir),L"Output folder");
            require(SetEnvironmentVariableW(L"TEMP",reportDir.c_str())&&
                    SetEnvironmentVariableW(L"TMP",reportDir.c_str()),L"Temporary files");
            // External codecs need an existing working directory on portable runs.
            if(!fs::is_directory(home))home=reportDir;
            code=measure();
        }else if(!*cmd){
            BenchUI::Window ui;ui.create(L"Kitski Benchmark",456,554);
            ui.show();ui.go(BenchUI::Window::Welcome);ui.loop();
        }else code=1;
    }catch(...){code=2;}
    GdiplusShutdown(token);OleUninitialize();return code;
}
