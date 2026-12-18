#define ORYN_NOTES_TEST
#define WinMain TrayEntry
#include "Orbit.cpp"
#undef WinMain
#include <iostream>
int main(){
    using namespace Notes;
    GUID g{};CoCreateGuid(&g);wchar_t id[40];StringFromGUID2(g,id,40);
    auto wav=voicePath(id);
    fs::copy_file(L"checks/fixture.wav",wav);
    struct Cleanup{fs::path p;~Cleanup(){DeleteFileW(p.c_str());}} cleanup{wav};
    Voice v;v.load(id);
    if(v.bytes<32000)return 1;
    std::ifstream source(L"checks/fixture.wav",std::ios::binary),stored(wav,std::ios::binary);
    char tag[4];stored.read(tag,4);if(memcmp(tag,"OVC1",4))return 2;
    source.seekg(44);
    for(unsigned i=0;i<v.offsets.size();++i){
        Voice::Block b;if(!v.decode(stored,i,b))return 3;
        std::vector<BYTE> ref(b.blob.cbData);
        if(!source.read((char*)ref.data(),ref.size())||memcmp(ref.data(),b.blob.pbData,ref.size()))return 4;
    }
    std::cout<<"Encrypted chunks: "<<v.offsets.size()<<", PCM verified"<<std::endl;
    v.load(id);
    if(fs::exists(speechDir()/L"base.bin")){
        v.transcribe();if(!v.job)return 8;
        auto cancelled=v.work;v.clearJob();
        if(v.job||WaitForSingleObject(cancelled->stop,0)!=WAIT_OBJECT_0)return 9;
        cancelled.reset();
        v.transcribe();if(!v.job)return 5;
        if(WaitForSingleObject(v.job,60000)!=WAIT_OBJECT_0)return 6;
        auto text=v.transcript();v.clearJob();
        std::wcout<<text<<std::endl;
        if(text.find(L"camera")==wstring::npos)return 7;
    }
    return 0;
}
