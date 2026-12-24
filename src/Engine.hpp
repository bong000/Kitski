#pragma once
#include "FileActivity.hpp"
#include "VideoEncoders.hpp"
static void checkpoint();
#include "Documents.hpp"
#include <wincodec.h>
#include "../vendor/json.hpp"
using Args=vector<Str>;
static Str matchesType(const Path& p){
    auto match=[&](LPCWSTR pattern){return PathMatchSpecW(p.filename().c_str(),pattern);};
    if(fs::is_directory(p))return L"Folders";
    if(match(L"*.png;*.jpeg;*.jpg;*.gif;*.tiff;*.tif;*.bmp;*.heic;*.heif;*.webp;*.avif;*.svg;*.ico;*.jpe"))return L"Images";
    if(match(L"*.pdf"))return L"PDF";
    if(match(L"*.doc;*.docx;*.rtf;*.xls;*.xlsx;*.ppt;*.pptx;*.odt;*.ods;*.odp"))return L"Office";
    if(match(L"*.mkv;*.mov;*.avi;*.mp4;*.m4v;*.webm;*.wmv;*.mpg;*.mpeg"))return L"Video";
    if(match(L"*.m4a;*.mp3;*.aac;*.flac;*.opus;*.ogg;*.wav;*.wma;*.aiff"))return L"Audio";
    if(match(L"*.txt;*.md;*.markdown;*.tsv;*.cs;*.java;*.cpp;*.py;*.js;*.c;*.css;*.jsx;*.ts;*.tsx;*.yaml;*.yml;*.toml;*.html;*.xml;*.sql;*.rs;*.h;*.csv;*.go;*.log;*.json"))return L"Code";
    ifstream f(p,ios::binary);string header(24,0);f.read(header.data(),header.size());
    if(header.substr(0,5)=="%PDF-")return L"PDF";
    if(header.substr(0,4)=="\x89PNG"||header.substr(0,2)=="\xff\xd8"||header.substr(0,3)=="GIF"||header.substr(8,4)=="WEBP"||header.substr(8,4)=="heic"||header.substr(8,4)=="avif")return L"Images";
    if(header.substr(4,4)=="ftyp")return L"Video";
    if(header.substr(0,3)=="ID3"||header.substr(0,4)=="fLaC"||header.substr(8,4)=="WAVE")return L"Audio";
    return L"Files";
}
#include "Process.hpp"
using Child::quote;
static atomic<bool> cancelled{false};
static void checkpoint(){if(cancelled)throw Str();}
#include "ToolLookup.hpp"
static Path binary(const Str& name){
    auto tool=findTool(home,name);
    if(!tool.empty())return tool;
    const Str file=name+L".exe";
    if(name==L"ffmpeg"||name==L"ffprobe")
        throw Str(Components::media);
    throw Str(L"Cannot find ")+file+L". Install it on PATH or place it beside Kitski.";
}
static int run(const Str& program,const Args& args,Path output={},Path dir={},DWORD timeout=0){
    checkpoint();auto exe=binary(program);Str cmd=quote(exe);
    for(auto& arg:args)cmd+=L" "+quote(arg);
    STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};HANDLE sink=nullptr;
    if(!output.empty()){
        SECURITY_ATTRIBUTES sec{sizeof sec,nullptr,TRUE};
        sink=CreateFileW(output.c_str(),GENERIC_WRITE,FILE_SHARE_READ,&sec,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        require(sink!=INVALID_HANDLE_VALUE,L"Cannot write tool output.");

    }
    auto cwd=dir.empty()?home.c_str():dir.c_str();
    BOOL ok=sink?Child::start(exe.c_str(),cmd,cwd,pi,nullptr,sink):
        CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,cwd,&si,&pi);
    if(sink)CloseHandle(sink);require(ok,L"Could not start "+program);
    CloseHandle(pi.hThread);
    auto started=GetTickCount64();
    while(WaitForSingleObject(pi.hProcess,60)==WAIT_TIMEOUT){
        if(cancelled||(timeout&&GetTickCount64()-started>=timeout)){
            TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,3000);break;
        }
    }
    DWORD exit=1;GetExitCodeProcess(pi.hProcess,&exit);CloseHandle(pi.hProcess);checkpoint();return int(exit);
}
static int ff(Path in,Args flags,Path out,const Str& seek=L""){
    Args args={L"-nostdin",L"-v",L"error",L"-y",L"-protocol_whitelist",L"file,pipe"};
    if(!seek.empty())args.insert(args.end(),{L"-ss",seek});
    args.insert(args.end(),{L"-i",in});
    args.insert(args.end(),flags.begin(),flags.end());args.push_back(out);return run(L"ffmpeg",args);
}
static double number(Str,double,double);
#include "CropPlan.hpp"
static Pic wicLoad(const Path& p,CropPlan* geometry=nullptr){
    ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICFormatConverter> conv;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))||
       FAILED(factory->CreateDecoderFromFilename(p.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder))||
       FAILED(decoder->GetFrame(0,&frame))||FAILED(factory->CreateFormatConverter(&conv))||
       FAILED(conv->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return {};
    UINT w=0,h=0;
    if(FAILED(conv->GetSize(&w,&h)))return {};
    ComPtr<IWICBitmapScaler> scaler;
    IWICBitmapSource* pixels=conv.Get();
    if(geometry){
        geometry->width=w;geometry->height=h;geometry->reset();geometry->validate();
        double scale=min(1024./w,768./h);
        if(scale<1){
            w=max(1u,UINT(w*scale));h=max(1u,UINT(h*scale));
            if(FAILED(factory->CreateBitmapScaler(&scaler))||
               FAILED(scaler->Initialize(conv.Get(),w,h,WICBitmapInterpolationModeLinear)))return {};
            pixels=scaler.Get();
        }
    }
    auto b=canvas(w,h);BitmapData d;Rect r(0,0,w,h);
    if(b->LockBits(&r,ImageLockModeWrite,PixelFormat32bppARGB,&d)!=Ok)return {};
    auto hr=pixels->CopyPixels(nullptr,d.Stride,h*d.Stride,(BYTE*)d.Scan0);b->UnlockBits(&d);
    if(FAILED(hr))return {};
    ComPtr<IWICMetadataQueryReader> reader;
    if(SUCCEEDED(frame->GetMetadataQueryReader(&reader))){
        PROPVARIANT v={};
        if(SUCCEEDED(reader->GetMetadataByName(L"/app1/ifd/{ushort=274}",&v))&&v.vt==VT_UI2&&v.uiVal>=1&&v.uiVal<=8){
            if(geometry&&v.uiVal>=5){swap(geometry->width,geometry->height);geometry->reset();}
            int orient[]={0,0,4,2,6,5,1,7,3};b->RotateFlip((RotateFlipType)orient[v.uiVal]);
        }
        PropVariantClear(&v);
    }
    return b;
}
static Pic load(Path p,bool restrictImage=false){
    auto e=lower(p.extension().wstring());
    if(e!=L".svg"){auto pic=wicLoad(p);if(pic)return pic;}
    Temp t;auto png=t.root/L"input.png";
    bool ok=false;
    if(e==L".svg")ok=run(L"resvg",{p,png})==0;
    else if(restrictImage){
        ok=!run(L"ffmpeg",{L"-nostdin",L"-v",L"error",L"-protocol_whitelist",L"file",L"-format_whitelist",
            L"png_pipe,jpeg_pipe,webp_pipe,bmp_pipe,tiff_pipe,gif,ico,mov",L"-max_alloc",L"268435456",
            L"-i",p,L"-frames:v",L"1",L"-threads",L"1",png});
    }else ok=!ff(p,{L"-frames:v",L"1",L"-threads",L"1"},png);
    auto b=ok?wicLoad(png):Pic{};
    require(bool(b),L"Cannot decode "+p.filename().wstring()+L". Check the file or its codec.");return b;
}
static void jpegTarget(Pic b,const Path& out,uint64_t limit){
    auto pic=resizePic(b,b->GetWidth(),b->GetHeight(),true);
    // Probe quality in memory for typical images. Bound scratch use on large photos.
    const CLSID jpeg={0x557cf401,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    for(;;){
        int lo=42,hi=96,best=0,last=0;
        uint64_t bytes=0;
        bool memory=uint64_t(pic->GetWidth())*pic->GetHeight()<=4096*2160;
        while(lo<=hi){
            checkpoint();int q=(lo+hi)/2;
            if(memory){
                ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(nullptr,0));
                EncoderParameters params{};params.Count=1;
                params.Parameter[0]={EncoderQuality,1,EncoderParameterValueTypeLong,&q};
                STATSTG stat{};
                memory=stream&&pic->Save(stream.Get(),&jpeg,&params)==Ok&&SUCCEEDED(stream->Stat(&stat,STATFLAG_NONAME));
                if(memory)bytes=stat.cbSize.QuadPart;
            }
            if(!memory){savePic(pic,out,q);last=q;bytes=fs::file_size(out);}
            if(bytes<=limit){best=q;lo=q+1;}else hi=q-1;
        }
        if(best){if(best!=last)savePic(pic,out,best);return;}
        require(max(pic->GetWidth(),pic->GetHeight())>24,L"Target is too small for a JPEG.");
        double scale=min(.85,.94*sqrt(double(limit)/bytes));
        pic=resizePic(pic,max(1,int(pic->GetWidth()*scale)),max(1,int(pic->GetHeight()*scale)),true);
    }
}
static double number(Str s,double lo,double hi){
    size_t i=0;double value=0;
    try{value=stod(s,&i);}catch(...){throw Str(L"Enter a number.");}
    require(i==s.size()&&isfinite(value)&&value>=lo&&value<=hi,L"Number outside the supported range.");return value;
}
static vector<Str> split(Str input,wchar_t delimiter){
    vector<Str> v;wistringstream in(input);Str item;while(getline(in,item,delimiter))v.push_back(item);return v;
}
struct ImageRecipe {
    int width=1920,height=1920,quality=85;
    bool keepAspect=true;
    Str format=L"WebP";
    bool mono=false,mirror=false;
    int limitMB=0,percent=0;
};
static void picture(const Path& src,const Path& dst,Str op,Str arg,const Items& files,const ImageRecipe* recipe=nullptr){
    if(op==L"PDF"){
        PDF::Doc doc;for(auto& f:files){checkpoint();doc.insert(load(f));}doc.save(dst);return;
    }
    auto pic=load(src,recipe!=nullptr);
    int w=pic->GetWidth(),h=pic->GetHeight();
    if(recipe){
        auto& r=*recipe;
        if(r.percent||r.keepAspect){
            double scale=r.percent?r.percent/100.:min({1.,r.width?double(r.width)/w:1.,r.height?double(r.height)/h:1.});
            w=max(1,int(round(w*scale)));h=max(1,int(round(h*scale)));
        }else{
            w=r.width;h=r.height;
            require(w>0&&h>0,L"Enter a width and height.");
        }
        require(uint64_t(w)*h<=64000000,L"Choose a smaller image size.");
        // Rebuild pixels once, dropping source metadata and preserving alpha except for JPEG.
        pic=resizePic(pic,w,h,r.format==L"JPG");
        if(r.mirror)pic->RotateFlip(RotateNoneFlipX);
        op=r.mono?L"Mono":r.format;
    }
    if(op==L"Compress"){jpegTarget(pic,dst,uint64_t(number(arg,.001,100000)*1e6));return;}
    if(op==L"Rotate")pic->RotateFlip(Rotate90FlipNone);
    if(op==L"Mirror")pic->RotateFlip(RotateNoneFlipX);
    if(op==L"Resize"){int nw=int(number(arg,1,16384));pic=resizePic(pic,nw,max(1,int(round(double(h)*nw/w))));}
    if(op==L"Mono"){
        Rect r(0,0,w,h);BitmapData data;require(pic->LockBits(&r,ImageLockModeRead|ImageLockModeWrite,PixelFormat32bppARGB,&data)==Ok,L"Could not access image pixels.");
        for(int y=0;y<h;y++){BYTE* b=(BYTE*)data.Scan0+y*data.Stride;for(int x=0;x<w;x++,b+=4)b[0]=b[1]=b[2]=BYTE((b[0]*29+b[1]*150+b[2]*77)/256);}
        pic->UnlockBits(&data);
    }
    if(op==L"Collage"){
        int n=int(files.size()),cols=min(3,n);pic=canvas(cols*720,((n+cols-1)/cols)*720);
        Graphics g(pic.get());g.Clear(Color::White);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        for(int i=0;i<n;i++){checkpoint();auto b=load(files[i]);int k=min(b->GetWidth(),b->GetHeight());
            g.DrawImage(b.get(),Rect(i%cols*720+8,i/cols*720+8,704,704),(int(b->GetWidth())-k)/2,(int(b->GetHeight())-k)/2,k,k,UnitPixel);}
    }
    if(recipe){
        op=recipe->format;
        if(recipe->limitMB){jpegTarget(pic,dst,uint64_t(recipe->limitMB)*1000000);return;}
    }else if(op==L"JPG"||op==L"BMP")pic=resizePic(pic,w,h,true);
    if(op==L"WebP"||op==L"AVIF"){
        Temp tmp;auto png=tmp.root/L"image.png";savePic(pic,png);
        Args flags=op==L"AVIF"?Args{L"-c:v",L"libaom-av1",L"-still-picture",L"1",L"-cpu-used",L"6",L"-crf",L"25"}:Args{L"-c:v",L"libwebp",L"-quality",L"92"};
        if(recipe)flags.back()=to_wstring(recipe->quality);
        require(!ff(png,flags,dst),L"Image encoder unavailable.");return;
    }
    savePic(pic,dst,recipe?recipe->quality:94);
}
static Str codecUsed;
struct GifOptions{
    int width=720,fps=12;
    Str filter()const{
        require(width>=160&&width<=1280&&fps>=5&&fps<=30,L"Choose a GIF width and frame rate.");
        return L"fps="+to_wstring(fps)+L",scale=min(iw\\,"+to_wstring(width)+L"):-1:flags=lanczos";
    }
};
static void media(Path src,Path out,bool video,Str op,Str arg,const CropPlan* edit=nullptr,GifOptions gif={}){
    bool movie=out.extension()==L".mp4"||out.extension()==L".mov";
    Args base={L"-map_metadata",L"-1"};
    auto add=[&](Args a){base.insert(base.end(),a.begin(),a.end());};
    if(edit){
        require(video&&movie&&edit->duration>0,L"Expected video.");
        add({L"-map",L"0:V:0",L"-map_chapters",L"-1",L"-vf",edit->filter(),
             L"-t",to_wstring((edit->end-edit->start)/edit->speed),L"-movflags",L"+faststart"});
        if(edit->muted)add({L"-an"});
        else{
            add({L"-map",L"0:a:0?"});
            auto audio=edit->audioFilter();
            if(!audio.empty())add({L"-af",audio});
        }
    }
    Str seek;
    bool shortClip=edit&&edit->end-edit->start<=2&&int64_t(edit->box.Width)*edit->box.Height<=1280*720;
    if(op==L"Trim"){
        auto parts=split(arg,',');require(parts.size()==2,L"Use start,duration in seconds.");
        double start=number(parts[0],0,1e7),duration=number(parts[1],.01,1e7);
        if(movie){
            // Seek to the preceding keyframe and let FFmpeg decode the remainder.
            if(start>0)seek=parts[0];
            shortClip=duration<=1.5;
        }else add({L"-ss",parts[0]});
        add({L"-t",parts[1]});
    }
    if(op==L"Speed"){number(arg,.5,2);if(video)add({L"-vf",L"setpts=PTS/"+arg});add({L"-af",L"atempo="+arg});}
    if(op==L"Level")add({L"-af",L"loudnorm=I=-16:TP=-1.5:LRA=11",L"-ar",L"48000"});
    if(op==L"Silent")add({L"-an"});
    if(op==L"Mirror")add({L"-vf",L"hflip"});
    if(op==L"Rotate")add({L"-vf",L"transpose=clock"});
    if(op==L"Reverse")add({L"-vf",L"reverse",L"-af",L"areverse"});
    if(op==L"GIF")add({L"-an",L"-vf",gif.filter()});
    if(!movie&&op!=L"GIF")add({L"-vn"});
    uint64_t target=0;int budget=0;
    if(op==L"Compress"){
        Temp temp;auto details=temp.root/L"duration.txt";
        require(!run(L"ffprobe",{L"-v",L"error",L"-protocol_whitelist",L"file,pipe",L"-show_entries",L"format=duration",L"-of",L"default=nw=1:nk=1",src},details),L"Media length unavailable.");
        double duration=stod(readText(details));require(duration>0,L"Invalid duration.");
        target=uint64_t(number(arg,.001,100000)*1e6);
        budget=int(min(60000000.,target*7.55/duration));
    }
    for(int attempt=0;attempt<5;attempt++){
        Args flags=base;
        if(target&&movie){
            int audio=clamp(budget/7,32000,128000),rate=budget-audio;
            require(rate>50000,L"Target too small. Choose a larger size.");
            int maxWidth=rate>2500000?1920:rate>900000?1280:rate>400000?854:480;
            flags.insert(flags.end(),{L"-vf",L"scale=trunc(min(iw\\,"+to_wstring(maxWidth)+L")/2)*2:-2",L"-b:v",to_wstring(rate),L"-maxrate",to_wstring(rate),L"-bufsize",to_wstring(rate*2),L"-b:a",to_wstring(audio)});
        }else if(target){
            int rate=0;for(int k:{16,24,32,40,48,56,64,80,96,112,128,160,192,224,256,320})if(k*1000<=budget)rate=k;
            require(rate!=0,L"Target too small. Choose a larger size.");
            flags.insert(flags.end(),{L"-b:a",to_wstring(rate)+L"k"});if(rate<64)flags.insert(flags.end(),{L"-ac",L"1",L"-ar",L"22050"});
        }
        bool ok=false;
        if(movie){
            // On a short trim, starting the GPU encoder can cost more than
            // encoding the entire selection. Keep hardware fallback available.
            auto order=h264Encoders();
            Args codecs(order.begin(),order.end());
            if(shortClip)rotate(codecs.begin(),codecs.end()-1,codecs.end());
            for(const auto& codec:codecs){
                auto cfg=flags;cfg.insert(cfg.end(),{L"-c:v",codec,L"-pix_fmt",L"yuv420p",L"-c:a",L"aac"});
                if(shortClip&&codec==L"libx264")
                    cfg.insert(cfg.end(),{L"-preset",L"veryfast",L"-threads:v",L"4",L"-crf",L"17"});
                if(!target&&codec!=L"libx264")cfg.insert(cfg.end(),{L"-b:v",L"8M"});
                auto encode=[&]{
                    if(!edit)return ff(src,cfg,out,seek);
                    auto a=CropPlan::input(src,edit->start);
                    // Limit decoded input before reversing or changing playback speed.
                    a.insert(a.end()-2,{L"-t",to_wstring(edit->end-edit->start)});
                    a.insert(a.begin(),{L"-nostdin",L"-y"});
                    a.insert(a.end(),cfg.begin(),cfg.end());a.push_back(out);
                    return run(L"ffmpeg",a);
                };
                if(!encode()){codecUsed=codec;ok=true;break;}
            }
        }else ok=ff(src,flags,out)==0;
        require(ok,L"FFmpeg could not encode "+src.filename().wstring()+L". Check its audio and video streams.");
        auto actual=fs::file_size(out);require(actual>0,L"Empty media output.");
        if(!target||actual<=target)return;
        budget=int(budget*(double(target)/actual)*.87);
    }
    throw Str(L"Could not meet the requested file size.");
}

#include "Hash.hpp"
struct Product{Path src,temp,dest;int page=0,pages=0;};
static vector<Str> formats(Str kind){
    if(kind==L"Images")return {L"PNG",L"JPG",L"WebP",L"AVIF",L"TIFF",L"BMP",L"PDF"};
    if(kind==L"Video")return {L"MP4",L"MOV",L"GIF",L"MP3",L"WAV",L"M4A"};
    if(kind==L"Audio")return {L"MP3",L"WAV",L"M4A",L"FLAC"};
    if(kind==L"PDF")return {L"PNG",L"JPG",L"Text",L"Searchable"};
    if(kind==L"Office")return {L"PDF"};
    return {};
}
#include "DataFormats.hpp"
static Args formatsFor(Path p){
    Str type=matchesType(p),ext=lower(p.extension().wstring());
    Args options=formats(type);
    if(type==L"Office"){
        auto family=Office::family(p);auto backend=Office::engine(family);
        require(backend!=OfficeEngine::Automatic,L"Choose an installed app or download LibreOffice in Settings > Document converter.");
        if(family==Office::Writer)options={L"PDF",L"DOCX",L"ODT",L"RTF",L"Text",L"HTML"};
        if(family==Office::Calc)options={L"PDF",L"XLSX",L"ODS",L"CSV",L"TSV",L"JSON"};
        if(family==Office::Slides){
            options={L"PDF",L"PPTX",L"ODP",L"PNG",L"JPG"};
            if(backend==OfficeEngine::Microsoft){options.push_back(L"MP4");options.push_back(L"GIF");}
        }
    }else if(type==L"PDF"&&Office::engine(Office::Writer)==OfficeEngine::Microsoft)options.push_back(L"DOCX");
    else if(ext==L".csv"||ext==L".tsv")options={L"XLSX",L"CSV",L"TSV",L"JSON"};
    else if(ext==L".json")options={L"CSV",L"TSV",L"XLSX"};
    else if(ext==L".md"||ext==L".markdown"){
        options={L"HTML"};
        if(Office::engine(Office::Writer)!=OfficeEngine::Automatic)options={L"PDF",L"DOCX",L"HTML"};
    }
    if(ext==L".jpeg"||ext==L".jpe")ext=L".jpg";
    if(ext==L".tif")ext=L".tiff";
    options.erase(remove_if(options.begin(),options.end(),[&](Str fmt){return L"."+lower(fmt)==ext;}),options.end());
    return options;
}
static Args commonFormats(const Items& files){
    if(files.empty())return {};
    auto options=formatsFor(files.front());
    auto first=matchesType(files.front());
    for(size_t i=1;i<files.size()&&!options.empty();++i){
        auto current=matchesType(files[i]);
        auto next=formatsFor(files[i]);
        options.erase(remove_if(options.begin(),options.end(),[&](Str fmt){
            return find(next.begin(),next.end(),fmt)==next.end()||
                (current!=first&&(current==L"Images"||first==L"Images"||fmt==L"GIF"));
        }),options.end());
    }
    return options;
}
static Str suffix(Str type,Str op){
    if(op==L"Compress")return type==L"Video"?L".mp4":type==L"Audio"?L".mp3":L".jpg";
    if(op==L"Text")return L".txt";
    if(op==L"Images")return L".png";
    if(op==L"Audio")return L".m4a";
    for(auto& f:formats(type))if(op==f)return L"."+lower(op);
    if(type==L"Images")return L".png";
    if(type==L"Audio")return L".mp3";
    if(type==L"Video")return L".mp4";
    if(type==L"Code")return L".json";
    return L".pdf";
}
#include "Cutout.hpp"
#include "DocumentOCR.hpp"
#include "PdfExport.hpp"
struct Conversion{
    struct Mark {Pic image;PDF::Stamp spot;int turns;};
    struct Sheet {
        int file,page,turns=0;
        bool selected=false,splitBefore=false;
        shared_ptr<Mark> mark;
    };
    Str pdfMode=L"PDF";
    Path pdfOriginal;
    int comparePage=0;
    vector<Sheet> layout;
    void assemble(PDF::Doc& out,size_t begin,size_t stop){
        for(size_t i=begin;i<stop;){
            auto source=layout[i].file;
            PDF::Doc doc(files.at(source));
            do{
                checkpoint();
                auto first=layout[i].page;
                size_t end=i+1;
                while(end<stop&&layout[end].file==source&&layout[end].page==layout[end-1].page+1)++end;
                auto range=to_string(first+1);
                if(end>i+1)range+="-"+to_string(layout[end-1].page+1);
                out.append(doc,range);
                require(out.count()==int(end-begin),L"Could not import all pages.");
                for(;i<end;i++){
                    auto& sheet=layout[i];int at=int(i-begin);
                    auto rotateBy=[&](int turns){
                        if(!turns)return;
                        auto& lib=PDF::api();auto page=lib.FPDF_LoadPage(out.doc,at);
                        require(page,L"Could not rotate page.");
                        lib.FPDFPage_SetRotation(page,(lib.FPDFPage_GetRotation(page)+turns+4)%4);
                        lib.FPDF_ClosePage(page);
                    };
                    if(sheet.mark){
                        rotateBy(sheet.mark->turns);
                        auto spot=sheet.mark->spot;spot.page=at;
                        out.insert(sheet.mark->image,true,0,0,spot);
                        rotateBy(sheet.turns-sheet.mark->turns);
                    }else rotateBy(sheet.turns);
                }
            }while(i<stop&&layout[i].file==source);
        }
    }
    void organize(){
        auto f=files.front();
        if(pdfMode==L"Split"){
            bool each=none_of(layout.begin()+1,layout.end(),[](auto& p){return p.splitBefore;});
            for(size_t start=0;start<layout.size();){
                size_t end=start+1;
                while(!each&&end<layout.size()&&!layout[end].splitBefore)end++;
                PDF::Doc piece;assemble(piece,start,end);
                piece.save(stage(f,L".pdf",(each?L"Page ":L"Part ")+to_wstring(outputs.size()+1)));
                start=end;
            }
            return;
        }
        PDF::Doc out;assemble(out,0,layout.size());
        if(pdfMode==L"Searchable")DocumentOCR::searchable(out,stage(f,L".pdf",L"Searchable"));
        else if(pdfMode==L"Text"){
            ofstream stream(stage(f,L".txt",L"Text"),ios::binary);
            bool found=false;
            for(int i=0;i<out.count();i++){
                checkpoint();auto body=out.pageText(i);found|=DocumentOCR::hasText(body);
                stream<<utf8(body)<<"\r\n";
            }
            stream.close();require(bool(stream),L"Could not write text.");
            require(found,L"No embedded text. Choose Searchable PDF to run OCR first.");
        }else if(pdfMode==L"PNG"||pdfMode==L"JPG"){
            for(int i=0;i<out.count();i++){
                checkpoint();savePic(out.render(i,2200),stage(f,pdfMode==L"PNG"?L".png":L".jpg",L"Page "+to_wstring(i+1)));
            }
        }else if(pdfMode==L"Compress"){
            pdfOriginal=work.root/L"before.pdf";out.save(pdfOriginal);
            bool unchanged=files.size()==1&&PDF::Doc(f).count()==int(layout.size());
            for(size_t i=0;unchanged&&i<layout.size();i++)
                unchanged=layout[i].page==int(i)&&!layout[i].turns&&!layout[i].mark;
            auto dest=stage(f,L".pdf",L"Compressed");
            PDF::compressScans(out,work.root/L"scan.jpg",dest);
            outputs.back().page=clamp(comparePage,0,out.count()-1);
            if(fs::file_size(dest)>=fs::file_size(pdfOriginal))outputs.back().temp=pdfOriginal;
            if(unchanged){
                pdfOriginal=f;
                if(fs::file_size(outputs.back().temp)>=fs::file_size(f))outputs.clear();
            }
        }else out.save(stage(f,L".pdf",L"Edited"));
    }
    map<Path,PDF::Stamp> stamps;map<Path,Path> prepared;
    CropPlan framing;GifOptions gif;
    Temp work;Items files;Str op,arg;Pic signature;
    ImageRecipe recipe;
    Path outputFolder;
    atomic<int> current{0};vector<Product> outputs;
    Str error;
    Path stage(Path src,Str ending,Str label={}){
        auto file=work.root/(to_wstring(outputs.size())+ending);
        auto dest=(outputFolder.empty()?src.parent_path():outputFolder)/(src.stem().wstring()+L" - "+(label.empty()?op:label)+ending);
        outputs.push_back({src,file,dest});return file;
    }
    void processPDF(Path f){
        PDF::Doc doc(prepared.count(f)?prepared[f]:f);
        if(op==L"Searchable"){
            DocumentOCR::searchable(doc,stage(f,L".pdf",L"Searchable"));
        }else if(op==L"Contact"){
            // Limit a sheet to twelve pages so even large PDFs use bounded memory.
            for(int start=0;start<doc.count();start+=12){
                int n=min(12,doc.count()-start),cols=min(3,n);
                auto sheet=canvas(cols*520,((n+cols-1)/cols)*700);
                {
                    Graphics g(sheet.get());g.Clear(Color(255,232,234,238));
                    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
                    for(int j=0;j<n;j++){
                        checkpoint();int x=(j%cols)*520,y=(j/cols)*700;
                        fit(g,doc.render(start+j,760),{x+14,y+14,492,642});
                        text(g,to_wstring(start+j+1),{x,y+660,520,32},18,bg,false,true);
                    }
                }
                savePic(sheet,stage(f,L".png",L"Page grid "+to_wstring(1+start/12)));
            }
        }else if(op==L"Split"||op==L"Images"||op==L"PNG"||op==L"JPG"){
            bool slides=matchesType(f)==L"Office";
            int selected=slides&&!arg.empty()?int(number(arg,1,doc.count())):0;
            for(int i=selected?selected-1:0;i<(selected?selected:doc.count());i++){
                checkpoint();auto label=(slides?L"Slide ":L"Page ")+to_wstring(i+1);
                if(op!=L"Split")savePic(doc.render(i,2200),stage(f,op==L"JPG"?L".jpg":L".png",label));
                else{PDF::Doc one;one.append(doc,to_string(i+1));one.save(stage(f,L".pdf",label));}
                outputs.back().page=i;
            }
        }else if(op==L"Text"){
            Str content;for(int i=0;i<doc.count();i++){checkpoint();content+=doc.pageText(i)+L"\n";}writeText(stage(f,L".txt"),content);
        }else if(op==L"Pages"){
            PDF::Doc out;
            for(auto& section:split(arg,',')){
                auto pages=split(section,'-');require(!pages.empty()&&pages.size()<=2,L"Invalid page range");
                int start=int(number(pages.front(),1,doc.count())),end=int(number(pages.back(),1,doc.count()));
                for(int i=start;;i+=start<=end?1:-1){checkpoint();out.append(doc,to_string(i));if(i==end)break;}
            }
            out.save(stage(f,L".pdf"));
        }else{
            if(op==L"Merge")for(size_t i=1;i<files.size();i++){checkpoint();PDF::Doc next(files[i]);doc.append(next);}
            else if(op==L"Rotate")doc.rotate();
            else if(op==L"Sign"&&signature)doc.insert(signature,true,0,0,stamps[f]);
            else throw Str(L"Unsupported PDF action.");
            doc.save(stage(f,L".pdf"));
        }
    }
    void process(){
        if(op==L"Pages"&&!layout.empty()){organize();current=int(files.size());return;}
        if(op==L"BatchOCR"){
            DocumentOCR::batch(files,stage(files.front(),L".txt",L"Extracted text"),current);return;
        }
        unique_ptr<Vision::Batch> cutouts;
        if(op==L"Cutout"&&files.size()>1)cutouts=make_unique<Vision::Batch>(files.size(),true);
        for(auto& f:files){
            if(op==L"ScanDocument"){
                checkpoint();
                PDF::Doc page;auto image=Paper::clean(load(f));
                page.insert(image);page.save(stage(f,L".pdf",L"Scan"));current++;continue;
            }
            checkpoint();Str type=matchesType(f);
            if(op==L"Workflow"){
                require(type==L"Images",L"Choose images for this workflow.");
                picture(f,stage(f,L"."+lower(recipe.format),L"Export"),op,arg,files,&recipe);
                current++;continue;
            }
            if(op==L"Crop"){
                if(type==L"Images")savePic(framing.image(load(f,true)),stage(f,L".png"));
                else{
                    require(type==L"Video"&&files.size()==1,L"Edit one video at a time.");
                    media(f,stage(f,L".mp4"),true,op,arg,&framing);
                }
                current++;continue;
            }
            if(op==L"Cutout"){
                auto cut=removeBackground(load(f),cutouts.get());savePic(cut,stage(f,L".png",L"Cutout"));current++;continue;
            }
            if(op==L"Sign"&&signature){
                auto spot=stamps[f];
                if(type==L"Images"){
                    auto src=load(f);int w=src->GetWidth(),h=src->GetHeight();
                    auto result=canvas(w,h);
                    {Graphics g(result.get());g.DrawImage(src.get(),0,0,w,h);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
                    g.DrawImage(signature.get(),int(w*spot.x),int(h*spot.y),max(1,int(w*spot.width)),max(1,int(w*spot.width*signature->GetHeight()/signature->GetWidth())));}
                    savePic(result,stage(f,L".png",L"Signed"));
                }else{
                    processPDF(f);outputs.back().page=max(0,spot.page);
                }
                current++;continue;
            }
            if(op==L"Compress"&&fs::file_size(f)<=number(arg,.001,100000)*1e6){current++;continue;}
            if(op==L"ZIP"){
                Args args={L"-a",L"-cf",stage(f,L".zip")};set<Str> names;
                for(auto& p:files){require(names.insert(lower(p.filename().wstring())).second,L"ZIP needs distinct file names.");
                    args.insert(args.end(),{L"-C",p.parent_path(),L"./"+p.filename().wstring()});}
                require(!run(L"tar",args),L"Windows could not create the archive.");break;
            }else if(op==L"Format"||op==L"Minify"){
                require(fs::file_size(f)<=32*1024*1024,L"JSON is too large to format in memory (32 MB maximum).");
                auto json=nlohmann::ordered_json::parse(utf8(readText(f,32*1024*1024)));
                writeText(stage(f,L".json"),wide(json.dump(op==L"Format"?2:-1)));
            }else if(type==L"Code"){
                auto choices=formatsFor(f);
                require(find(choices.begin(),choices.end(),op)!=choices.end(),L"Unsupported table or text format.");
                auto ext=lower(f.extension().wstring());
                auto output=stage(f,L"."+lower(op));
                if(ext==L".md"||ext==L".markdown"){
                    auto html=work.root/L"document.html";
                    DataFormats::html(f,html,true);
                    if(op==L"HTML")fs::rename(html,output);else Office::convert(html,output);
                }else DataFormats::table(f,output,op);
            }else if(type==L"Office"||(type==L"PDF"&&op==L"DOCX")){
                auto choices=formatsFor(f);
                require(find(choices.begin(),choices.end(),op)!=choices.end(),L"Unsupported document format.");
                auto base=work.root/to_wstring(outputs.size());
                if(op==L"PNG"||op==L"JPG"){
                    auto pdf=base.wstring()+L"-slides.pdf";
                    Office::convert(f,pdf);prepared[f]=pdf;processPDF(f);
                }else if(op==L"CSV"||op==L"TSV"||op==L"JSON"){
                    vector<pair<Path,Str>> csv;int sheet=arg.empty()?0:int(number(arg,1,65535));
                    Office::convert(f,base.wstring()+L".csv",90000,sheet,&csv);
                    for(auto& [src,name]:csv){
                        auto output=stage(f,L"."+lower(op),name);
                        if(op==L"CSV")fs::rename(src,output);else DataFormats::table(src,output,op);
                    }
                }else if(op==L"HTML"){
                    auto txt=base.wstring()+L".txt";Office::convert(f,txt);
                    DataFormats::html(txt,stage(f,L".html"),false);
                }else if(op==L"GIF"){
                    auto video=base.wstring()+L".mp4";Office::convert(f,video,300000);
                    media(video,stage(f,L".gif"),true,op,L"",nullptr,gif);
                }else Office::convert(f,stage(f,op==L"Text"?L".txt":L"."+lower(op)),op==L"MP4"?300000:90000);
            }
            else if(type==L"PDF")processPDF(f);
            else if(type==L"Images")picture(f,stage(f,suffix(type,op)),op,arg,files);
            else if(type==L"Audio"||type==L"Video")media(f,stage(f,suffix(type,op)),type==L"Video",op,arg,nullptr,gif);
            else throw Str(L"No conversion available for ")+f.filename().wstring();
            current++;
            if(op==L"Collage"||op==L"Merge"||(type==L"Images"&&op==L"PDF"))break;
        }
        for(auto& item:outputs)require(fs::file_size(item.temp)>0||op==L"Text",L"Empty output.");
        current=int(files.size());
    }
    void save(){
        for(auto& out:outputs){checkpoint();out.dest=available(out.dest);fs::copy_file(out.temp,out.dest);
            FileActivity::remember(op==L"Compress"?FileActivity::Compressed:FileActivity::Converted,out.dest.wstring());
        }
    }
};
