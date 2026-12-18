#pragma once
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audiopolicy.h>
namespace Mixer {
using std::vector;
static wstring deviceId(IMMDevice* device){
    LPWSTR id=nullptr;
    if(!device||FAILED(device->GetId(&id)))return {};
    wstring value=id;CoTaskMemFree(id);return value;
}
static wstring deviceName(IMMDevice* d){
    static constexpr PROPERTYKEY friendly={{0xa45c254e,0xdf1c,0x4efd,{0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}},14};
    ComPtr<IPropertyStore> store;PROPVARIANT prop{};wstring result=L"Audio output";
    if(SUCCEEDED(d->OpenPropertyStore(STGM_READ,&store))&&SUCCEEDED(store->GetValue(friendly,&prop))
            &&prop.vt==VT_LPWSTR&&prop.pwszVal)result=prop.pwszVal;
    PropVariantClear(&prop);return result;
}
static ComPtr<IMMDeviceEnumerator> devices(){
    ComPtr<IMMDeviceEnumerator> e;CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&e));return e;
}
static ComPtr<IAudioEndpointVolume> endpoint(IMMDevice* d){
    ComPtr<IAudioEndpointVolume> vol;
    if(d)d->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_INPROC_SERVER,nullptr,(void**)vol.GetAddressOf());
    return vol;
}
// Optional Windows policy interface. Only set default playback on explicit selection.
// Leave the separate communications role alone.
struct Policy: IUnknown{
    virtual HRESULT STDMETHODCALLTYPE mix()=0;
    virtual HRESULT STDMETHODCALLTYPE format()=0;
    virtual HRESULT STDMETHODCALLTYPE reset()=0;
    virtual HRESULT STDMETHODCALLTYPE setFormat()=0;
    virtual HRESULT STDMETHODCALLTYPE period()=0;
    virtual HRESULT STDMETHODCALLTYPE setPeriod()=0;
    virtual HRESULT STDMETHODCALLTYPE share()=0;
    virtual HRESULT STDMETHODCALLTYPE setShare()=0;
    virtual HRESULT STDMETHODCALLTYPE property()=0;
    virtual HRESULT STDMETHODCALLTYPE setProperty()=0;
    virtual HRESULT STDMETHODCALLTYPE setDefault(LPCWSTR,ERole)=0;
};
static bool selectOutput(const wstring& id){
    constexpr GUID cls={0x870af99c,0x171d,0x4f9e,{0xaf,0x0d,0xe6,0x3d,0xf4,0x0c,0x2b,0xc9}};
    constexpr GUID iid={0xf8679f50,0x850a,0x41cf,{0x9c,0x72,0x43,0x0f,0x29,0x02,0x90,0xc8}};
    ComPtr<Policy> p;
    if(id.empty()||FAILED(CoCreateInstance(cls,nullptr,CLSCTX_INPROC_SERVER,iid,(void**)p.GetAddressOf())))return false;
    return SUCCEEDED(p->setDefault(id.c_str(),eConsole))&&SUCCEEDED(p->setDefault(id.c_str(),eMultimedia));
}
struct Row{
    wstring label,path;
    ComPtr<IAudioEndpointVolume> master;
    vector<ComPtr<ISimpleAudioVolume>> sessions;
    float volume=0;bool muted=false;
    bool read(){
        float level=0;BOOL silent=FALSE;
        if(master){
            if(FAILED(master->GetMasterVolumeLevelScalar(&level))||FAILED(master->GetMute(&silent)))return false;
        }else{
            bool any=false;silent=TRUE;
            for(auto& v:sessions){
                float x;BOOL m;
                if(SUCCEEDED(v->GetMasterVolume(&x))&&SUCCEEDED(v->GetMute(&m))){
                    level=std::max(level,x);if(!m)silent=FALSE;any=true;
                }
            }
            if(!any)return false;
        }
        bool changed=volume!=level||muted!=bool(silent);volume=level;muted=bool(silent);return changed;
    }
    bool set(float x){
        x=std::clamp(x,0.f,1.f);
        bool ok=false;
        if(master)ok=SUCCEEDED(master->SetMasterVolumeLevelScalar(x,nullptr));
        for(auto& v:sessions)ok|=SUCCEEDED(v->SetMasterVolume(x,nullptr));
        if(ok)volume=x;
        return ok;
    }
    bool toggle(){
        bool ok=false;
        if(master)ok=SUCCEEDED(master->SetMute(!muted,nullptr));
        for(auto& v:sessions)ok|=SUCCEEDED(v->SetMute(!muted,nullptr));
        if(ok)muted=!muted;
        return ok;
    }
};
static wstring appName(IAudioSessionControl2* session,DWORD pid,wstring& file){
    if(session->IsSystemSoundsSession()==S_OK)return L"System sounds";
    HANDLE proc=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    wchar_t path[1024]{};DWORD n=_countof(path);
    if(proc){
        bool ok=QueryFullProcessImageNameW(proc,0,path,&n);CloseHandle(proc);
        if(ok){
            file=path;auto base=PathFindFileNameW(path);PathRemoveExtensionW(base);
            if(*base){CharUpperBuffW(base,1);return base;}
        }
    }
    LPWSTR title=nullptr;wstring name;
    if(SUCCEEDED(session->GetDisplayName(&title))&&title){name=title;CoTaskMemFree(title);}
    return name.empty()||name[0]=='@'?L"App "+std::to_wstring(pid):name;
}
struct Audio {
    ComPtr<IMMDeviceEnumerator> api;
    vector<Row> rows;
    vector<std::pair<wstring,wstring>> outputs;
    wstring current;
    void scan(bool apps=true){
        if(!api)api=devices();
        rows.clear();current.clear();
        ComPtr<IMMDevice> device;
        if(!api||FAILED(api->GetDefaultAudioEndpoint(eRender,eMultimedia,&device)))return;
        current=deviceId(device.Get());
        Row row;row.master=endpoint(device.Get());if(!row.master)return;
        row.label=apps?deviceName(device.Get()):L"";row.read();rows.push_back(std::move(row));
        if(!apps)return;
        ComPtr<IAudioSessionManager2> manager;ComPtr<IAudioSessionEnumerator> sessions;
        if(FAILED(device->Activate(__uuidof(IAudioSessionManager2),CLSCTX_INPROC_SERVER,nullptr,(void**)manager.GetAddressOf()))
           ||FAILED(manager->GetSessionEnumerator(&sessions)))return;
        int count=0;sessions->GetCount(&count);
        for(int i=0;i<count;++i){
            ComPtr<IAudioSessionControl> c;ComPtr<IAudioSessionControl2> control;
            ComPtr<ISimpleAudioVolume> volume;AudioSessionState state;DWORD pid=0;
            if(FAILED(sessions->GetSession(i,&c))||FAILED(c.As(&control))||FAILED(c.As(&volume))||
               FAILED(c->GetState(&state))||state==AudioSessionStateExpired||FAILED(control->GetProcessId(&pid)))continue;
            wstring file;auto name=appName(control.Get(),pid,file);
            auto it=std::find_if(rows.begin()+1,rows.end(),[&](auto& r){return r.label==name;});
            if(it==rows.end()){rows.emplace_back();it=rows.end()-1;it->label=name;it->path=file;}
            it->sessions.push_back(std::move(volume));
        }
        std::sort(rows.begin()+1,rows.end(),[](auto& a,auto& b){return a.label<b.label;});
        for(size_t i=1;i<rows.size();i++)rows[i].read();
    }
    void enumerate(){
        outputs.clear();ComPtr<IMMDeviceCollection> list;
        if(!api||FAILED(api->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,&list)))return;
        UINT n=0;list->GetCount(&n);
        for(UINT i=0;i<n;i++){
            ComPtr<IMMDevice> d;
            if(SUCCEEDED(list->Item(i,&d)))outputs.emplace_back(deviceId(d.Get()),deviceName(d.Get()));
        }
    }
};
static void step(int delta){
    static int carry=0;carry+=delta;int steps=carry/WHEEL_DELTA;carry%=WHEEL_DELTA;
    if(!steps)return;
    Audio a;a.scan(false);
    if(a.rows.empty()||!a.rows[0].set(a.rows[0].volume+.02f*steps))note(L"Audio output unavailable.");
}
}
