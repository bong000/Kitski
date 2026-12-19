#define NOMINMAX
#define _stdcall __stdcall
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <cmath>
#include <algorithm>
#include <vector>
#include <map>
#include <string>
#include "OCRData.hpp"
#include <onnxruntime_c_api.h>
using namespace std;
using Path=filesystem::path;
static const OrtApi* api;
static OrtEnv* env;
static OrtMemoryInfo* memory;
static OrtSessionOptions* opts;
static OrtAllocator* alloc;
static Path base;
static void check(OrtStatus* status){
    if(status){fprintf(stderr,"%s\n",api->GetErrorMessage(status));api->ReleaseStatus(status);throw 2;}
}
struct Box{int x,y,w,h;};
struct Model{
    OrtSession* session=nullptr;
    char *input=nullptr,*output=nullptr;
    vector<wstring> dict;
    Model(wstring name,wstring lang=L""){
        check(api->CreateSession(env,(base/(name+L".onnx")).c_str(),opts,&session));
        check(api->SessionGetInputName(session,0,alloc,&input));
        check(api->SessionGetOutputName(session,0,alloc,&output));
        if(!lang.empty()){
            dict.emplace_back();
            ifstream f(base/(lang+L".txt"));
            for(string s;getline(f,s);){
                wchar_t buf[32];int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),buf,32);
                dict.emplace_back(buf,n);
            }
            dict.emplace_back(L" ");
        }
    }
    ~Model(){alloc->Free(alloc,input);alloc->Free(alloc,output);api->ReleaseSession(session);}
    vector<float> run(OCRData& d,Box b,int width,int height,int pad=0){
        int stride=width+pad,area=stride*height;
        vector<float> pixels(area*3);
        static const float mean[]={.485f,.456f,.406f},sd[]={.229f,.224f,.225f};
        for(int y=0;y<height;y++){
            float yy=clamp((y+.5f)*b.h/height-.5f,0.f,float(b.h-1));
            int v=int(yy);float fy=yy-v;
            auto row=d.pixels()+4*((b.y+v)*d.width+b.x);
            auto next=v+1<b.h?row+d.width*4:row;
            for(int x=0;x<width;x++){
                float xx=clamp((x+.5f)*b.w/width-.5f,0.f,float(b.w-1));
                int u=int(xx);float fx=xx-u;
                for(int c=0;c<3;c++){
                    int i=4*u+c,j=u+1<b.w?i+4:i;
                    float val=((row[i]*(1-fx)+row[j]*fx)*(1-fy)+(next[i]*(1-fx)+next[j]*fx)*fy)/255.f;
                    pixels[c*area+y*stride+x]=dict.empty()?(val-mean[c])/sd[c]:val*2-1;
                }
            }
        }
        int64_t shape[]={1,3,height,stride};OrtValue *in=nullptr,*out=nullptr;
        check(api->CreateTensorWithDataAsOrtValue(memory,pixels.data(),pixels.size()*4,shape,4,ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT,&in));
        const OrtValue* feed=in;
        check(api->Run(session,nullptr,&input,&feed,1,&output,1,&out));
        api->ReleaseValue(in);
        OrtTensorTypeAndShapeInfo* info=nullptr;size_t n=0;float* raw=nullptr;
        check(api->GetTensorTypeAndShape(out,&info));check(api->GetTensorShapeElementCount(info,&n));
        check(api->GetTensorMutableData(out,(void**)&raw));
        vector<float> result(raw,raw+n);api->ReleaseTensorTypeAndShapeInfo(info);api->ReleaseValue(out);
        return result;
    }
    pair<float,wstring> recognize(OCRData& d,Box b){
        int w=clamp(int(ceil(48.*b.w/b.h)),12,2048);
        auto a=run(d,b,w,48,max(320,(w+7)/8*8)-w);
        size_t k=dict.size(),prev=0;
        if(k<10||a.size()%k)throw 3;
        wstring text;float sum=0;int n=0;
        for(size_t i=0;i<a.size();i+=k){
            auto start=a.begin()+i;size_t id=max_element(start,start+k)-start;
            if(id&&id!=prev){text+=dict[id];sum+=start[id];n++;}
            prev=id;
        }
        return {n?sum/n:0,text};
    }
};
static vector<Box> detect(OCRData& d){
    double scale=min(2.,1280./max(d.width,d.height));
    int w=max(32,int(round(d.width*scale/32))*32),h=max(32,int(round(d.height*scale/32))*32);
    auto a=Model(L"pp-ocrv5_mobile_det").run(d,{0,0,d.width,d.height},w,h);
    if(a.size()!=size_t(w*h))throw 4;
    vector<Box> boxes;vector<int> queue;
    for(int i=0;i<w*h&&boxes.size()<512;i++){
        if(a[i]<.3f)continue;
        int x=i%w,y=i/w,r=x,t=y;
        queue.clear();queue.push_back(i);float score=a[i];a[i]=0;
        for(size_t j=0;j<queue.size();j++){
            int px=queue[j]%w,py=queue[j]/w;
            x=min(x,px);y=min(y,py);r=max(r,px);t=max(t,py);
            for(int v=max(0,py-1);v<=min(h-1,py+1);v++)for(int u=max(0,px-1);u<=min(w-1,px+1);u++){
                int k=v*w+u;if(a[k]>=.3f){score+=a[k];a[k]=0;queue.push_back(k);}
            }
        }
        if(queue.size()<12||score/queue.size()<.55||r-x<3||t-y<2)continue;
        int delta=max(2,int(.72*(r-x)*(t-y)/(r-x+t-y)));
        int left=max(0,x-delta)*d.width/w,top=max(0,y-delta)*d.height/h;
        boxes.push_back({left,top,min(w,r+delta+1)*d.width/w-left,min(h,t+delta+1)*d.height/h-top});
    }
    sort(boxes.begin(),boxes.end(),[](Box a,Box b){return a.y+a.h/2<b.y+b.h/2;});
    for(size_t i=0,j;i<boxes.size();i=j){
        auto first=boxes[i];j=i+1;
        while(j<boxes.size()&&boxes[j].y+boxes[j].h/2-first.y-first.h/2<first.h*.45)j++;
        sort(boxes.begin()+i,boxes.begin()+j,[](Box a,Box b){return a.x<b.x;});
    }
    return boxes;
}
static void process(OCRData& d){
    auto boxes=detect(d);
    if(boxes.empty()&&d.width>d.height*2)boxes.push_back({0,0,d.width,d.height});
    if(boxes.empty())return;
    Model en(L"en_pp-ocrv5_mobile_rec",L"en");
    unique_ptr<Model> ar;
    map<wstring,unique_ptr<Model>> extra;
    for(auto b:boxes){
        if(b.w<2||b.h<2)continue;
        auto [score,text]=en.recognize(d,b);
        if(score<.93f&&filesystem::exists(base/L"arabic_pp-ocrv5_mobile_rec.onnx")){
            if(!ar)ar=make_unique<Model>(L"arabic_pp-ocrv5_mobile_rec",L"arabic");
            auto other=ar->recognize(d,b);
            if(other.first>score&&any_of(other.second.begin(),other.second.end(),[](wchar_t c){return c>=0x600&&c<=0x6ff;})){
                score=other.first;text=other.second;
                // The Arabic recognizer emits visual order. Keep LTR runs intact.
                reverse(text.begin(),text.end());
                auto ltr=[](wchar_t c){
                    return (c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||
                           (c>=0x660&&c<=0x669)||(c>=0x6f0&&c<=0x6f9);
                };
                for(size_t i=0,j;i<text.size();i=j){
                    j=i+1;if(!ltr(text[i]))continue;
                    while(j<text.size()&&ltr(text[j]))j++;
                    reverse(text.begin()+i,text.begin()+j);
                }
            }
        }
        if(score<.92f)for(wstring lang:{L"latin",L"cyrillic",L"el",L"korean",L"devanagari"}){
            auto stem=lang+L"_pp-ocrv5_mobile_rec";
            if(!filesystem::exists(base/(stem+L".onnx")))continue;
            try{
                auto& model=extra[lang];if(!model)model=make_unique<Model>(stem,lang);
                auto other=model->recognize(d,b);
                if(other.first>score+.02f&&!other.second.empty()){score=other.first;text=other.second;}
            }catch(...){}
        }
        if(score<.5f||text.empty()||text.size()>=512)continue;
        auto& line=d.lines[d.count++];line={b.x,b.y,b.w,b.h};wcscpy(line.text,text.c_str());
    }
}
// U2-Net-P expects RGB input.
static void segment(OCRData& d){
    if(d.width!=320||d.height!=320)throw 6;
    auto px=d.pixels();
    for(int i=0;i<320*320;i++)swap(px[i*4],px[i*4+2]);
    Model model(L"u2netp");
    auto mask=model.run(d,{0,0,320,320},320,320);
    if(mask.size()!=320*320)throw 7;
    auto range=minmax_element(mask.begin(),mask.end());
    float lo=*range.first,span=*range.second-lo;
    if(!(span>.025f))throw 8;
    for(int i=0;i<320*320;i++)px[i]=uint8_t(255*clamp((mask[i]-lo)/span,0.f,1.f)+.5f);
    d.count=-2;
}
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 1;
    try{
        auto d=(OCRData*)MapViewOfFile((HANDLE)(uintptr_t)wcstoull(argv[1],nullptr,10),FILE_MAP_WRITE,0,0,0);
        if(!d||d->width<1||d->height<1||max(d->width,d->height)>3200)return 1;
        MEMORY_BASIC_INFORMATION region{};
        if(!VirtualQuery(d,&region,sizeof region)||region.RegionSize<sizeof(*d)+4*d->width*d->height)return 1;
        wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);base=Path(path).parent_path()/L"ocr";
        auto lib=LoadLibraryExW((base/L"onnxruntime.dll").c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto get=(decltype(&OrtGetApiBase))GetProcAddress(lib,"OrtGetApiBase");if(!lib||!get)return 1;
        api=get()->GetApi(ORT_API_VERSION);if(!api)return 1;
        check(api->CreateEnv(ORT_LOGGING_LEVEL_ERROR,"Oryn",&env));check(api->DisableTelemetryEvents(env));
        check(api->CreateSessionOptions(&opts));check(api->SetIntraOpNumThreads(opts,3));
        // Cutout runs one inference per process. Release intermediate buffers
        // instead of keeping an arena for subsequent frames.
        if(d->count==-1){
            check(api->DisableCpuMemArena(opts));
            check(api->DisableMemPattern(opts));
        }
        check(api->SetSessionGraphOptimizationLevel(opts,ORT_ENABLE_EXTENDED));
        check(api->CreateCpuMemoryInfo(OrtArenaAllocator,OrtMemTypeDefault,&memory));check(api->GetAllocatorWithDefaultOptions(&alloc));
        if(d->count==-1)segment(*d);else{d->count=0;process(*d);}
        api->ReleaseMemoryInfo(memory);api->ReleaseSessionOptions(opts);api->ReleaseEnv(env);
        return 0;
    }catch(int e){return e;}catch(...){return 5;}
}
