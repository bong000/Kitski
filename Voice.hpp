#pragma once
#include <mmsystem.h>
#include <filesystem>
#include <map>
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
    return fs::path(file).parent_path()/L"speech";
}
static HANDLE transcribe(fs::path wav,fs::path output){
    auto dir=speechDir(),cli=dir/L"whisper-cli.exe",model=dir/L"base.bin";
    if(!PathFileExistsW(cli.c_str())||!PathFileExistsW(model.c_str()))return nullptr;
    auto quote=[](fs::path p){return L"\""+p.wstring()+L"\"";};
    auto cmd=quote(cli)+L" -ng -t 4 -l auto -nt -otxt -of "+quote(output)+L" -m "+quote(model)+L" -f "+quote(wav);
    STARTUPINFOW si{sizeof si};PROCESS_INFORMATION pi{};
    if(!CreateProcessW(cli.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS,nullptr,dir.c_str(),&si,&pi))return nullptr;
    CloseHandle(pi.hThread);return pi.hProcess;
}
static wstring transcript(fs::path path){
    std::ifstream in(path,std::ios::binary);
    std::string raw((std::istreambuf_iterator<char>(in)),{});
    if(raw.empty()||raw.size()>1024*1024)return {};
    wstring out(raw.size(),0);out.resize(MultiByteToWideChar(CP_UTF8,0,raw.data(),int(raw.size()),out.data(),int(out.size())));
    for(auto& c:out)if(c==L'\n'||c==L'\r')c=L' ';
    auto i=out.find_first_not_of(L" \t\ufeff");
    return i==wstring::npos?L"":out.substr(i,out.find_last_not_of(L" \t")-i+1);
}
// PCM streams straight to disk. Only six 40 ms buffers and 48 peaks stay resident.
struct Voice {
    HWAVEIN mic=nullptr;
    WAVEHDR blocks[6]{};
    short samples[6][640]{};
    std::ofstream out;
    fs::path path;
    unsigned bytes=0,pos=0;
    bool playing=false,opened=false;
    float peaks[48]{};
    HANDLE job=nullptr;
    fs::path textBase;
    static constexpr int rate=16000;
    static void header(std::ostream& f,unsigned n){
        auto put=[&](unsigned v,int size){f.write((char*)&v,size);};
        f.seekp(0);f.write("RIFF",4);put(n+36,4);f.write("WAVEfmt ",8);put(16,4);
        put(1,2);put(1,2);put(rate,4);put(rate*2,4);put(2,2);put(16,2);f.write("data",4);put(n,4);
    }
    void resetPlay(){
        if(opened)mciSendStringW(L"close orynvoice",nullptr,0,nullptr);
        playing=opened=false;pos=0;
    }
    bool command(wstring cmd){return !mciSendStringW(cmd.c_str(),nullptr,0,nullptr);}
    bool play(){
        if(!opened){
            if(!command(L"open \""+path.wstring()+L"\" type waveaudio alias orynvoice"))return false;
            opened=true;command(L"set orynvoice time format milliseconds");
        }
        if(pos>=bytes/32)pos=0;
        playing=command(L"play orynvoice from "+std::to_wstring(pos));return playing;
    }
    void update(){
        wchar_t result[64]{};
        if(!mciSendStringW(L"status orynvoice position",result,64,nullptr))pos=_wtoi(result);
        if(mciSendStringW(L"status orynvoice mode",result,64,nullptr)||wcscmp(result,L"playing")){playing=false;pos=0;}
    }
    void load(const wstring& id){
        resetPlay();path=voicePath(id);bytes=0;std::fill_n(peaks,48,0.f);
        if(path.empty())return;
        std::ifstream f(path,std::ios::binary|std::ios::ate);
        if(!f||f.tellg()<=44)return;
        bytes=unsigned(f.tellg()-std::streamoff(44));
        for(int i=0;i<48;++i){
            unsigned offset=(bytes/96)*i*2;short data[256]{};
            f.clear();f.seekg(44+offset);f.read((char*)data,std::min<unsigned>(sizeof data,bytes-offset));
            for(short s:data)peaks[i]=std::max(peaks[i],fabsf(float(s))/32768);
        }
    }
    bool start(HWND h,const wstring& id){
        load(id);if(path.empty()||bytes)return false;
        std::error_code ec;fs::create_directories(path.parent_path(),ec);if(ec)return false;
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
        if(waveInOpen(&mic,WAVE_MAPPER,&fmt,(DWORD_PTR)h,0,CALLBACK_WINDOW))return false;
        out.open(path,std::ios::binary);header(out,0);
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
            out.write(b->lpData,b->dwBytesRecorded);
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
        header(out,bytes);out.close();
        if(!out||!bytes){DeleteFileW(path.c_str());bytes=0;return false;}
        return true;
    }
    void clearJob(){
        if(job){
            if(WaitForSingleObject(job,0)==WAIT_TIMEOUT){TerminateProcess(job,1);WaitForSingleObject(job,1000);}
            CloseHandle(job);job=nullptr;
            DeleteFileW((textBase.wstring()+L".txt").c_str());
        }
    }
    ~Voice(){clearJob();resetPlay();}
};
}

