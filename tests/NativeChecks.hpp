#pragma once
static int checks(bool office){
    auto dir=home/L"checks";fs::create_directories(dir);ofstream log(dir/L"tools.log");
    try{
        Shelf demo;
        for(int n=0;n<2;n++){
            if(n)demo.paths={L"Design/Coast.png",L"Notes/Brief.pdf",L"Clips/Replay.mp4"};
            demo.W=Shelf::shelfWidth;demo.H=demo.preferredHeight();
            auto view=canvas(demo.W,demo.H);
            {Graphics g(view.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);
             g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);demo.draw(g);}
            savePic(view,dir/(n?L"ShelfFiles.png":L"Shelf.png"));
        }
        auto brand=canvas(256,256);
        {Graphics g(brand.get());auto dc=g.GetHDC();
         auto icon=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,256,256,LR_SHARED);
         require(icon&&DrawIconEx(dc,0,0,icon,256,256,0,nullptr,DI_NORMAL),L"Icon resource");g.ReleaseHDC(dc);}
        savePic(brand,dir/L"Oryn.png");
        auto qr=Vision::qr(L"https://example.org/orbit");
        require(Vision::scan(qr)==L"https://example.org/orbit",L"QR round trip");
        auto slide=canvas(750,170);
        {Graphics g(slide.get());g.Clear(Color::White);text(g,L"ORBIT TEST 123456789",{10,10,730,145},46,Color::Black);}
        DWORD rc=99;size_t peak=0;auto startOCR=GetTickCount64();
        auto recognized=Vision::paddle(slide,&rc,&peak);
        log<<"Paddle "<<rc<<" "<<utf8(recognized.body)<<" peak KiB "<<peak/1024<<" time ms "<<GetTickCount64()-startOCR<<endl;
        require(!rc&&recognized.body.find(L"123456789")!=Str::npos,L"OCR digits");
        require(Vision::sparseOCR({L"ab",{{0,0,640,24}}})&&
                !Vision::sparseOCR({L"\u0639\u0631\u0628\u064a",{{0,0,640,24}}})&&
                !Vision::sparseOCR(recognized),L"OCR fallback selection");
        auto tilted=canvas(840,135);
        {
            Graphics g(tilted.get());g.Clear(Color::White);
            g.TranslateTransform(10,30);g.RotateTransform(-1.5f);
            text(g,L"Please keep your ticket until the end of the journey.",{0,0,810,70},24,Color::Black);
        }
        auto repeat=Vision::paddle(tilted,&rc);
        require(!rc&&repeat.body.find(L"keep your ticket")!=Str::npos,L"OCR tilted line");
        if(fs::exists(home/L"ocr/arabic_pp-ocrv5_mobile_rec.onnx")){
        auto arabic=canvas(700,128);
        {Graphics g(arabic.get());g.Clear(Color::White);text(g,L"\u0645\u0631\u062d\u0628\u0627 \u0628\u0627\u0644\u0639\u0627\u0644\u0645",{10,10,670,105},48,Color::Black);}
        startOCR=GetTickCount64();
        auto ar=Vision::paddle(arabic,&rc,&peak);
        log<<"Arabic "<<rc<<" "<<utf8(ar.body)<<" peak KiB "<<peak/1024<<" time ms "<<GetTickCount64()-startOCR<<endl;
        require(ar.body==L"\u0645\u0631\u062d\u0628\u0627 \u0628\u0627\u0644\u0639\u0627\u0644\u0645",L"Arabic reading order");
        }
        require(translationURL(L"a&b #\u0627",L"ar")==L"https://translate.google.com/?sl=auto&tl=ar&op=translate&text=a%26b%20%23%D8%A7",L"Translate URL encoding");
        require(recognized.body.find(L"ORBIT")!=Str::npos&&!recognized.boxes.empty(),L"OCR test");
        {
            Translation demo;demo.W=414;demo.H=328;demo.original.body=L"Please send me the file before the meeting.";
            demo.pair=L"en-ar";demo.target=(HWND)1;
            if(fs::exists(home/L"en-ar"/L"tokenizer.json")){
                demo.output=runTranslation(demo.original.body,demo.pair,demo.stop);
                require(arabicText(demo.output),L"Translation worker");
                log<<"Offline translation pipe passed"<<endl;
            }else demo.output=L"\u0645\u0631\u062d\u0628\u0627";
            auto pic=canvas(414,328);
            {Graphics g(pic.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);demo.draw(g);}
            savePic(pic,dir/L"Translation.png");
            demo.image=slide;demo.original.boxes={{30,20,600,100}};
            require(demo.overlay()->GetWidth()==750,L"Translation overlay");
        }
        log<<"OCR and QR passed"<<endl;
        Temp tmp;auto folder=tmp.root;
        require(cleanURL(L"https://youtu.be/test?si=abc&t=3&utm_campaign=x#x")==L"https://youtu.be/test?t=3#x",L"URL cleanup");
        Str track=L"https://open.spotify.com/track/0000000000000000000000";
        require(cleanURL(track+L"?si=0123456789abcdef")==track,L"Spotify share ID");
        require(cleanURL(track+L"?t=31&si=x&SI=y&utm_medium=social&context=abc#play")==track+L"?t=31&context=abc#play",L"Keep playback parameters");
        Str unrelated=L"https://notspotify.com/youtube.com/watch?si=important";
        require(cleanURL(unrelated)==unrelated,L"Host-specific cleanup");
        log<<"Spotify, playback and unrelated URL tests passed"<<endl;
        require(cleanURL(L"https://example.org/?si=abcdef0123456789&%75TM_source=a&q=two%20words&fbclid=1&ttclid=2&q=3#here")==L"https://example.org/?q=two%20words&q=3#here",L"General cleanup");
        require(cleanURL(L"https://x.com/a/status/3?s=46&t=abc")==L"https://x.com/a/status/3",L"Social cleanup");
        require(cleanURL(L"https://www.youtube.com/watch?v=abc&list=L&si=xyz&t=31")==L"https://www.youtube.com/watch?v=abc&list=L&t=31",L"Playlist cleanup");
        Str signedUrl=L"https://example.com/a?utm_source=x&X-Amz-Signature=123";
        require(cleanURL(signedUrl)==signedUrl,L"Signed link");
        require(baseURL(L"https://example.org/path?a=b#hash")==L"https://example.org/path",L"Base URL");
        log<<"General link cleanup and base URL passed"<<endl;
        require(uniqueLines(L"a\r\nb\na")==L"a\r\nb",L"Unique lines");
        auto green=parseColour(L"hsl(120, 100%, 50%)");
        require(green&&green->GetG()==255&&!green->GetR()&&!green->GetB(),L"HSL input");
        auto red=parseColour(L"rgb(255, 0, 0)");
        require(red&&colourString(*red,2)==L"hsl(0, 100%, 50%)",L"Colour conversion");
        {
            Items paths={folder/L"one.txt",folder/L"two.txt"};
            for(auto& p:paths)writeText(p,L"test");
            auto plan=renamePlan(paths,L"{name}-{n}",L"one",L"new",2);
            require(plan[0].filename()==L"NEW-01.txt",L"Rename preview");
            bool rejected=false;try{renamePlan(paths,L"dup",L"",L"",0);}catch(const Str&){rejected=true;}
            require(rejected,L"Duplicate rejection");
            moveBatch(paths,plan);moveBatch(plan,paths);
            require(fs::exists(paths[0])&&fs::exists(paths[1]),L"Undo rename");
        }
        log<<"Smart transforms and batch rename passed"<<endl;
        auto src=folder/L"Coast & sky.png";
        auto scene=canvas(1080,640);
        {
            Graphics g(scene.get());g.SetSmoothingMode(SmoothingModeAntiAlias);
            LinearGradientBrush field(Point(0,0),Point(1082,642),Color(255,29,65,88),Color(255,34,140,136));
            g.FillRectangle(&field,0,0,1080,640);
            Pen white(Color(155,210,255,255),3);
            g.DrawRectangle(&white,50,45,980,550);g.DrawLine(&white,540,45,540,595);g.DrawEllipse(&white,420,200,240,240);
            g.DrawRectangle(&white,50,190,150,260);g.DrawRectangle(&white,880,190,150,260);
            SolidBrush team(Color(255,255,226,95));
            for(auto p:vector<Point>{{120,340},{310,190},{310,440},{465,310},{695,250}})g.FillEllipse(&team,p.X-10,p.Y-10,21,21);
            text(g,L"REPLAY     /     02:16",{80,66,320,36},20,ink,true);
        }
        savePic(scene,src);
        {
            Clips clips;ClipEntry image;
            image.encode(scene);
            auto smaller=fitClipboardPNG(image,image.png.size()/2);
            require(smaller.png.size()<=image.png.size()/2&&smaller.decode()->GetWidth()<1080,L"Clipboard PNG compression");
            require(fitClipboardPNG(image,image.png.size()).png==image.png,L"Preserve in-budget screenshot");
            log<<"In-memory screenshot compression passed"<<endl;
            clips.starFile=folder/L"test.dat";clips.stars={image,{L"test"}};clips.persist();
            clips.stars.clear();clips.restore();
            require(clips.stars.size()==2&&clips.stars[0].png==image.png&&clips.stars[1].value==L"test",L"Favourite protection");
            auto copy=image.decode();Color pixel1,pixel2;
            scene->GetPixel(200,200,&pixel1);copy->GetPixel(200,200,&pixel2);
            require(pixel1.GetValue()==pixel2.GetValue()&&copy->GetWidth()==1080,L"Clipboard image round trip");
            clips.insert(image);clips.insert(image);require(clips.clips.size()==1,L"Image deduplication");
            clips.insert({L"Meeting notes and project references"});
            clips.W=478;clips.H=clips.preferredHeight();
            auto demo=canvas(clips.W,clips.H);
            {Graphics g(demo.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);clips.draw(g);}
            savePic(demo,dir/L"Clipboard.png");
            for(int i=0;i<45;i++)clips.insert({to_wstring(i)});
            require(clips.clips.size()==40,L"History limit");
            log<<"Clipboard PNG, preview, deduplication and history passed"<<endl;
        }
        Capture capture;capture.desktop=scene;capture.W=1080;capture.H=640;
        capture.monitor={0,0,1080,640};capture.select({55,50,960,520});
        capture.history.push_back({Arrow,{312,204},{440,294},capture.colors[1],5});
        capture.history.push_back({Box,{644,193},{751,291},capture.colors[2],4});
        capture.history.push_back({Step,{414,215},{},capture.colors[0],4,{},L"1"});
        capture.history.push_back({Type,{564,130},{},capture.colors[2],3,{},L"Watch this angle"});
        auto flat=capture.flatten();require(flat->GetWidth()==960,L"Selection failed.");
        auto screen=canvas(1080,640);{Graphics g(screen.get());g.SetSmoothingMode(SmoothingModeAntiAlias);capture.draw(g);}
        for(int id:{90,99})require(any_of(capture.hits.begin(),capture.hits.end(),[&](auto& hit){return hit.second==id&&capture.rectBar.Contains(hit.first);}),L"Primary OCR and translate");
        savePic(screen,dir/L"Capture.png");savePic(flat,dir/L"Selection.png");
        Lecture lecture;
        for(int section:{0,61,62}){
            auto bar=canvas(lecture.barWidth,lecture.barHeight);
            lecture.hits.clear();lecture.section=section;
            {Graphics g(bar.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);lecture.draw(g);}
            for(auto& hit:lecture.hits)require(hit.first.GetRight()<=lecture.barWidth&&hit.first.GetBottom()<=lecture.barHeight,L"Strip overflow");
            savePic(bar,dir/(section==0?L"LiveInk.png":section==61?L"Shapes.png":L"InkStyle.png"));
        }
        log<<"capture, coaching toolbar passed"<<endl;
        if(fs::exists(dir/L"sample.heic"))log<<"HEIC width "<<load(dir/L"sample.heic")->GetWidth()<<endl;
        auto original=hashFile(src);require(original.size()==64,L"SHA256");
        for(Str op:{L"PNG",L"JPG",L"TIFF",L"BMP",L"WebP",L"AVIF",L"Resize",L"Rotate",L"Mirror",L"Mono",L"Compress",L"Collage",L"PDF"}){
            Conversion job;job.op=op;job.arg=op==L"Resize"?L"480":L"0.013";job.files={src};if(op==L"PDF"||op==L"Collage")job.files.push_back(src);
            job.process();auto file=job.outputs.front().temp;
            if(op==L"PDF"){
                PDF::Doc doc(file);require(doc.count()==2,L"PDF page count");auto pic=doc.render(0,480);require(pic->GetWidth()==480,L"PDF render");
                Look preview;preview.W=640;preview.H=427;preview.pic=doc.render(0);preview.description=L"PDF   /   99 KB";
                for(int pages:{1,2}){
                    preview.hits.clear();preview.count=pages;
                    auto out=canvas(preview.W,preview.H);
                    {Graphics g(out.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);preview.draw(g);}
                    require((preview.hit(133,400)==3)==(pages>1),L"PDF navigation");
                    savePic(out,dir/(pages==1?L"Look.png":L"LookPages.png"));
                }
                for(Str action:{L"Merge",L"Pages",L"Sign",L"Text",L"Split",L"Images",L"PNG",L"JPG",L"Contact",L"Rotate"}){
                    Conversion pdf;pdf.op=action;pdf.files={file};if(action==L"Merge")pdf.files.push_back(file);
                    pdf.arg=L"2,1";pdf.signature=pic;pdf.process();
                    if(action==L"Contact")require(load(pdf.outputs[0].temp)->GetWidth()==1040,L"Page grid");
                    if(action==L"PNG"||action==L"JPG"){
                        require(pdf.outputs.size()==2&&pdf.outputs[1].page==1&&load(pdf.outputs.back().temp)->GetWidth()==2200,L"Page conversion");
                        ConvertPanel review;review.W=688;review.H=342;review.done=true;review.job.op=action;review.job.outputs=pdf.outputs;review.preview();
                        auto image=canvas(688,342);
                        {Graphics g(image.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);review.draw(g);}
                        savePic(image,dir/L"Conversion.png");
                        require(review.hit(600,310)==1&&review.hit(645,310)==2&&review.hit(555,310)==7,L"Review controls");
                    }
                    if(action==L"Merge")require(PDF::Doc(pdf.outputs.front().temp).count()==4,L"Merge count");
                    log<<utf8(action)<<" passed"<<endl;
                }
            }else{
                auto p=load(file);if(op==L"Resize")require(p->GetWidth()==480,L"Resize");
                if(op==L"Compress")require(fs::file_size(file)<=13000,L"JPEG target");
            }
            log<<utf8(op)<<" passed"<<endl;
        }
        auto svg=folder/L"input.svg";writeText(svg,L"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"128\" height=\"48\"><rect width=\"100\" height=\"30\" fill=\"red\"/></svg>");
        require(load(svg)->GetWidth()==128,L"SVG");
        auto json=folder/L"sample.json";writeText(json,L"{\"hello\": 123}");
        for(Str op:{L"ZIP",L"Format",L"Minify"}){
            Conversion job;job.files={json};job.op=op;if(op==L"ZIP")job.files.push_back(src);job.process();job.save();
        }
        log<<"SVG, ZIP, JSON passed"<<endl;
        auto clip=folder/L"clip.mp4";
        require(!run(L"ffmpeg",{L"-v",L"error",L"-f",L"lavfi",L"-i",L"testsrc2=s=640x480:d=3",L"-f",L"lavfi",L"-i",L"sine=duration=3",clip}),L"Generate test clip");
        {
            CropEditor video;video.source=clip;
            video.plan.probe(clip,video.scratch.root);
            auto expected=video.decode(1);
            require(bool(expected),L"Video preview");
            video.drag=22;video.cursor=.5;video.seek();
            video.drag=0;video.cursor=1;video.seek();
            auto until=GetTickCount64()+10000;
            Pic settled;
            while(GetTickCount64()<until){
                {lock_guard<mutex> lock(video.guard);
                    if(video.ready&&!video.wanted&&video.resolved){settled=video.latest;break;}}
                Sleep(10);
            }
            require(bool(settled),L"Video scrub timeout");
            auto a=folder/L"expected.png",b=folder/L"settled.png";
            savePic(expected,a);savePic(settled,b);
            require(hashFile(a)==hashFile(b),L"Settled video frame mismatch");
            log<<"Scrub and final seek passed"<<endl;
            auto& p=video.plan;p.box={32,24,320,240};p.start=.5;p.end=1.7;
            auto out=folder/L"cropped.mp4";
            media(clip,out,true,L"Crop",L"",&p);
            CropPlan check;check.probe(out,video.scratch.root);
            require(check.width==320&&check.height==240&&abs(check.duration-1.2)<.1,L"Crop and trim");
        }
        for(Str op:{L"MP4",L"GIF",L"MP3",L"WAV",L"M4A",L"Compress",L"Speed",L"Trim",L"Silent"}){
            Conversion job;job.op=op;job.files={clip};job.arg=op==L"Compress"?L"0.10":op==L"Trim"?L"0,1":L"1.25";job.process();
            if(op==L"Compress")require(fs::file_size(job.outputs.front().temp)<=100000,L"Video limit");
            if(op==L"WAV"){Conversion level;level.files={job.outputs[0].temp};level.op=L"Level";level.process();log<<"Level passed"<<endl;Conversion a;a.files={job.outputs[0].temp};a.op=L"Compress";a.arg=L"0.022";a.process();require(fs::file_size(a.outputs[0].temp)<=22000,L"Audio limit");}
            log<<utf8(op)<<" passed "<<utf8(codecUsed)<<endl;
        }
        if(office){
            auto in=folder/L"sample.rtf";writeText(in,L"{\\rtf1\\ansi Oryn test}");
            auto pdf=folder/L"export.pdf";Office::convert(in,pdf);require(PDF::Doc(pdf).count()==1,L"Office export");log<<"Office passed"<<endl;
        }
        require(hashFile(src)==original,L"Source changed");log<<"Passed"<<endl;return 0;
    }catch(Str& s){log<<utf8(s)<<endl;}catch(exception& e){log<<e.what()<<endl;}return 1;
}

static int motionChecks(){
    auto dir=home/L"checks";fs::create_directories(dir);ofstream log(dir/L"motion.log");
    using Clock=View::Clock;
    auto settle=[&](View& v){
        auto until=Clock::now()+std::chrono::seconds(2);
        while(v.animating&&Clock::now()<until){
            MSG msg;
            if(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);
            else MsgWaitForMultipleObjects(0,nullptr,FALSE,20,QS_ALLINPUT);
        }
        require(!v.animating&&v.motion,L"Animation timeout");
    };
    try{
        for(int count:{0,1,6}){
            Clips clips;
            for(int i=0;i<count;i++){ClipEntry entry;entry.value=L"Sample";clips.clips.push_back(std::move(entry));}
            clips.forceMotion=true;clips.openPanel();
            require(clips.H==clips.preferredHeight(),L"Clipboard initial height");
            clips.show();
            RECT before{},after{};GetWindowRect(clips.h,&before);
            require(clips.animating&&clips.fadeIn,L"Clipboard opening fade");
            if(count==1){
                float start=clips.visibility;clips.close();
                require(clips.visibility<=start,L"Clipboard interrupted fade");
            }else{
                settle(clips);GetWindowRect(clips.h,&after);
                require(EqualRect(&before,&after)&&!(GetWindowLongPtrW(clips.h,GWL_EXSTYLE)&WS_EX_LAYERED),L"Clipboard settled frame");
                clips.close();
            }
            settle(clips);require(clips.finished,L"Clipboard close");
        }
        log<<"Clipboard initial sizing, fade and reversal passed"<<endl;
        struct Sample:Shelf{
            int paints=0;
            void draw(Graphics& g)override{paints++;Shelf::draw(g);}
        } shelfTest;
        shelfTest.forceMotion=true;shelfTest.create(L"Oryn Shelf",364,174);
        shelfTest.show();settle(shelfTest);
        require(SendMessageW(shelfTest.h,WM_GETICON,ICON_SMALL,0)!=0,L"No icon");
        SendMessageW(shelfTest.h,WM_LBUTTONUP,0,MAKELPARAM(shelfTest.W-50,15));
        require((GetWindowLongW(shelfTest.h,GWL_EXSTYLE)&WS_EX_APPWINDOW)&&!shelfTest.animating,L"Taskbar frame missing");
        settle(shelfTest);
        require(IsIconic(shelfTest.h)&&!shelfTest.finished,L"Minimize failed");
        ShowWindow(shelfTest.h,SW_RESTORE);settle(shelfTest);
        require(!IsIconic(shelfTest.h)&&shelfTest.visibility==1,L"Restore failed");
        log<<"Shelf minimize + restore passed"<<endl;
        shelfTest.close();settle(shelfTest);
        log<<"Shelf open + close paints: "<<shelfTest.paints<<endl;
        require(shelfTest.finished,L"Close failed");
        Capture cap;cap.desktop=canvas(1920,1080);
        {Graphics g(cap.desktop.get());g.Clear(Color(255,48,126,176));}
        Picker picker;picker.desktop=cap.desktop;picker.mouse={100,100};
        require(picker.sample()==L"#307EB0",L"Hex value");
        cap.forceMotion=true;cap.monitor={0,0,1920,1080};
        cap.create(L"Oryn Capture test",1920,1080,true,0,0);
        cap.show();settle(cap);
        cap.mouse=cap.a={70,125};cap.down=true;
        auto begin=Clock::now();
        for(int i=0;i<110;i++){
            cap.message(WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(80+15*i,140+8*i));
            UpdateWindow(cap.h);
        }
        auto elapsed=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
        log<<"1920x1080 selection drag ms/update: "<<elapsed/110<<endl;
        require(GetPixel(cap.buffer,200,200)==RGB(48,126,176)&&GetPixel(cap.buffer,60,70)!=RGB(48,126,176),L"Incorrect repaint");
        cap.select(cap.region);UpdateWindow(cap.h);
        for(auto& pair:cap.hits)require(!cap.toolName(pair.second).empty(),L"Missing tooltip");
        cap.hover=Arrow;cap.track(WM_MOUSEHOVER,0,0);
        require(cap.tip&&IsWindowVisible(cap.tip),L"Tooltip not visible");
        cap.track(WM_KEYDOWN,0,0);
        cap.close();settle(cap);
        log<<"Picker, partial painting, hover and transitions passed"<<endl;return 0;
    }catch(Str& e){log<<utf8(e)<<endl;return 1;}
}
