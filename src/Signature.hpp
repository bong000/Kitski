#pragma once
#include "Sensitive.hpp"
struct SignPad:ToolView{
    Str toolName(int id)override{
        switch(id){case 1:return L"Clear drawing";case 2:return targets.empty()?L"Insert into a document":L"Insert into selection";case 3:return L"Save on this PC";
            case 6:return L"Browse for a signature image";case 7:return L"Restore saved signature";
            case 4:return L"Forget saved signature";case 5:return L"Copy transparent signature";default:return L"";}
    }
    Pic sig=canvas(860,280);Point last;bool drag=false,marked=false,ok=false,saved=false,dirty=false;
    Items targets;
    static bool supported(const Items& paths){
        if(paths.empty())return false;
        auto kind=matchesType(paths.front());
        if(kind!=L"PDF"&&kind!=L"Office"&&kind!=L"Images")return false;
        return all_of(paths.begin(),paths.end(),[&](const Path& f){return matchesType(f)==kind;});
    }
    Path file;
    void restore(Path path){
        file=path;saved=fs::exists(file);
        if(!saved)return;
        try{
            auto size=fs::file_size(file);if(!size||size>2*1024*1024){noteFailure=true;return;}
            vector<BYTE> data(size);ifstream f(file,ios::binary);if(!f.read((char*)data.data(),size)){noteFailure=true;return;}
            ClipEntry item;item.png=protect(std::move(data),false,true);ScopedWipe wipe{item.png};
            auto image=item.decode();
            if(image->GetWidth()==860&&image->GetHeight()==280){sig=image;marked=true;dirty=noteFailure=false;}else noteFailure=true;
        }catch(...){noteFailure=true;}
    }
    bool noteFailure=false;
    void save(){
        ClipEntry item;item.encode(sig);auto data=protect(std::move(item.png),true,true);
        auto tmp=file;tmp+=L".new";ofstream f(tmp,ios::binary|ios::trunc);
        f.write((const char*)data.data(),data.size());f.close();
        require(f&&MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),L"Could not save signature.");
        dirty=false;saved=true;noteFailure=false;
    }
    void importImage(const Path& source){
        auto image=load(source);
        auto paper=canvas(860,280);
        {Graphics g(paper.get());g.Clear(Color::Transparent);
            g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            fit(g,image,{8,8,844,264});}
        // Convert white paper to alpha, retaining coloured strokes and soft edges.
        BitmapData data{};Rect bounds(0,0,860,280);
        require(paper->LockBits(&bounds,ImageLockModeRead|ImageLockModeWrite,PixelFormat32bppARGB,&data)==Ok,L"Cannot read signature.");
        bool inkFound=false;
        for(int y=0;y<280;y++){
            auto px=(BYTE*)data.Scan0+y*data.Stride;
            for(int x=0;x<860;x++,px+=4){
                if(!px[3])continue;
                int white=min({px[0],px[1],px[2]});
                if(white>=240){px[3]=0;continue;}
                for(int i=0;i<3;i++)px[i]=(px[i]-white)*255/(255-white);
                px[3]=px[3]*(255-white)/255;
                inkFound|=px[3]>24;
            }
        }
        paper->UnlockBits(&data);
        require(inkFound,L"No signature found. Choose dark ink on white or transparent paper.");
        sig=paper;marked=dirty=true;noteFailure=false;
    }
    void start(Items selected={}){
        targets=std::move(selected);restore(localData()/L"signature.dat");
        create(L"Oryn Signature",470,268);loop();
    }
    void draw(Graphics& g)override{
        Str status=noteFailure?L"Signature unavailable":saved&&!dirty&&marked?L"Saved signature":marked?L"New signature":L"Draw a signature";
        text(g,status,{20,5,180,40},14,muted);
        if(!targets.empty())text(g,targets.size()==1?targets[0].filename().wstring():to_wstring(targets.size())+L" files",{206,5,244,40},13,muted);
        roundBox(g,{20,50,430,140},7,Color(255,249,250,252));
        if(!marked){Pen guide(Color(255,215,222,231));g.DrawLine(&guide,42,150,428,150);}
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.DrawImage(sig.get(),20,50,430,140);
        toolChip(*this,g,6,82,{20,210,36,36},false,3,false,true);
        if(marked)toolChip(*this,g,1,9,{64,210,36,36},false,3,false,true);
        if(saved){
            toolChip(*this,g,4,33,{108,210,36,36},false,3,false,true);
            if(dirty||!marked)toolChip(*this,g,7,41,{152,210,36,36},false,3,false,true);
        }
        if(marked){
            if(dirty||!saved)toolChip(*this,g,3,21,{326,210,36,36},false,3,false,true);
            toolChip(*this,g,5,22,{370,210,36,36},false,3,false,true);
            toolChip(*this,g,2,87,{414,210,36,36},true,3);
        }
    }
    void click(int id)override{
        if(id==6){
            if(h)hideTip();
            auto paths=pick(false,true,L"Choose a signature image");
            if(paths.empty())return;
            importImage(paths.front());
        }
        if(id==7&&saved)restore(file);
        if(id==4&&saved){
            require(fs::remove(file),L"Could not delete signature.");saved=false;noteFailure=false;id=1;
        }
        if(id==1){sig=canvas(860,280);marked=dirty=false;}
        if(id==2&&marked){
            if(targets.empty()){
                hideTip();
                auto paths=pick(false,false,L"Choose documents to sign");
                if(paths.empty())return;
                require(supported(paths),L"Choose PDFs, Office documents or images of the same type.");
                targets=std::move(paths);
            }
            ok=true;close();return;
        }
        if(id==3&&marked)save();
        if(id==5&&marked){ClipEntry item;item.encode(sig);copyPic(h,sig,&item.png,true);}
        repaint();
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        track(m,l,w);Point pt((GET_X_LPARAM(l)-20)*2,(GET_Y_LPARAM(l)-50)*2);
        if(m==WM_LBUTTONDOWN&&Rect(0,0,860,280).Contains(pt)){drag=true;last=pt;SetCapture(h);}
        if(drag&&m==WM_MOUSEMOVE){
            Graphics g(sig.get());g.SetSmoothingMode(SmoothingModeAntiAlias);
            Pen pen(Color::Black,4);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
            g.DrawLine(&pen,last,pt);last=pt;marked=dirty=true;repaint();
        }
        if(m==WM_CAPTURECHANGED)drag=false;
        if(drag&&m==WM_LBUTTONUP){drag=false;ReleaseCapture();return 0;}
        return View::message(m,w,l);
    }
};
struct Placement:ToolView{
    Pic sig,preview;unique_ptr<PDF::Doc> doc;
    PDF::Stamp spot{0,.67,.8,.27};bool ok=false,moving=false;Rect page,stamp;
    Str toolName(int id)override{
        static const wchar_t* tags[]={L"",L"Previous page",L"Next page",L"Smaller",L"Larger",L"Apply to copy"};
        return id>0&&id<6?tags[id]:L"";
    }
    void position(){
        double aspect=double(sig->GetHeight())/sig->GetWidth()*page.Width/page.Height;
        spot.width=clamp(spot.width,min(.06,.98/aspect),min(.8,.98/aspect));
        spot.x=clamp(spot.x,0.,1-spot.width);spot.y=clamp(spot.y,0.,1-spot.width*aspect);
        stamp=Rect(page.X+int(page.Width*spot.x),page.Y+int(page.Height*spot.y),max(1,int(page.Width*spot.width)),max(1,int(page.Height*spot.width*aspect)));
    }
    void draw(Graphics& g)override{
        float s=min((W-30.f)/preview->GetWidth(),(H-82.f)/preview->GetHeight());
        int w=max(1,int(preview->GetWidth()*s)),h=max(1,int(preview->GetHeight()*s));
        page=Rect((W-w)/2,12+(H-82-h)/2,w,h);position();
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.DrawImage(preview.get(),page);g.DrawImage(sig.get(),stamp);
        Pen border(tint,1);g.DrawRectangle(&border,stamp);
        if(doc&&doc->count()>1){
            toolChip(*this,g,1,80,{16,H-50,34,34},false,3,false,true);
            text(g,to_wstring(spot.page+1)+L" / "+to_wstring(doc->count()),{50,H-50,94,34},13,ink,false,true);
            toolChip(*this,g,2,81,{144,H-50,34,34},false,3,false,true);
        }
        toolChip(*this,g,3,85,{W/2-42,H-50,34,34},false,3,false,true);
        toolChip(*this,g,4,86,{W/2+8,H-50,34,34},false,3,false,true);
        toolChip(*this,g,5,87,{W-55,H-51,36,36},true,3);
    }
    void click(int id)override{
        if(id==5){ok=true;close();return;}
        if(doc&&(id==1||id==2)){
            int next=clamp(spot.page+(id==1?-1:1),0,doc->count()-1);
            preview=doc->render(next,1400);spot.page=next;
        }
        if(id==3||id==4)spot.width*=id==3?.85:1/.85;
        position();repaint();
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        track(m,l,w);Point pt(GET_X_LPARAM(l),GET_Y_LPARAM(l));
        if(m==WM_MOUSEWHEEL){click(GET_WHEEL_DELTA_WPARAM(w)>0?4:3);return 0;}
        if(m==WM_LBUTTONDOWN&&page.Contains(pt)){moving=true;SetCapture(h);}
        if(moving&&(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN)){
            spot.x=(pt.X-page.X-stamp.Width*.5)/page.Width;
            spot.y=(pt.Y-page.Y-stamp.Height*.5)/page.Height;
            position();repaint();return 0;
        }
        if(m==WM_CAPTURECHANGED)moving=false;
        if(moving&&m==WM_LBUTTONUP){moving=false;ReleaseCapture();return 0;}
        return View::message(m,w,l);
    }
    bool placePage(Pic rendered,Pic image){
        sig=image;preview=rendered;
        create(L"Oryn Sign",740,620,false,0,0,true);
        loop();return ok;
    }
    bool place(Path file,Pic image){
        sig=image;
        if(matchesType(file)==L"PDF"){doc=make_unique<PDF::Doc>(file);spot.page=doc->count()-1;preview=doc->render(spot.page,1400);}
        else preview=load(file);
        RECT r{};SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
        create(L"Oryn Sign  |  "+file.filename().wstring(),min(800L,r.right-r.left-36),min(786L,r.bottom-r.top-60),false,0,0,true);
        loop();return ok;
    }
};
