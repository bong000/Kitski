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
struct Box{
    int x,y,w,h;
    float slope=0,band=0;
};
#include "OCRLayout.hpp"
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
        // Rectify only the sampled strip. Keep the source pixels and hit boxes
        // in original coordinates for capture and translation overlays.
        bool tilt=b.band>0;
        float heightIn=tilt?b.band:b.h;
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
                if(tilt){
                    float sy=(b.h-heightIn)*.5f+(y+.5f)*heightIn/height-.5f
                             +b.slope*(xx-(b.w-1)*.5f);
                    sy=clamp(sy,0.f,float(b.h-1));v=int(sy);fy=sy-v;
                    row=d.pixels()+4*((b.y+v)*d.width+b.x);
                    next=v+1<b.h?row+d.width*4:row;
                }
                for(int c=0;c<3;c++){
                    int i=4*u+c,j=u+1<b.w?i+4:i;
                    float val=((row[i]*(1-fx)+row[j]*fx)*(1-fy)+(next[i]*(1-fx)+next[j]*fx)*fy)/255.f;
                    pixels[c*area+y*stride+x]=dict.empty()?(val-mean[c])/sd[c]:val*2-1;
                }
            }
        }
        return infer(pixels,3,height,stride);
    }
    vector<float> infer(vector<float>& pixels,int channels,int height,int stride,vector<float>* marks=nullptr){
        int64_t shape[]={1,channels,height,stride};OrtValue *in=nullptr,*out=nullptr;
        check(api->CreateTensorWithDataAsOrtValue(memory,pixels.data(),pixels.size()*4,shape,4,ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT,&in));
        OrtValue* second=nullptr;
        if(marks){
            shape[1]=4;
            check(api->CreateTensorWithDataAsOrtValue(memory,marks->data(),marks->size()*4,shape,4,ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT,&second));
        }
        const OrtValue* feed[]={in,second};const char* names[]={input,"marks"};
        check(api->Run(session,nullptr,names,feed,marks?2:1,&output,1,&out));
        if(second)api->ReleaseValue(second);
        api->ReleaseValue(in);
        OrtTensorTypeAndShapeInfo* info=nullptr;size_t n=0;float* raw=nullptr;
        check(api->GetTensorTypeAndShape(out,&info));check(api->GetTensorShapeElementCount(info,&n));
        check(api->GetTensorMutableData(out,(void**)&raw));
        vector<float> result(raw,raw+n);api->ReleaseTensorTypeAndShapeInfo(info);api->ReleaseValue(out);
        return result;
    }
    pair<float,wstring> recognize(OCRData& d,Box b){
        int w=clamp(int(ceil(48.*b.w/(b.band>0?b.band:b.h))),12,2048);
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
#include "OCRScripts.hpp"
struct Models {
    Model detector{L"pp-ocrv5_mobile_det"};
    unique_ptr<Model> english,ar;
    map<wstring,unique_ptr<Model>> extra;
};
static vector<Box> detect(OCRData& d,Model& detector){
    double scale=min(2.,1280./max(d.width,d.height));
    int w=max(32,int(round(d.width*scale/32))*32),h=max(32,int(round(d.height*scale/32))*32);
    auto a=detector.run(d,{0,0,d.width,d.height},w,h);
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
        float slope=0,band=0;
        if(r-x>4*(t-y)&&r-x>=70){
            // Fit a baseline through the text probability component before
            // padding. Bounding height alone includes skew across the row.
            double sx=0,sy=0,xx=0,xy=0;
            for(int p:queue){
                double u=p%w-x,v=p/w-y;sx+=u;sy+=v;xx+=u*u;xy+=u*v;
            }
            double m=(xy-sx*sy/queue.size())/max(1.,xx-sx*sx/queue.size());
            if(abs(m)<.21){
                slope=float(m*d.height*w/(double(d.width)*h));
                double low=1e6,high=-1e6;
                for(int p:queue){
                    double dy=p/w-y-m*(p%w-x);low=min(low,dy);high=max(high,dy);
                }
                band=float((high-low+1)*2.30*d.height/h);
            }
        }
        int delta=max(2,int(.72*(r-x)*(t-y)/(r-x+t-y)));
        int left=max(0,x-delta)*d.width/w,top=max(0,y-delta)*d.height/h;
        boxes.push_back({left,top,min(w,r+delta+1)*d.width/w-left,min(h,t+delta+1)*d.height/h-top,slope,band});
    }
    deskew(boxes);
    sort(boxes.begin(),boxes.end(),[](Box a,Box b){return a.y+a.h/2<b.y+b.h/2;});
    for(size_t i=0,j;i<boxes.size();i=j){
        auto first=boxes[i];j=i+1;
        while(j<boxes.size()&&boxes[j].y+boxes[j].h/2-first.y-first.h/2<first.h*.45)j++;
        sort(boxes.begin()+i,boxes.begin()+j,[](Box a,Box b){return a.x<b.x;});
    }
    return boxes;
}
static void process(OCRData& d,Models& models){
    auto boxes=detect(d,models.detector);
    if(boxes.empty()&&d.width>d.height*2)boxes.push_back({0,0,d.width,d.height});
    if(boxes.empty())return;
    if(!models.english)models.english=make_unique<Model>(L"en_pp-ocrv5_mobile_rec",L"en");
    auto& en=*models.english;
    auto& ar=models.ar;
    auto& extra=models.extra;
    int budget=64;
    for(auto& b:boxes){
        if(b.w<2||b.h<2)continue;
        auto [score,text]=en.recognize(d,b);
        if(iconColumn(b,boxes)&&!(score>.95f&&any_of(text.begin(),text.end(),latinDigit)))continue;
        if(b.w<1.55*b.h&&score<.86f&&besideLabel(b,boxes))continue;
        if(score<.93f&&filesystem::exists(base/L"arabic_pp-ocrv5_mobile_rec.onnx")){
            if(!ar)ar=make_unique<Model>(L"arabic_pp-ocrv5_mobile_rec",L"arabic");
            auto other=ar->recognize(d,b);
            // The dot-shaped Arabic zero can disappear at line scale.
            // Accept only a stronger second reading with the same other characters.
            if(!b.band&&budget&&other.first<.96f&&b.h>=16&&
               any_of(other.second.begin(),other.second.end(),[](wchar_t c){return c>=0x661&&c<=0x669;})){
                --budget;
                int pad=max(2,b.h/7);Box full=b;full.y=max(0,b.y-pad);
                full.h=min(int(d.height),b.y+b.h+pad)-full.y;
                auto retry=ar->recognize(d,full);
                if(retry.first>other.first&&retry.second.size()==other.second.size()+1){
                    auto shorter=retry.second;
                    auto pos=shorter.find_first_of(L"\u0660");
                    if(pos!=wstring::npos&&shorter.erase(pos,1)==other.second)other=move(retry);
                }
            }
            if(any_of(other.second.begin(),other.second.end(),arabic)){
                bool mixed=other.first>.70f&&other.first+.1f>=score&&
                    (any_of(text.begin(),text.end(),latinDigit)||any_of(other.second.begin(),other.second.end(),latinDigit));
                auto joined=mixed?mixedLine(d,b,en,*ar,budget):wstring();
                if(!joined.empty()){text=move(joined);score=max(score,other.first);}
                else if(other.first>score){text=logicalRTL(other.second);score=other.first;}
            }
        }
        // Retry tiny lines with a little more vertical context. Only accept
        // spacing changes, never replace letters or digits on this pass.
        if(b.h<=18&&b.w>12*b.h&&!b.band&&budget&&text.find(L' ')!=wstring::npos){
            --budget;
            Box more=b;more.y=max(0,b.y-3);more.h=min(int(d.height)-more.y,b.y+b.h+3-more.y);
            auto alt=en.recognize(d,more);
            auto compact=[](wstring s){s.erase(remove(s.begin(),s.end(),L' '),s.end());return s;};
            if(alt.first>=max(.94f,score-.02f)&&alt.second.size()>text.size()&&compact(alt.second)==compact(text))text=move(alt.second);
        }
        mathSymbols(d,b,en,text,budget);
        if(score<.92f)for(wstring lang:{L"latin",L"cyrillic",L"el",L"korean",L"devanagari"}){
            auto stem=lang+L"_pp-ocrv5_mobile_rec";
            if(!filesystem::exists(base/(stem+L".onnx")))continue;
            try{
                auto& model=extra[lang];if(!model)model=make_unique<Model>(stem,lang);
                auto other=model->recognize(d,b);
                if(other.first>score+.02f&&!other.second.empty()){score=other.first;text=other.second;}
            }catch(...){}
        }
        if(b.w<1.4*b.h&&b.w>.75*b.h&&score<.98f&&b.h>60&&boxes.size()>3&&
           count_if(boxes.begin(),boxes.end(),[&](Box v){return v.w>2*v.h&&v.h*2<b.h;})>=3)continue;
        if(score<.5f||text.empty()||text.size()>=512)continue;
        // A detector can split a single RTL line at a word space. The boxes
        // are sorted visually, so prepend the right-hand word in logical order.
        if(d.count&&arabic(text.front())){
            auto& prev=d.lines[d.count-1];
            int gap=b.x-prev.x-prev.w;
            if(arabic(prev.text[0])&&abs(2*(b.y-prev.y)+b.h-prev.h)<min(b.h,prev.h)/2&&
               gap>=-min(b.h,prev.h)/2&&gap<=min(b.h,prev.h)/2&&
               text.size()+1+wcslen(prev.text)<512){
                int bottom=max(prev.y+prev.h,b.y+b.h);
                prev.y=min(prev.y,b.y);prev.h=bottom-prev.y;
                prev.w=max(prev.w,b.x+b.w-prev.x);
                text+=L' ';text+=prev.text;
                wcscpy(prev.text,text.c_str());
                continue;
            }
        }
        auto& line=d.lines[d.count++];line={b.x,b.y,b.w,b.h};wcscpy(line.text,text.c_str());
    }
}
#include "CutoutModel.hpp"
int wmain(int argc,wchar_t** argv){
    bool gpu=argc==5&&!wcscmp(argv[4],L"--gpu");
    if(argc!=2&&argc!=4&&!gpu)return 1;
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    try{
        auto handle=[&](int i){return (HANDLE)(uintptr_t)wcstoull(argv[i],nullptr,10);};
        HANDLE section=handle(1);
        auto channel=argc>=4?(HANDLE*)MapViewOfFile(section,FILE_MAP_READ,0,0,sizeof(HANDLE)):nullptr;
        if(argc>=4&&!channel)return 1;
        wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);base=Path(path).parent_path()/L"ocr";
        if(gpu&&!LoadLibraryExW(L"DirectML.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32))return 2;
        auto lib=LoadLibraryExW((base/L"onnxruntime.dll").c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto get=(decltype(&OrtGetApiBase))GetProcAddress(lib,"OrtGetApiBase");if(!lib||!get)return 1;
        api=get()->GetApi(ORT_API_VERSION);if(!api)return 1;
        check(api->CreateEnv(ORT_LOGGING_LEVEL_ERROR,"Oryn",&env));check(api->DisableTelemetryEvents(env));
        check(api->CreateSessionOptions(&opts));
        // Reuse scratch buffers only when the short-lived CPU worker has headroom.
        DWORD_PTR affinity=0,system=0;
        unsigned available=0;
        if(GetProcessAffinityMask(GetCurrentProcess(),&affinity,&system))
            for(;affinity;affinity&=affinity-1)++available;
        MEMORYSTATUSEX ram{};ram.dwLength=sizeof ram;
        SYSTEM_POWER_STATUS power{};
        bool fast=!gpu&&available>=8&&GlobalMemoryStatusEx(&ram)&&ram.ullAvailPhys>=1280ull*1024*1024
                  &&GetSystemPowerStatus(&power)&&power.ACLineStatus==1;
        check(api->SetIntraOpNumThreads(opts,fast?5:available&&available<3?int(available):3));
        if(!fast)check(api->DisableCpuMemArena(opts));
        check(api->DisableMemPattern(opts));
        if(gpu){
            using EnableDml=OrtStatus*(ORT_API_CALL*)(OrtSessionOptions*,int);
            auto append=reinterpret_cast<EnableDml>(GetProcAddress(lib,"OrtSessionOptionsAppendExecutionProvider_DML"));
            if(!append)return 2;
            check(append(opts,0));
        }
        check(api->SetSessionGraphOptimizationLevel(opts,ORT_ENABLE_EXTENDED));
        check(api->CreateCpuMemoryInfo(OrtArenaAllocator,OrtMemTypeDefault,&memory));check(api->GetAllocatorWithDefaultOptions(&alloc));
        unique_ptr<Models> models;
        CutoutSessions nets;
        for(int n=0;n<16;n++){
            if(channel){
                if(WaitForSingleObject(handle(2),2000)!=WAIT_OBJECT_0||!*channel)break;
                section=*channel;
            }
            auto d=(OCRData*)MapViewOfFile(section,FILE_MAP_WRITE,0,0,0);
            CloseHandle(section);
            if(!d||d->width<1||d->height<1||max(d->width,d->height)>3200)return 1;
            MEMORY_BASIC_INFORMATION region{};
            if(!VirtualQuery(d,&region,sizeof region)||region.RegionSize<sizeof(*d)+4*d->width*d->height)return 1;
            if(d->count==-1||d->count==-3)segment(*d,nets,channel!=nullptr);
            else{
                if(!models){
                    // Mobile OCR loads many small graphs. Keep setup cheap on the first call.
                    check(api->SetSessionGraphOptimizationLevel(opts,ORT_ENABLE_BASIC));
                    models=make_unique<Models>();
                }
                d->count=0;
                process(*d,*models);
            }
            UnmapViewOfFile(d);
            if(!channel||!SetEvent(handle(3)))break;
        }
        models.reset();nets={};
        api->ReleaseMemoryInfo(memory);api->ReleaseSessionOptions(opts);api->ReleaseEnv(env);
        return 0;
    }catch(int e){return e;}catch(...){return 5;}
}
