#pragma once
// Source-pixel coordinates, after orientation, rotation and horizontal flip.
struct CropPlan {
    int width=0,height=0,angle=0;
    bool mirror=false,nativePreview=false;
    Rect box{};
    double start=0,end=0,duration=0;
    bool muted=false,backwards=false;
    double speed=1;
    int extent(int a,int b)const{
        if(angle%90==0)return angle%180?b:a;
        double r=angle*3.141592653589793/180;
        return int(ceil(abs(a*cos(r))+abs(b*sin(r))));
    }
    int w()const{return extent(width,height);}
    int h()const{return extent(height,width);}
    void reset(){angle=0;mirror=muted=backwards=false;speed=1;box={0,0,width,height};start=0;end=duration;}
    void orient(Pic& p)const{
        if(mirror)require(p->RotateFlip(RotateNoneFlipX)==Ok,L"Cannot flip this image.");
        if(!angle)return;
        if(angle%90==0){
            require(p->RotateFlip(RotateFlipType(angle/90))==Ok,L"Cannot rotate this image.");
            return;
        }
        int a=p->GetWidth(),b=p->GetHeight(),x=extent(a,b),y=extent(b,a);
        require(x<=65535&&y<=65535&&int64_t(x)*y<=125000000,L"Rotated image is too large.");
        auto out=canvas(x,y);
        {
            Graphics g(out.get());
            g.Clear(duration?Color::Black:Color::Transparent);
            g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            g.TranslateTransform(x*.5f,y*.5f);
            g.RotateTransform(float(angle));
            require(g.DrawImage(p.get(),-a*.5f,-b*.5f,float(a),float(b))==Ok,L"Cannot rotate this image.");
        }
        p=std::move(out);
    }
    void validate()const{
        require(isfinite(speed)&&speed>=.5&&speed<=2,L"Invalid playback speed.");
        require(width>0&&height>0&&width<=65535&&height<=65535&&int64_t(width)*height<=125000000&&
            angle>=0&&angle<360&&int64_t(w())*h()<=125000000&&box.X>=0&&box.Y>=0&&box.Width>0&&box.Height>0&&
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
        if(mirror)f+=L"hflip,";
        if(angle%90==0){
            for(int i=0;i<angle/90;++i)f+=L"transpose=clock,";
        }else f+=L"rotate="+to_wstring(angle)+L"*PI/180:ow="+to_wstring(w())+L":oh="+to_wstring(h())+L",";
        f+=L"crop="+to_wstring(box.Width)+L":"+to_wstring(box.Height)+L":"+to_wstring(box.X)+L":"+to_wstring(box.Y)+L":exact=1";
        if(backwards)f+=L",reverse";
        if(speed!=1)f+=L",setpts=PTS/"+to_wstring(speed);
        // Repeat the last frame through its stretched interval on slow clips.
        if(speed<1)f+=L",fps=source_fps";
        return f;
    }
    Str audioFilter()const{
        Str f=backwards?L"areverse":L"";
        if(speed!=1){if(!f.empty())f+=L",";f+=L"atempo="+to_wstring(speed);}
        return f;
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
