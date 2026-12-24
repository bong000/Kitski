#pragma once
#include "FileActivity.hpp"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <ks.h>
#include <ksmedia.h>
#include "DesktopFrames.hpp"
#include "VideoEncoders.hpp"
namespace Record {
static double seconds(){
    LARGE_INTEGER q;QueryPerformanceCounter(&q);
    static double freq=[](){LARGE_INTEGER f;QueryPerformanceFrequency(&f);return double(f.QuadPart);}();
    return q.QuadPart/freq;
}
struct Sound {
    ComPtr<IAudioClient> client;
    ComPtr<IAudioCaptureClient> stream;
    Path file;
    ofstream pcm;
    int rate=0,channels=0,stride=0;
    Str format;
    int64_t cursor=0;
    void open(Path path,bool system){
        Str error=system?L"System audio is unavailable. Check your playback device.":L"Microphone unavailable. Check microphone access in Windows.";
        ComPtr<IMMDeviceEnumerator> devices;ComPtr<IMMDevice> device;
        require(SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&devices)))&&
            SUCCEEDED(devices->GetDefaultAudioEndpoint(system?eRender:eCapture,eConsole,&device))&&
            SUCCEEDED(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,(void**)client.GetAddressOf())),error);
        WAVEFORMATEX* mix=nullptr;require(SUCCEEDED(client->GetMixFormat(&mix)),error);
        rate=mix->nSamplesPerSec;channels=mix->nChannels;stride=mix->nBlockAlign;
        int tag=mix->wFormatTag;
        if(tag==WAVE_FORMAT_EXTENSIBLE){
            if(mix->cbSize<sizeof(WAVEFORMATEXTENSIBLE)-sizeof(WAVEFORMATEX)){
                CoTaskMemFree(mix);require(false,error);return;
            }
            tag=((WAVEFORMATEXTENSIBLE*)mix)->SubFormat.Data1;
        }
        if(tag==WAVE_FORMAT_IEEE_FLOAT&&mix->wBitsPerSample==32)format=L"f32le";
        if(tag==WAVE_FORMAT_PCM&&(mix->wBitsPerSample==16||mix->wBitsPerSample==24||mix->wBitsPerSample==32))format=L"s"+to_wstring(mix->wBitsPerSample)+L"le";
        auto hr=client->Initialize(AUDCLNT_SHAREMODE_SHARED,system?AUDCLNT_STREAMFLAGS_LOOPBACK:0,3000000,0,mix,nullptr);
        CoTaskMemFree(mix);
        require(!format.empty()&&SUCCEEDED(hr)&&SUCCEEDED(client->GetService(IID_PPV_ARGS(&stream))),error);
        file=path;pcm.open(file,ios::binary);require(bool(pcm),L"Cannot save audio.");
    }
    void start(){if(client)require(SUCCEEDED(client->Start()),L"Could not start audio capture.");}
    void silence(int64_t frames){
        static const char zeros[8192]{};
        for(auto bytes=frames*stride;bytes>0;bytes-=sizeof zeros)pcm.write(zeros,min<int64_t>(bytes,sizeof zeros));
        cursor+=frames;
    }
    void drain(double origin,double elapsed){
        if(!stream)return;
        for(;;){
            BYTE* data=nullptr;UINT32 n=0;DWORD flags=0;UINT64 stamp=0;
            auto hr=stream->GetBuffer(&data,&n,&flags,nullptr,&stamp);
            if(hr==AUDCLNT_S_BUFFER_EMPTY)break;
            require(SUCCEEDED(hr),L"Audio device disconnected.");
            if(!n){stream->ReleaseBuffer(0);break;}
            if(!data&&!(flags&AUDCLNT_BUFFERFLAGS_SILENT)){
                stream->ReleaseBuffer(n);require(false,L"Audio device returned an invalid packet.");return;
            }
            double at=stamp*1e-7-origin;
            if((flags&AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR)||at>elapsed+.2||at<elapsed-1)at=elapsed-double(n)/rate;
            int64_t diff=llround(at*rate)-cursor;
            if(diff>rate/80)silence(diff);
            int skip=diff<-rate/80?int(min<int64_t>(n,-diff)):0;
            if(flags&AUDCLNT_BUFFERFLAGS_SILENT)silence(n-skip);
            else if(n>skip){pcm.write((char*)data+skip*stride,(n-skip)*stride);cursor+=n-skip;}
            stream->ReleaseBuffer(n);require(bool(pcm),L"Could not write audio. Check free space.");
        }
    }
    void pause(){if(client){client->Stop();client->Reset();}}
    void finish(double duration){
        if(!client)return;
        pause();stream.Reset();client.Reset();
        silence(max<int64_t>(1,llround(duration*rate)-cursor));pcm.close();
        require(bool(pcm),L"Audio save failed.");
    }
    void input(Args& args){
        if(!file.empty())args.insert(args.end(),{L"-f",format,L"-ar",to_wstring(rate),L"-ac",to_wstring(channels),L"-i",file});
    }
};
// Bounded back pressure: one reusable DIB and a small pipe, no queue of captured frames.
struct Encoder {
    HANDLE writer=nullptr,process=nullptr;
    // Initialize the codec before starting the capture clock. Use real
    // encoder startup as the hardware probe, reusing the empty capture DIB.
    static constexpr int warmFrames=6;
    void open(Path dest,int w,int h,int fps,void* blank){
        ZeroMemory(blank,size_t(w)*h*4);
        for(Str codec:h264Encoders()){
            launch(dest,w,h,fps,codec);
            bool primed=true;
            for(int i=0;i<warmFrames;i++){
                if(!writeFrame(blank,w*h*4)){primed=false;break;}
            }
            if(primed&&WaitForSingleObject(process,0)==WAIT_TIMEOUT)return;
            finish();
        }
        throw Str(L"Cannot initialize video recording. Check FFmpeg and available disk space.");
    }
    void launch(Path dest,int w,int h,int fps,const Str& codec){
        Str dims=to_wstring(w)+L"x"+to_wstring(h);
        auto exe=binary(L"ffmpeg");
        // The first recorded frame must be independent of the discarded
        // warmup packets. Rebase its timestamp to keep audio aligned.
        Str cmd=quote(exe)+L" -y -loglevel error -filter_threads 2 -threads 1 -probesize 32 -analyzeduration 0 -f rawvideo -pixel_format bgra -video_size "+dims+L" -framerate "+to_wstring(fps)+
            L" -i pipe:0 -an -pix_fmt yuv420p -c:v "+codec+
            (codec==L"libx264"?L" -threads 4 -preset ultrafast -crf 19 -tune zerolatency":
             (codec==L"h264_nvenc"?Str(L" -surfaces 4 -delay 0 -rc-lookahead 0"):Str())+
             (fps==60?L" -b:v 16M":L" -b:v 10M"))+
             (codec==L"h264_qsv"||codec==L"h264_amf"?L" -forced_idr 1":L" -forced-idr 1")+
             L" -bf 0 -force_key_frames expr:eq(n,"+to_wstring(warmFrames)+
             L") -bsf:v noise=drop='lt(n,"+to_wstring(warmFrames)+
             L")' -avoid_negative_ts make_zero -movflags +faststart "+quote(dest);
        SECURITY_ATTRIBUTES sa{sizeof sa,nullptr,TRUE};HANDLE reader=nullptr;
        require(CreatePipe(&reader,&writer,&sa,262144),L"Cannot create video pipe.");
        SetHandleInformation(writer,HANDLE_FLAG_INHERIT,0);

        PROCESS_INFORMATION pi{};
        auto ok=Child::start(exe.c_str(),cmd,home.c_str(),pi,reader,nullptr);
        CloseHandle(reader);require(ok,L"Cannot start FFmpeg.");CloseHandle(pi.hThread);process=pi.hProcess;
    }
    bool writeFrame(void* pixels,DWORD bytes){
        DWORD sent=0;
        return WriteFile(writer,pixels,bytes,&sent,nullptr)&&bytes==sent;
    }
    void send(void* pixels,DWORD bytes){
        require(writeFrame(pixels,bytes),L"Video encoder stopped. Check free space and FFmpeg.");
    }
    bool finish(){
        if(writer){CloseHandle(writer);writer=nullptr;}
        if(!process)return false;
        if(WaitForSingleObject(process,30000)==WAIT_TIMEOUT)TerminateProcess(process,1);
        DWORD status=1;GetExitCodeProcess(process,&status);CloseHandle(process);process=nullptr;
        return status==0;
    }
    ~Encoder(){finish();}
};
struct Surface {
    std::unique_ptr<DesktopFrames> desktop;
    void accelerate(Rect r){
        auto candidate=std::make_unique<DesktopFrames>();
        if(candidate->open(r.X,r.Y,r.Width,r.Height))desktop=std::move(candidate);
    }
    HDC src=nullptr,dc=nullptr;
    HBITMAP bitmap=nullptr;HGDIOBJ old=nullptr;void* pixels=nullptr;
    void init(int w,int h,bool test){
        if(!test)src=GetDC(nullptr);
        dc=CreateCompatibleDC(src);
        BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
        bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        require((src||test)&&dc&&bitmap&&pixels,L"Cannot allocate recording surface.");
        old=SelectObject(dc,bitmap);
    }
    void get(Rect r,int frame){
        if(!src){
            RECT box{0,0,r.Width,r.Height};FillRect(dc,&box,(HBRUSH)GetStockObject(BLACK_BRUSH));
            int x=(frame*5)%(r.Width-30);box={x,20,x+30,70};FillRect(dc,&box,(HBRUSH)GetStockObject(WHITE_BRUSH));
        }else{
            if(desktop){
                bool changed=false;
                if(!desktop->read(pixels,changed))desktop.reset();
                else if(!changed||!desktop->pointer)return;
            }
            if(!desktop)require(BitBlt(dc,0,0,r.Width,r.Height,src,r.X,r.Y,SRCCOPY|CAPTUREBLT),L"Screen capture interrupted.");
            CURSORINFO c{sizeof c};ICONINFO icon{};
            if(GetCursorInfo(&c)&&(c.flags&CURSOR_SHOWING)&&GetIconInfo(c.hCursor,&icon)){
                DrawIconEx(dc,c.ptScreenPos.x-r.X-icon.xHotspot,c.ptScreenPos.y-r.Y-icon.yHotspot,c.hCursor,0,0,0,nullptr,DI_NORMAL);
                if(icon.hbmColor)DeleteObject(icon.hbmColor);if(icon.hbmMask)DeleteObject(icon.hbmMask);
            }
        }
        GdiFlush();
    }
    ~Surface(){if(old)SelectObject(dc,old);if(bitmap)DeleteObject(bitmap);if(dc)DeleteDC(dc);if(src)ReleaseDC(nullptr,src);}
};
static void mix(Path video,Path result,Sound& mic,Sound& system,double duration){
    if(mic.file.empty()&&system.file.empty()){fs::rename(video,result);return;}
    Args args={L"-y",L"-v",L"error",L"-nostdin",L"-i",video};
    mic.input(args);system.input(args);
    if(!mic.file.empty()&&!system.file.empty())args.insert(args.end(),{L"-filter_complex",L"[1:a][2:a]amix=inputs=2:duration=longest:normalize=0,alimiter=limit=0.94,apad[a]",L"-map",L"0:v",L"-map",L"[a]"});
    else args.insert(args.end(),{L"-af",L"apad"});
    args.insert(args.end(),{L"-t",to_wstring(duration),L"-shortest",L"-c:v",L"copy",L"-ac",L"2",L"-ar",L"48000",L"-c:a",L"aac",L"-b:a",L"160k",L"-movflags",L"+faststart",result});
    require(!run(L"ffmpeg",args),L"Unable to combine audio and video.");
}
struct Session {
    bool transient=false;
    atomic<bool> stop{false},paused{false},ready{false},done{false};
    atomic<int> frames{0};
    int fps=30,captured=0;Rect area;bool microphone=false,system=false;
    HANDLE pace=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);
    HANDLE wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    Path result;Str error;thread worker;Pic poster;
    void makePoster(void* pixels,int w,int h){
        // Sample a real frame, never the blank frames used to warm up the encoder.
        double scale=min({1.,960./w,640./h});
        Bitmap frame(w,h,w*4,PixelFormat32bppRGB,(BYTE*)pixels);
        auto thumb=canvas(max(1,int(w*scale)),max(1,int(h*scale)));
        Graphics g(thumb.get());g.SetInterpolationMode(InterpolationModeBilinear);
        if(g.DrawImage(&frame,0,0,int(thumb->GetWidth()),int(thumb->GetHeight()))==Ok)poster=thumb;
    }
    void requestStop(){stop=true;SetEvent(wake);}
    ~Session(){requestStop();if(worker.joinable())worker.join();if(wake)CloseHandle(wake);if(pace)CloseHandle(pace);}
    void encode(Path dest,bool test=false){
        Temp temp;
        area.Width&=~1;area.Height&=~1;
        int w=area.Width,h=area.Height;
        require(wake!=nullptr,L"Recording timer unavailable.");
        require(w>=2&&h>=2&&uint64_t(w)*h<=64000000,L"Choose a smaller recording area.");
        Path raw=temp.root/L"capture.mp4";
        Surface dib;dib.init(w,h,test);
        Encoder encoder;encoder.open(raw,w,h,fps,dib.pixels);
        if(stop)return;
        if(!test&&fps>=60)dib.accelerate(area);
        Sound input,output;
        if(!test&&microphone)input.open(temp.root/L"mic.raw",false);
        if(!test&&system)output.open(temp.root/L"output.raw",true);
        input.start();output.start();
        double origin=seconds();ready=true;
        while(!stop){
            if(paused){
                input.pause();output.pause();
                while(paused&&!stop)WaitForSingleObject(wake,INFINITE);
                if(stop)break;
                origin=seconds()-double(frames)/fps;input.start();output.start();
            }
            double elapsed=seconds()-origin;
            input.drain(origin,elapsed);output.drain(origin,elapsed);
            double wait=double(frames)/fps-elapsed;
            if(wait>.0005){
                LARGE_INTEGER due;due.QuadPart=-LONGLONG(wait*1e7);
                HANDLE signals[]={wake,pace};
                if(pace&&SetWaitableTimer(pace,&due,0,nullptr,nullptr,FALSE))WaitForMultipleObjects(2,signals,FALSE,INFINITE);
                else WaitForSingleObject(wake,DWORD(ceil(wait*1000)));
                continue;
            }
            int target=int(elapsed*fps)+1;
            require(target-frames<fps*3,L"Encoder cannot keep up. Try 30 fps or a smaller area.");
            if(paused||stop)continue;
            dib.get(area,frames);++captured;
            do{encoder.send(dib.pixels,w*h*4);++frames;}while(frames<target&&!stop&&!paused);
            if(captured==1)try{makePoster(dib.pixels,w,h);}catch(...){/* Playback still works without a poster. */}
            if(test&&frames>=fps)break;
        }
        dib.desktop.reset(); // Release the display before audio mixing and export.
        double duration=double(frames)/fps;
        input.finish(duration);output.finish(duration);
        require(encoder.finish()&&frames>0,L"No video was recorded.");
        if(test){
            for(auto sound:{&input,&output}){
                sound->rate=16000;sound->channels=1;sound->format=L"s16le";
                sound->file=temp.root/(sound==&input?L"tone1.pcm":L"tone2.pcm");
                ofstream f(sound->file,ios::binary);
                for(int i=0;i<16000;++i){short v=short(6000*sin(i*(sound==&input?.17:.29)));f.write((char*)&v,2);}
            }
        }
        try{mix(raw,temp.root/L"out.mp4",input,output,duration);}
        catch(...){
            if(fs::is_regular_file(raw)){
                fs::copy_file(raw,dest);
                throw Str(L"Audio export failed. Video saved without audio: ")+dest.wstring();
            }
            throw;
        }
        fs::copy_file(temp.root/L"out.mp4",dest);result=dest;
        if(!test&&!transient)FileActivity::remember(FileActivity::Recorded,dest.wstring());
    }
    void launch(Path dest,bool test=false){
        worker=thread([this,dest,test]{
            auto hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
            try{encode(dest,test);}catch(const Str& s){error=s;}catch(const exception& e){error=wide(e.what());}catch(...){error=L"Recording failed.";}
            if(SUCCEEDED(hr))CoUninitialize();done=true;
        });
    }
};
}
