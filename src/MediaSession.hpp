#pragma once
#include <atomic>
#include <deque>
#include <thread>
#include <wincodec.h>
namespace Music {
using Obj=ComPtr<IUnknown>;
constexpr UINT fresh=Protocol::MediaUpdate;
struct Track{
    wstring title,artist,source;
    bool playing=false,previous=false,next=false,toggle=false,seek=false,available=false,failed=false;
    double pos=0,length=0,rate=1;
    ULONGLONG stamp=0;
    std::shared_ptr<std::vector<DWORD>> cover;
    double elapsed()const{
        return std::clamp(pos+(playing?(GetTickCount64()-stamp)*.001*rate:0.),0.,length);
    }
};
struct Command{int id;double fraction;wstring source;};
struct Feed{
    HWND hwnd;
    std::atomic<bool> closed{false},spotify{false},suspended{false};
    HANDLE finished=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    HANDLE wake=CreateEvent(nullptr,FALSE,FALSE,nullptr);
    std::mutex lock;
    std::deque<Command> queue;
    Track latest;
    bool ready=false;
    std::atomic<bool> refresh{true};
    ~Feed(){if(finished)CloseHandle(finished);if(wake)CloseHandle(wake);}
    void send(Command c){
        std::lock_guard<std::mutex> g(lock);
        if(queue.size()<8)queue.push_back(c);
        SetEvent(wake);
    }
    void publish(const Track& t){
        std::lock_guard<std::mutex> g(lock);
        if(closed||suspended)return;
        latest=t;ready=true;PostMessageW(hwnd,fresh,0,0);
    }
};
// Windows.Media.Control WinRT ABI, from Windows.Media.winmd. All service calls
// and thumbnail decoding run off the UI thread and are scoped to the player.
struct Reader{
    std::shared_ptr<Feed> feed;
    // TypedEventHandler<sender, args> delegates only wake the reader.
    // Keep no HWND or Reader pointer in a potentially late callback.
    struct Signal final : IUnknown {
        std::atomic<ULONG> refs{1};
        IID type;
        std::weak_ptr<Feed> target;
        Signal(IID id,const std::shared_ptr<Feed>& f):type(id),target(f){}
        HRESULT WINAPI QueryInterface(REFIID id,void** out) override {
            if(!out)return E_POINTER;
            *out=nullptr;
            if(id!=IID_IUnknown&&id!=type&&id!=__uuidof(IAgileObject))return E_NOINTERFACE;
            *out=static_cast<IUnknown*>(this);AddRef();return S_OK;
        }
        ULONG WINAPI AddRef() override{return ++refs;}
        ULONG WINAPI Release() override{auto n=--refs;if(!n)delete this;return n;}
        virtual HRESULT WINAPI Invoke(IUnknown*,IUnknown*){
            if(auto f=target.lock();f&&!f->closed&&!f->suspended)SetEvent(f->wake);
            return S_OK;
        }
    };
    Obj manager;
    static void check(HRESULT hr){if(FAILED(hr))throw hr;}
    static IID guid(LPCWSTR s){IID i;check(IIDFromString(s,&i));return i;}
    template<class... A>static void call(const Obj& obj,int index,A... a){
        if(!obj)throw HRESULT(E_POINTER);
        auto table=*reinterpret_cast<void***>(obj.Get());
        using F=HRESULT(WINAPI*)(IUnknown*,A...);
        check(reinterpret_cast<F>(table[index])(obj.Get(),a...));
    }
    template<class T>static T value(const Obj& obj,int index){T v{};call(obj,index,&v);return v;}
    static Obj get(const Obj& obj,int index){Obj v;call(obj,index,v.GetAddressOf());return v;}
    static wstring str(const Obj& obj,int index){
        auto h=value<HSTRING>(obj,index);
        wstring s=WindowsGetStringRawBuffer(h,nullptr);WindowsDeleteString(h);
        if(s.size()>512)s.resize(512);return s;
    }
    struct Watch {
        Obj source;
        INT64 token=0;
        int remove=0;
        void reset(){
            if(source){try{call(source,remove,token);}catch(HRESULT){}source.Reset();}
        }
        ~Watch(){reset();}
        bool bind(const Obj& o,int slot,LPCWSTR type,const std::shared_ptr<Feed>& f){
            if(source.Get()==o.Get())return true;
            reset();if(!o)return true;
            try{
                ComPtr<Signal> handler;
                handler.Attach(new Signal(guid(type),f));
                call(o,slot,handler.Get(),&token);
                source=o;remove=slot+1;return true;
            }catch(HRESULT){return false;}
        }
    };
    Obj wait(Obj op){
        if(!op)throw HRESULT(E_POINTER);
        Obj info;check(op->QueryInterface(guid(L"{00000036-0000-0000-C000-000000000046}"),(void**)info.GetAddressOf()));
        for(int i=0;i<180&&!feed->closed;i++){
            int status=value<int>(info,7);
            if(status==1)return op;
            if(status!=0)throw HRESULT(E_FAIL);
            Sleep(10);
        }
        call(info,9);throw HRESULT(E_ABORT);
    }
    Obj result(const Obj& o,int index){return get(wait(get(o,index)),8);}
    void connect(){
        constexpr wchar_t name[]=L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";
        HSTRING key;HSTRING_HEADER header;Obj factory;
        check(WindowsCreateStringReference(name,_countof(name)-1,&header,&key));
        check(RoGetActivationFactory(key,guid(L"{2050c4ee-11a0-57de-aed7-c97c70338245}"),(void**)factory.GetAddressOf()));
        manager=result(factory,6);
    }
    std::shared_ptr<std::vector<DWORD>> artwork(Obj ref){
        if(!ref)return {};
        auto random=result(ref,6);
        using Bridge=HRESULT(WINAPI*)(IUnknown*,REFIID,void**);
        static HMODULE shcore=LoadLibraryExW(L"shcore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto bridge=(Bridge)GetProcAddress(shcore,"CreateStreamOverRandomAccessStream");
        if(!bridge)return {};
        ComPtr<IStream> stream;
        check(bridge(random.Get(),IID_IStream,(void**)stream.GetAddressOf()));
        ComPtr<IWICImagingFactory> wic;check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
        ComPtr<IWICBitmapDecoder> dec;ComPtr<IWICBitmapFrameDecode> frame;
        check(wic->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&dec));
        check(dec->GetFrame(0,&frame));
        UINT w,h;check(frame->GetSize(&w,&h));
        if(!w||!h||uint64_t(w)*h>16000000)return {};
        int s=std::min(w,h);WICRect box{(int(w)-s)/2,(int(h)-s)/2,s,s};
        ComPtr<IWICBitmapClipper> crop;check(wic->CreateBitmapClipper(&crop));check(crop->Initialize(frame.Get(),&box));
        ComPtr<IWICBitmapScaler> scaler;check(wic->CreateBitmapScaler(&scaler));
        check(scaler->Initialize(crop.Get(),192,192,WICBitmapInterpolationModeLinear));
        ComPtr<IWICFormatConverter> convert;check(wic->CreateFormatConverter(&convert));
        check(convert->Initialize(scaler.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
        auto out=std::make_shared<std::vector<DWORD>>(192*192);
        check(convert->CopyPixels(nullptr,768,192*768,(BYTE*)out->data()));return out;
    }
    void process(){
        Track prior;int attempts=0;
        Watch current,sessions,playback,metadata;
        // Windows.Media.Control manager slots 8/10 and session slots 27/29.
        // A timed refresh covers providers that omit notifications.
        while(!feed->closed){
            if(feed->suspended){playback.reset();metadata.reset();current.reset();sessions.reset();WaitForSingleObject(feed->wake,INFINITE);continue;}
            Command cmd{};
            {std::lock_guard<std::mutex> guard(feed->lock);
             if(!feed->queue.empty()){cmd=feed->queue.front();feed->queue.pop_front();}}
            Track t;bool subscribed=false;
            bool force=feed->refresh.exchange(false)||cmd.id;
            try{
                if(!manager)connect();
                subscribed=current.bind(manager,8,L"{5346cf73-abef-5e82-a45d-566551d7bbf7}",feed);
                subscribed=sessions.bind(manager,10,L"{a7cd70f2-8c12-5934-a913-adbe23e307e6}",feed)&&subscribed;
                auto session=get(manager,6);
                if(feed->spotify){
                    auto list=get(manager,7);UINT count=value<UINT>(list,7);
                    for(UINT i=0;i<count;i++){
                        Obj app;call(list,6,i,app.GetAddressOf());
                        if(app&&StrStrIW(str(app,6).c_str(),L"spotify")){session=app;break;}
                    }
                }
                subscribed=playback.bind(session,27,L"{15eadeff-e946-5884-8dea-96e2a8455f03}",feed)&&subscribed;
                subscribed=metadata.bind(session,29,L"{d229d5e5-b4d4-5f17-957f-9c55ef5ef3d9}",feed)&&subscribed;
                if(session){
                    t.source=str(session,6);
                    auto playing=get(session,9);
                    bool active=value<int>(playing,7)==4;
                    auto controls=get(playing,6);
                    if(cmd.id&&cmd.source==t.source){
                        Obj op;
                        if(cmd.id==4){
                            auto time=get(session,8);
                            auto start=value<INT64>(time,6),end=value<INT64>(time,7);
                            if(end>start&&value<BYTE>(controls,20))call(session,24,start+INT64((end-start)*cmd.fraction),op.GetAddressOf());
                        }else{
                            int slot=cmd.id==1?17:cmd.id==3?16:value<BYTE>(controls,16)?20:active?11:10;
                            op=get(session,slot);
                        }
                        if(op)value<BYTE>(wait(op),8);
                        Sleep(80);playing=get(session,9);controls=get(playing,6);
                    }
                    t.playing=value<int>(playing,7)==4;
                    t.previous=value<BYTE>(controls,13);t.next=value<BYTE>(controls,12);
                    t.toggle=value<BYTE>(controls,16)||value<BYTE>(controls,t.playing?7:6);
                    t.available=true;
                    auto meta=result(session,7);
                    if(meta){
                        t.title=str(meta,6);t.artist=str(meta,9);
                        if(t.artist.empty())t.artist=str(meta,7);
                        if(t.title==prior.title&&t.artist==prior.artist&&t.source==prior.source)t.cover=prior.cover;
                        else attempts=0;
                        if(!t.cover&&attempts<3){attempts++;try{t.cover=artwork(get(meta,15));}catch(HRESULT){}}

                    }
                    try{
                        auto time=get(session,8);
                        double start=value<INT64>(time,6)*1e-7;
                        t.length=std::max(0.,value<INT64>(time,7)*1e-7-start);
                        t.pos=value<INT64>(time,10)*1e-7-start;
                        t.seek=t.length>0&&value<BYTE>(controls,20);
                        auto speed=get(playing,10);if(speed)t.rate=value<double>(speed,6);
                        if(t.playing){
                            FILETIME ft;GetSystemTimeAsFileTime(&ft);
                            double age=((INT64(ft.dwHighDateTime)<<32)+ft.dwLowDateTime-value<INT64>(time,11))*1e-7;
                            if(age>0&&age<t.length)t.pos+=age*t.rate;
                        }
                    }catch(HRESULT){}
                }
            }catch(HRESULT){
                playback.reset();metadata.reset();current.reset();sessions.reset();
                manager.Reset();t.failed=true;subscribed=false;
            }
            t.stamp=GetTickCount64();
            if(force||t.title!=prior.title||t.artist!=prior.artist||t.source!=prior.source||
               t.available!=prior.available||t.failed!=prior.failed||t.playing!=prior.playing||
               t.previous!=prior.previous||t.next!=prior.next||t.toggle!=prior.toggle||
               t.seek!=prior.seek||t.cover!=prior.cover||t.length!=prior.length||
               t.rate!=prior.rate||fabs(t.elapsed()-prior.elapsed())>.35){
                feed->publish(t);prior=t;
            }
            {std::lock_guard<std::mutex> guard(feed->lock);if(!feed->queue.empty())continue;}
            bool needCover=t.available&&!t.cover&&attempts<3;
            DWORD interval=subscribed&&!needCover?(t.playing?4000:12000):(t.available?1750:2600);
            WaitForSingleObject(feed->wake,interval);
        }
    }
};
static void monitor(std::shared_ptr<Feed> feed){
    HRESULT hr=RoInitialize(RO_INIT_MULTITHREADED);
    if(SUCCEEDED(hr)){
        try{Reader{feed}.process();}catch(...){Track t;t.failed=true;feed->publish(t);}
        RoUninitialize();
    }else{Track t;t.failed=true;feed->publish(t);}
    SetEvent(feed->finished);
}
}
