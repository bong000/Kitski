#pragma once
#include <roapi.h>
#include <winstring.h>
#include <future>
#include <psapi.h>
#include "OCRData.hpp"
#include "Acceleration.hpp"
#include "../vendor/qr/qrcodegen.hpp"
#include "../vendor/qr/quirc.h"
namespace Vision {
using Obj=ComPtr<IUnknown>;
template<typename... Args> static void call(const Obj& obj,int n,Args... args){
    require(bool(obj),L"Windows OCR is unavailable.");
    using Fn=HRESULT(WINAPI*)(IUnknown*,Args...);
    auto fn=(Fn)(*reinterpret_cast<void***>(obj.Get()))[n];
    auto rc=fn(obj.Get(),args...);
    if(FAILED(rc))throw Str(L"Windows OCR failed at ")+to_wstring(n)+L" ("+to_wstring(rc)+L")";
}
static IID iid(const wchar_t* id){IID value{};IIDFromString(id,&value);return value;}
static Obj activation(const wchar_t* name,const wchar_t* id){
    Obj o;HSTRING_HEADER ref;HSTRING key;
    WindowsCreateStringReference(name,UINT32(wcslen(name)),&ref,&key);
    require(SUCCEEDED(RoGetActivationFactory(key,iid(id),(void**)o.GetAddressOf())),L"Windows OCR is unavailable.");return o;
}
static Obj get(const Obj& obj,int n){Obj result;call(obj,n,result.GetAddressOf());return result;}
static Str stringValue(const Obj& o,int n){
    HSTRING s=nullptr;call(o,n,&s);Str value=WindowsGetStringRawBuffer(s,nullptr);WindowsDeleteString(s);return value;
}
struct Readout {Str body;vector<Rect> boxes;};
static Readout recognize(Pic src,bool splitColumns=false){
    auto factory=activation(L"Windows.Media.Ocr.OcrEngine",L"{5BFFA85A-3384-3540-9940-699120D428A8}");
    auto engine=get(factory,10);require(bool(engine),L"Install an OCR language in Windows language settings.");
    UINT maxEdge=0;call(factory,6,&maxEdge);
    double scale=min(2.,min(3000u,maxEdge)/double(max(src->GetWidth(),src->GetHeight())));
    int w=max(1,int(src->GetWidth()*scale)),h=max(1,int(src->GetHeight()*scale));
    auto pic=resizePic(src,w,h,true);
    Obj bytes;auto buf=activation(L"Windows.Storage.Streams.Buffer",L"{71AF914D-C10F-484B-BC50-14BC623B3A27}");
    UINT len=w*h*4;call(buf,6,len,bytes.GetAddressOf());call(bytes,8,len);
    Obj access;require(SUCCEEDED(bytes->QueryInterface(iid(L"{905A0FEF-BC53-11DF-8C49-001E4FC686DA}"),(void**)access.GetAddressOf())),L"Pixel buffer unavailable.");
    BYTE* ptr=nullptr;call(access,3,&ptr);
    BitmapData bits{};Rect r(0,0,w,h);require(pic->LockBits(&r,ImageLockModeRead,PixelFormat32bppARGB,&bits)==Ok,L"Cannot read pixels.");
    for(int y=0;y<h;y++)memcpy(ptr+w*4*y,(BYTE*)bits.Scan0+y*bits.Stride,w*4);
    pic->UnlockBits(&bits);
    Obj bitmap;auto images=activation(L"Windows.Graphics.Imaging.SoftwareBitmap",L"{DF0385DB-672F-4A9D-806E-C2442F343E86}");
    call(images,9,bytes.Get(),87,w,h,bitmap.GetAddressOf());
    Obj operation,info;call(engine,6,bitmap.Get(),operation.GetAddressOf());
    require(SUCCEEDED(operation->QueryInterface(iid(L"{00000036-0000-0000-C000-000000000046}"),(void**)info.GetAddressOf())),L"OCR did not start.");
    int status=0;for(int i=0;i<2000;i++){call(info,7,&status);if(status)break;Sleep(8);}
    require(status==1,L"OCR could not read this image.");
    auto result=get(operation,8);auto lines=get(result,6);UINT n=0;call(lines,7,&n);
    Readout out;
    for(UINT i=0;i<n;i++){
        Obj line;call(lines,6,i,line.GetAddressOf());auto s=stringValue(line,7);
        auto append=[&](const Str& value,Rect bounds){
            if(value.empty())return;
            if(!out.body.empty())out.body+=L"\r\n";
            out.body+=value;out.boxes.push_back(bounds);
        };
        Str cell;

        auto words=get(line,6);UINT count=0;call(words,7,&count);
        Rect box;
        for(UINT j=0;j<count;j++){
            Obj word;call(words,6,j,word.GetAddressOf());RectF f;call(word,6,&f);
            Rect b(int(f.X/scale),int(f.Y/scale),int(ceil(f.Width/scale)),int(ceil(f.Height/scale)));
            if(splitColumns){
                if(j&&b.X-box.GetRight()>max(6,max(b.Height,box.Height))){
                    append(cell,box);cell.clear();
                }
                if(cell.empty())box=b;
                else{cell+=L' ';Rect::Union(box,box,b);}
                cell+=stringValue(word,7);
            }else if(!j)box=b;else Rect::Union(box,box,b);
        }
        append(cell.empty()?s:cell,box);
    }
    return out;
}
#include "Paddle.hpp"
static bool sparseOCR(const Readout& result){
    // An implausibly short transcription of a wide line can indicate
    // partial recognition. Avoid replacing other scripts with English.
    if(result.body.empty())return true;
    if(any_of(result.body.begin(),result.body.end(),[](wchar_t c){return c>=0x370;}))return false;
    double spans=0;
    for(auto b:result.boxes)spans+=double(b.Width)/max(1,b.Height);
    return spans>10&&result.body.size()<spans*.95;
}
static Readout read(Pic pic,DWORD* status=nullptr,size_t* peak=nullptr,bool cache=true,bool* checked=nullptr,bool splitColumns=false,Batch* batch=nullptr){
    Readout result;
    try{result=paddle(pic,status,peak,nullptr,cache,nullptr,batch);}catch(...){}
    if(!sparseOCR(result))return result;
    if(checked)*checked=true;
    try{
        auto alternative=std::async(std::launch::async,[pic,splitColumns]{
            require(SUCCEEDED(RoInitialize(RO_INIT_MULTITHREADED)),L"OCR initialization failed.");
            struct Cleanup{~Cleanup(){RoUninitialize();}} done;
            return recognize(pic,splitColumns);
        }).get();
        auto letters=[](const Str& s){return count_if(s.begin(),s.end(),[](wchar_t c){return iswalnum(c);});};
        if(result.body.empty()||letters(alternative.body)>letters(result.body)*1.25+3)return alternative;
    }catch(...){if(result.body.empty())throw;}
    return result;
}
static Readout batchRead(Pic pic,Batch& batch){
    return read(pic,nullptr,nullptr,true,nullptr,false,&batch);
}
static void copyOCR(HWND h,Pic pic){
    auto body=read(pic).body;require(!body.empty(),L"No text recognized.");copyText(h,body);
}
static Pic qr(const Str& text){
    require(!text.empty()&&text.size()<=3000,L"Choose shorter text for a QR code.");
    auto code=qrcodegen::QrCode::encodeText(utf8(text).c_str(),qrcodegen::QrCode::Ecc::MEDIUM);
    int n=code.getSize(),step=max(3,500/(n+8)),size=(n+8)*step;
    auto out=canvas(size,size);Graphics g(out.get());g.Clear(Color::White);SolidBrush b(Color::Black);
    for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(code.getModule(x,y))g.FillRectangle(&b,(x+4)*step,(y+4)*step,step,step);
    return out;
}
static Str scan(Pic in){
    int w=in->GetWidth(),h=in->GetHeight();
    if(max(w,h)>2600){double scale=2600./max(w,h);in=resizePic(in,w=max(1,int(w*scale)),h=max(1,int(h*scale)));}
    unique_ptr<quirc,decltype(&quirc_destroy)> q(quirc_new(),quirc_destroy);
    require(q&&quirc_resize(q.get(),w,h)==0,L"QR reader unavailable.");
    auto dst=quirc_begin(q.get(),nullptr,nullptr);
    BitmapData data{};Rect area(0,0,w,h);require(in->LockBits(&area,ImageLockModeRead,PixelFormat32bppARGB,&data)==Ok,L"Pixels unavailable.");
    for(int y=0;y<h;y++){auto p=(BYTE*)data.Scan0+data.Stride*y;for(int x=0;x<w;x++,p+=4)*dst++=BYTE((p[2]*77+p[1]*150+p[0]*29)>>8);}
    in->UnlockBits(&data);quirc_end(q.get());
    for(int i=0;i<quirc_count(q.get());i++){
        quirc_code code;quirc_data data;quirc_extract(q.get(),i,&code);
        if(quirc_decode(&code,&data)){quirc_flip(&code);if(quirc_decode(&code,&data))continue;}
        return wide(string((char*)data.payload,data.payload_len));
    }
    throw Str(L"No readable QR code found.");
}
}
