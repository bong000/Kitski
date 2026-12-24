#pragma once
#include "Exchange.hpp"
#include "SearchUsage.hpp"
#include "WindowsSettings.hpp"
#include "LocalSearch.hpp"
#include "StorageQuery.hpp"
// The palette shares the ring's Direct2D surface, focus and animation clock.
#include "ActionCatalog.hpp"
struct Palette {
    std::vector<ActionCatalog::Entry> savedActions;
    struct Result {wstring op,title,icon,detail;int rank;};
    std::vector<Result> rows;
    LocalSearch::Results targets;
    bool searching=false,limited=false,previewArmed=false,historyOff=false;
    LocalSearch::Target actionTarget{};
    std::vector<Result> priorRows;
    int priorSelection=0;
    float priorOffset=0;
    bool actionsOpen()const{return !actionTarget.path.empty();}
    const LocalSearch::Target* document(int i)const{
        if(i<0||i>=int(rows.size())||rows[i].op.rfind(L"Local:",0)!=0)return nullptr;
        auto k=wcstoul(rows[i].op.c_str()+6,nullptr,10);
        return k<targets.size()&&targets[k].target.kind!=LocalSearch::App?&targets[k].target:nullptr;
    }
    bool fileMenu(int i){
        auto t=document(i);if(!t)return false;
        actionTarget=*t;priorRows=std::move(rows);priorSelection=i;priorOffset=goal;
        selected=0;goal=offset=0;underPointer=-1;rows.clear();allSelected=false;
        auto type=classify({t->path});
        bool media=type==L"Images"||type==L"Video"||type==L"Audio";
        if(t->kind==LocalSearch::Folder)rows.push_back({L"Storage",L"Storage",L"Storage",L"",0});
        if(media)rows.push_back({L"Compress",L"Compress",L"Compress",L"",0});
        if(type==L"PDF")rows.push_back({L"Pages",L"Edit PDF",L"Pages",L"",0});
        if(media||type==L"Office"||type==L"PDF")rows.push_back({L"Universal",L"Convert",L"Universal",L"",0});
        rows.push_back({L"Rename",L"Rename",L"Files",L"",0});
        rows.push_back({L"Shelf",L"Add to Shelf",L"Shelf",L"",0});
        rows.push_back({L"QuickActions",L"Quick actions",L"Universal",L"",0});
        if(t->kind==LocalSearch::Document)rows.push_back({L"Preview",L"Quick Look",L"Preview",L"Space",0});
        rows.push_back({L"Reveal",L"Show in Explorer",L"Reveal",L"Ctrl+Enter",0});
        resizeResults();return true;
    }
    void backToResults(){
        rows=std::move(priorRows);actionTarget={};selected=priorSelection;
        goal=offset=priorOffset;underPointer=-1;resizeResults();
    }
    void clearLocal(){
        LocalSearch::cancel();targets.clear();priorRows.clear();actionTarget={};previewArmed=historyOff=searching=limited=false;
    }
    wstring query;
    bool allSelected=false;
    int selected=0;
    float offset=0,goal=0;
    double scrollTick=0;
    int underPointer=-1;
    bool active=false;
    float mix=0,from=0,height=343,oldHeight=343,targetHeight=343;
    double start=0,heightStart=0;
    POINT pointer{};
    static constexpr int limit=6;
    static wstring fold(wstring s){
        CharLowerBuffW(s.data(),DWORD(s.size()));
        for(auto& c:s)if(c=='-'||c=='_'||c=='/')c=' ';
        return s;
    }
    // Bounded Damerau distance, including adjacent key swaps. No per-word heap allocation.
    static int distance(std::wstring_view a,std::wstring_view b,int cap){
        int n=int(a.size()),m=int(b.size());
        if(n>32||m>32||abs(n-m)>cap)return cap+1;
        int d[3][33];for(int j=0;j<=m;j++)d[0][j]=j;
        for(int i=1;i<=n;i++){
            auto r=d[i%3],prev=d[(i+2)%3];r[0]=i;int best=i;
            for(int j=1;j<=m;j++){
                r[j]=std::min({r[j-1]+1,prev[j]+1,prev[j-1]+int(a[i-1]!=b[j-1])});
                if(i>1&&j>1&&a[i-1]==b[j-2]&&a[i-2]==b[j-1])r[j]=std::min(r[j],1+d[(i+1)%3][j-2]);
                best=std::min(best,r[j]);
            }
            if(best>cap)return cap+1;
        }
        return d[n%3][m];
    }
    static wstring terms(const wstring& raw){
        auto q=fold(raw);
        for(auto& c:q)if(wcschr(L".,?!:;()+'",c))c=' ';
        std::wistringstream in(q);wstring out;
        for(wstring token;in>>token;){
            static constexpr std::wstring_view stop[]={L"a",L"an",L"the",L"this",L"that",L"my",L"me",L"i",L"want",L"please",L"can",L"you",L"to",L"of",L"on",L"from",L"it",L"for",L"is",L"into",L"with",L"how",L"do",L"and"};
            if(q.find(' ')!=wstring::npos&&std::find(std::begin(stop),std::end(stop),token)!=std::end(stop))continue;
            if(!out.empty())out+=' ';
            out+=token;
        }
        return out.empty()?q:out;
    }
    struct CommandTerms {
        wstring title,words,hint,folded;
    };
    // Only fixed commands occupy slots. Context and remapped shortcuts can
    // change between queries, so compare the inputs before reusing a slot.
    std::vector<CommandTerms> commands;
    static int rank(const wstring& q,std::wstring_view label,const wstring& all,
                    const wstring& prefix,const wstring& whole){
        if(q.empty())return 0;
        if(q==label)return 0;
        if(label.find(q)==0)return label.size()>q.size()&&label[q.size()]==' '?2:10;
        if(label.find(prefix)!=wstring::npos)return 14;
        if(all.find(whole)!=wstring::npos)return 17;
        if(all.find(prefix)!=wstring::npos)return 22;
        std::wstring_view rest(q),pool(all);
        int cost=25,matched=0,missed=0;
        while(!rest.empty()){
            auto end=rest.find(L' ');auto word=rest.substr(0,end);
            rest.remove_prefix(end==rest.npos?rest.size():end+1);
            if(word.empty())continue;
            int best=99,cap=word.size()>=7?2:word.size()>=4?1:0;
            for(size_t i=0;i<pool.size();){
                auto j=pool.find(' ',i);if(j==pool.npos)j=pool.size();
                auto token=pool.substr(i,j-i);int extra=i<label.size()?0:3;
                if(token==word)best=std::min(best,extra);
                else if(token.substr(0,word.size())==word)best=std::min(best,extra+1);
                else if(cap){
                    int diff=distance(word,token,cap);
                    if(diff<=cap)best=std::min(best,extra+diff*6);
                }
                if(!best)break;
                i=j+1;
            }
            if(best==99&&word.size()>=2){
                size_t pos=0;
                for(auto c:word){auto i=label.find(c,pos);if(i==wstring::npos){pos=0;break;}pos=i+1;}
                if(pos)best=13+int(pos-word.size());
            }
            if(best==99)missed++;else{matched++;cost+=best;}
        }
        if(!matched||missed>=matched)return -1;
        return cost+missed*28;
    }
    Calc::Answer answer;
    wstring completion;
    Calc::Options unitOptions;
    double lastAnswer=NAN;
    void resizeResults(){
        oldHeight=height;targetHeight=68+44*std::clamp(int(rows.size()),1,limit);heightStart=nowMs();
        if(!paint.motion)height=targetHeight;
    }
    void collect(){
        if(actionsOpen())return;
        previewArmed=false;historyOff=false;
        rows.clear();selected=0;goal=offset=0;underPointer=-1;
        searching=limited=false;targets.clear();
        if(auto intent=ActionCatalog::parse(query);!intent.op.empty()){
            LocalSearch::cancel();answer={};completion.clear();unitOptions.clear();
            rows.push_back({intent.op,intent.title,L"Universal",intent.op.rfind(L"RecentLimit:",0)==0?L"Videos":files.empty()?L"Choose files":L"Selection",0});
            resizeResults();return;
        }
        auto storage=StorageQuery::parse(query);
        if(storage.mode>=0){
            LocalSearch::cancel();answer={};completion.clear();unitOptions.clear();
            rows.push_back({storage.op(),storage.title(),L"Storage",L"Storage",0});
            resizeResults();return;
        }
        LocalSearch::Query local(query);
        historyOff=local.intent.historyOnly()&&!FileActivity::enabled();
        if(local.scope==LocalSearch::Query::All){if(!collectCommands()){LocalSearch::cancel();return;}}
        else{answer={};completion.clear();unitOptions.clear();}
        collectLocal(local);
    }
    bool collectCommands(){
        auto request=Countdown::parse(query);
        if(request){
            answer={};completion.clear();unitOptions.clear();
            rows.push_back({L"Schedule",request.title(),request.spec.mode?L"Bell":L"Focus",request.spec.label.empty()?
                (request.spec.repeat==1?L"Daily":request.spec.repeat==2?L"Weekdays":request.spec.mode?
                (request.spec.due==request.spec.next(time(nullptr),true)?L"Tomorrow":L"Today"):L"Start"):request.spec.label,0});
            resizeResults();return false;
        }
        if(query.size()>=4){
            auto phrase=query;CharLowerBuffW(phrase.data(),DWORD(phrase.size()));
            bool relative=phrase.rfind(L"remi",0)==0||phrase.rfind(L"timer ",0)==0;
            if(relative||phrase.rfind(L"wake me",0)==0||phrase.rfind(L"alarm ",0)==0){
                answer={};completion.clear();unitOptions.clear();
                if(relative){
                    auto start=phrase.find_last_not_of(L"abcdefghijklmnopqrstuvwxyz");
                    if(start!=wstring::npos&&start+1<phrase.size()&&phrase.find_first_of(L"0123456789")!=wstring::npos){
                        auto suffix=phrase.substr(start+1);
                        for(wstring unit:{L"minutes",L"seconds",L"hours"})if(unit.find(suffix)==0){
                            auto full=phrase.substr(0,start+1)+unit;
                            auto suggestion=Countdown::parse(full);
                            if(suggestion){
                                completion=unit.substr(suffix.size());
                                rows.push_back({L"Schedule",suggestion.title(),L"Focus",L"Start",0});resizeResults();return false;
                            }
                        }
                    }
                }
                rows.push_back(relative?Result{L"Timer",L"Timer",L"Focus",L"5 min",0}:Result{L"Alarm",L"Alarm",L"Bell",L"07:30",0});
                resizeResults();return false;
            }
        }
        auto price=Rates::price(query);
        if(!price.empty()){
            auto base=Rates::baseCurrency();
            if(price.substr(price.size()-3)!=base)price+=L" to "+base;
            else price.clear();
        }
        answer=Calc::evaluate(price.empty()?query:price,lastAnswer,Rates::convert,&completion,&unitOptions);
        if(!completion.empty()&&query.size()+completion.size()>96)completion.clear();
        if(!answer.title.empty()){
            for(size_t i=0;i<unitOptions.size();i++){
                const auto& choice=unitOptions[i];
                if(query.size()+choice.tail.size()<=96)
                    rows.push_back({L"Unit",choice.title,L"Reveal",L"",int(i)});
            }
            if(answer.title==L"Choose a currency"){
                Calc::choices(query,[&](wstring title,const wchar_t* code){
                    title[0]-=32;
                    if(title.substr(0,3)==L"Us ")title[1]='S';
                    rows.push_back({L"Currency",title,L"Reveal",code,0});
                });
            }
            if(rows.empty())rows.push_back({L"Calculation",answer.title,L"Copy",answer.detail,0});
            resizeResults();return false;
        }
        auto q=terms(query);while(!q.empty()&&q.back()==' ')q.pop_back();
        auto prefix=L" "+q,whole=prefix+L" ";
        size_t slot=0;
        auto add=[&](std::wstring_view op,std::wstring_view title,std::wstring_view icon,std::wstring_view hint,std::wstring_view words=L""){
            if(slot==commands.size())commands.emplace_back();
            auto& c=commands[slot++];
            if(c.title!=title||c.words!=words||c.hint!=hint){
                c.title=title;c.words=words;c.hint=hint;
                c.folded=fold(c.title+L" "+c.words+L" "+c.hint);
            }
            int score=rank(q,std::wstring_view(c.folded).substr(0,title.size()),c.folded,prefix,whole);
            if(score>=0&&hint==L"Selection"&&score>=10)score-=5;
            if(score>=0)rows.push_back({wstring(op),c.title,wstring(icon),c.hint,score});
        };
        // One capture result. Explicit recognition queries preselect the smart action.
        auto first=rows.size();
        add(L"Capture",L"Capture",L"Capture",Keys::hint(Protocol::Capture),L"screen screenshot snip screen grab region take snapshot capture window print screen ss");
        add(L"SmartCapture",L"Smart Capture",L"SmartCapture",L"Capture",L"recognize recognise calculate prices measurements links email");
        if(rows.size()==first+2){
            if(rows.back().rank<rows[first].rank)rows[first]=std::move(rows.back());
            rows.pop_back();
        }
        add(L"Translate",L"Translate",L"Translate",Keys::hint(Protocol::Translate),L"translation arabic english selection translate language highlighted text screenshot read ترجمة");
        add(L"Annotate",L"Annotate",L"Annotate",Keys::hint(Protocol::LiveInk),L"draw live ink pen coach");
        add(L"Smart",L"Smart Paste",L"Smart",Keys::hint(Protocol::Smart),L"clipboard format json deduplicate uppercase lowercase");
        add(L"Clipboard",L"Clipboard",L"Clipboard",L"History",L"favorites favourites clips");
        add(L"Shelf",L"File shelf",L"Shelf",Keys::hint(Protocol::Shelf),L"stash collect");
        add(L"Universal",L"Convert files",L"Universal",L"Files",L"conversion images pdf audio video mp3 png jpg");
        add(L"Compress",L"Compress",L"Compress",Keys::hint(Protocol::Compress),L"make smaller reduce file size shrink fit email limit mb image video photo audio compress zip");
        add(files.empty()?L"PreviewFile":L"Preview",L"Quick Look",L"Preview",Keys::hint(Protocol::Look),L"preview");
        add(L"Colour",L"Pick colour",L"Colour",L"Screen",L"color picker eyedropper hex");
        add(L"QuickRecord",L"Quick Record",L"Capture",L"Capture",L"screen record recording video clip screencast microphone");
        add(L"TableCapture",L"Copy table",L"Pages",L"Screen",L"extract spreadsheet excel cells tsv");
        add(L"Settings",L"Settings",L"Settings",L"Kitski",L"preferences options configuration startup components");
        add(L"Companion",L"Companion",L"Fox",L"Settings",L"desktop fox desktop pet mascot kitski fox settings personality coat size wander boop pounce tail chase perching fox themes window surfing hold dropped files");
        add(L"Storage",L"Storage",L"Storage",L"",L"disk space usage map largest files folders drives storage analyzer");
        add(L"BaseCurrency",L"Base currency",L"Tools",L"Settings",L"settings home money exchange prices");
        add(L"ReadScreen",L"Copy text from screen",L"OCR",L"Capture",L"ocr grab words extract recognize scan read text screenshot image picture copy words");
        add(L"ReadQR",L"Scan QR code",L"Scan",L"Capture",L"read qr");
        add(L"MakeQR",L"Create QR code",L"Scan",L"Clipboard",L"generate qr");
        add(L"Ruler",L"Pixel ruler",L"Ruler",L"Screen",L"measure dimensions distance pixels size width height how wide tall");
        add(L"Present",L"Presentation mode",L"Annotate",L"Live Ink",L"presenter coach keys highlight");
        add(L"Magnify",L"Magnifier",L"Reveal",L"Live Ink",L"magnify zoom lens");
        add(L"Spotlight",L"Spotlight",L"Focus",L"Live Ink",L"highlight");
        add(L"Laser",L"Laser pointer",L"Annotate",L"Live Ink");
        add(L"Board",L"Whiteboard",L"Annotate",L"Live Ink");
        add(L"FadeInk",L"Fading ink",L"Annotate",L"Live Ink",L"temporary");
        add(L"Browse",L"Browse files",L"Browse",L"Files",L"choose open");
        add(L"Keys",L"Shortcuts",L"Keys",L"Kitski",L"hotkeys keyboard bindings remap shortcut change ring enable");
        add(L"Mixer",L"Audio mixer",L"Mixer",Keys::hint(Protocol::Mixer),L"sound app session mute volume speaker headphones output device");
        add(L"Peek",Peek::depth?L"Restore Peek":L"Peek",L"Peek",Keys::get(Protocol::Peek).active?Keys::hint(Protocol::Peek):L"Shortcuts",L"ghost window transparent see through pin opacity");
        add(L"Music",L"Music player",L"Music",L"Kitski",L"spotify media music playback now playing song edge");
        if(kind==L"Quick tools")add(L"Browser",L"Browser ring",L"WebCopy",L"Tools",L"browser actions page link bookmark");
        if(kind==L"Browser"){
            add(L"WebSave",L"Save to shelf",L"WebSave",L"Browser",L"save link bookmark page tab");
            add(L"WebNote",L"Save selection to Notes",L"WebNote",L"Browser",L"clip note quote highlight source");
            add(L"WebCopy",L"Copy clean link",L"WebCopy",L"Browser",L"page address url trackers");
        }
        add(kind==L"Browser"?L"WebDownload":L"Download",L"Download video",L"Video",L"Link",L"save video audio music mp3 m4a opus wav url twitter x youtube tiktok reddit instagram vimeo yt-dlp downloader");
        add(L"Clean",L"Clean link",L"Shield",L"Clipboard",L"url tracking trackers remove strip tracking links clean link spotify youtube");
        add(L"Count",L"Word count",L"Count",L"Clipboard",L"characters");
        add(L"Plain",L"Plain text",L"Text",L"Clipboard",L"strip formatting remove formatting paste without formatting");
        add(L"Notes",L"Notes",L"Notes",L"Sticky notes",L"sticky notes memo jot reminder quick scratchpad voice note microphone audio recording");
        add(L"Alarm",L"Alarm",L"Bell",L"Clock",L"wake up reminder schedule");
        add(L"Timer",L"Timer",L"Focus",L"Countdown",L"focus pomodoro clock minutes seconds alarm");
        add(awake?L"Rest":L"Awake",awake?L"Allow sleep":L"Stay awake",awake?L"Rest":L"Awake",L"Power",L"caffeine coffee keep awake prevent sleep stop sleeping screen on computer dont turn off");
        if(kind==L"Quick tools"&&!q.empty())add(L"Tools",L"Tools ring",L"Tools",L"Kitski",L"open tools submenu");
        add(L"Customize",L"Customize home ring",L"Tools",L"Kitski",L"customise layout edit reorder pins tools slots customize shortcuts");
        add(L"CustomizeTools",L"Customize Tools ring",L"Tools",L"Kitski",L"tools submenu customise secondary wheel");
        add(L"Appearance",L"Appearance",L"Colour",L"Kitski",L"settings theme material transparency blur glass acrylic contrast smoked bubble liquid frosted solid");
        add(L"Packs",L"Language packs",L"Tools",L"Kitski",L"settings packs download ocr ffmpeg translation");
        auto file=[&](const wchar_t* op,const wchar_t* label,wstring type,wstring keywords=L""){
            bool use=!files.empty()&&(type==L"Files"||type.find(kind)!=wstring::npos);
            if(wstring(op)==L"BatchOCR"&&!files.empty())use=std::all_of(files.begin(),files.end(),[](const auto& path){return PathMatchSpecW(path.c_str(),L"*.pdf;*.png;*.jpg;*.jpeg;*.bmp;*.tif;*.tiff;*.webp");});
            if(kind==L"Folders"&&wstring(op)==L"SHA256")use=false;
            if(wstring(op)==L"Compare"&&files.size()!=2)use=false;
            if((wstring(op)==L"ImageEditor"||wstring(op)==L"VideoEditor")&&files.size()!=1)use=false;
            if(wstring(op)==L"Merge"&&files.size()<2)use=false;
            if(wstring(op)==L"Rename"&&kind==L"Folders"&&files.size()>1)use=false;
            add(use?wstring(op):L"Pick:"+wstring(op),label,op,use?L"Selection":L"Choose files",keywords+L" "+type);
        };
        file(L"Cutout",L"Remove background",L"Images",L"cutout isolate subject transparent background remover");
        add(L"CropClipboard",L"Crop clipboard image",L"Crop",L"Clipboard",L"crop screenshot");
        add(L"CutClipboard",L"Remove clipboard background",L"Cutout",L"Clipboard",L"cutout paste screenshot transparent image");
        add(L"Signature",L"Saved signature",L"Sign",L"Kitski",L"handwriting draw save reuse copy signature");
        file(L"Compare",L"Compare images",L"Images",L"slider difference");
        file(L"Rename",L"Rename files",L"Files",L"batch replace numbering bulk names change name multiple");
        file(L"ZIP",L"Create ZIP",L"Files",L"archive zip bundle folder");
        file(L"ImageEditor",L"Edit image",L"Images",L"photo picture editor resize rotate flip grayscale");
        file(L"Resize",L"Resize images",L"Images",L"scale change resolution dimensions width height");
        file(L"Collage",L"Make collage",L"Images");
        file(L"Mono",L"Grayscale",L"Images",L"greyscale monochrome");
        file(L"Rotate",L"Rotate",L"Images PDF Video");
        file(L"Mirror",L"Mirror",L"Images Video",L"flip");
        file(L"Crop",L"Crop",L"Images Video",L"square aspect ratio trim video cut crop and trim");
        file(L"Pin",L"Pin image",L"Images",L"reference floating");
        file(L"ScanDocument",L"Scan document",L"Images",L"scanner straighten perspective paper photo PDF");
        file(L"Searchable",L"Searchable PDF",L"PDF",L"ocr scans selectable text");
        file(L"BatchOCR",L"Batch OCR",L"Images PDF",L"extract text multiple documents");
        file(L"TableFile",L"Extract table",L"Images PDF",L"excel columns cells spreadsheet");
        file(L"OCR",L"Extract image text",L"Images",L"ocr");
        file(L"Scan",L"Read QR from image",L"Images",L"scan");
        file(L"Pixels",L"Copy image",L"Images");
        file(L"Merge",L"Merge PDFs",L"PDF",L"combine join documents pdfs");
        file(L"Split",L"Split PDF",L"PDF");
        file(L"Sign",L"Sign document",L"PDF Office Images",L"signature sign pdf word image");
        file(L"Pages",L"Edit PDF",L"PDF",L"organize reorder arrange rotate duplicate extract delete merge pages editor");
        file(L"CompressPDF",L"Compress PDF",L"PDF",L"reduce size shrink scans");
        file(L"Contact",L"PDF page grid",L"PDF",L"contact sheet");
        file(L"Text",L"Extract PDF text",L"PDF");
        file(L"VideoEditor",L"Edit video",L"Video",L"clip movie editor trim crop speed mirror rotate mute reverse");
        file(L"Trim",L"Trim media",L"Video Audio",L"cut");
        file(L"Speed",L"Change speed",L"Video Audio");
        file(L"Silent",L"Mute video",L"Video",L"remove audio");
        file(L"Reverse",L"Reverse video",L"Video");
        file(L"Level",L"Level audio",L"Audio",L"normalize volume");
        file(L"Path",L"Copy path",L"Files");file(L"Name",L"Copy name",L"Files");
        file(L"SHA256",L"SHA256 checksum",L"Files",L"hash");
        file(L"Info",L"File information",L"Files",L"properties");
        file(L"Copy",L"Copy to folder",L"Files");file(L"Collect",L"Copy files",L"Files");
        file(L"Duplicate",L"Duplicate file",L"Files");file(L"Reveal",L"Show in Explorer",L"Files");
        file(L"Terminal",L"Open terminal",L"Files",L"cmd");
        file(L"Format",L"Format JSON",L"Code");file(L"Minify",L"Minify JSON",L"Code");
        file(L"Stats",L"File word count",L"Code");file(L"Contents",L"Copy text file",L"Code");
        if(kind==L"Folders"&&!files.empty())add(L"PasteFile",L"Paste as file",L"PasteFile",L"Selection");
        // Find the destination format in conversion queries such as "png to jpg".
        const auto last=q.substr(q.find_last_of(L' ')+1);
        auto format=[&](wstring type,wstring sources,wstring aliases){
            auto ext=fold(type);bool matches=!files.empty()&&sources.find(kind)!=wstring::npos;
            bool explicitTarget=last==ext||(ext==L"jpg"&&last==L"jpeg")||(ext==L"mp3"&&(q==L"extract audio"||q==L"audio video"||q==L"get audio video"));
            if(!q.empty()&&!matches&&!explicitTarget&&q.find(L"convert")==wstring::npos&&q.find(L"export")==wstring::npos)return;
            wstring label=L"Convert to "+type;
            int score=rank(q,fold(label),fold(label+L" "+aliases+L" export "+ext),prefix,whole);
            if(explicitTarget&&(q==last||q.find(L"convert")!=wstring::npos||q.find(L"export")!=wstring::npos||
                fold(query).find(L" to ")!=wstring::npos||fold(query).find(L" into ")!=wstring::npos||ext==L"mp3"))score=1;
            if(score>=0)rows.push_back({(matches?L"As:":L"Pick:As:")+type,label,L"Universal",matches?L"Selection":L"Choose files",score});
        };
        for(auto type:{L"JPG",L"PNG"})format(type,L"Images PDF",L"jpeg photo");
        for(auto type:{L"WebP",L"AVIF",L"BMP",L"TIFF"})format(type,L"Images",L"image");
        format(L"PDF",L"Images Office",L"document");
        for(auto type:{L"MP4",L"MOV",L"GIF"})format(type,L"Video",L"video");
        for(auto type:{L"MP3",L"WAV",L"M4A"})format(type,L"Video Audio",L"audio");
        format(L"FLAC",L"Audio",L"audio");
        add(L"Workflows",L"Workflows",L"Tools",L"Actions",L"custom commands snippets quicklinks create workflow recipes");
        add(L"QuickActions",L"Quick actions",L"Tools",L"Files",L"batch workflow");
        add(L"WebRecipe",L"Prepare for web",L"Resize",L"Images",L"optimize webp workflow");
        add(L"PackFiles",L"Create ZIP",L"Files",L"Files",L"archive zip these");
        add(L"TextTools",L"Text tools",L"Clipboard",L"Clipboard",L"transform paste uppercase lowercase trim sort lines deduplicate extract urls");
        add(L"QuickGif",L"Quick GIF",L"Capture",L"Capture",L"record screen gif");
        add(L"Swatches",L"Colour palette",L"Colour",L"Image",L"color palette hex dominant colours");
        add(L"FindDuplicates",L"Find duplicates",L"Files",L"Files",L"duplicate finder identical files");
        add(L"DiffText",L"Compare text files",L"Compare",L"Text",L"diff lines");
        if(q.size()>=2){
            for(auto& page:WindowsSettings::pages)
                add(page.target,page.title,L"Settings",q.find(L"settings")!=wstring::npos&&q!=L"settings"?L"Windows settings":L"Windows",page.aliases);
        }
        for(auto& entry:savedActions){
            auto cmd=L"Saved:"+std::to_wstring(entry.id);
            if(!q.empty()&&terms(entry.name)==q)rows.push_back({cmd,entry.name,L"Tools",L"Saved",0});
            else add(cmd,entry.name,L"Tools",L"Saved",L"custom command");
        }
        // A direct tool name beats incidental keywords and fuzzy suggestions.
        if(!q.empty()&&std::any_of(rows.begin(),rows.end(),[](auto& r){return r.rank<=2;}))
            rows.erase(std::remove_if(rows.begin(),rows.end(),[](auto& r){return r.rank>14;}),rows.end());
        for(auto& row:rows)row.rank=SearchUsage::adjust(row.rank,q.empty(),row.op);
        return true;
    }
    void collectLocal(const LocalSearch::Query& local){
        // Sort by relevance within each source. A late file search must not
        // displace a matching tool while the user is about to press Enter.
        std::stable_sort(rows.begin(),rows.end(),[](auto& a,auto& b){return a.rank<b.rank;});
        if(active&&(!local.text.empty()||local.intent.active)){
            targets=LocalSearch::search(local,query,searching,limited);
            for(size_t i=0;i<targets.size();i++){
                auto& m=targets[i];auto& t=m.target;
                bool app=t.kind==LocalSearch::App,folder=t.kind==LocalSearch::Folder;
                wstring detail=L"App";
                if(!app){
                    auto parent=t.path.substr(0,t.path.rfind(L'\\'));
                    detail=parent.substr(parent.rfind(L'\\')+1);
                    if(parent.size()<=32)detail=parent;
                    else if(parent.size()>3)detail=parent.substr(0,3)+L"\u2026\\"+detail;
                    if(local.intent.large){
                        wchar_t size[40];swprintf(size,40,m.order>=1000000000?L"%.1f GB   ":L"%.1f MB   ",
                            double(m.order)/(m.order>=1000000000?1e9:1e6));
                        detail=size+detail;
                    }
                }
                rows.push_back({L"Local:"+std::to_wstring(i),t.title,app?L"Tools":folder?L"Files":L"Preview",detail,m.rank});
            }
        }else LocalSearch::cancel();
        resizeResults();
    }
    void reset(){clearLocal();answer={};completion.clear();unitOptions.clear();allSelected=false;active=false;mix=from=0;oldHeight=targetHeight=height=343;query.clear();rows.clear();selected=0;goal=offset=0;underPointer=-1;}
    unsigned example=0;
    void toggle(bool on){
        if(on&&!active)savedActions=ActionCatalog::list();
        if(on&&!active)example=(example+1)%3;
        active=on;from=mix;start=nowMs();GetCursorPos(&pointer);
        if(on){hot=-1;searchHover=0;std::fill_n(level,8,0.f);}
        else{oldHeight=height;targetHeight=343;heightStart=start;}
        if(!paint.motion){mix=on?1:0;height=targetHeight;}
    }
    bool step(double now){
        auto ease=[](double t){float u=std::clamp(float(t),0.f,1.f);return u*u*(3-2*u);};
        mix=now-start>=145?(active?1.f:0.f):from+((active?1.f:0.f)-from)*ease((now-start)/145.);
        height=now-heightStart>=120?targetHeight:oldHeight+(targetHeight-oldHeight)*ease((now-heightStart)/120.);
        if(offset!=goal){
            float dt=std::clamp(float(now-scrollTick),1.f,80.f);scrollTick=now;
            offset+=(goal-offset)*(1-std::exp(-dt/32.f));
            if(std::abs(goal-offset)<.008f)offset=goal;
            if(underPointer>=0)selected=std::clamp(int(offset+underPointer/44.f),0,int(rows.size())-1);
        }
        return mix!=(active?1:0)||height!=targetHeight||offset!=goal;
    }
    void move(int delta){
        int n=int(rows.size());if(!n)return;
        underPointer=-1;
        selected=(selected+n+delta)%n;
        goal=std::clamp(goal,float(std::max(0,selected-limit+1)),float(std::min(selected,std::max(0,n-limit))));
        if(!paint.motion||std::abs(goal-offset)>limit)offset=goal;
        else if(goal!=offset){scrollTick=nowMs();requestFrame();}
        GetCursorPos(&pointer);
    }
    void wheel(int delta,POINT pt){
        int n=int(rows.size());
        if(!delta||!n)return;
        previewArmed=true;
        float next=std::clamp(goal-2.f*delta/WHEEL_DELTA,0.f,float(std::max(0,n-limit)));
        if(next==goal)return;
        if(goal==offset)scrollTick=nowMs();
        goal=next;
        float yInList=pt.y/paint.scale-y()-58;
        underPointer=(pt.x/paint.scale>=17&&pt.x/paint.scale<343&&yInList>=0&&yInList<limit*44)?int(yInList):-1;
        if(underPointer<0)selected=std::clamp(selected,int(ceil(goal)),int(goal)+limit-1);
        if(paint.motion)requestFrame();
        else{
            offset=goal;
            if(underPointer>=0)selected=std::min(n-1,int(offset+underPointer/44.f));
        }
    }
    float y()const{return 8.5f+5.5f*mix;}
    int hit(POINT pt)const{
        float x=pt.x/paint.scale,b=pt.y/paint.scale-y();
        if(x<9||x>=351||b<0||b>=height)return -2;
        if(b<58||x<17||x>343)return -1;
        int i=int(offset+(b-58)/44);return b<58+limit*44&&i<int(rows.size())?i:-1;
    }
    ComPtr<IDWriteTextFormat> inputFont,resultFont;
    void draw(){
        auto& p=paint;auto rt=p.rt.Get();
        if(!inputFont||!resultFont){
            for(auto f:{std::addressof(inputFont),std::addressof(resultFont)}){
                p.dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,
                    f==std::addressof(inputFont)?17.f:14.5f,L"en-us",f->GetAddressOf());
                if(!*f)return;
                (*f)->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);(*f)->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            }
        }
        float a=std::max(0.f,(mix-.35f)/.65f);
        float t=y()+9*(1-mix);
        rt->PushAxisAlignedClip(RectF(19,y()+4,341,y()+height-5),D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        p.symbol(outline(L"Reveal"),37,t+27,.86f,p.accent,a);
        static constexpr const wchar_t* hints[]={L"Search or try 100 USD in EUR",L"Search or try 15% of 840",L"Search or try 5 miles in km"};
        wstring shown=actionsOpen()?actionTarget.title:query.empty()?hints[example]:query;ComPtr<IDWriteTextLayout> layout;
        p.dw->CreateTextLayout(shown.data(),UINT32(shown.size()),inputFont.Get(),2000,38,&layout);
        if(layout){
            DWRITE_TEXT_METRICS metrics{};layout->GetMetrics(&metrics);
            float width=metrics.widthIncludingTrailingWhitespace;
            rt->PushAxisAlignedClip(RectF(59,t+5,321,t+48),D2D1_ANTIALIAS_MODE_ALIASED);
            if(allSelected)rt->FillRectangle(RectF(59,t+15,61+std::min(width,256.f),t+39),p.color(p.accent,.34f*a));
            rt->DrawTextLayout(Point2F(59-std::max(0.f,width-256),t+8),layout.Get(),p.color(p.ink,a*(query.empty()?.52f:1.f)));
            float caret=59+(query.empty()?0:std::min(256.f,width)+2);
            if(!actionsOpen()&&!allSelected&&!completion.empty()&&caret<314)
                rt->DrawText(completion.data(),UINT32(completion.size()),inputFont.Get(),RectF(caret+1,t+8,480,t+46),
                             p.color(p.ink,.48f*a),D2D1_DRAW_TEXT_OPTIONS_CLIP);
            if(!actionsOpen()&&!allSelected)rt->DrawLine(Point2F(caret,t+18),Point2F(caret,t+36),p.color(p.accent,a),1.4f);
            rt->PopAxisAlignedClip();
        }
        rt->DrawLine(Point2F(25,t+51),Point2F(335,t+51),p.color(p.ink,.13f*a));
        if(rows.empty())p.label(searching?L"Searching…":historyOff?L"Remember files is off":limited?L"No matches in indexed folders":L"No matches",180,t+80,p.ink,280,.65f*a);
        rt->PushAxisAlignedClip(RectF(19,t+58,341,t+58+44*limit),D2D1_ANTIALIAS_MODE_ALIASED);
        for(int j=int(offset);j<offset+limit&&j<int(rows.size());j++){
            auto& r=rows[j];bool picked=j==selected;
            float cy=t+80+roundf(44*(j-offset));
            if(picked&&(p.look.highlight||p.contrast))rt->FillRoundedRectangle(RoundedRect(RectF(19,cy-20,341,cy+20),7,7),p.color(p.ink,(p.light?.07f:.10f)*a));
            if(r.op==L"Calculation"){
                auto ink=p.color(p.accent,a);
                for(float dy:{-2.5f,2.5f})rt->DrawLine(Point2F(31,cy+dy),Point2F(44,cy+dy),ink,1.7f);
                float right=answer.valid?299.f:329.f;
                float mid=r.detail.empty()?cy:cy-8;
                auto font=r.title.size()>23?resultFont.Get():inputFont.Get();
                rt->DrawText(r.title.data(),UINT32(r.title.size()),font,RectF(59,mid-14,right,mid+14),
                            p.color(picked?p.accent:p.ink,a*(answer.valid?1.f:.68f)),D2D1_DRAW_TEXT_OPTIONS_CLIP);
                if(!r.detail.empty()){
                    auto& detail=r.detail;
                    rt->DrawText(detail.data(),UINT32(detail.size()),resultFont.Get(),RectF(59,cy+1,299,cy+21),
                                 p.color(p.ink,.64f*a),D2D1_DRAW_TEXT_OPTIONS_CLIP);
                }
                if(answer.valid)p.symbol(outline(L"Copy"),317,cy,.83f,p.accent,a);
                continue;
            }
            p.symbol(outline(r.icon),38,cy,.81f,picked?p.accent:p.ink,a);
            if(r.op.rfind(L"Local:",0)==0){
                rt->DrawText(r.title.data(),UINT32(r.title.size()),resultFont.Get(),RectF(59,cy-20,picked&&document(j)?282:329,cy+1),
                    p.color(picked?p.accent:p.ink,a),D2D1_DRAW_TEXT_OPTIONS_CLIP);
                bool menuHint=picked&&document(j);
                if(menuHint)p.label(L"Tab",306,cy,p.accent,40,a*.88f);
                rt->DrawText(r.detail.data(),UINT32(r.detail.size()),resultFont.Get(),RectF(59,cy,menuHint?282:329,cy+19),
                    p.color(p.ink,.64f*a),D2D1_DRAW_TEXT_OPTIONS_CLIP);
                continue;
            }
            rt->DrawText(r.title.data(),UINT32(r.title.size()),resultFont.Get(),RectF(59,cy-19,240,cy+19),p.color(picked?p.accent:p.ink,a),D2D1_DRAW_TEXT_OPTIONS_CLIP);
            p.label(r.detail,285,cy,p.ink,100,a*(picked?.8f:.56f));
        }
        rt->PopAxisAlignedClip();
        if(rows.size()>limit){
            float track=height-70,len=std::max(12.f,track*limit/rows.size()),v=t+59+(track-len)*offset/(rows.size()-limit);
            rt->FillRoundedRectangle(RoundedRect(RectF(337,v,339,v+len),1,1),p.color(p.ink,a*.25f));
        }
        rt->PopAxisAlignedClip();
    }
};
static Palette palette;
