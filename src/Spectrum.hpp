#pragma once
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <atomic>
#include <thread>
#include <memory>
namespace Music {
// Pack two real channels into one complex transform. Adding power from +/-
// frequencies preserves stereo energy even when the sides have opposite phase.
struct Spectrum {
    using Levels=std::array<float,5>;
    struct Pair {float re,im;};
    static constexpr unsigned N=2048;
    Pair samples[N]{},work[N],rot[N/2];
    float hann[N];unsigned short reverse[N];
    int ends[5]{};
    unsigned cursor=0,remaining;
    explicit Spectrum(unsigned rate):remaining(N/2){
        constexpr float turn=6.28318530718f;
        for(unsigned i=0;i<N;i++){
            float angle=turn*i/N;
            if(i<N/2)rot[i]={cosf(angle),-sinf(angle)};
            hann[i]=.5f-.5f*cosf(angle);
            unsigned j=0;for(unsigned b=1;b<N;b*=2)j=(j<<1)|!!(i&b);
            reverse[i]=j;
        }
        int cut[]={140,400,1400,4500,18000};
        for(int k=0;k<5;k++)ends[k]=std::min(int(N/2),int(ceil(double(cut[k])*N/rate)));
    }
    bool push(float left,float right){
        samples[cursor]={left,right};cursor=(cursor+1)&(N-1);
        if(--remaining)return false;
        remaining=N/2;return true;
    }
    Levels analyze(){
        for(unsigned i=0;i<N;i++){
            Pair v=samples[(cursor+i)&(N-1)];
            work[reverse[i]]={v.re*hann[i],v.im*hann[i]};
        }
        for(unsigned step=1;step<N;step*=2){
            unsigned stride=N/(2*step);
            for(unsigned base=0;base<N;base+=step*2){
                for(unsigned j=0;j<step;j++){
                    Pair w=rot[j*stride],a=work[base+j],b=work[base+j+step];
                    float x=w.re*b.re-w.im*b.im,y=w.re*b.im+w.im*b.re;
                    work[base+j]={a.re+x,a.im+y};work[base+j+step]={a.re-x,a.im-y};
                }
            }
        }
        Levels levels{};
        auto energy=[](Pair p){return p.re*p.re+p.im*p.im;};
        int bin=1;
        constexpr float tilt[]={0,1,3,5,8};
        for(int i=0;i<5;i++){
            float e=0;
            for(;bin<ends[i];bin++)e+=energy(work[bin])+energy(work[N-bin]);
            // Hann power normalization; modest treble compensation, no AGC on silence.
            float db=10*log10f(e/(.75f*N*N)+1.e-12f)+tilt[i];
            levels[i]=std::clamp((db+62.f)/54.f,0.f,1.f);
        }
        return levels;
    }
};
struct AudioTap {
    struct Event {
        HANDLE handle;
        explicit Event(bool manual):handle(CreateEventW(nullptr,manual,FALSE,nullptr)){}
        ~Event(){if(handle)CloseHandle(handle);}
    } stop{true};
    std::atomic<float> levels[5]{};
    std::atomic<bool> connected{false},finished{false};
    std::atomic<unsigned> transforms{0};
    std::atomic<ULONGLONG> lastData{0};
    std::atomic<HRESULT> error{S_OK};
    struct Format {
        WAVEFORMATEX* f=nullptr;bool fp=false;
        ~Format(){CoTaskMemFree(f);}
        void validate(){
            if(!f||f->nChannels<1||f->nChannels>32||f->nSamplesPerSec<8000||f->nSamplesPerSec>384000)throw HRESULT(E_INVALIDARG);
            int tag=f->wFormatTag;
            if(tag==WAVE_FORMAT_EXTENSIBLE&&f->cbSize>=22)
                tag=reinterpret_cast<WAVEFORMATEXTENSIBLE*>(f)->SubFormat.Data1;
            fp=tag==WAVE_FORMAT_IEEE_FLOAT;
            int b=f->wBitsPerSample;
            if((fp?b!=32:tag!=WAVE_FORMAT_PCM||(b!=16&&b!=24&&b!=32))||f->nBlockAlign!=f->nChannels*b/8)
                throw HRESULT(AUDCLNT_E_UNSUPPORTED_FORMAT);
        }
        float sample(const BYTE* p)const{
            if(fp){float x;memcpy(&x,p,4);return std::isfinite(x)?x:0;}
            if(f->wBitsPerSample==16){int16_t x;memcpy(&x,p,2);return x/32768.f;}
            int32_t x=0;int n=f->wBitsPerSample/8;memcpy((BYTE*)&x+4-n,p,n);return x/2147483648.f;
        }
    };
    static void check(HRESULT hr){if(FAILED(hr))throw hr;}
    static wstring endpoint(IMMDevice* device){
        LPWSTR id=nullptr;check(device->GetId(&id));wstring s(id);CoTaskMemFree(id);return s;
    }
    void listen(){
        Event signal(false);
        if(!signal.handle)throw HRESULT(E_FAIL);
        ComPtr<IMMDeviceEnumerator> devices;
        check(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&devices)));
        ComPtr<IMMDevice> output;
        check(devices->GetDefaultAudioEndpoint(eRender,eMultimedia,&output));
        auto id=endpoint(output.Get());
        ComPtr<IAudioClient> client;
        check(output->Activate(__uuidof(IAudioClient),CLSCTX_INPROC_SERVER,nullptr,(void**)client.GetAddressOf()));
        Format fmt;check(client->GetMixFormat(&fmt.f));fmt.validate();
        check(client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK|AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
                                 0,0,fmt.f,nullptr));
        check(client->SetEventHandle(signal.handle));
        ComPtr<IAudioCaptureClient> capture;
        check(client->GetService(IID_PPV_ARGS(&capture)));
        // Average adjacent samples on high-rate endpoints to keep the analysis near 48 kHz.
        unsigned decimate=std::max(1u,unsigned(fmt.f->nSamplesPerSec/44100));
        Spectrum fft(fmt.f->nSamplesPerSec/decimate);
        unsigned count=0;float left=0,right=0;
        HANDLE waits[]={stop.handle,signal.handle};
        ULONGLONG nextCheck=GetTickCount64()+2000;
        check(client->Start());error=S_OK;connected=true;
        for(;;){
            DWORD wake=WaitForMultipleObjects(2,waits,FALSE,300);
            if(wake==WAIT_OBJECT_0)break;
            if(wake==WAIT_FAILED)throw HRESULT(E_FAIL);
            auto now=GetTickCount64();
            if(now>=nextCheck){
                nextCheck=now+2000;
                ComPtr<IMMDevice> current;
                check(devices->GetDefaultAudioEndpoint(eRender,eMultimedia,&current));
                if(endpoint(current.Get())!=id)break;
            }
            bool transform=false;
            for(;;){
                UINT32 frames=0;DWORD flags=0;BYTE* bytes=nullptr;
                HRESULT hr=capture->GetBuffer(&bytes,&frames,&flags,nullptr,nullptr);
                if(hr==AUDCLNT_S_BUFFER_EMPTY)break;
                check(hr);
                if(flags&AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY){
                    memset(fft.samples,0,sizeof fft.samples);count=0;left=right=0;
                }
                bool silent=(flags&AUDCLNT_BUFFERFLAGS_SILENT)||!bytes;
                for(UINT32 j=0;j<frames;j++){
                    if(!silent){
                        auto src=bytes+j*fmt.f->nBlockAlign;
                        float l=fmt.sample(src);
                        left+=l;right+=fmt.f->nChannels==1?l:fmt.sample(src+fmt.f->wBitsPerSample/8);
                    }
                    if(++count==decimate){
                        transform|=fft.push(left/count,right/count);left=right=0;count=0;
                    }
                }
                check(capture->ReleaseBuffer(frames));
                if(!frames)break;
            }
            if(transform){
                auto bins=fft.analyze();
                for(int i=0;i<5;i++)levels[i].store(bins[i],std::memory_order_relaxed);
                lastData=now;transforms++;
            }
        }
        client->Stop();
    }
    void run(){
        HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        if(SUCCEEDED(hr)){
            while(WaitForSingleObject(stop.handle,0)==WAIT_TIMEOUT){
                try{listen();}catch(HRESULT e){error=e;}catch(...){error=E_FAIL;}
                connected=false;lastData=0;
                if(WaitForSingleObject(stop.handle,FAILED(error.load())?3000:0)!=WAIT_TIMEOUT)break;
            }
            CoUninitialize();
        }else error=hr;
        finished=true;
    }
};
struct Visualizer {
    std::shared_ptr<AudioTap> tap;
    bool enabled=false;
    void update(bool playing){
        if(!enabled||!playing){
            if(tap){SetEvent(tap->stop.handle);tap.reset();}
        }else if(!tap){
            auto state=std::make_shared<AudioTap>();
            if(!state->stop.handle)return;
            try{std::thread([state]{state->run();}).detach();tap=state;}catch(...){}
        }
    }
    ~Visualizer(){update(false);}
};
}
