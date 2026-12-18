#pragma once
#include <mmsystem.h>
#include <filesystem>
#include <map>
#include "Process.hpp"
namespace Notes {
namespace fs=std::filesystem;
static fs::path audioDir(){
#ifdef ORYN_NOTES_TEST
    return fs::absolute(L"checks");
#endif
    wchar_t folder[MAX_PATH]{};
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,folder)))return {};
    return fs::path(folder)/L"Oryn"/L"Voice";
}
static fs::path voicePath(const wstring& id){
    auto folder=audioDir();GUID guid{};
    if(folder.empty()||id.size()!=38||CLSIDFromString(id.c_str(),&guid)!=S_OK)return {};
    wchar_t canonical[40];StringFromGUID2(guid,canonical,40);
    return folder/(wstring(canonical)+L".wav");
}
static fs::path speechDir(){
    wchar_t file[32768];GetModuleFileNameW(nullptr,file,32768);
    auto dir=fs::path(file).parent_path();
#ifdef ORYN_NOTES_TEST
    if(dir.filename()==L"checks")dir=dir.parent_path();
#endif
    return dir/L"speech";
}
// PCM streams straight to disk. Only six 40 ms buffers and 48 peaks stay resident.
struct Voice {
    HWAVEIN mic=nullptr;
    WAVEHDR blocks[6]{};
    short samples[6][640]{};
    std::ofstream out;
    fs::path path;
    unsigned bytes=0,pos=0;
    bool playing=false;
    float peaks[48]{};
    HANDLE job=nullptr;

    static constexpr int rate=16000;
    static void header(std::ostream& f,unsigned n){
        auto put=[&](unsigned v,int size){f.write((char*)&v,size);};
        f.seekp(0);f.write("RIFF",4);put(n+36,4);f.write("WAVEfmt ",8);put(16,4);
        put(1,2);put(1,2);put(rate,4);put(rate*2,4);put(2,2);put(16,2);f.write("data",4);put(n,4);
    }
    #include "VoiceStorage.hpp"
    bool start(HWND h,const wstring& id){
        load(id);if(path.empty()||bytes)return false;
        std::error_code ec;fs::create_directories(path.parent_path(),ec);if(ec)return false;
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
        if(waveInOpen(&mic,WAVE_MAPPER,&fmt,(DWORD_PTR)h,0,CALLBACK_WINDOW))return false;
        pending.reserve(chunk);out.open(path,std::ios::binary);Meta meta;out.write((char*)&meta,sizeof meta);
        for(int i=0;i<6;i++){
            auto& b=blocks[i];b={};b.lpData=(char*)samples[i];b.dwBufferLength=sizeof samples[i];
            if(waveInPrepareHeader(mic,&b,sizeof b)||waveInAddBuffer(mic,&b,sizeof b)){stop(h);return false;}
        }
        if(!out||waveInStart(mic)){stop(h);return false;}
        return true;
    }
    bool packet(WAVEHDR* b,bool again){
        if(!mic||std::none_of(std::begin(blocks),std::end(blocks),[&](auto& v){return &v==b;}))return false;
        if(b->dwBytesRecorded&&out){
            if(!append(b->lpData,b->dwBytesRecorded)){out.setstate(std::ios::badbit);return false;}
            float peak=0;
            for(unsigned j=0;j<b->dwBytesRecorded/2;j++)peak=std::max(peak,fabsf(float(((short*)b->lpData)[j]))/32768);
            std::move(peaks+1,peaks+48,peaks);peaks[47]=peak;
            bytes+=b->dwBytesRecorded;
        }
        return !again||(out&&bytes<rate*2*7200&&!waveInAddBuffer(mic,b,sizeof *b));
    }
    bool stop(HWND h){
        if(!mic)return true;
        waveInReset(mic);MSG m;
        while(PeekMessageW(&m,h,MM_WIM_DATA,MM_WIM_DATA,PM_REMOVE))if((HWAVEIN)m.wParam==mic)packet((WAVEHDR*)m.lParam,false);
        for(auto& b:blocks)if(b.dwFlags&WHDR_PREPARED)waveInUnprepareHeader(mic,&b,sizeof b);
        waveInClose(mic);mic=nullptr;
        if(!writeMeta()){DeleteFileW(path.c_str());bytes=0;return false;}
        return true;
    }
    void clearJob(){
        if(job){
            if(WaitForSingleObject(job,0)==WAIT_TIMEOUT){TerminateProcess(job,1);WaitForSingleObject(job,1000);}
            CloseHandle(job);job=nullptr;
        }
        if(transcriptFile){CloseHandle(transcriptFile);transcriptFile=nullptr;}
    }
    ~Voice(){clearJob();resetPlay();}
};
}

