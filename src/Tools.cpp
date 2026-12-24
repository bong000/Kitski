#include "LiveInk.hpp"
#include "Panels.hpp"
#include "ImageEditor.hpp"
#include "RecordUI.hpp"
#include <exdisp.h>
using Files=vector<Str>;
#include "Explorer.hpp"
#include "VideoDownload.hpp"
#include "Smart.hpp"
#include "Selected.hpp"
#include "BrowserPage.hpp"
#include "SmartCapture.hpp"
static HWND host,receiver;
static int active=0;
static bool computing=false;
#include "Storage.hpp"
static Str pending;
static void dispatch(int command,Str payload){
    Items paths;Str op;HWND target=GetForegroundWindow();
    if(command==Protocol::Shelf)op=L"Shelf";
    if(command==Protocol::Look){
        if(previewWindow){PostMessageW(previewWindow,WM_CLOSE,0,0);return;}
        for(auto& f:explorerFiles(GetForegroundWindow()))paths.emplace_back(f);
        if(paths.empty())paths=pick();
        if(paths.empty())return;op=L"Preview";
    }
    if(command==Protocol::Dispatch){
        auto fields=split(payload,L'\n');if(fields.size()<2)return;
        op=fields[0];target=(HWND)(uintptr_t)wcstoull(fields[1].c_str(),nullptr,10);for(size_t i=2;i<fields.size();i++)if(!fields[i].empty())paths.emplace_back(fields[i]);
    }
    if(op==L"QuickGif"){
        require(!computing,L"Another action is in progress.");
        computing=true;safe([&]{
            Rect box;
            {Capture c;c.video=true;c.start();if(!c.record)return;box=c.region;box.Offset(c.ox,c.oy);}
            Record::Pill().start(box,false,false,false,true);
        });computing=false;return;
    }
    if(Actions::handles(op)){
        require(!computing,L"Another action is in progress.");
        computing=true;safe([&]{Actions::start(op,paths,receiver);});computing=false;return;
    }
    if(op==L"BaseCurrency"){Insight::configure();return;}
    if(op==L"Storage"||op.rfind(L"Storage:",0)==0){Storage::MapView().start(op,paths);return;}
    if(op==L"SmartCapture"||op==L"TableCapture"){
        require(!computing,L"Another conversion is in progress.");
        Capture c;c.afterSelection=op==L"SmartCapture"?122:118;c.start();return;
    }
    if(op==L"OpenLook"){dispatch(Protocol::Look,{});return;}
    if(op==L"WebSave"||op==L"WebNote"||op==L"WebCopy"){BrowserPage::run(op,target,receiver);return;}
    if(op==L"Signature"||op==L"Pick:Sign"||op==L"Sign"){
        require(!computing,L"Another conversion is in progress.");
        if(op==L"Signature")paths.clear();
        if(!SignPad::supported(paths))paths.clear();
        computing=true;safe([&]{ConvertPanel().start(paths,L"Sign");});computing=false;return;
    }
    if(op==L"CropClipboard"||op==L"CutClipboard"){
        require(!computing,L"Another conversion is in progress.");
        ClipEntry image;require(image.read(receiver)&&image.thumb,L"Copy an image first.");
        Temp tmp;auto path=tmp.root/L"Clipboard.png";savePic(image.decode(),path);
        computing=true;safe([&]{ConvertPanel panel;panel.clipSource=true;panel.start({path},op==L"CropClipboard"?L"Crop":L"Cutout");});computing=false;return;
    }
    if(op==L"Compress"&&paths.empty()){require(!computing,L"Another conversion is in progress.");standaloneCompress(receiver,target);return;}
    if(op==L"Pick:Crop"){
        require(!computing,L"Another conversion is in progress.");
        int from=CompressSource().choose(L"Crop",L"Image or video",{{L"From clipboard    Ctrl+V",22},{L"Choose files",82}});
        if(from<0)return;
        if(!from){
            paths=clipboardFiles(receiver);
            if(paths.empty()){
                ClipEntry item;require(item.read(receiver)&&item.thumb,L"Copy an image or media files first.");
                cropClip(item);return;
            }
            op=L"Crop";
        }
    }
    if(op.rfind(L"Pick:",0)==0){
        op.erase(0,5);paths=pick();if(paths.empty())return;
        auto type=matchesType(paths.front());
        auto is=[&](const Str& options){return (L" "+options+L" ").find(L" "+op+L" ")!=Str::npos;};
        if(is(L"Cutout Compare Resize Collage Mono Rotate Mirror Crop Pin OCR Scan Pixels Merge Split Pages Contact Text CompressPDF Trim Speed Silent Reverse Level")){
            for(auto& p:paths)require(matchesType(p)==type,L"Choose files of the same kind.");
            if(op==L"Rotate")require(type==L"PDF"||type==L"Images"||type==L"Video",L"Choose images, video or PDFs.");
            else if(is(L"Mirror Crop"))require(type==L"Images"||type==L"Video",L"Choose images or video.");
            else if(is(L"Merge Split Pages Contact Text CompressPDF"))require(type==L"PDF",L"Choose PDF files.");
            else if(is(L"Trim Speed"))require(type==L"Video"||type==L"Audio",L"Choose audio or video.");
            else if(is(L"Silent Reverse"))require(type==L"Video",L"Choose video files.");
            else if(op==L"Level")require(type==L"Audio",L"Choose audio files.");
            else require(type==L"Images",L"Choose images.");
        }
    }
    if(op.rfind(L"As:",0)==0){
        auto format=op.substr(3);require(!paths.empty()&&!computing,L"Choose a file first.");
        auto choices=commonFormats(paths);
        require(find(choices.begin(),choices.end(),format)!=choices.end(),L"Choose a compatible source file.");

        computing=true;safe([&]{ConvertPanel().start(paths,format);});computing=false;return;
    }
    if(op==L"Clean"||op==L"MakeQR"){
        ClipEntry item;require(item.read(receiver,true)&&!item.value.empty(),L"Copy text first.");
        if(op==L"MakeQR"){QRCard().start(item.value);return;}
        auto url=lower(item.value);
        require((url.rfind(L"https://",0)==0||url.rfind(L"http://",0)==0)&&url.find_first_of(L" \r\n\t")==Str::npos,L"Copy a link first.");
        copyText(receiver,cleanURL(item.value));return;
    }
    if(op==L"Download"||op==L"WebDownload"||op==L"Smart"){
        require(!computing,L"Another conversion is in progress.");
        computing=true;safe([&]{
            if(op==L"Smart")smartPaste(receiver,target);
            else if(op==L"WebDownload")BrowserPage::run(op,target,receiver);
            else{ClipEntry item;item.read(receiver,true);VideoDownload::start(item.value);}
        });computing=false;return;
    }
    if(op==L"DropLink"&&paths.size()==1){parkLink({paths.front().wstring(),{}});return;}
    if(op==L"Shelf"){park(paths);return;}
    if(op==L"Clipboard"){if(Clips::activeWindow)SetForegroundWindow(Clips::activeWindow);else Clips().start();return;}
    if(op==L"Universal"){
        require(!computing,L"Another conversion is in progress.");
        if(paths.empty()&&selectionSource(target))for(auto& f:explorerFiles(target))paths.emplace_back(f);
        computing=true;safe([&]{FormatChoice().start(paths);});computing=false;return;
    }
    if(op==L"Plain"||op==L"Count"){
        ClipEntry entry;
        require(IsClipboardFormatAvailable(CF_UNICODETEXT)&&entry.read(receiver,true)&&!entry.value.empty(),L"No clipboard text available.");
        if(op==L"Plain")copyText(receiver,entry.value);
        else{
            wistringstream words(entry.value);Str word;int n=0;while(words>>word)n++;
            report(to_wstring(n)+L" words\n"+to_wstring(entry.value.size())+L" characters");
        }
        return;
    }
    if(paths.empty())return;
    if(op==L"OCR"&&paths.size()>1)op=L"BatchOCR";
    if(op==L"TableFile"||op==L"ScanDocument"||op==L"BatchOCR"||op==L"Searchable"){
        require(!computing,L"Another conversion is in progress.");
        for(auto& p:paths){
            auto type=matchesType(p);
            require((type==L"Images"&&op!=L"Searchable")||(type==L"PDF"&&op!=L"ScanDocument"),L"Choose a compatible image or PDF.");
        }
        if(op==L"TableFile"){
            require(paths.size()==1,L"Choose one table at a time.");
            auto f=paths.front();
            if(matchesType(f)==L"PDF"){
                PDF::Doc doc(f);int count=doc.count();
                int n=count>1?int(number(Prompt().ask(L"Table page",L"1"),1,count)):1;
                smartSelection(receiver,doc.render(n-1,2000),true);
            }else smartSelection(receiver,load(f),true);
            return;
        }
    }
    auto f=paths[0];auto parent=f.parent_path();auto name=f.filename().wstring();
    if(op==L"Compare"){Compare().start(paths);return;}
    if(op==L"ImageEditor"){
        require(paths.size()==1&&matchesType(f)==L"Images",L"Choose one image to edit.");
        ImageEditor().start(f);return;
    }
    if(op==L"PasteFile"){smartPaste(receiver,target,f);return;}
    if(op==L"OCR"){Vision::copyOCR(receiver,load(f));return;}
    if(op==L"Scan"){copyText(receiver,Vision::scan(load(f)));return;}
    if(op==L"Pin"){pinHere(sampleImage(f));return;}
    if(op==L"Pixels"){copyPic(receiver,load(f));return;}
    if(op==L"Preview"){Look().start(f);return;}
    if(op==L"Reveal"){revealFile(f);return;}
    if(op==L"Collect"){copyFiles(receiver,paths);return;}
    if(op==L"Name"||op==L"Path"||op==L"SHA256"){
        Str value;
        for(auto& p:paths){if(!value.empty())value+=L"\r\n";value+=op==L"Name"?p.filename().wstring():op==L"Path"?p.wstring():hashFile(p);}
        copyText(receiver,value);return;
    }
    if(op==L"Info"){report(f.wstring()+L"\n\n"+matchesType(f)+(fs::is_directory(f)?L"":L"    "+sizeText(fs::file_size(f))));return;}
    if(op==L"Stats"||op==L"Contents"){
        require(fs::is_regular_file(f)&&fs::file_size(f)<=4000000,L"Choose a text file under 4 MB.");
        auto content=readText(f);
        if(op==L"Contents")copyText(receiver,content);
        else{wistringstream tokens(content);Str word;int count=0;while(tokens>>word)count++;report(to_wstring(count)+L" words    "+to_wstring(content.size())+L" characters    "+to_wstring(1+std::count(content.begin(),content.end(),L'\n'))+L" lines");}
        return;
    }
    if(op==L"Terminal"){
        auto dir=fs::is_directory(f)?f:parent;
        ShellExecuteW(nullptr,L"open",binary(L"cmd").c_str(),L"/d",dir.c_str(),SW_SHOWNORMAL);return;
    }
    if(op==L"Rename"){
        if(paths.size()>1||!fs::is_directory(f)){Batch().start(paths);return;}
        auto newName=Prompt().ask(L"Rename",name);
        require(!newName.empty()&&newName.find_first_of(L"/\\:*?\"<>|")==Str::npos&&newName.back()!=L'.'&&newName.back()!=L' ',L"Invalid name.");
        require(MoveFileW(f.c_str(),(parent/newName).c_str()),L"Could not rename. Check the name and permissions.");return;
    }
    if(op==L"Copy"||op==L"Duplicate"){
        Items target;if(op==L"Copy"){target=pick(true);if(target.empty())return;}
        if(paths.empty())return;
        require(!computing,L"Another operation is in progress.");
        Transfer transfer;Path last;computing=true;
        try{transfer.run(L"Copying",[&]{last=transfer.copy(paths,target.empty()?Path{}:target.front());});}
        catch(...){computing=false;throw;}
        computing=false;
        revealFile(last);return;
    }
    require(!computing,L"Another conversion is in progress.");
    computing=true;safe([&]{ConvertPanel().start(paths,op);});computing=false;
}
static LRESULT CALLBACK control(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(msg==History::changed){if(!Clips::activeWindow)History::store.trimIfEmpty();if(Clips::activeWindow)PostMessageW(Clips::activeWindow,History::changed,0,0);return 0;}
    if(msg==WM_COPYDATA){
        if(quitting)return 2;
        auto p=(COPYDATASTRUCT*)l;
        if((HWND)w!=host||!host||!pending.empty()||!p||p->dwData!=0x4F524254||
            !p->lpData||!p->cbData||p->cbData%2||p->cbData>8388608)return 0;
        auto data=static_cast<const wchar_t*>(p->lpData);
        auto length=p->cbData/sizeof(wchar_t);
        if(wmemchr(data,0,length)||!wmemchr(data,L'\n',length))return 0;
        try{pending.assign(data,length);}catch(...){return 0;}
        if(!PostMessageW(h,Protocol::Request,Protocol::Dispatch,0)){pending.clear();return 0;}
        KillTimer(h,1);
        return 1;
    }
    if(msg==Protocol::Request){
        if(w==Protocol::Quit){quitting=true;cancelled=true;PostQuitMessage(0);return 0;}
        if(w==Protocol::Shelf||w==Protocol::Look||w==Protocol::Dispatch){
            KillTimer(h,1);Str data;if(w==Protocol::Dispatch)data.swap(pending);
            active++;safe([&]{dispatch(int(w),data);});active--;
            if(!active)SetTimer(h,1,1200,nullptr);
        }
        return 0;
    }
    if(msg==WM_TIMER&&w==1&&!active&&pending.empty()){quitting=true;PostQuitMessage(0);return 0;}
    return DefWindowProcW(h,msg,w,l);
}
#ifdef ORYN_ENABLE_TESTS
#include "NativeChecks.hpp"
#include "ShelfCheck.hpp"
#include "MediaExport.hpp"
#include "EditChecks.hpp"
#endif
int WINAPI WinMain(HINSTANCE inst,HINSTANCE,LPSTR cmd,int){
    tint=Color(0xff000000u|Appearance::read().accent(false));
    instance=inst;SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);home=Path(path).parent_path();
    OleInitialize(nullptr);
    if(!strncmp(cmd,"--office-export ",16)){
        int result=Office::worker();OleUninitialize();return result;
    }
    GdiplusStartupInput startup;ULONG_PTR token;GdiplusStartup(&token,&startup,nullptr);
    auto typeEngine=make_unique<ToolTypography>();
    INITCOMMONCONTROLSEX controls={sizeof controls,ICC_STANDARD_CLASSES};InitCommonControlsEx(&controls);
    int status=0;
#ifdef ORYN_ENABLE_TESTS
    if(strstr(cmd,"--shelf-check"))status=shelfCheck();
    else if(strstr(cmd,"--media-export"))status=mediaExportCheck(strstr(cmd,"--local-download")!=nullptr);
    else if(strstr(cmd,"--record-check"))status=Record::check();
    else if(strstr(cmd,"--edit-check"))status=editChecks();
    else if(strstr(cmd,"--motion-check"))status=motionChecks();
    else if(strstr(cmd,"--overlay-test")){try{Lecture().start(true);}catch(const Str& reason){OutputDebugStringW(reason.c_str());std::wofstream("checks/overlay-error.txt")<<reason;status=1;}catch(...){status=1;}}
    else if(strstr(cmd,"--test"))status=checks(strstr(cmd,"office")!=nullptr);
    else
#endif
    safe([&]{
        istringstream args(cmd);int id=0;uintptr_t handle=0;args>>id>>handle;host=(HWND)handle;
        VideoDownload::tray=host;
        if(id==Protocol::Translate){translateSelection(host);return;}
        if(id==Protocol::SelectionHints){try{translateSelection(host,true);}catch(...){}return;}
        uintptr_t shared=0,sync=0;
        if(host&&args>>shared>>sync&&shared&&sync&&History::store.attach((HANDLE)shared,(HANDLE)sync)){
            History::tray=host;SetHandleInformation((HANDLE)shared,HANDLE_FLAG_INHERIT,0);SetHandleInformation((HANDLE)sync,HANDLE_FLAG_INHERIT,0);
        }
#ifdef ORYN_ENABLE_TESTS
        if(id==Protocol::HistoryTest){
            status=1;
            if(History::tray){
                {
                    Clips window;window.refresh();
                    if(!window.record||window.clips.size()!=3)return;
                    auto& image=window.clips.front();
                    if(image.png.empty()||image.thumb||image.value!=L"64 × 64")return;
                    window.W=478;window.H=280;
                    auto frame=canvas(window.W,window.H);Graphics g(frame.get());
                    window.draw(g);
                    if(!image.thumb||image.previewFailed)return;
                }
                Clips reopened;reopened.refresh();
                if(reopened.clips.size()==3&&reopened.clips[1].value==L"one"&&reopened.clips[2].value==L"two")status=0;
            }
            return;
        }
#endif
        if(id==Protocol::Capture||id==Protocol::Ruler||id==Protocol::Record){
            bool mic,sound,fast;Rect box;
            {
                Capture c;c.measuring=c.extended=id==Protocol::Ruler;c.video=id==Protocol::Record;c.start();
                if(!c.record)return;
                box=c.region;box.Offset(c.ox,c.oy);mic=c.voice;sound=c.sound;fast=c.fast;
            }
            Record::Pill().start(box,mic,sound,fast);return;
        }
        if(id==Protocol::Picker){Picker().start();return;}
        if(id>=Protocol::ReadScreen&&id<=Protocol::ReadQR){Capture c;c.afterSelection=90+id-Protocol::ReadScreen;c.start();return;}
        if(id>=Protocol::Present&&id<=Protocol::FadeInk){int modes[]={38,39,12,8,10,36};Lecture().start(false,modes[id-Protocol::Present]);return;}
        if(id==Protocol::LiveInk){Lecture().start();return;}
        if(!id){FormatChoice().start({});return;}
        WNDCLASSW cls={};cls.lpfnWndProc=control;cls.hInstance=inst;cls.lpszClassName=L"Oryn.Receiver";
        RegisterClassW(&cls);receiver=CreateWindowW(cls.lpszClassName,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,inst,nullptr);
        History::receiver=receiver;
        if(host)SendMessageW(host,Protocol::Ready,(WPARAM)receiver,0);
        SetTimer(receiver,1,3500,nullptr);
        if(id!=Protocol::Dispatch)PostMessageW(receiver,Protocol::Request,id,0);
        MSG msg;while(!quitting&&GetMessageW(&msg,NULL,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
        DestroyWindow(receiver);
    });
    Notice::drain();typeEngine.reset();GdiplusShutdown(token);OleUninitialize();return status;
}
