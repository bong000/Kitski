#pragma once
#include "Studio.hpp"
#include "OfficeLinks.hpp"
namespace PDF{
struct Stamp{int page=-1;double x=0,y=0,width=0;};
using H=void*;
struct Writer{int version=1;int (*write)(Writer*,const void*,unsigned long);ofstream stream;};
struct Library{
    HMODULE dll=LoadLibraryExW((home/L"pdfium.dll").c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    template<class T>T fn(const char* s){auto p=GetProcAddress(dll,s);require(p,L"PDFium is missing or incompatible.");return reinterpret_cast<T>(p);}
#define PDF_API(R,name,...) R (*name)(__VA_ARGS__)=fn<R(*)(__VA_ARGS__)>(#name)
    PDF_API(void,FPDF_InitLibrary);
    PDF_API(void,FPDF_DestroyLibrary);
    PDF_API(H,FPDF_LoadMemDocument64,const void*,size_t,const char*);
    PDF_API(H,FPDF_CreateNewDocument);
    PDF_API(int,FPDF_GetPageCount,H);
    PDF_API(H,FPDF_LoadPage,H,int);
    PDF_API(H,FPDFPage_New,H,int,double,double);
    PDF_API(double,FPDF_GetPageWidth,H);
    PDF_API(double,FPDF_GetPageHeight,H);
    PDF_API(int,FPDFPage_GetRotation,H);
    PDF_API(void,FPDFPage_SetRotation,H,int);
    PDF_API(int,FPDF_ImportPages,H,H,const char*,int);
    PDF_API(void,FPDF_ClosePage,H);
    PDF_API(void,FPDF_CloseDocument,H);
    PDF_API(int,FPDF_SaveAsCopy,H,Writer*,unsigned long);
    PDF_API(H,FPDFBitmap_CreateEx,int,int,int,void*,int);
    PDF_API(void,FPDFBitmap_Destroy,H);
    PDF_API(void,FPDF_RenderPageBitmap,H,H,int,int,int,int,int,int);
    PDF_API(H,FPDFText_LoadPage,H);
    PDF_API(int,FPDFText_CountChars,H);
    PDF_API(int,FPDFText_GetText,H,int,int,wchar_t*);
    PDF_API(void,FPDFText_ClosePage,H);
    PDF_API(H,FPDFPageObj_NewImageObj,H);
    PDF_API(int,FPDFImageObj_SetBitmap,H*,int,H,H);
    PDF_API(int,FPDFImageObj_SetMatrix,H,double,double,double,double,double,double);
    PDF_API(void,FPDFPage_InsertObject,H,H);
    PDF_API(int,FPDFPage_GenerateContent,H);
#undef PDF_API
    Library(){FPDF_InitLibrary();}
    ~Library(){FPDF_DestroyLibrary();FreeLibrary(dll);}
};
inline Library& api(){static Library lib;return lib;}
struct Doc{
    vector<char> data;
    H doc=nullptr;
    Doc(const Doc&)=delete;
    Doc(Path p={}){
        if(p.empty())doc=api().FPDF_CreateNewDocument();
        else{
            auto bytes=fs::file_size(p);require(bytes&&bytes<=512ULL*1024*1024,L"PDF is empty or exceeds the 512 MB in-memory limit.");data.resize(bytes);ifstream f(p,ios::binary);
            require(bool(f.read(data.data(),data.size())),L"PDF could not be read.");
            doc=api().FPDF_LoadMemDocument64(data.data(),data.size(),nullptr);
        }
        require(doc,L"Could not open PDF. Check whether it is password-protected.");
    }
    ~Doc(){if(doc)api().FPDF_CloseDocument(doc);}
    int count(){return api().FPDF_GetPageCount(doc);}
    void append(Doc& source,string pages=""){
        require(api().FPDF_ImportPages(doc,source.doc,pages.empty()?nullptr:pages.c_str(),count()),L"Could not import those pages.");
    }
    void save(Path p){
        Writer w;w.write=[](Writer* writer,const void* data,unsigned long len)->int{return !!writer->stream.write((const char*)data,len);};
        w.stream.open(p,ios::binary);require(count()>0&&api().FPDF_SaveAsCopy(doc,&w,2),L"Could not write PDF.");
        w.stream.close();require(bool(w.stream),L"PDF write failed.");
    }
    void insert(Pic image,bool signing=false,double paperW=0,double paperH=0,Stamp stamp={}){
        int w=image->GetWidth(),h=image->GetHeight();
        H page=signing?api().FPDF_LoadPage(doc,stamp.page<0?count()-1:stamp.page):api().FPDFPage_New(doc,count(),paperW?paperW:w*.75,paperH?paperH:h*.75);
        require(page,L"No PDF page available.");
        double pw=api().FPDF_GetPageWidth(page),ph=api().FPDF_GetPageHeight(page);
        double width=signing?(stamp.width?pw*stamp.width:min(165.,pw*.4)):pw,height=signing?width*h/w:ph;
        Rect r(0,0,w,h);BitmapData bits;image->LockBits(&r,ImageLockModeRead,PixelFormat32bppARGB,&bits);
        H bmp=api().FPDFBitmap_CreateEx(w,h,4,bits.Scan0,bits.Stride);
        H obj=api().FPDFPageObj_NewImageObj(doc);
        bool ok=bmp&&obj&&api().FPDFImageObj_SetBitmap(nullptr,0,obj,bmp)&&api().FPDFImageObj_SetMatrix(obj,width,0,0,height,signing?(stamp.width?stamp.x*pw:pw-width-20):0,signing?(stamp.width?(1-stamp.y)*ph-height:20):0);
        if(ok){api().FPDFPage_InsertObject(page,obj);ok=api().FPDFPage_GenerateContent(page);}
        api().FPDF_ClosePage(page);if(bmp)api().FPDFBitmap_Destroy(bmp);image->UnlockBits(&bits);
        require(ok,L"Failed to embed image.");
    }
    Pic render(int index,int maxEdge=1600){
        auto& lib=api();H p=lib.FPDF_LoadPage(doc,index);require(p,L"Page unavailable.");
        double w=lib.FPDF_GetPageWidth(p),h=lib.FPDF_GetPageHeight(p);
        if(!isfinite(w)||!isfinite(h)||w<=0||h<=0){lib.FPDF_ClosePage(p);throw Str(L"Invalid PDF page dimensions.");}
        double s=maxEdge/max(w,h);
        int a=max(1,int(w*s)),b=max(1,int(h*s));
        auto image=canvas(a,b);{Graphics g(image.get());g.Clear(Color::White);}
        Rect r(0,0,a,b);BitmapData data;if(image->LockBits(&r,ImageLockModeRead|ImageLockModeWrite,PixelFormat32bppARGB,&data)!=Ok){lib.FPDF_ClosePage(p);throw Str(L"PDF bitmap unavailable.");}
        H bmp=lib.FPDFBitmap_CreateEx(a,b,4,data.Scan0,data.Stride);if(bmp){lib.FPDF_RenderPageBitmap(bmp,p,0,0,a,b,0,1);lib.FPDFBitmap_Destroy(bmp);}
        image->UnlockBits(&data);lib.FPDF_ClosePage(p);require(bmp,L"Failed to render PDF.");return image;
    }
    Str pageText(int index){
        auto& lib=api();H page=lib.FPDF_LoadPage(doc,index);require(page,L"Invalid page.");
        H body=lib.FPDFText_LoadPage(page);
        if(!body){lib.FPDF_ClosePage(page);throw Str(L"PDF text unavailable.");}
        int n=max(0,lib.FPDFText_CountChars(body));
        if(n>8000000){lib.FPDFText_ClosePage(body);lib.FPDF_ClosePage(page);throw Str(L"Too much text on one page.");}
        Str s(n*2+2,0);if(n)lib.FPDFText_GetText(body,0,n,s.data());s.resize(wcslen(s.c_str()));
        lib.FPDFText_ClosePage(body);lib.FPDF_ClosePage(page);return s;
    }
    void flatCopy(Path dest){
        Doc output;
        for(int i=0;i<count();i++){
            checkpoint();auto page=api().FPDF_LoadPage(doc,i);require(page,L"Invalid page.");
            double w=api().FPDF_GetPageWidth(page),h=api().FPDF_GetPageHeight(page);
            api().FPDF_ClosePage(page);
            auto pixels=render(i,2200);
            output.insert(pixels,false,w,h);
        }
        output.save(dest);
    }
    void rotate(){
        for(int i=0;i<count();i++){
            auto page=api().FPDF_LoadPage(doc,i);require(page,L"Invalid page.");
            api().FPDFPage_SetRotation(page,(api().FPDFPage_GetRotation(page)+1)%4);api().FPDF_ClosePage(page);
        }
    }
};
}

// Late-bound Office automation: open read-only in the installed desktop app.
namespace Office {
using Dispatch=ComPtr<IDispatch>;
static VARIANT num(long x){VARIANT v={};v.vt=VT_I4;v.lVal=x;return v;}
static VARIANT flag(bool x){VARIANT v={};v.vt=VT_BOOL;v.boolVal=x?VARIANT_TRUE:VARIANT_FALSE;return v;}
static VARIANT str(const Path& path){VARIANT v={};v.vt=VT_BSTR;v.bstrVal=SysAllocString(path.c_str());return v;}
static VARIANT invoke(Dispatch d,Str key,WORD mode,vector<VARIANT> args={}){
    LPOLESTR name=key.data();DISPID member,put=DISPID_PROPERTYPUT;
    HRESULT hr=d->GetIDsOfNames(IID_NULL,&name,1,LOCALE_USER_DEFAULT,&member);
    reverse(args.begin(),args.end());bool set=mode==DISPATCH_PROPERTYPUT;
    DISPPARAMS params={args.data(),set?&put:nullptr,UINT(args.size()),UINT(set)};VARIANT out={};EXCEPINFO err={};
    if(SUCCEEDED(hr))hr=d->Invoke(member,IID_NULL,LOCALE_USER_DEFAULT,mode,&params,&out,&err,nullptr);
    for(auto& a:args)VariantClear(&a);
    Str why=err.bstrDescription?err.bstrDescription:L"";SysFreeString(err.bstrDescription);SysFreeString(err.bstrSource);SysFreeString(err.bstrHelpFile);
    require(SUCCEEDED(hr),L"Office could not complete "+key+L". "+why);return out;
}
static Dispatch obj(VARIANT v){require(v.vt==VT_DISPATCH&&v.pdispVal,L"Office did not return a document.");Dispatch d;d.Attach(v.pdispVal);return d;}
static void convert(Path src,Path dest){
    auto e=lower(src.extension().wstring());bool excel=e.find(L".xls")==0,ppt=e.find(L".ppt")==0;
    if(e==L".docx"||e==L".pptx"||e==L".xlsx")inspectPackage(src);
    CLSID cls;
    require(SUCCEEDED(CLSIDFromProgID(excel?L"Excel.Application":ppt?L"PowerPoint.Application":L"Word.Application",&cls)),L"Microsoft Office is required for this file.");
    Dispatch app,doc;require(SUCCEEDED(CoCreateInstance(cls,nullptr,CLSCTX_LOCAL_SERVER,IID_PPV_ARGS(&app))),L"Could not start the installed Office application.");
    auto get=DISPATCH_PROPERTYGET,call=DISPATCH_METHOD,put=DISPATCH_PROPERTYPUT;
    long security=0;bool changed=false;
    auto cleanup=[&](){
        if(doc)try{if(ppt)invoke(doc,L"Close",call);else invoke(doc,L"Close",call,{flag(false)});}catch(...){}
        if(changed)try{invoke(app,L"AutomationSecurity",put,{num(security)});}catch(...){}
        if(!ppt)try{invoke(app,L"Quit",call);}catch(...){}
    };
    try{
        security=invoke(app,L"AutomationSecurity",get).lVal;
        invoke(app,L"AutomationSecurity",put,{num(3)});changed=true;
        if(!ppt)invoke(app,L"DisplayAlerts",put,{excel?flag(false):num(0)});
        auto docs=obj(invoke(app,ppt?L"Presentations":excel?L"Workbooks":L"Documents",get));
        VARIANT skip{};skip.vt=VT_ERROR;skip.scode=DISP_E_PARAMNOTFOUND;
        if(ppt){
            doc=obj(invoke(docs,L"Open",call,{str(src),num(-1),num(-1),num(0)}));
            invoke(doc,L"SaveAs",call,{str(dest),num(32)});
        }else if(excel){
            doc=obj(invoke(docs,L"Open",call,{str(src),num(0),flag(true),skip,str(L""),str(L""),flag(true),skip,skip,skip,skip,skip,flag(false)}));
            invoke(doc,L"ExportAsFixedFormat",call,{num(0),str(dest)});
        }else{
            doc=obj(invoke(docs,L"Open",call,{str(src),flag(false),flag(true),flag(false),str(L""),str(L""),flag(false),skip,skip,skip,skip,flag(false),flag(false),skip,flag(true),skip}));
            invoke(doc,L"ExportAsFixedFormat",call,{str(dest),num(17)});
        }
    }catch(...){cleanup();throw;}
    cleanup();
}
}
