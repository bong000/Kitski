// Included in Voice. Audio stays in small, individually authenticated DPAPI blocks.
// Index recordings by file offset.
static constexpr unsigned chunk=65536,limit=16000*2*7200+8192;
struct Meta {char tag[4]={'O','V','C','1'};unsigned size=0;float bars[48]{};};
std::vector<BYTE> pending;
std::vector<std::streamoff> offsets;
struct Block {
    DATA_BLOB blob{};
    ~Block(){if(blob.pbData){SecureZeroMemory(blob.pbData,blob.cbData);LocalFree(blob.pbData);}}
};
static DATA_BLOB domain(){
    static BYTE label[]="Oryn.Voice.v1";
    return {sizeof label,label};
}
static bool seal(std::ostream& stream,BYTE* buffer,unsigned count){
    DATA_BLOB src{count,buffer};Block b;
    auto salt=domain();
    if(!CryptProtectData(&src,L"Kitski voice",&salt,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&b.blob))return false;
    stream.write((char*)&b.blob.cbData,4);
    return bool(stream.write((char*)b.blob.pbData,b.blob.cbData));
}
bool append(const char* data,unsigned n){
    while(n){
        unsigned take=std::min(n,chunk-unsigned(pending.size()));
        pending.insert(pending.end(),data,data+take);data+=take;n-=take;
        if(pending.size()==chunk){
            bool ok=seal(out,pending.data(),chunk);
            SecureZeroMemory(pending.data(),chunk);pending.clear();
            if(!ok)return false;
        }
    }
    return true;
}
bool writeMeta(){
    bool ok=pending.empty()||seal(out,pending.data(),unsigned(pending.size()));
    if(!pending.empty())SecureZeroMemory(pending.data(),pending.size());
    pending.clear();Meta meta;meta.size=bytes;std::copy_n(peaks,48,meta.bars);
    out.seekp(0);out.write((char*)&meta,sizeof meta);out.close();
    return ok&&bool(out)&&bytes;
}
bool decode(std::ifstream& f,unsigned i,Block& b){
    if(i>=offsets.size())return false;
    f.clear();f.seekg(offsets[i]);DWORD n=0;
    if(!f.read((char*)&n,4)||!n||n>chunk+4096)return false;
    std::vector<BYTE> data(n);if(!f.read((char*)data.data(),n))return false;
    DATA_BLOB src{n,data.data()};
    auto salt=domain();
    return CryptUnprotectData(&src,nullptr,&salt,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&b.blob)
        &&b.blob.cbData==std::min(chunk,bytes-i*chunk);
}
bool index(){
    offsets.clear();std::ifstream f(path,std::ios::binary);Meta meta;
    if(!f.read((char*)&meta,sizeof meta)||memcmp(meta.tag,"OVC1",4)||!meta.size||meta.size>limit)return false;
    for(unsigned j=0;j<meta.size;j+=chunk){
        DWORD n=0;offsets.push_back(f.tellg());
        if(!f.read((char*)&n,4)||!n||n>chunk+4096)return false;
        f.seekg(n,std::ios::cur);
    }
    std::error_code ec;auto length=fs::file_size(path,ec);
    if(ec||f.tellg()!=std::streampos(length))return false;
    bytes=meta.size;
    for(int j=0;j<48;j++)peaks[j]=std::isfinite(meta.bars[j])?std::clamp(meta.bars[j],0.f,1.f):0;
    return true;
}
void load(const wstring& id){
    resetPlay();path=voicePath(id);bytes=0;offsets.clear();std::fill_n(peaks,48,0.f);
    if(path.empty())return;
    std::ifstream f(path,std::ios::binary);
    char header[44];if(!f.read(header,sizeof header))return;
    if(!memcmp(header,"OVC1",4)){index();return;}
    if(memcmp(header,"RIFF",4)||memcmp(header+8,"WAVEfmt ",8)||memcmp(header+36,"data",4))return;
    // Only migrate the PCM WAV written by older Oryn versions. Verify the replacement before committing.
    DWORD size=0;memcpy(&size,header+40,4);if(!size||size>limit)return;
    auto tmp=path;tmp+=L".protect";
    out.open(tmp,std::ios::binary);Meta m;out.write((char*)&m,sizeof m);
    std::vector<short> pcm(chunk/2);
    while(bytes<size&&out){
        auto n=std::min<unsigned>(chunk,size-bytes);
        if(!f.read((char*)pcm.data(),n)||!append((char*)pcm.data(),n))break;
        for(unsigned k=0;k<n/2;k+=16){
            auto j=(bytes+k*2)*48ULL/size;
            peaks[j]=std::max(peaks[j],fabsf(float(pcm[k]))/32768);
        }
        bytes+=n;
    }
    SecureZeroMemory(pcm.data(),chunk);f.close();
    bool ok=writeMeta()&&bytes==size;
    auto original=path;path=tmp;
    if(ok){
        ok=index();std::ifstream verify(tmp,std::ios::binary);
        for(unsigned i=0;ok&&i<offsets.size();++i){Block b;ok=decode(verify,i,b);}
    }
    path=original;
    if(!ok||!MoveFileExW(tmp.c_str(),original.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(tmp.c_str());bytes=0;offsets.clear();
    }
}
HWAVEOUT speaker=nullptr;
struct Playing {WAVEHDR hdr{};Block block;};
std::unique_ptr<Playing[]> queued;
std::ifstream reader;
unsigned next=0,originMs=0;
void resetPlay(){
    if(speaker){
        waveOutReset(speaker);
        for(int j=0;j<2;j++)if(queued[j].hdr.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(speaker,&queued[j].hdr,sizeof(WAVEHDR));
        waveOutClose(speaker);speaker=nullptr;
    }
    reader.close();queued.reset();playing=false;pos=0;
}
bool refill(){
    bool busy=false;
    for(int j=0;j<2;j++){
        auto& slot=queued[j];auto& hdr=slot.hdr;
        if(hdr.dwFlags&WHDR_INQUEUE){busy=true;continue;}
        if(hdr.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(speaker,&hdr,sizeof hdr);
        if(next>=bytes)continue;
        auto& raw=slot.block.blob;
        if(raw.pbData){SecureZeroMemory(raw.pbData,raw.cbData);LocalFree(raw.pbData);raw={};}
        if(!decode(reader,next/chunk,slot.block))return false;
        unsigned skip=next%chunk;
        hdr={};hdr.lpData=(char*)raw.pbData+skip;hdr.dwBufferLength=raw.cbData-skip;
        if(waveOutPrepareHeader(speaker,&hdr,sizeof hdr)||waveOutWrite(speaker,&hdr,sizeof hdr))return false;
        next+=hdr.dwBufferLength;busy=true;
    }
    return busy;
}
bool play(){
    unsigned from=pos;resetPlay();if(!bytes)return false;
    originMs=pos=from>=bytes/32?0:from;next=pos*32;
    reader.open(path,std::ios::binary);queued=std::make_unique<Playing[]>(2);
    WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
    if(!reader||waveOutOpen(&speaker,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)||!refill()){resetPlay();return false;}
    return playing=true;
}
void update(){
    MMTIME t{};t.wType=TIME_BYTES;
    if(!waveOutGetPosition(speaker,&t,sizeof t))pos=originMs+(t.wType==TIME_BYTES?t.u.cb/32:t.wType==TIME_SAMPLES?t.u.sample/16:t.u.ms);
    if(!refill())resetPlay();
}
// Whisper reads stdin and writes stdout. The temporary streams cannot be reopened
// by name, and the OS deletes them when the last process handle closes.
HANDLE transcriptFile=nullptr;
static HANDLE scratch(){
    GUID id{};wchar_t name[48];
    if(FAILED(CoCreateGuid(&id))||!StringFromGUID2(id,name,48))return nullptr;
    auto path=audioDir()/name;SECURITY_ATTRIBUTES sa{sizeof sa,nullptr,TRUE};
    HANDLE handle=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,0,&sa,CREATE_NEW,
        FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    return handle==INVALID_HANDLE_VALUE?nullptr:handle;
}
struct Work {
    fs::path source;
    unsigned size;
    std::vector<std::streamoff> index;
    HANDLE stop=CreateEventW(nullptr,TRUE,FALSE,nullptr),output=scratch();
    ~Work(){if(stop)CloseHandle(stop);if(output)CloseHandle(output);}
};
std::shared_ptr<Work> work;
static DWORD WINAPI runSpeech(void* arg){
    std::unique_ptr<std::shared_ptr<Work>> owner(static_cast<std::shared_ptr<Work>*>(arg));
    Work& task=**owner;
    try{
        Voice local;
        local.path=task.source;local.bytes=task.size;local.offsets.swap(task.index);
        return local.prepare(task);
    }catch(...){return 1;}
}
void transcribe(){
    resetPlay();
    if(job||!bytes||!fs::exists(speechDir()/L"whisper-cli.exe")||!fs::exists(speechDir()/L"base.bin"))return;
    work.reset(new Work{path,bytes,offsets});
    if(!work->stop||!work->output){work.reset();return;}
    auto arg=new std::shared_ptr<Work>(work);
    job=CreateThread(nullptr,0,runSpeech,arg,0,nullptr);
    if(!job){delete arg;work.reset();return;}
    SetThreadPriority(job,THREAD_PRIORITY_BELOW_NORMAL);
    transcriptFile=work->output;
}
DWORD prepare(Work& task){
    auto dir=speechDir(),cli=dir/L"whisper-cli.exe",model=dir/L"base.bin";
    HANDLE in=scratch();if(!in)return 1;
    struct Close {HANDLE h;~Close(){CloseHandle(h);}} close{in};
    std::ifstream f(path,std::ios::binary);
    std::ostringstream head;header(head,bytes);DWORD written=0;
    bool ok=WriteFile(in,head.str().data(),44,&written,nullptr)&&written==44;
    for(unsigned i=0;ok&&i<offsets.size();++i){
        if(WaitForSingleObject(task.stop,0)!=WAIT_TIMEOUT)return 1;
        Block b;ok=decode(f,i,b)&&WriteFile(in,b.blob.pbData,b.blob.cbData,&written,nullptr)&&written==b.blob.cbData;
    }
    auto attempt=[&](const fs::path& engine,bool gpu)->DWORD{
        if(SetFilePointer(in,0,nullptr,FILE_BEGIN)==INVALID_SET_FILE_POINTER||
           SetFilePointer(task.output,0,nullptr,FILE_BEGIN)==INVALID_SET_FILE_POINTER||!SetEndOfFile(task.output))return 1;
        auto cmd=Child::quote(engine.wstring())+(gpu?L"":L" -ng")+L" -t 4 -l auto -nt -np -of oryn -m "+Child::quote(model.wstring())+L" -f -";
        PROCESS_INFORMATION pi{};
        if(!ok||WaitForSingleObject(task.stop,0)!=WAIT_TIMEOUT||
           !Child::start(engine.c_str(),cmd,dir.c_str(),pi,in,task.output,BELOW_NORMAL_PRIORITY_CLASS))return 1;
        CloseHandle(pi.hThread);
        HANDLE waits[]={pi.hProcess,task.stop};
        DWORD status=1;
        if(WaitForMultipleObjects(2,waits,FALSE,INFINITE)==WAIT_OBJECT_0)GetExitCodeProcess(pi.hProcess,&status);
        else {TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,1000);}
        CloseHandle(pi.hProcess);return status;
    };
    if(Acceleration::speech(dir.parent_path(),bytes)){
        if(!attempt(dir.parent_path()/L"accel/whisper-vulkan.exe",true)&&GetFileSize(task.output,nullptr)>0)return 0;
        if(WaitForSingleObject(task.stop,0)!=WAIT_TIMEOUT)return 1;
    }
    return attempt(cli,false);
}
wstring transcript(){
    if(!transcriptFile)return {};
    DWORD n=GetFileSize(transcriptFile,nullptr);if(!n||n>1024*1024)return {};
    std::string raw(n,0);SetFilePointer(transcriptFile,0,nullptr,FILE_BEGIN);
    if(!ReadFile(transcriptFile,raw.data(),n,&n,nullptr))return {};
    wstring text(n,0);text.resize(MultiByteToWideChar(CP_UTF8,0,raw.data(),n,text.data(),n));
    SecureZeroMemory(raw.data(),raw.size());
    for(auto& c:text)if(c==L'\n'||c==L'\r')c=L' ';
    auto i=text.find_first_not_of(L" \t\ufeff");
    return i==wstring::npos?L"":text.substr(i,text.find_last_not_of(L" \t")-i+1);
}
