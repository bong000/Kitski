#pragma once
#include "History.hpp"
#include "Links.hpp"
#include <wincodec.h>
#include <atomic>
namespace History {
static std::atomic<ULONGLONG> requested{0};
static std::atomic<bool> running{false},stopping{false};
static bool enabled=false;
static std::atomic<bool> autoClean{false};
static std::atomic<DWORD> ownSequence{0};
static constexpr LPCWSTR pref=AppPaths::key;
static bool saveBitmap(HBITMAP image,DWORD epoch){
    ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmap> source;
    ComPtr<IWICBitmapEncoder> encoder;ComPtr<IWICBitmapFrameEncode> frame;ComPtr<IStream> stream;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))||
       FAILED(factory->CreateBitmapFromHBITMAP(image,nullptr,WICBitmapIgnoreAlpha,&source))||
       FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream))||
       FAILED(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder))||
       FAILED(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache))||
       FAILED(encoder->CreateNewFrame(&frame,nullptr))||FAILED(frame->Initialize(nullptr))||
       FAILED(frame->WriteSource(source.Get(),nullptr))||FAILED(frame->Commit())||FAILED(encoder->Commit()))return false;
    STATSTG stat{};HGLOBAL mem=nullptr;
    if(FAILED(stream->Stat(&stat,STATFLAG_NONAME))||stat.cbSize.QuadPart>limit||FAILED(GetHGlobalFromStream(stream.Get(),&mem)))return false;
    auto ptr=GlobalLock(mem);bool ok=ptr&&store.add(true,ptr,stat.cbSize.LowPart,epoch);
    if(ptr)GlobalUnlock(mem);return ok;
}
// Called with the clipboard open, after releasing all source handles.
static bool rewriteLink(std::wstring& text,DWORD sequence){
    if(!autoClean||text.find(L'?')==std::wstring::npos||text.find_first_of(L" \r\n\t<>\"")!=std::wstring::npos)return false;
    auto prefix=OrbitLinks::lower(text.substr(0,8));
    size_t start=prefix==L"https://"?8:prefix.rfind(L"http://",0)==0?7:0;
    if(!start||text.find_first_of(L"/?#",start)==start||IsClipboardFormatAvailable(CF_HDROP)||
       IsClipboardFormatAvailable(RegisterClipboardFormatW(L"CanUploadToCloudClipboard")))return false;
    auto clean=OrbitLinks::cleanURL(text);
    if(clean==text)return false;
    auto bytes=(clean.size()+1)*sizeof(wchar_t);
    auto mem=GlobalAlloc(GMEM_MOVEABLE,bytes);
    if(!mem)return false;
    auto ptr=GlobalLock(mem);
    if(!ptr){GlobalFree(mem);return false;}
    memcpy(ptr,clean.c_str(),bytes);GlobalUnlock(mem);
    if(!autoClean||sequence!=GetClipboardSequenceNumber()||!EmptyClipboard()||!SetClipboardData(CF_UNICODETEXT,mem)){
        GlobalFree(mem);return false;
    }
    ownSequence=GetClipboardSequenceNumber();
    text.swap(clean);return true;
}
static bool captureChange(DWORD sequence,DWORD token){
    if((!token&&!autoClean)||!sequence)return false;
    for(int attempt=0;;attempt++){
        if(stopping||sequence==ownSequence||sequence!=GetClipboardSequenceNumber())return false;
        if(OpenClipboard(tray))break;
        if(attempt==5)return false;
        Sleep(8);
    }
    HBITMAP copy=nullptr;bool ok=false;
    if(sequence==GetClipboardSequenceNumber()&&!excluded()){
        static UINT png=RegisterClipboardFormatW(L"PNG");
        bool image=IsClipboardFormatAvailable(png)!=FALSE;
        if(!image&&IsClipboardFormatAvailable(CF_BITMAP)){
            if(!token){CloseClipboard();return false;}
            auto src=(HBITMAP)GetClipboardData(CF_BITMAP);BITMAP info{};
            if(src&&GetObjectW(src,sizeof info,&info)&&uint64_t(info.bmWidth)*abs(info.bmHeight)<=16000000)
                copy=(HBITMAP)CopyImage(src,IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION);
        }else if(image?token!=0:IsClipboardFormatAvailable(CF_UNICODETEXT)!=FALSE){
            auto mem=GetClipboardData(image?png:CF_UNICODETEXT);
            auto bytes=mem?GlobalSize(mem):0;
            if(bytes&&bytes<=(image?limit:128004)){
                if(auto ptr=GlobalLock(mem)){
                    if(!image)bytes=wcsnlen((wchar_t*)ptr,bytes/2)*2;
                    if(!image&&autoClean&&bytes>=18&&bytes<=32768){
                        std::wstring text((wchar_t*)ptr,bytes/2);
                        GlobalUnlock(mem);
                        rewriteLink(text,sequence);
                        if(token)ok=store.add(false,text.data(),text.size()*2,token);
                    }else{
                        if(token)ok=store.add(image,ptr,bytes,token);
                        GlobalUnlock(mem);
                    }
                }
            }
        }
    }
    CloseClipboard();
    if(copy){
        HRESULT apartment=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        if(SUCCEEDED(apartment)||apartment==RPC_E_CHANGED_MODE){
            ok=saveBitmap(copy,token);if(SUCCEEDED(apartment))CoUninitialize();
        }
        DeleteObject(copy);
    }
    return ok;
}
static DWORD WINAPI worker(void*){
    for(;;){
        auto request=requested.exchange(0);
        DWORD token=DWORD(request>>32);
        if((token||autoClean)&&token==store.epoch()&&captureChange(DWORD(request),token)&&!stopping)PostMessageW(tray,changed,0,0);
        running=false;
        if(!requested.load()||running.exchange(true))break;
    }
    return 0;
}
static void notify(){
    if(!enabled&&!autoClean)return;
    DWORD sequence=GetClipboardSequenceNumber();
    if(sequence==ownSequence)return;
    requested=(ULONGLONG(store.epoch())<<32)|sequence;
    if(!running.exchange(true)&&!QueueUserWorkItem(worker,nullptr,WT_EXECUTEDEFAULT))running=false;
}
static bool listen(bool on){
    if(on)return AddClipboardFormatListener(tray)!=FALSE;
    RemoveClipboardFormatListener(tray);requested=0;return true;
}
static void setAutoClean(bool on,bool persist){
    if(on==autoClean)return;
    if(!enabled&&!listen(on)){note(L"Auto-clean unavailable.");return;}
    autoClean=on;
    if(persist){
        DWORD value=on;
        if(RegSetKeyValueW(HKEY_CURRENT_USER,pref,L"AutoCleanLinks",REG_DWORD,&value,sizeof value)!=ERROR_SUCCESS)
            note(L"Could not save the auto-clean preference.");
    }
}
static void configure(bool on,bool persist){
    if(!store.state)return;
    if(on!=enabled){
        if(!autoClean&&!listen(on)){note(L"Clipboard history unavailable.");return;}
        enabled=on;store.enable(on);
    }
    if(persist){
        DWORD value=enabled;
        RegSetKeyValueW(HKEY_CURRENT_USER,pref,L"BackgroundHistory",REG_DWORD,&value,sizeof value);
    }
    PostMessageW(tray,changed,0,0);
}
static void begin(HWND window){
    stopping=false;tray=window;
    if(!store.create()){note(L"Clipboard history unavailable.");return;}
    DWORD value=1,size=sizeof value;
    if(RegGetValueW(HKEY_CURRENT_USER,pref,L"BackgroundHistory",RRF_RT_REG_DWORD,nullptr,&value,&size)!=ERROR_SUCCESS)value=1;
    configure(value!=0,false);
    size=sizeof value;value=0;
    if(RegGetValueW(HKEY_CURRENT_USER,pref,L"AutoCleanLinks",RRF_RT_REG_DWORD,nullptr,&value,&size)==ERROR_SUCCESS&&value==1)
        setAutoClean(true,false);
}
static void stop(){
    stopping=true;requested=0;
    setAutoClean(false,false);configure(false,false);store.clear();
    // A delayed renderer can outlive the message loop. Leave its mapping to process cleanup.
    for(int i=0;running.load()&&i<30;++i)Sleep(2);
    if(running.load())store.deferCleanup=true;
}
static bool startHelper(STARTUPINFOW& fallback,wchar_t* args){
    if(!store.state)return CreateProcessW(exe,args,nullptr,nullptr,FALSE,0,nullptr,nullptr,&fallback,&child);
    STARTUPINFOEXW info{};info.StartupInfo.cb=sizeof info;
    SIZE_T bytes=0;InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
    std::vector<BYTE> attrs(bytes);info.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)attrs.data();
    if(!InitializeProcThreadAttributeList(info.lpAttributeList,1,0,&bytes))return false;
    HANDLE handles[]={store.section,store.mutex};
    bool ok=UpdateProcThreadAttribute(info.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles,sizeof handles,nullptr,nullptr)&&
        CreateProcessW(exe,args,nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT,nullptr,nullptr,&info.StartupInfo,&child);
    DeleteProcThreadAttributeList(info.lpAttributeList);return ok;
}
}
