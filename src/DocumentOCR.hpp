#pragma once
#include "Vision.hpp"
#include "Paper.hpp"
namespace DocumentOCR {
using namespace PDF;
inline bool hasText(const Str& text){
    return any_of(text.begin(),text.end(),[](wchar_t c){return c>32&&!iswspace(c);});
}
struct TextLayer {
    Doc& pdf;
    H latin=nullptr,unicode=nullptr;
    ~TextLayer(){for(auto font:{latin,unicode})if(font)api().FPDFFont_Close(font);}
    H font(const Str& line){
        if(all_of(line.begin(),line.end(),[](wchar_t c){return c>=32&&c<=126;})){
            if(!latin)latin=api().FPDFText_LoadStandardFont(pdf.doc,"Helvetica");
            return latin;
        }
        if(!unicode){
            wchar_t dir[MAX_PATH]{};
            require(GetWindowsDirectoryW(dir,MAX_PATH)<MAX_PATH&&*dir,L"Windows fonts unavailable.");
            ifstream file(Path(dir)/L"Fonts"/L"arial.ttf",ios::binary|ios::ate);
            auto n=file.tellg();require(n>0&&n<16000000,L"Cannot load the PDF text font.");
            vector<BYTE> bytes(static_cast<size_t>(n));
            file.seekg(0);require(bool(file.read((char*)bytes.data(),n)),L"Cannot read the PDF text font.");
            unicode=api().FPDFText_LoadFont(pdf.doc,bytes.data(),unsigned(bytes.size()),2,1);
        }
        return unicode;
    }
    int add(int index,const Vision::Readout& read,int w,int h){
        auto& lib=api();
        struct Page {H p;~Page(){if(p)api().FPDF_ClosePage(p);}} page{lib.FPDF_LoadPage(pdf.doc,index)};
        require(page.p,L"Cannot open PDF page.");
        auto point=[&](int x,int y){
            double a,b;
            require(lib.FPDF_DeviceToPage(page.p,0,0,w,h,0,x,y,&a,&b)&&isfinite(a)&&isfinite(b),L"Invalid PDF coordinates.");
            return pair<double,double>{a,b};
        };
        wistringstream source(read.body);Str line;int added=0;
        for(auto box:read.boxes){
            if(!getline(source,line))break;
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            if(!hasText(line)||box.Width<1||box.Height<1)continue;
            checkpoint();
            // PDFium reads Arabic glyphs in visual order. Preserve numeric spans.
            auto rtl=[](wchar_t c){return (c>=0x621&&c<=0x64a)||(c>=0x671&&c<=0x6d3);};
            if(any_of(line.begin(),line.end(),rtl)&&line.find_first_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ")==Str::npos){
                reverse(line.begin(),line.end());
                for(size_t j=0;j<line.size();){
                    auto digit=[](wchar_t c){return (c>='0'&&c<='9')||(c>=0x660&&c<=0x669)||(c>=0x6f0&&c<=0x6f9);};
                    if(!digit(line[j])){++j;continue;}
                    auto start=j++;
                    while(j<line.size()&&digit(line[j]))++j;
                    reverse(line.begin()+start,line.begin()+j);
                }
            }
            int inset=box.Height/7;
            box.Y+=inset;box.Height-=2*inset;
            H face=font(line);require(face,L"Cannot embed the text font.");
            struct Object {H p;~Object(){if(p)api().FPDFPageObj_Destroy(p);}} obj{lib.FPDFPageObj_CreateTextObj(pdf.doc,face,12)};
            require(obj.p&&lib.FPDFText_SetText(obj.p,line.c_str())&&lib.FPDFTextObj_SetTextRenderMode(obj.p,3),L"Cannot create invisible text.");
            float l,b,r,t;
            require(lib.FPDFPageObj_GetBounds(obj.p,&l,&b,&r,&t)&&r>l&&t>b,L"Invalid text bounds.");
            // Transform both axes through PDFium to account for rotation and crop boxes.
            auto [x,y]=point(box.X,box.GetBottom());
            auto [x1,y1]=point(box.GetRight(),box.GetBottom());
            auto [x2,y2]=point(box.X,box.Y);
            double A=(x1-x)/(r-l),B=(y1-y)/(r-l),C=(x2-x)/(t-b),D=(y2-y)/(t-b);
            lib.FPDFPageObj_Transform(obj.p,A,B,C,D,x-l*A-b*C,y-l*B-b*D);
            lib.FPDFPage_InsertObject(page.p,obj.p);obj.p=nullptr;added++;
        }
        if(added)require(lib.FPDFPage_GenerateContent(page.p),L"Cannot save the search layer.");
        return added;
    }
};
inline void searchable(Doc& doc,const Path& output){
    TextLayer layer{doc};
    Vision::Batch worker(doc.count());
    int added=0;bool existing=false;
    for(int i=0;i<doc.count();i++){
        checkpoint();
        if(hasText(doc.pageText(i))){existing=true;continue;}
        auto image=doc.render(i,2000);
        auto read=Vision::batchRead(image,worker);
        added+=layer.add(i,read,image->GetWidth(),image->GetHeight());
    }
    require(added>0,existing?L"No new text found. This PDF already contains text.":L"No readable text found.");
    checkpoint();doc.save(output);
}
inline void batch(const Items& files,const Path& output,atomic<int>& current){
    Vision::Batch worker(files.size());
    ofstream stream(output,ios::binary);bool found=false;
    auto append=[&](const Str& text){
        if(!hasText(text))return;
        if(found)stream<<"\r\n\r\n";
        stream<<utf8(text);found=true;
        require(stream.good()&&stream.tellp()<=64000000,L"Could not write text. Try a smaller batch.");
    };
    for(auto& f:files){
        checkpoint();
        if(matchesType(f)==L"PDF"){
            Doc doc(f);
            worker.consider(doc.count());
            for(int i=0;i<doc.count();i++){
                checkpoint();auto text=doc.pageText(i);
                if(hasText(text))append(text);else append(Vision::batchRead(doc.render(i,2000),worker).body);
            }
        }else{
            require(matchesType(f)==L"Images",L"Choose images or PDFs.");
            append(Vision::batchRead(load(f),worker).body);
        }
        current++;
    }
    stream.close();require(found&&stream.good(),L"Could not extract text.");
}
}
