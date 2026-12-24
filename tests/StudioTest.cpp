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
    {
        Storage::MapView map;
        auto now=GetTickCount64();
        map.measuredAt=now;
        map.req.root=L"C:\\one\\";
        Storage::Request dest{L"C:\\two\\",true};
        map.cache.push_back({{L"C:\\old\\",true},{},now-31000,1024});
        map.cache.push_back({dest,{},now,1024});
        map.cache.back().result.skipped=17;
        for(int i=0;i<3;++i)
            map.cache.push_back({{to_wstring(i),true},{},now,1024});
        map.change(dest);
        require(!map.loading&&map.data.skipped==17&&map.cache.size()==4&&
                map.cache.front().request.root==L"0",L"Storage cache hit before eviction");
        map.data.lists[0].items.resize(1);
        map.data.lists[0].items[0].path.reserve(2200000);
        map.change({L"C:\\one\\",true});
        require(!map.loading&&map.cache.size()==3,L"Skip oversized storage reports");
    }
    {
        Temp temp;
        auto image=canvas(480,320);
        {Graphics g(image.get());g.Clear(Color::White);SolidBrush brush(Color::Blue);g.FillEllipse(&brush,30,30,200,200);}
        auto jpeg=temp.root/L"target.jpg";
        for(auto limit:{1800,12000}){
            jpegTarget(image,jpeg,limit);
            require(fs::file_size(jpeg)<=uint64_t(limit)&&load(jpeg)->GetWidth()>0,L"JPEG size and decode");
        }
        Capture capture;capture.desktop=image;capture.W=480;capture.H=320;
        auto target=canvas(480,320);
        {Graphics g(target.get());g.Clear(Color::Red);g.SetClip(Rect(100,100,40,40));capture.background(g);}
        Color inside,outside;target->GetPixel(110,110,&inside);target->GetPixel(99,110,&outside);
        require(inside.GetValue()==Color::Blue&&outside.GetValue()==Color::Red,L"Capture clip origin and bounds");
        ClipEntry original;original.encode(image);
        Clips history;history.starFile=temp.root/L"stars.dat";
        history.stars.assign(12,original);history.persist();history.stars.clear();history.restore();
        history.saved=true;history.query=L"480";history.W=478;history.H=222;
        auto view=canvas(history.W,history.H);Graphics g(view.get());
        require(history.stars.size()==12&&!history.stars.front().thumb,L"Defer favourite thumbnails");
        history.draw(g);
        require(history.visible.size()==12&&history.stars[0].thumb&&history.stars[1].thumb&&
                !history.stars[2].thumb,L"Only render visible thumbnails");
        history.top=10;history.hits.clear();history.draw(g);
        require(history.stars.back().thumb&&!history.stars[5].thumb,L"Render newly visible favourites");
        ClipEntry invalid;invalid.png=original.png;invalid.png[16]=255;
        require(!invalid.describePng(),L"Reject oversized image headers");
    }
    {
        Temp temp;Items paths={temp.root/L"my file.pdf",temp.root/L"second.png"};
        for(auto& p:paths)writeText(p,L"test");
        auto block=dropData(paths);auto decoded=droppedFiles((HDROP)block);GlobalFree(block);
        require(decoded==paths,L"Explorer file list");
        Str first=paths[0].wstring();
        require(shelfTextFiles(L"\""+first+L"\"\r\n\""+paths[1].wstring()+L"\"")==paths,L"Copy as path");
        require(shelfTextFiles(first)==Items{paths[0]}&&shelfTextFiles(first+L"\nother text").empty()
                &&shelfTextFiles(L"\\\\example\\share\\file").empty(),L"Plain clipboard paths");
    }
    if(Acceleration::use(Acceleration::Cpu,true)||Acceleration::use(Acceleration::Automatic,false)||
       !Acceleration::use(Acceleration::Automatic,true)||!Acceleration::use(Acceleration::PreferGpu,false))return 91;
    if(fs::is_regular_file(L"release/Oryn.OCR.exe")){
        // Exercise the real worker fallback without changing user preferences.
        Temp isolated;
        auto previous=home;
        home=isolated.root;
        fs::create_directories(home/L"ocr");
        fs::copy_file(previous.parent_path()/L"release/Oryn.OCR.exe",home/L"Oryn.OCR.exe");
        for(auto file:{L"onnxruntime.dll",L"cutout12.onnx",L"cutout-detail.onnx"})
            fs::copy_file(previous.parent_path()/L"release/ocr"/file,home/L"ocr"/file);
        auto pic=canvas(256,256);
        {Graphics g(pic.get());g.Clear(Color::White);SolidBrush brush(Color::Red);g.FillEllipse(&brush,50,50,156,156);}
        Vision::Batch batch(8,true);batch.worker.gpu=true;
        batch.worker.simulateGpuFailure=true;
        vector<BYTE> mask,again;
        DWORD status=1;
        Vision::paddle(pic,&status,nullptr,&mask,true,nullptr,&batch);
        if(status||batch.worker.gpu||mask.size()!=1024*1024)return 92;
        auto process=batch.worker.process;
        Vision::paddle(pic,&status,nullptr,&again,true,nullptr,&batch);
        if(status||!process||process!=batch.worker.process||mask!=again)return 93;
        HANDLE wait=nullptr;
        if(!DuplicateHandle(GetCurrentProcess(),process,GetCurrentProcess(),&wait,SYNCHRONIZE,FALSE,0))return 94;
        batch.worker.reset();
        auto stopped=WaitForSingleObject(wait,5000);CloseHandle(wait);
        if(stopped!=WAIT_OBJECT_0)return 95;
        home=previous;
        std::cout<<"Cutout fallback, repeated mask and worker cleanup OK\n";
    }
    {
        Temp temp;
        auto page=canvas(120,160);
        {Graphics g(page.get());g.Clear(Color::White);}
        auto first=temp.root/L"first.pdf",second=temp.root/L"second.pdf";
        {PDF::Doc pdf;pdf.insert(page,false,120,160);pdf.insert(page,false,140,180);pdf.save(first);}
        {PDF::Doc pdf;pdf.insert(page,false,200,150);pdf.save(second);}
        Conversion c;c.files={first};c.op=L"Pages";
        PageEditor editor(c);editor.W=824;editor.H=536;editor.append(c.files,false);
        editor.nextThumb();editor.collectThumb();
        require(editor.thumbs.at({0,0})!=nullptr,L"PDF thumbnail");
        editor.onlySelected=true;editor.message(WM_SIZE,0,MAKELPARAM(824,536));
        require(editor.onlySelected,L"Resize broadened export scope");
        editor.onlySelected=false;
        editor.append({second},true);editor.drop(0);editor.click(4);editor.click(5);
        editor.click(6);editor.click(2);editor.click(3);editor.click(2);
        require(c.layout.size()==4&&c.layout[0].file==1&&c.layout[1].turns==1,L"Page history");
        editor.click(7);require(c.layout.size()==1,L"Extract page");editor.click(2);
        c.process();PDF::Doc result(c.outputs.front().temp);
        require(result.count()==4&&result.render(0,200)->GetWidth()==150&&
            result.render(1,200)->GetWidth()==150&&result.render(2,160)->GetWidth()==120&&
            result.render(3,180)->GetWidth()==140&&PDF::Doc(first).count()==2,L"Edited PDF order and rotation");
        auto sig=canvas(40,20);
        {Graphics g(sig.get());g.Clear(Color::Black);}
        c.layout.front().mark=make_shared<Conversion::Mark>(Conversion::Mark{sig,{0,.25,.3,.4},1});
        c.layout[2].splitBefore=true;c.pdfMode=L"Split";c.process();
        require(c.outputs.size()==3&&PDF::Doc(c.outputs[1].temp).count()==2&&PDF::Doc(c.outputs[2].temp).count()==2,L"Split points");
        auto signedPage=PDF::Doc(c.outputs[1].temp).render(0,200);Color signedPixel;
        signedPage->GetPixel(60,70,&signedPixel);require(signedPixel.GetR()<20,L"Rotated signature");
        c.pdfMode=L"Compress";c.process();
        require(PDF::Doc(c.outputs.back().temp).count()==4,L"Compress scan");
        c.pdfMode=L"PNG";c.layout.resize(1);c.process();
        require(load(c.outputs.back().temp)->GetHeight()==2200,L"Export image");
        auto image=canvas(128,128);
        {Graphics g(image.get());g.Clear(Color(255,110,150,190));SolidBrush orange(Color(255,238,140,30));g.FillRectangle(&orange,32,32,64,64);}
        auto matte=canvas(128,128);
        {Graphics g(matte.get());g.Clear(Color(0,0,0,0));SolidBrush b(Color::White);g.FillRectangle(&b,32,32,32,32);}
        Color key,p;
        require(ColourKey::suggest(image,matte,key),L"Colour key suggestion");
        auto cut=ColourKey::apply(image,key);cut->GetPixel(10,10,&p);require(!p.GetA(),L"Sky");
        cut->GetPixel(85,85,&p);require(p.GetA()==255&&!ColourKey::suggest(image,cut,key),L"Recover foreground");
        CutoutEditor edit;edit.prepare(image,cut);edit.trim=true;
        require(edit.result()->GetWidth()==64,L"Trim margins");
        edit.subtract=true;
        edit.task=async(launch::async,[]{
            vector<BYTE> mask(320*320);
            for(int i=0;i<320*320;i++)if(i%320>160)mask[i]=255;
            return mask;
        });
        edit.task.wait();edit.finishSelection();
        require(edit.alpha[64*128+42]==255&&!edit.alpha[64*128+85],L"Exclude preserves other subjects");
        edit.click(7);edit.subtract=false;
        edit.box={0,0,128,128};edit.mode=2;edit.last={64,64};edit.saveState();edit.brush(edit.last);
        require(!edit.alpha[64*128+64],L"Erase subject");edit.click(7);
        require(edit.alpha[64*128+64]==255,L"Undo erase");edit.click(4);
        require(edit.alpha[32*128+32]<255,L"Feather edges");
        ConvertPanel panel;panel.W=688;panel.H=446;panel.done=true;
        panel.job.op=L"Cutout";panel.job.outputs.push_back({L"test.png",L"out.png"});
        panel.before=image;panel.after=cut;
        panel.message(WM_KEYDOWN,'B',0);
        require(panel.brush&&panel.brush->mode==2,L"Open brush directly");
        auto stroke=[&]{
            panel.message(WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(344,219));
            panel.message(WM_LBUTTONUP,0,MAKELPARAM(344,219));
            auto result=panel.brush->touchUp(cut);
            result->GetPixel(85,85,&p);require(p.GetA()==255,L"Keep untouched detail");
            result->GetPixel(64,64,&p);return p.GetA();
        };
        require(stroke()==0,L"Erase directly on preview");
        panel.click(57);require(stroke()==255,L"Restore original pixels");
        panel.click(60);require(!panel.brush->alpha[64*128+64],L"Undo restore");
        panel.message(WM_KEYDOWN,VK_ESCAPE,0);
        cut->GetPixel(64,64,&p);require(!panel.brush&&p.GetA()==255,L"Cancel without modifying cutout");
    }
    {
        Color p;
        ImageEditor editor;auto photo=canvas(8,4);
        photo->SetPixel(0,0,Color(255,255,0,0));
        editor.prepare(photo);editor.click(3);editor.click(2);
        auto turned=editor.render(true);turned->GetPixel(3,7,&p);
        require(p.GetR()==255&&turned->GetWidth()==4,L"Rotate after mirror");
        editor.click(4);editor.render(true)->GetPixel(3,7,&p);
        require(p.GetR()==p.GetB()&&p.GetR()>0,L"Grayscale");
        editor.click(1);editor.digits=L"16000";require(!editor.validWidth(),L"Reject huge resize");
        editor.digits=L"12";editor.click(10);
        require(editor.render(true)->GetHeight()==24,L"Proportional resize");
        editor.click(5);require(editor.state.width==4,L"Undo resize");
        editor.click(6);require(editor.state.width==12,L"Redo resize");
        photo->GetPixel(0,0,&p);require(p.GetR()==255&&!p.GetG(),L"Preserve image source");
        editor.area={0,0,40,80};editor.click(editor.CropArea);editor.selection={20,40,20,40};
        auto size=editor.croppedSize(editor.sourceBox(editor.selection));
        editor.click(editor.Apply);
        auto cropped=editor.render(true);
        require(size.Width==int(cropped->GetWidth())&&size.Height==int(cropped->GetHeight()),L"Crop preview matches export");
        require(cropped->GetWidth()==6&&cropped->GetHeight()==12&&editor.state.frame.X==0&&editor.state.frame.Y==0,L"Crop after rotate, flip and resize");
        editor.click(5);require(editor.state.frame.Width==8,L"Undo crop");
    }
    {
        auto photo=canvas(256,128);
        {Graphics g(photo.get());g.Clear(Color::Black);SolidBrush white(Color::White);
            for(int i=0;i<256;i+=2)g.FillRectangle(&white,i,0,1,128);}
        ImageEditor editor;editor.prepare(photo);editor.area={0,0,256,128};
        editor.click(editor.BlurArea);editor.selection={20,20,100,80};editor.previewRegion();
        editor.click(editor.Apply);Color p;
        editor.render(true)->GetPixel(50,50,&p);require(p.GetR()>0&&p.GetR()<255,L"Blur selection");
        editor.render(true)->GetPixel(200,50,&p);require(p.GetR()==255,L"Outside selection");
        editor.click(5);editor.click(editor.BlurArea);editor.selection={20,20,100,80};
        editor.click(editor.Mosaic);editor.click(editor.Apply);editor.click(2);
        editor.render(true)->GetPixel(77,50,&p);require(p.GetR()>0&&p.GetR()<255,L"Rotate pixelated region");
        editor.click(editor.Adjust);editor.levels[0]=40;editor.click(editor.Apply);
        editor.render(true)->GetPixel(77,201,&p);require(p.GetR()>80,L"Apply brightness");
        editor.click(editor.Compare);editor.compare->GetPixel(77,201,&p);
        require(!p.GetR(),L"Before view shares current orientation");
        editor.click(editor.Compare);editor.mask.assign(1024*1024,0);editor.click(editor.Cutout);
        editor.render(true)->GetPixel(77,201,&p);require(!p.GetA(),L"Cutout alpha");
        editor.click(5);editor.render(true)->GetPixel(77,201,&p);require(p.GetA()==255,L"Undo cutout");
        std::cout<<"Image editor geometry, effects, compare and alpha OK"<<std::endl;
        std::cout<<"PDF page edits and colour key OK"<<std::endl;
    }
    {
        Vision::Readout cells{L"Item\r\nQty\r\nPrice\r\nTea\r\n=SUM(A1)",{
            {10,5,35,14},{130,6,20,14},{210,5,50,14},{10,35,24,14},{210,35,80,14}}};
        require(Insight::table(cells)==L"Item\tQty\tPrice\r\nTea\t\t'=SUM(A1)",L"Table alignment");
        require(Insight::calculation(L"18 * 4").copy==L"72",L"Calculation");
        require(Insight::calculation(L"6'2\"").valid&&Insight::calculation(L"32 F").valid,L"Measurement");
        require(Insight::price(L"Total: \u00a3149.99")==L"149.99 GBP",L"Price");
        require(Insight::phone(L"+1 (202) 555-0123")==L"+12025550123",L"Phone");
        auto page=canvas(480,420);
        {
            Graphics g(page.get());g.Clear(Color::Black);SolidBrush paper(Color::White);
            Point corners[]={{60,40},{420,65},{390,380},{70,360}};
            g.FillPolygon(&paper,corners,4);
        }
        auto scan=Paper::clean(page);
        require(scan->GetWidth()<400&&scan->GetHeight()>280,L"Page detection");
        Temp tmp;auto output=tmp.root/L"Searchable.pdf";
        {PDF::Doc doc;doc.insert(scan);DocumentOCR::TextLayer layer{doc};
        layer.add(0,{L"North Coast",{{12,15,120,18}}},scan->GetWidth(),scan->GetHeight());doc.save(output);}
        require(PDF::Doc(output).pageText(0).find(L"North Coast")!=Str::npos,L"Searchable PDF");
        std::cout<<"Smart Capture, table, scan and PDF text OK\n";
    }
    Office::inspectPackage(fs::absolute(L"checks/hyperlink.docx"));
    try{Office::inspectPackage(fs::absolute(L"checks/image.docx"));return 12;}
    catch(const Str& e){if(e.find(L"external resources")==Str::npos)throw;}
    std::cout<<"Office relationship filtering OK\n";
    {
        Path root;
        {
            Temp scratch;root=scratch.root;
            if(root.native().size()>2&&root.native()[1]==':'){
                Path deep=L"\\\\?\\"+root.native();
                for(int i=0;i<12;i++)deep/=L"nested-profile-folder";
                fs::create_directories(deep);
                writeText(deep/L"settings.txt",L"scratch");
            }
        }
        require(!fs::exists(root),L"Long profile cleanup");
        Temp tmp;
        auto csv=tmp.root/L"data.csv",json=tmp.root/L"data.json",book=tmp.root/L"data.xlsx";
        writeText(csv,L"Name,Note\r\nAda,\"Hello, \"\"Ada\"\"\nline two\"\r\n");
        DataFormats::table(csv,json,L"JSON");
        auto table=DataFormats::objects(readText(json));
        require(table.size()==2&&table[1][1]==L"Hello, \"Ada\"\nline two",L"CSV quoting");
        try{DataFormats::objects(L"[{\"a\":1,\"a\":2}]");return 71;}catch(const Str&){}
        try{DataFormats::parse(L"\"a\"extra,b",',');return 72;}catch(const Str&){}
        require(DataFormats::parse(L"\"\",\"one\"\r\n",',').at(0)==Args({L"",L"one"}),L"Empty quoted cell");
        DataFormats::table(json,book,L"XLSX");Office::inspectPackage(book);
        require(commonFormats({csv,json})==Args({L"XLSX",L"TSV"}),L"Common data formats");
        require(formatsFor(L"clip.mp4")==Args({L"MOV",L"GIF",L"MP3",L"WAV",L"M4A"}),L"Video choices");
        require(Office::supported(L"report.ods",L".xlsx")&&!Office::supported(L"report.ods",L".docx"),L"Document routing");
        std::cout<<"Document choices, CSV, JSON and workbook OK\n";
    }
    ToolTypography type;
    {
        FormatChoice picker;picker.W=488;picker.H=106;
        picker.list=formatsFor(L"photo.png");
        picker.group(L"Image",{L"PNG",L"JPG",L"WebP",L"AVIF",L"TIFF",L"BMP"});
        auto target=canvas(488,106);Graphics g(target.get());
        picker.draw(g);
        require(picker.hits.size()==5&&picker.hit(461,65)==101,L"Forward overflow arrow");
        picker.click(101);picker.hits.clear();picker.draw(g);
        require(picker.hit(110,65)==100&&picker.hit(461,65)<0,L"Back overflow arrow");
        require(picker.hit(406,65)==4,L"Last format reachable");
    }
    if(GetEnvironmentVariableW(L"ORYN_TEST_WORKBOOK",nullptr,0)){
        wchar_t fixture[2048]{};
        require(GetEnvironmentVariableW(L"ORYN_TEST_WORKBOOK",fixture,2048)<2048,L"Workbook fixture path too long");
        Conversion job;job.files={Path(fixture)};job.op=L"CSV";job.process();
        require(job.outputs.size()==2,L"Expected two worksheets");
        for(auto& item:job.outputs){
            auto value=readText(item.temp);
            auto name=item.dest.stem().wstring();
            require((name.find(L"Sheet1")!=Str::npos&&value.find(L"First")!=Str::npos)||
                    (name.find(L"Sheet2")!=Str::npos&&value.find(L"Second")!=Str::npos),L"Sheet labels");
        }
        std::cout<<"Two named worksheet exports OK\n";
    }
    {
        CropEditor edit;edit.W=820;edit.H=548;
        edit.plan.width=640;edit.plan.height=480;edit.plan.reset();
        edit.preview=canvas(640,480);
        auto view=canvas(edit.W,edit.H);Graphics g(view.get());
        edit.draw(g);edit.ratio=2;edit.resetBox();
        require(edit.plan.box.Equals(Rect(80,0,480,480)),L"Square crop");
        edit.rotateBy(90);edit.plan.validate();
        require(edit.plan.box.Equals(Rect(0,80,480,480)),L"Crop orientation");
        edit.flipHorizontal();
        require(edit.plan.angle==270&&edit.plan.mirror,L"Horizontal flip after rotation");
        edit.flipHorizontal();
        edit.rotateBy(270);
        require(edit.plan.box.Equals(Rect(80,0,480,480)),L"Crop inverse rotation");
        edit.rotateBy(45);edit.plan.validate();
        auto angled=edit.plan.image(canvas(640,480));
        require(angled->GetWidth()==792&&angled->GetHeight()==792,L"Expanded rotation");
        edit.click(5);
        for(int i=0;i<7;++i){
            edit.ratio=i;edit.resetBox();
            for(int edge:{1,2,4,8,5,6,9,10,16}){
                edit.drag=edge;edit.initial=edit.plan.box;edit.origin={200,200};
                for(int x:{-300,20,175,229,460,990}){
                    edit.move(x,400-x);edit.plan.validate();
                }
                edit.resetBox();
            }
        }
        edit.plan.box={80,60,320,240};
        Temp samples;
        auto image=samples.root/L"fixture.png";
        savePic(canvas(2048,1024),image);
        CropPlan dims;
        auto small=wicLoad(image,&dims);
        require(small&&small->GetWidth()==1024&&dims.width==2048&&dims.height==1024,L"Scaled crop preview");
        auto result=edit.plan.image(canvas(320,240));
        require(result->GetWidth()==160&&result->GetHeight()==120,L"Relative batch crop");
        auto rejects=[](CropPlan bad){
            try{bad.validate();}catch(const Str&){return true;}return false;
        };
        auto invalid=edit.plan;invalid.box.X=INT_MAX;
        require(rejects(invalid),L"Crop overflow");
        invalid=edit.plan;invalid.duration=5;invalid.start=4;invalid.end=3;
        require(rejects(invalid),L"Reversed trim");
        invalid.end=NAN;require(rejects(invalid),L"Nonfinite trim");
        CropPlan clip;clip.width=320;clip.height=180;clip.duration=5;clip.reset();
        clip.backwards=true;clip.speed=1.5;clip.muted=true;
        require(clip.filter().find(L",reverse,setpts=PTS/1.5")!=Str::npos&&
                clip.audioFilter().find(L"areverse,atempo=1.5")==0,L"Combined video filters");
        clip.speed=NAN;require(rejects(clip),L"Nonfinite playback speed");
        clip.reset();require(!clip.backwards&&!clip.muted&&clip.speed==1&&clip.audioFilter().empty(),L"Reset video edits");
        Bitmap testPanel(414,300,PixelFormat32bppPARGB);
        Graphics testGraphics(&testPanel);
        Prompt prompt;prompt.W=440;prompt.label=L"Clip note";
        prompt.draw(testGraphics);
        require(prompt.hit(402,48)==2,L"Prompt apply aligned with text field");
        prompt.hits.clear();prompt.multiline=true;prompt.draw(testGraphics);
        require(prompt.hit(402,16)==2&&prompt.hit(402,56)<0,L"Clip note action above multiline editor");
        Translation translation;
        translation.W=414;translation.H=300;translation.pair=L"en-ar";
        translation.draw(testGraphics);
        require(translation.hit(85,270)==4,L"Google Translate visible before typing");
        translation.online=0;translation.hits.clear();translation.draw(testGraphics);
        int sendY=translation.divider()+23;
        require(translation.hit(36,sendY)!=10,L"No empty online sends");
        translation.original.body=L"sample";translation.hits.clear();translation.draw(testGraphics);
        require(translation.hit(36,sendY)==10&&translation.hit(348,270)==11,L"Explicit browser action and offline return");
        {
            Translation tr;tr.pair=L"en-es";
            tr.create(L"Translate test",414,300,false,0,0,true);
            for(int i=0;i<80;i++)tr.original.body+=L"Line of text\n";
            tr.editor();tr.output=tr.original.body;tr.draw(testGraphics);
            auto wheel=[&](HWND dest,int delta,int row){
                POINT pt{tr.px(40),tr.px(tr.header+row)};ClientToScreen(tr.h,&pt);
                SendMessageW(dest,WM_MOUSEWHEEL,MAKEWPARAM(0,delta),MAKELPARAM(pt.x,pt.y));
            };
            auto top=[&]{return SendMessageW(tr.edit,EM_GETFIRSTVISIBLELINE,0,0);};
            require(tr.sourcePane.limit&&tr.resultPane.limit&&!top(),L"Long translation panes");
            for(int i=0;i<12;i++)wheel(tr.edit,-10,65);
            require(top()==3&&!tr.resultPane.scroll,L"Trackpad scroll in input");
            wheel(tr.edit,-120,tr.divider()+25);
            require(top()==3&&tr.resultPane.scroll==40,L"Scroll result while input focused");
            wheel(tr.h,120,65);
            require(!top()&&tr.resultPane.scroll==40,L"Independent reverse input scroll");
            tr.original.body=L"Short";tr.setSource();tr.draw(testGraphics);
            require(!tr.sourcePane.limit,L"Short input needs no scrollbar");
        }
        for(int i=0;i<3;++i)require(!prompt.wheelSteps(MAKEWPARAM(0,30)),L"Fractional wheel input");
        require(prompt.wheelSteps(MAKEWPARAM(0,30))==1,L"Full wheel step");
        require(prompt.wheelSteps(MAKEWPARAM(0,-240))==-2,L"Multiple reverse wheel steps");
        Look zoomView;zoomView.sheet=true;zoomView.bufferW=16;zoomView.paintTop=1;zoomView.paintBottom=9;
        DWORD pixels[16*8]{};
        zoomView.framePixels=pixels;
        Bitmap sample(2,2,PixelFormat32bppARGB);
        {Graphics fill(&sample);fill.Clear(Color(128,255,0,0));}
        require(zoomView.fastPreview(testGraphics,sample,{-1,0,14,10},{0,0,16,10},Color(255,0,0,255)),L"Interactive resize");
        require(pixels[0]==0xff80007f&&pixels[7*16+12]==0xff80007f&&pixels[13]==0,L"Preview alpha and clipping");
        SignPad pad;pad.W=470;pad.H=268;
        require(pad.pad().Equals(Rect(20,50,430,140)),L"Default signature dimensions");
        pad.newStroke();pad.append({40,40});pad.append({180,40});
        pad.newStroke();pad.append({90,100});
        pad.click(8);Color linePixel,dotPixel;
        pad.sig->GetPixel(100,40,&linePixel);pad.sig->GetPixel(90,100,&dotPixel);
        require(linePixel.GetA()>200&&!dotPixel.GetA(),L"One stroke undo");
        pad.click(9);pad.sig->GetPixel(90,100,&dotPixel);
        require(dotPixel.GetA()>200,L"Signature redo");
        pad.click(1);require(!pad.marked,L"Clear drawing");
        pad.click(8);require(pad.marked,L"Undo clear");
        pad.newStroke();pad.append({45,55});pad.click(9);
        require(pad.marked&&pad.cursor==int(pad.strokes.size()),L"Discard redo branch");
        pad.W=900;pad.H=408;
        require(pad.pad().Width==860&&pad.pad().Height==280,L"Signature resize");
        Placement placement;
        placement.sig=canvas(40,10);placement.page={0,0,400,400};placement.position();
        int left=placement.stamp.X,top=placement.stamp.Y;
        placement.message(WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(left+2,top+3));
        require(placement.stamp.X==left&&placement.stamp.Y==top,L"Signature grab anchor");
        placement.message(WM_LBUTTONUP,0,MAKELPARAM(left-18,top-17));
        require(!placement.moving&&abs(placement.stamp.X-left+20)<=1&&abs(placement.stamp.Y-top+20)<=1,L"Signature drag release");
        require(pad.output()->GetWidth()==2580,L"Vector signature export");
        for(int dpi:{96,120,144,168,192}){
            placement.viewDpi=dpi;placement.spot.width=.12;placement.position();
            placement.message(WM_LBUTTONDOWN,MK_LBUTTON,placement.logicalMouse(MAKELPARAM(150,150)));
            auto start=placement.deviceStamp();
            for(int i=1;i<=90;i++){
                placement.message(WM_MOUSEMOVE,MK_LBUTTON,placement.logicalMouse(MAKELPARAM(150+i,150-i)));
                auto pos=placement.deviceStamp();
                require(pos.X==start.X+i&&pos.Y==start.Y-i,L"One physical pixel per drag step: DPI "+to_wstring(dpi)+L" step "+to_wstring(i));
            }
            placement.message(WM_LBUTTONUP,0,placement.logicalMouse(MAKELPARAM(240,60)));
        }
        OnlineTarget picker;
        picker.filter();
        require(picker.matches.size()==249,L"Online translation targets");
        picker.query=L"UR";picker.filter();
        require(Str(googleTargets[picker.matches.at(0)].code)==L"ur",L"Target by code");
        picker.query=L"traditional";picker.filter();
        require(Str(googleTargets[picker.matches.at(0)].code)==L"zh-TW",L"Target by partial name");
        picker.message(WM_MOUSEWHEEL,MAKEWPARAM(0,-120),0);
        require(!picker.top,L"Short language list should stay still");
        vector<Point> lineSamples{{0,0},{4,2}};
        Lecture::sample(lineSamples,{8,0});
        require(lineSamples[1].Y==1&&lineSamples.back().X==8,L"Pen stabilization");
        Mark path{},shape{};path.points={{0,0},{32,3},{52,0},{90,1}};
        require(InkFit::fit(path,shape)&&shape.tool==PenTool&&shape.points.size()==2,L"Line fit");
        path.points={{0,0},{50,80},{100,0},{0,0}};
        require(InkFit::fit(path,shape)&&shape.tool==InkTriangle,L"Triangle fit");
        for(int direction:{1,-1}){
            auto checkLoop=[&](vector<Point> points,int tool){
                if(direction<0)reverse(points.begin(),points.end());
                path.points=std::move(points);
                require(InkFit::fit(path,shape)&&shape.tool==tool,L"Overshot closed shape");
            };
            checkLoop({{106,213},{117,202},{125,186},{134,160},{145,124},{154,107},{166,93},{176,84},{182,81},{184,96},{190,121},{198,145},{208,166},{222,193},{195,197},{157,203},{115,210},{90,214},{66,218}},InkTriangle);
            for(auto corner:shape.points)require(corner.X>95,L"Triangle kept the overshoot");
            checkLoop({{100,150},{100,60},{220,60},{220,150},{62,150}},Box);
            require(shape.a.X>95,L"Rectangle kept the overshoot");
            vector<Point> loop;
            for(int i=0;i<=55;++i){
                double t=i*6.283185/48;
                loop.emplace_back(int(75*cos(t)),int(52*sin(t)));
            }
            checkLoop(loop,CircleTool);
        }
        path.points={{10,10},{100,10},{76,24},{100,10},{76,-5}};
        require(InkFit::fit(path,shape)&&shape.tool==InkArrow&&shape.b.X>95,L"Arrow fit");
        reverse(path.points.begin(),path.points.end());
        require(InkFit::fit(path,shape)&&shape.tool==InkArrow&&shape.b.X>95,L"Head first");
        path.points={{0,0},{50,80},{100,0}};
        require(!InkFit::fit(path,shape),L"Keep V freehand");
        path.points={{0,0},{100,0},{76,-18}};
        require(!InkFit::fit(path,shape),L"Keep one-sided hook freehand");
        path.points={{137,322},{143,299},{154,265},{165,239},{174,221},{186,206},{205,194},{230,183},{253,177},{282,171},{312,167},{342,164},{370,162},{399,160},{308,133},{372,133},{391,135},{404,140},{404,157},{371,214}};
        for(int direction:{1,-1}){
            require(InkFit::fit(path,shape)&&shape.tool==InkArrow&&shape.b.X>385&&shape.points.size()>8,
                    L"Asymmetric arrow with a retraced upper wing");
            reverse(path.points.begin(),path.points.end());
        }
        path.tool=PenTool;path.points.resize(14);
        Mark wings{};wings.points={{308,133},{372,133},{391,135},{404,140},{404,157},{371,214}};
        require(InkFit::joinHead(path,wings,shape)&&shape.b.X>385,L"Offset two-stroke arrow");
        for(int radius:{50,95}){
            path.points.clear();
            for(int i=0;i<=48;++i){
                double t=i*6.283185/48;
                path.points.emplace_back(int(radius*cos(t))+i%3,int(50*sin(t)));
            }
            require(InkFit::fit(path,shape)&&shape.tool==CircleTool,L"Oval fit");
        }
        Shelf collection;collection.paths={L"persistent"};
        require(collection.toolName(100).find(L"Space")!=Str::npos,L"Shelf preview hint");
        require(collection.toolName(6)==L"Add from clipboard (Ctrl+V)",L"Shelf shortcut");
        {
            Capture shot;shot.selecting=false;
            require(shot.toolName(PenTool)==L"Pen (4)"&&shot.toolName(21)==L"Save (Ctrl+S)",L"Capture shortcuts");
            require(CropEditor().toolName(6)==L"Review output (Enter)",L"Crop shortcut");
        }
        collection.switchShelf();
        collection.paths={L"temporary"};collection.switchShelf();
        require(collection.paths[0]==L"persistent"&&collection.other[0]==L"temporary",L"Shelf isolation");
        std::cout<<"Crop geometry, batch scaling, invalid ranges and shelf isolation OK\n";
    }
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
    std::vector<RECT> monitors;
    EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR,HDC,LPRECT r,LPARAM data)->BOOL{
        reinterpret_cast<std::vector<RECT>*>(data)->push_back(*r);return TRUE;
    },(LPARAM)&monitors);
    for(auto r:monitors){
        SetWindowPos(v.h,nullptr,r.left+50,r.top+50,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
        auto dpi=GetDpiForWindow(v.h);
        std::cout<<"Physical monitor at "<<r.left<<","<<r.top<<" DPI "<<dpi<<std::endl;
        if(v.viewDpi!=int(dpi)||IsWindowVisible(v.h))return 21;
        v.picked=-1;SendMessageW(v.h,WM_LBUTTONUP,0,MAKELPARAM(v.px(174),v.px(66)));
        if(v.picked!=7)return 22;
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
    {
        Lecture ink;
        auto& shape=ink.slides[0].emplace_back();
        shape.tool=Box;shape.a={0,0};shape.b={100,40};shape.width=2;
        shape.angle=90;shape.pose={2,0,300,220};
        // The right edge rotates to the bottom before the drag and resize.
        Point edge=shape.pose.map({50,70});
        if(ink.pick(edge,true)!=0||ink.pick(edge)!=0||ink.pick({50,70},true)!=-1)return 251;
    }
    std::vector<BYTE> bytes{1,2,3,4,5};
    auto encrypted=protect(bytes,true,true);
    if(protect(encrypted,false,true)!=bytes)return 8;
    try{protect(encrypted,false);return 9;}catch(const Str&){}
    Temp t;auto file=t.root/L"sample.json";writeText(file,L"{\"ok\":true}");
    if(Child::quote(L"D:\\")!=L"\"D:\\\\\"")return 10;
    if(run(L"where",{L"cmd.exe"},t.root/L"out.txt")||!fs::file_size(t.root/L"out.txt"))return 11;
    auto sample=t.root/L"sample.pdf";
    {PDF::Doc d;d.insert(canvas(50,50));d.save(sample);}
    {PDF::Doc d(sample);if(d.count()!=1||!d.render(0,100))return 13;
     PDF::Doc merged;merged.append(d);merged.append(d);merged.save(t.root/L"merged.pdf");}
    if(PDF::Doc(t.root/L"merged.pdf").count()!=2)return 14;
    // Unreferenced stream forces a large source without increasing page complexity.
    auto large=t.root/L"large.pdf";
    {
        std::ofstream out(large,std::ios::binary);
        out<<"%PDF-1.7\n";std::vector<std::streamoff> offsets;
        for(std::string body:{"<</Type/Catalog/Pages 2 0 R>>","<</Type/Pages/Count 1/Kids[3 0 R]>>",
                              "<</Type/Page/Parent 2 0 R/MediaBox[0 0 100 100]>>","<</Length 134217728>>"}){
            offsets.push_back(out.tellp());out<<offsets.size()<<" 0 obj\n"<<body<<"\n";
            if(offsets.size()==4){out<<"stream\n";out.seekp(134217728,ios::cur);out<<"\nendstream\n";}
            out<<"endobj\n";
        }
        auto xref=out.tellp();out<<"xref\n0 5\n0000000000 65535 f\r\n";
        for(auto offset:offsets)out<<std::setw(10)<<std::setfill('0')<<offset<<" 00000 n\r\n";
        out<<"trailer\n<</Size 5/Root 1 0 R>>\nstartxref\n"<<xref<<"\n%%EOF\n";
    }
    {PDF::Doc d(large);if(d.count()!=1||!d.render(0,100)||d.requested>1024*1024)return 23;
     std::cout<<"128 MiB PDF requested "<<d.requested<<" bytes for first page\n";}
    std::cout<<"PDF random access, render, save, merge OK"<<std::endl;
    try{Office::convert(L"timeout.fixture",t.root/L"timeout.pdf",180);return 15;}
    catch(const Str& e){if(e.find(L"timed out")==Str::npos)throw;}
    try{Office::convert(L"checks/image.docx",t.root/L"blocked.pdf");return 16;}
    catch(const Str& e){if(e.find(L"external resources")==Str::npos)throw;}
    std::cout<<"Office worker rejection and timeout OK"<<std::endl;
    auto source=t.root/L"src",dest=t.root/L"dest";
    fs::create_directories(source/L"nested");fs::create_directory(dest);
    writeText(source/L"nested/file.txt",L"test");
    Transfer transfer;
    auto copy=transfer.copy({source},dest);
    if(readText(copy/L"nested/file.txt")!=L"test"||transfer.bytes!=4)return 17;
    Transfer interrupted;interrupted.stop=true;
    try{interrupted.copy({source},dest);return 18;}catch(const Str&){}
    try{transfer.copy({source},source/L"nested");return 19;}catch(const Str&){}
    auto locked=t.root/L"locked.txt";writeText(locked,L"held");
    auto lock=CreateFileW(locked.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
    if(lock==INVALID_HANDLE_VALUE)return 24;
    bool failed=false;
    try{Transfer().copy({source,locked},dest);}catch(...){failed=true;}
    CloseHandle(lock);
    if(!failed)return 25;
    if(std::distance(fs::directory_iterator(dest),fs::directory_iterator{})!=1)return 20;
    std::cout<<"Folder transfer, cancellation and recursive destination guard OK"<<std::endl;
    std::cout<<"DPAPI separation, quoting and restricted subprocess output OK\n";
    return 0;
}
int main(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    instance=GetModuleHandleW(nullptr);home=fs::absolute(L"checks");OleInitialize(nullptr);
    GdiplusStartupInput input;ULONG_PTR gd;GdiplusStartup(&gd,&input,nullptr);
    int code=90;
    try{code=checksHidden();}catch(const Str& e){std::wcerr<<e<<std::endl;}
    GdiplusShutdown(gd);OleUninitialize();return code;
}
