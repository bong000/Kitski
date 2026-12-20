#pragma once
#include "Studio.hpp"
#include "OfficeLinks.hpp"
#include "OfficeEngine.hpp"
#include "Process.hpp"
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
    // FPDF_FILEACCESS ABI. Windows unsigned long is 32 bits even on x64.
    struct Access {unsigned long length;int (*read)(void*,unsigned long,BYTE*,unsigned long);void* context;};
    PDF_API(H,FPDF_LoadCustomDocument,Access*,const char*);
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
    PDF_API(H,FPDFText_LoadStandardFont,H,const char*);
    PDF_API(H,FPDFText_LoadFont,H,const BYTE*,unsigned int,int,int);
    PDF_API(void,FPDFFont_Close,H);
    PDF_API(H,FPDFPageObj_CreateTextObj,H,H,float);
    PDF_API(void,FPDFPageObj_Destroy,H);
    PDF_API(int,FPDFText_SetText,H,const wchar_t*);
    PDF_API(int,FPDFTextObj_SetTextRenderMode,H,int);
    PDF_API(int,FPDFPageObj_GetBounds,H,float*,float*,float*,float*);
    PDF_API(void,FPDFPageObj_Transform,H,double,double,double,double,double,double);
    PDF_API(int,FPDF_DeviceToPage,H,int,int,int,int,int,int,int,double*,double*);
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
    ifstream input;
    Library::Access access{};
#ifdef ORYN_ENABLE_TESTS
    uint64_t requested=0;
#endif
    static int readBlock(void* context,unsigned long at,BYTE* buffer,unsigned long n){
        auto& self=*static_cast<Doc*>(context);
        if(at>self.access.length||n>self.access.length-at)return 0;
#ifdef ORYN_ENABLE_TESTS
        self.requested+=n;
#endif
        auto& file=self.input;
        file.clear();file.seekg(at);
        return bool(file.read(reinterpret_cast<char*>(buffer),n));
    }
    H doc=nullptr;
    Doc(const Doc&)=delete;
    Doc(Path p={}){
        if(p.empty())doc=api().FPDF_CreateNewDocument();
        else{
            input.open(p,ios::binary|ios::ate);
            require(bool(input),L"PDF could not be read.");
            streamoff size=input.tellg();
            require(size>0&&size<=ULONG_MAX,L"PDF must be nonempty and smaller than 4 GiB.");
            access={static_cast<unsigned long>(size),readBlock,this};
            doc=api().FPDF_LoadCustomDocument(&access,nullptr);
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
        double a=width,b=0,c=0,d=height,x=signing?pw-width-20:0,y=signing?20:0;
        bool positioned=true;
        if(signing&&stamp.width){
            // Map the three visible corners back to PDF space, including CropBox and /Rotate.
            constexpr int scale=1000000;
            int left=int(stamp.x*scale),right=left+int(stamp.width*scale);
            int top=int(stamp.y*scale),bottom=top+int(height/ph*scale);
            auto point=[&](int u,int v,double& s,double& t){
                return api().FPDF_DeviceToPage(page,0,0,scale,scale,0,u,v,&s,&t)&&isfinite(s)&&isfinite(t);
            };
            positioned=point(left,bottom,x,y)&&point(right,bottom,a,b)&&point(left,top,c,d);
            a-=x;b-=y;c-=x;d-=y;
        }
        bool ok=positioned&&bmp&&obj&&api().FPDFImageObj_SetBitmap(nullptr,0,obj,bmp)&&api().FPDFImageObj_SetMatrix(obj,a,b,c,d,x,y);
        if(!ok&&obj)api().FPDFPageObj_Destroy(obj);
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
    void rotate(){
        for(int i=0;i<count();i++){
            auto page=api().FPDF_LoadPage(doc,i);require(page,L"Invalid page.");
            api().FPDFPage_SetRotation(page,(api().FPDFPage_GetRotation(page)+1)%4);api().FPDF_ClosePage(page);
        }
    }
};
}

#include "DocumentFormats.hpp"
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
static void exportDocument(Path src,Path dest,int sheet){
    auto e=lower(src.extension().wstring());bool excel=family(src)==Calc,ppt=family(src)==Slides;Str ext=dest.extension().wstring();
    if(e==L".docx"||e==L".pptx"||e==L".xlsx")inspectPackage(src);
    auto backend=engine(family(src));
    require(backend!=OfficeEngine::Automatic,L"Choose an installed converter in Settings > Document converter.");
    if(backend==OfficeEngine::Libre){
        require(ext!=L".mp4"&&e!=L".pdf",L"This format needs Microsoft Office.");
        libreExport(src,dest,sheet);return;
    }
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
            if(ext==L".mp4"){
                invoke(doc,L"CreateVideo",call,{str(dest),flag(true),num(5),num(1080),num(30),num(85)});
                for(;;){
                    Sleep(250);long state=invoke(doc,L"CreateVideoStatus",get).lVal;
                    if(state==3)break;
                    require(state!=4,L"PowerPoint could not export the video.");
                }
            }else invoke(doc,L"SaveAs",call,{str(dest),num(ext==L".pdf"?32:ext==L".odp"?35:24)});
        }else if(excel){
            doc=obj(invoke(docs,L"Open",call,{str(src),num(0),flag(true),skip,str(L""),str(L""),flag(true),skip,skip,skip,skip,skip,flag(false)}));
            if(ext==L".pdf")invoke(doc,L"ExportAsFixedFormat",call,{num(0),str(dest)});
            else if(ext==L".csv"){
                auto sheets=obj(invoke(doc,L"Worksheets",get));
                long n=invoke(sheets,L"Count",get).lVal;
                require(sheet<=n&&n>0,L"Check the worksheet number.");
                for(int i=sheet?sheet:1;i<=(sheet?sheet:n);++i){
                    auto tab=obj(invoke(sheets,L"Item",get,{num(i)}));
                    auto title=invoke(tab,L"Name",get);
                    Str name=title.vt==VT_BSTR&&title.bstrVal?title.bstrVal:L"";
                    VariantClear(&title);
                    if(!name.empty())writeText(dest.parent_path()/(L"sheet"+to_wstring(sheet?1:i)+L".txt"),name);
                    invoke(tab,L"Copy",call);
                    auto copy=obj(invoke(app,L"ActiveWorkbook",get));
                    auto path=dest.parent_path()/(L"sheet"+to_wstring(sheet?1:i)+L".csv");
                    invoke(copy,L"SaveAs",call,{str(path),num(62)});
                    invoke(copy,L"Close",call,{flag(false)});
                }
            }else invoke(doc,L"SaveAs",call,{str(dest),num(ext==L".ods"?60:51)});
        }else{
            doc=obj(invoke(docs,L"Open",call,{str(src),flag(false),flag(true),flag(false),str(L""),str(L""),flag(false),skip,skip,skip,skip,flag(false),flag(false),skip,flag(true),skip}));
            if(ext==L".pdf")invoke(doc,L"ExportAsFixedFormat",call,{str(dest),num(17)});
            else invoke(doc,L"SaveAs2",call,{str(dest),num(ext==L".rtf"?6:ext==L".txt"?7:ext==L".odt"?23:12),flag(false),str(L""),flag(false)});
        }
    }catch(...){cleanup();throw;}
    cleanup();
}

// Run COM only in a disposable worker. Never terminate the user's Office instance.
static int worker(){
    int count=0;
    auto args=CommandLineToArgvW(GetCommandLineW(),&count);
    if(!args||count!=5){if(args)LocalFree(args);return 2;}
    Path src=args[2];Str ext=args[3];int sheet=_wtoi(args[4]);LocalFree(args);
    try{
        auto dir=fs::current_path();
        if(dir.filename().wstring().rfind(L"Oryn-{",0)!=0||!fs::is_empty(dir)||sheet<0)return 2;
#ifdef ORYN_ENABLE_TESTS
        if(src.filename()==L"timeout.fixture"){Sleep(5000);return 1;}
#endif
        if(!supported(src,ext))return 2;
        exportDocument(src,dir/(L"output"+ext),sheet);return 0;
    }catch(const Str& why){try{writeText(L"reason.txt",why);}catch(...){}}
    catch(...){}
    return 1;
}
static void convert(Path src,Path dest,DWORD timeout=90000,int sheet=0,vector<pair<Path,Str>>* sheets=nullptr){
    // Keep the profile at the temp root. Calc creates deeply nested extension
    // caches that exceed MAX_PATH under a second conversion directory.
    Temp work;
    auto exe=home/L"Oryn.UI.exe";
#ifdef ORYN_ENABLE_TESTS
    exe=fs::absolute(L"checks/Oryn.TestUI.exe");
#endif
    Str cmd=Child::quote(exe.wstring())+L" --office-export "+Child::quote(fs::absolute(src).wstring())+L" "+Child::quote(dest.extension().wstring())+L" "+to_wstring(sheet);
    PROCESS_INFORMATION pi{};
    require(Child::start(exe.c_str(),cmd,work.root.c_str(),pi,nullptr,nullptr),L"Cannot start Office converter.");
    CloseHandle(pi.hThread);
    auto start=GetTickCount64();DWORD code=1;
    try{
        for(;;){
            checkpoint();
            auto state=WaitForSingleObject(pi.hProcess,50);
            if(state==WAIT_OBJECT_0)break;
            require(state==WAIT_TIMEOUT&&GetTickCount64()-start<timeout,L"Office conversion timed out. Check for an Office prompt.");
        }
        GetExitCodeProcess(pi.hProcess,&code);
    }catch(...){TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,1000);CloseHandle(pi.hProcess);throw;}
    CloseHandle(pi.hProcess);
    if(code&&fs::exists(work.root/L"reason.txt"))throw readText(work.root/L"reason.txt");
    if(!code&&sheets){
        for(int i=1;;i++){
            auto csv=work.root/(L"sheet"+to_wstring(i)+L".csv");
            if(!fs::is_regular_file(csv))break;
            Path next=dest.wstring()+to_wstring(i)+L".csv";
            auto title=work.root/(L"sheet"+to_wstring(i)+L".txt");
            Str name=fs::is_regular_file(title)?readText(title,512):L"";
            for(auto& c:name)if(c<32||wcschr(L"<>:\"/\\\\|?*",c))c='_';
            if(name.empty())name=L"Sheet "+to_wstring(sheet?sheet:i);
            fs::rename(csv,next);sheets->emplace_back(next,name);
        }
        require(!sheets->empty(),L"Could not export worksheets.");return;
    }
    auto output=work.root/(L"output"+dest.extension().wstring());
    require(!code&&fs::is_regular_file(output)&&fs::file_size(output)>0,L"Office conversion failed.");
    fs::rename(output,dest);
}
}
