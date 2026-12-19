static int mediaExportCheck(bool localDownload){
    ofstream log(home/L"media-export.log");
    try{
        for(auto url:{L"file:///clip",L"--exec",L"http://",L"https://u:p@example.org",L"https://example.org\n--version"})
            require(!VideoDownload::valid(url),L"Link validation");
        require(VideoDownload::valid(L"https://x.com/example/status/1?s=12"),L"Post link");
        VideoDownload::Options setup;
        setup.W=setup.width;setup.H=setup.height;setup.url=L"https://example.com/music";
        setup.click(12);
        require(setup.format==VideoDownload::Format::MP3,L"MP3 selection");
        auto image=canvas(setup.W,setup.H);
        {Graphics g(image.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);setup.draw(g);}
        require(setup.hit(setup.W-36,113)==2&&setup.toolName(2).find(L"Enter")!=Str::npos,L"Folder icon");
        require(setup.hit(34,113)==-1,L"Hide video quality for audio");
        savePic(image,home/L"download-audio.png");
        setup.click(11);setup.hits.clear();
        {PaintPalette palette(true,Appearance{Appearance::Frost});Graphics g(image.get());
            g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);setup.draw(g);}
        require(setup.hit(34,113)==20&&setup.hit(setup.W-36,113)==2,L"Video controls");
        savePic(image,home/L"download-video.png");
        Temp work;
        Path clip=work.root/L"video.mp4";
        require(!run(L"ffmpeg",{L"-v",L"error",L"-f",L"lavfi",L"-i",L"testsrc2=s=640x360:d=2",clip}),L"Test input");
        ConvertPanel view;view.job.op=L"GIF";view.job.files={clip};view.done=true;
        view.W=480;view.H=404;view.before=view.poster(clip);require(bool(view.before),L"Poster");view.sourceSize=fs::file_size(clip);
        auto render=[&](Str file){
            auto canvasPic=canvas(view.W,view.H);
            {Graphics g(canvasPic.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);view.draw(g);}
            savePic(canvasPic,home/file);
        };
        render(L"gif-options.png");
        view.dragSetting=20;view.adjustGif(-10);require(view.options.width==160,L"Min width");
        view.adjustGif(view.W);require(view.options.width==1280,L"Max width");
        view.dragSetting=30;view.adjustGif(view.W);require(view.options.fps==30,L"Max rate");
        view.dragSetting=0;
        for(auto config:{GifOptions{},GifOptions{320,10},GifOptions{480,30}}){
            view.options=view.job.gif=config;view.job.outputs.clear();view.job.process();
            view.preview();
            require(view.gifReady()&&view.after&&view.after->GetWidth()==unsigned(min(config.width,640)),L"GIF preview width");
            require(view.destSize==fs::file_size(view.job.outputs.front().temp),L"GIF size");
            auto stats=work.root/L"count.txt";
            require(!run(L"ffprobe",{L"-v",L"error",L"-count_frames",L"-show_entries",L"stream=nb_read_frames",L"-of",L"csv=p=0",view.job.outputs.front().temp},stats),L"Frame count");
            require(stoi(readText(stats))==config.fps*2,L"GIF rate");
            log<<config.width<<" px "<<config.fps<<" fps "<<view.destSize<<" bytes"<<endl;
            render(L"gif-size.png");
            view.options.width=960;require(!view.gifReady(),L"Invalidate old size");
        }
        view.job.save();require(fs::file_size(view.job.outputs.front().dest)==view.destSize,L"Saved size");
        if(localDownload){
            Temp dir;Transfer task;
            auto file=VideoDownload::fetch(L"http://127.0.0.1:47475/clip.mp4",dir.root,720,task);
            require(fs::file_size(file)==fs::file_size(home/L"video-fixture/clip.mp4"),L"Local video download");
            log<<"Local download passed"<<endl;
            for(auto format:{VideoDownload::Format::MP4,VideoDownload::Format::MP3,VideoDownload::Format::M4A,VideoDownload::Format::Opus,VideoDownload::Format::WAV}){
                Temp output;
                auto path=VideoDownload::fetch(L"http://127.0.0.1:47475/clip.mp4",output.root,0,task,format);
                auto expected=Str(L".")+VideoDownload::extension(format);
                require(path.extension()==expected,L"Download format");
                auto info=output.root/L"streams.txt";
                require(!run(L"ffprobe",{L"-v",L"error",L"-show_entries",L"stream=codec_type",L"-of",L"csv=p=0",path},info),L"Downloaded streams");
                auto streams=readText(info);
                require(streams.find(L"audio")!=Str::npos&&(streams.find(L"video")==Str::npos)==VideoDownload::audio(format),L"Audio and video stream selection");
                log<<utf8(expected)<<" download passed"<<endl;
            }
        }
        return 0;
    }catch(Str& e){log<<utf8(e);}catch(exception& e){log<<e.what();}
    return 1;
}
