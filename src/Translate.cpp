#define NOMINMAX
#define _stdcall __stdcall
#include <windows.h>
#include <psapi.h>
#include <io.h>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <memory>
#include <unordered_map>
#include <onnxruntime_c_api.h>
#include "../vendor/json.hpp"
using namespace std;
using Path=filesystem::path;
using IDs=vector<int64_t>;
static const OrtApi* api;
static OrtEnv* env;
static OrtMemoryInfo* memory;
static OrtSessionOptions* opts;
static OrtAllocator* alloc;
static void check(OrtStatus* s){
    if(s){string error=api->GetErrorMessage(s);api->ReleaseStatus(s);throw runtime_error(error);}
}
using Value=shared_ptr<OrtValue>;
static Value tensor(void* data,size_t bytes,IDs shape,ONNXTensorElementDataType type=ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64){
    OrtValue* v=nullptr;
    check(api->CreateTensorWithDataAsOrtValue(memory,data,bytes,shape.data(),shape.size(),type,&v));
    return Value(v,api->ReleaseValue);
}
static Value integers(IDs& data){return tensor(data.data(),data.size()*8,{1,int64_t(data.size())});}
using Feed=unordered_map<string,Value>;
struct Net{
    OrtSession* session=nullptr;
    vector<char*> in,out;
    Net(Path path){
        check(api->CreateSession(env,path.c_str(),opts,&session));
        size_t n=0;check(api->SessionGetInputCount(session,&n));in.resize(n);
        for(size_t i=0;i<n;i++)check(api->SessionGetInputName(session,i,alloc,&in[i]));
        check(api->SessionGetOutputCount(session,&n));out.resize(n);
        for(size_t i=0;i<n;i++)check(api->SessionGetOutputName(session,i,alloc,&out[i]));
    }
    ~Net(){for(auto p:in)alloc->Free(alloc,p);for(auto p:out)alloc->Free(alloc,p);api->ReleaseSession(session);}
    Feed run(const Feed& feed){
        vector<const OrtValue*> input;vector<OrtValue*> output(out.size());
        for(auto key:in){
            if(!feed.count(key))throw runtime_error(string("Missing input: ")+key);
            input.push_back(feed.at(key).get());
        }
        check(api->Run(session,nullptr,in.data(),input.data(),in.size(),out.data(),out.size(),output.data()));
        Feed result;for(size_t i=0;i<out.size();i++)result[out[i]]=Value(output[i],api->ReleaseValue);
        return result;
    }
};
struct Vocabulary{
    vector<string> pieces;
    vector<float> score;
    unordered_map<string,int> index;
    size_t longest=0;
    Vocabulary(Path path){
        ifstream file(path);auto json=nlohmann::json::parse(file);
        for(auto& row:json.at("model").at("vocab")){
            string piece=row[0];float weight=row[1];
            if(weight>-99&&weight<0){index[piece]=int(pieces.size());longest=max(longest,piece.size());}
            pieces.push_back(piece);score.push_back(weight);
        }
        if(pieces.size()<100||pieces.back()!="<pad>")throw runtime_error("Bad vocabulary");
    }
    IDs encode(string text,bool arabicTarget){
        istringstream words(text);IDs result;
        if(arabicTarget&&pieces[4]==">>ara<<")result.push_back(4);
        for(string word;words>>word;){
            string s="\xe2\x96\x81"+word;
            if(s.size()>4096)throw runtime_error("Text too long");
            vector<float> best(s.size()+1,-1e9f);
            vector<int> prev(s.size()+1),token(s.size()+1);
            best[0]=0;
            for(size_t i=0;i<s.size();i++){
                if(best[i]<-1e8)continue;
                for(size_t j=i+1;j<=min(s.size(),i+longest);j++){
                    auto it=index.find(s.substr(i,j-i));
                    if(it!=index.end()&&best[i]+score[it->second]>best[j]){
                        best[j]=best[i]+score[it->second];prev[j]=int(i);token[j]=it->second;
                    }
                }
                size_t j=i+1;while(j<s.size()&&(s[j]&192)==128)j++;
                if(best[j]<best[i]-35){best[j]=best[i]-35;prev[j]=int(i);token[j]=1;}
            }
            IDs ids;for(int j=int(s.size());j>0;j=prev[j])ids.push_back(token[j]);
            result.insert(result.end(),ids.rbegin(),ids.rend());
        }
        result.push_back(0);return result;
    }
};
struct Translator{
    Vocabulary vocab;Net encoder,decoder;bool toArabic;
    Translator(Path p,bool ar):vocab(p/L"tokenizer.json"),encoder(p/L"encoder_model_quantized.onnx"),decoder(p/L"decoder_model_merged_quantized.onnx"),toArabic(ar){}
    string translate(string s){
        auto ids=vocab.encode(s,toArabic);
        if(ids.size()>256)throw runtime_error("Use a shorter passage.");
        IDs mask(ids.size(),1),next={int64_t(vocab.pieces.size()-1)};
        auto states=encoder.run({{"input_ids",integers(ids)},{"attention_mask",integers(mask)}});
        bool cache=false;float dummy=0;
        Feed feed={{"encoder_hidden_states",states.at("last_hidden_state")},{"encoder_attention_mask",integers(mask)},
                   {"input_ids",integers(next)},{"use_cache_branch",tensor(&cache,1,{1},ONNX_TENSOR_ELEMENT_DATA_TYPE_BOOL)}};
        auto empty=tensor(&dummy,0,{1,8,0,64},ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT);
        for(string name:decoder.in)if(name.rfind("past_key_values.",0)==0)feed[name]=empty;
        string result;
        for(size_t step=0;step<min<size_t>(384,ids.size()*3+18);step++){
            auto output=decoder.run(feed);
            float* scores=nullptr;check(api->GetTensorMutableData(output.at("logits").get(),(void**)&scores));
            OrtTensorTypeAndShapeInfo* shape=nullptr;size_t n=0;
            check(api->GetTensorTypeAndShape(output.at("logits").get(),&shape));check(api->GetTensorShapeElementCount(shape,&n));api->ReleaseTensorTypeAndShapeInfo(shape);
            if(n!=vocab.pieces.size())throw runtime_error("Vocabulary mismatch");
            int id=int(max_element(scores,scores+n-1)-scores);
            if(!id)break;
            result+=vocab.pieces[id];next[0]=id;
            for(auto& [key,value]:output)if(key.rfind("present.",0)==0&&(!cache||key.find(".decoder.")!=string::npos))
                feed["past_key_values."+key.substr(8)]=value;
            cache=true;
        }
        for(size_t i=0;(i=result.find("\xe2\x96\x81",i))!=string::npos;)result.replace(i,3," ");
        if(!result.empty()&&result.front()==' ')result.erase(0,1);
        return result;
    }
};
int wmain(int argc,wchar_t** argv){
    if(argc<2)return 1;
    bool bench=argc==3&&wstring(argv[2])==L"--bench";
    auto start=GetTickCount64();
    try{
        SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
        _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
        wstring pair=argv[1];if(pair!=L"ar-en"&&pair!=L"en-ar"&&pair!=L"es-en"&&pair!=L"en-es"&&pair!=L"fr-en"&&pair!=L"en-fr"&&pair!=L"de-en"&&pair!=L"en-de")return 1;
        wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);auto home=Path(path).parent_path();
        auto lib=LoadLibraryExW((home/L"ocr"/L"onnxruntime.dll").c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!lib)return 2;
        auto get=(decltype(&OrtGetApiBase))GetProcAddress(lib,"OrtGetApiBase");if(!get)return 2;
        api=get()->GetApi(ORT_API_VERSION);if(!api)return 2;
        check(api->CreateEnv(ORT_LOGGING_LEVEL_ERROR,"Oryn",&env));check(api->DisableTelemetryEvents(env));
        check(api->CreateSessionOptions(&opts));check(api->SetIntraOpNumThreads(opts,3));
        check(api->SetSessionGraphOptimizationLevel(opts,ORT_ENABLE_EXTENDED));
        
        check(api->CreateCpuMemoryInfo(OrtArenaAllocator,OrtMemTypeDefault,&memory));check(api->GetAllocatorWithDefaultOptions(&alloc));
        {
            Translator t(home/pair,pair==L"en-ar");
            if(bench)cerr<<"load "<<GetTickCount64()-start<<" ms\n";
            for(string s;getline(cin,s);){
                if(!s.empty()&&s.back()=='\r')s.pop_back();
                auto mark=GetTickCount64();
                string translated;
                for(size_t begin=0;begin<s.size();){
                    size_t end=begin;
                    while(end<s.size()){
                        char ch=s[end++];
                        if((ch=='.'||ch=='!'||ch=='?')&&end<s.size()&&s[end]==' ')break;
                    }
                    if(!translated.empty())translated+=' ';
                    translated+=t.translate(s.substr(begin,end-begin));
                    begin=s.find_first_not_of(' ',end);
                }
                cout<<translated<<'\n'<<flush;
                if(bench){PROCESS_MEMORY_COUNTERS pm{};GetProcessMemoryInfo(GetCurrentProcess(),&pm,sizeof pm);cerr<<GetTickCount64()-mark<<" ms, peak "<<pm.PeakWorkingSetSize/1024<<" KiB\n";}
            }
        }
        api->ReleaseMemoryInfo(memory);api->ReleaseSessionOptions(opts);api->ReleaseEnv(env);return 0;
    }catch(exception& e){if(bench)cerr<<e.what()<<endl;return 3;}
}

