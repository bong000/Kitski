#pragma once
namespace PDF {
// Recompress only single-image scans. Keep vector art, selectable text,
// annotations and placed signatures as PDF objects.
inline void compressScans(Doc& source,const Path& scratch,const Path& dst){
    auto& lib=api();
    auto objects=lib.fn<int(*)(H)>("FPDFPage_CountObjects");
    auto annotations=lib.fn<int(*)(H)>("FPDFPage_GetAnnotCount");
    auto object=lib.fn<H(*)(H,int)>("FPDFPage_GetObject");
    auto type=lib.fn<int(*)(H)>("FPDFPageObj_GetType");
    auto jpeg=lib.fn<int(*)(H*,int,H,Library::Access*)>("FPDFImageObj_LoadJpegFileInline");
    struct PageRef{H p;~PageRef(){if(p)api().FPDF_ClosePage(p);}};
    int first=0;
    Doc result;
    auto copy=[&](int end){
        if(end>first)result.append(source,to_string(first+1)+"-"+to_string(end));
    };
    for(int i=0;i<source.count();++i){
        checkpoint();
        double w,h;
        {
            PageRef page{lib.FPDF_LoadPage(source.doc,i)};
            require(page.p,L"Could not open a PDF page.");
            if(objects(page.p)!=1||annotations(page.p)!=0)continue;
            auto obj=object(page.p,0);
            if(!obj||type(obj)!=3)continue;
            w=lib.FPDF_GetPageWidth(page.p);h=lib.FPDF_GetPageHeight(page.p);
        }
        copy(i);first=i+1;
        auto scan=source.render(i,2000);
        savePic(scan,scratch,80);
        ifstream stream(scratch,ios::binary|ios::ate);
        auto length=streamoff(stream.tellg());
        require(length>0&&length<=ULONG_MAX,L"Could not encode scan.");
        Library::Access access{(unsigned long)length,[](void* ctx,unsigned long at,BYTE* buf,unsigned long n)->int{
            auto& in=*static_cast<ifstream*>(ctx);
            in.clear();in.seekg(at);return bool(in.read((char*)buf,n));
        },&stream};
        PageRef page{lib.FPDFPage_New(result.doc,i,w,h)};
        require(page.p,L"Could not create PDF page.");
        H image=lib.FPDFPageObj_NewImageObj(result.doc);
        require(image,L"Could not create scan.");
        if(!jpeg(nullptr,0,image,&access)||!lib.FPDFImageObj_SetMatrix(image,w,0,0,h,0,0)){
            lib.FPDFPageObj_Destroy(image);throw Str(L"Could not insert scan.");
        }
        lib.FPDFPage_InsertObject(page.p,image);
        require(lib.FPDFPage_GenerateContent(page.p),L"Could not finish scan.");
    }
    copy(source.count());result.save(dst);
}
}
