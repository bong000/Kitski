#pragma once
// Source-pixel coordinates, after orientation, rotation and horizontal flip.
struct CropPlan {
    int width=0,height=0,turns=0;
    bool mirror=false,nativePreview=false;
    Rect box{};
    double start=0,end=0,duration=0;
    int w()const{return turns%2?height:width;}
    int h()const{return turns%2?width:height;}
    void reset(){turns=0;mirror=false;box={0,0,width,height};start=0;end=duration;}
    void orient(Pic& p)const{
        if(turns||mirror)require(p->RotateFlip(RotateFlipType(turns+(mirror?4:0)))==Ok,L"Cannot rotate this image.");
    }
    void validate()const{
        require(width>0&&height>0&&width<=65535&&height<=65535&&int64_t(width)*height<=125000000&&
            turns>=0&&turns<4&&box.X>=0&&box.Y>=0&&box.Width>0&&box.Height>0&&
            box.X<=w()-box.Width&&box.Y<=h()-box.Height,L"Invalid crop dimensions.");
        require(isfinite(start)&&isfinite(end)&&isfinite(duration)&&start>=0&&end>=start&&end<=duration&&duration<=1e7&&
            (!duration||(end-start>=.0099&&box.Width>=2&&box.Height>=2&&!(box.Width%2||box.Height%2))),L"Invalid video range or dimensions.");
    }
    Pic image(Pic p)const{
        validate();
        require(!duration,L"Select only images for this crop.");
        orient(p);
        // Map edges independently so a batch preserves the same relative region.
        int a=p->GetWidth(),b=p->GetHeight();
        int x=min(a-1,MulDiv(box.X,a,w())),y=min(b-1,MulDiv(box.Y,b,h()));
        return crop(p,{x,y,max(1,MulDiv(box.GetRight(),a,w())-x),max(1,MulDiv(box.GetBottom(),b,h())-y)});
    }
    Str filter()const{
        validate();
        Str f;
        for(int i=0;i<turns;++i)f+=L"transpose=clock,";
        if(mirror)f+=L"hflip,";
        return f+L"crop="+to_wstring(box.Width)+L":"+to_wstring(box.Height)+L":"+to_wstring(box.X)+L":"+to_wstring(box.Y)+L":exact=1";
    }
    static Args input(const Path& file,double seek){
        require(file.is_absolute()&&fs::is_regular_file(file)&&isfinite(seek)&&seek>=0&&seek<=1e7,L"Choose a local video.");
        Args a={L"-v",L"error",L"-protocol_whitelist",L"file",L"-format_whitelist",L"mov,matroska,webm,avi,asf,mpeg,mpegvideo",
            L"-max_alloc",L"268435456"};
        if(seek>0)a.insert(a.end(),{L"-ss",to_wstring(seek)});
        a.insert(a.end(),{L"-i",file});return a;
    }
    void probe(const Path& file,Path dir){
        auto data=dir/L"metadata.json";
        auto a=input(file,0);
        a.insert(a.begin(),{L"-select_streams",L"V:0",L"-show_entries",L"stream=width,height,duration,codec_name:stream_side_data=rotation:format=duration",L"-of",L"json"});
        require(!run(L"ffprobe",a,data,{},15000),L"Cannot read video. Check the file and FFmpeg installation.");
        auto j=nlohmann::json::parse(utf8(readText(data,65536)),nullptr,false);
        require(!j.is_discarded()&&j.contains("streams")&&!j["streams"].empty(),L"No video stream found.");
        auto& s=j["streams"].at(0);
        width=s.at("width").get<int>();height=s.at("height").get<int>();
        nativePreview=int64_t(width)*height<=2073600&&s.value("codec_name","")=="h264"&&lower(file.extension().wstring())==L".mp4";
        if(s.contains("side_data_list"))for(auto& item:s["side_data_list"]){
            auto rotation=item.value("rotation",0);
            if(rotation)nativePreview=false;
            if(rotation%180!=0)swap(width,height);
        }
        duration=number(wide(s.value("duration",j.at("format").value("duration",string()))),.01,1e7);
        reset();box.Width&=~1;box.Height&=~1;validate();
        require(int64_t(width)*height<=40000000,L"Video is too large to preview.");
    }
};
