#pragma once
#include "Sensitive.hpp"
struct SignPad:ToolView{
    Str toolName(int id)override{
        switch(id){case 1:return L"Clear drawing";case 2:return targets.empty()?L"Insert into a document":L"Insert into selection";case 3:return L"Save on this PC";
            case 8:return L"Undo (Ctrl+Z)";case 9:return L"Redo (Ctrl+Y)";
            case 6:return L"Browse for a signature image";case 7:return L"Restore saved signature";
            case 4:return L"Forget saved signature";case 5:return L"Copy transparent signature";default:return L"";}
    }
    Pic sig=canvas(860,280);Point last;bool drag=false,marked=false,ok=false,saved=false,dirty=false;
    Items targets;
    // Empty strokes represent Clear. Only imported or restored ink needs a raster base.
    using Stroke=vector<Point>;
    vector<Stroke> strokes;
    Pic base;
    int cursor=0,savedAt=-1;
    Rect pad()const{
        double scale=min((W-40)/860.,(H-128)/280.);
        int w=max(1,int(round(860*scale))),height=max(1,int(round(280*scale)));
        return {(W-w)/2,50+(H-128-height)/2,w,height};
    }
    void resetHistory(bool clean){
        strokes.clear();cursor=0;base=marked?sig:Pic{};savedAt=clean?0:-1;
    }
    static void inkStroke(Graphics& g,const Stroke& stroke,size_t from=0){
        if(stroke.empty()){g.Clear(Color::Transparent);return;}
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        if(!from){
            SolidBrush dot(Color::Black);
            g.FillEllipse(&dot,stroke[0].X-2,stroke[0].Y-2,4,4);
        }
        Pen pen(Color::Black,4);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
        for(size_t i=max(size_t(1),from);i<stroke.size();++i)g.DrawLine(&pen,stroke[i-1],stroke[i]);
    }
    void newStroke(){
        if(cursor<savedAt)savedAt=-1;
        strokes.resize(cursor);
        if(cursor==128){
            auto buffer=base?base:canvas(860,280);
            {Graphics g(buffer.get());inkStroke(g,strokes.front());}
            base=strokes.front().empty()?Pic{}:buffer;
            strokes.erase(strokes.begin());--cursor;if(savedAt>=0)--savedAt;
        }
        if(base==sig)sig=crop(base,{0,0,860,280});
        strokes.emplace_back();++cursor;
    }
    void history(int delta){
        int next=cursor+delta;if(next<0||next>int(strokes.size()))return;
        if(drag){drag=false;if(GetCapture()==h)ReleaseCapture();}
        auto buffer=base?crop(base,{0,0,860,280}):canvas(860,280);
        {Graphics g(buffer.get());
            for(int i=0;i<next;i++)inkStroke(g,strokes[i]);
        }
        cursor=next;sig=buffer;marked=cursor?!strokes[cursor-1].empty():bool(base);
        dirty=marked&&cursor!=savedAt;repaint();
    }
    void append(Point pt){
        auto& stroke=strokes[cursor-1];
        if(!stroke.empty()&&last.X==pt.X&&last.Y==pt.Y)return;
        stroke.push_back(pt);
        {Graphics g(sig.get());inkStroke(g,stroke,stroke.size()-1);}
        if(stroke.size()==1||!h)repaint();
        else{
            auto area=pad();
            int lo=clamp(min(last.Y,pt.Y)-5,0,280),hi=clamp(max(last.Y,pt.Y)+5,0,280);
            RECT strip{px(area.X),px(header+area.Y+MulDiv(lo,area.Height,280)-2),
                       px(area.GetRight()),px(header+area.Y+MulDiv(hi,area.Height,280)+2)};
            View::dirty=true;InvalidateRect(h,&strip,FALSE);
        }
        last=pt;marked=dirty=true;
    }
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
            if(image->GetWidth()==860&&image->GetHeight()==280){sig=image;marked=true;dirty=noteFailure=false;resetHistory(true);}else noteFailure=true;
        }catch(...){noteFailure=true;}
    }
    bool noteFailure=false;
    void save(){
        ClipEntry item;item.encode(sig);auto data=protect(std::move(item.png),true,true);
        auto tmp=file;tmp+=L".new";ofstream f(tmp,ios::binary|ios::trunc);
        f.write((const char*)data.data(),data.size());f.close();
        require(f&&MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),L"Could not save signature.");
        dirty=false;saved=true;noteFailure=false;savedAt=cursor;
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
        sig=paper;marked=dirty=true;noteFailure=false;resetHistory(false);
    }
    void start(Items selected={}){
        targets=std::move(selected);restore(localData()/L"signature.dat");
        create(L"Kitski Signature",470,268,false,0,0,true,L"Window.SignPad",470,298);loop();
    }
    void draw(Graphics& g)override{
        Str status=noteFailure?L"Signature unavailable":saved&&!dirty&&marked?L"Saved signature":marked?L"New signature":L"Draw a signature";
        text(g,status,{20,5,180,40},14,muted);
        if(!targets.empty())text(g,targets.size()==1?targets[0].filename().wstring():to_wstring(targets.size())+L" files",{206,5,W-226,40},13,muted);
        auto area=pad();
        Color paper(255,249,250,252);
        SolidBrush background(paper);g.FillRectangle(&background,area);
        if(!marked){
            Pen guide(Color(255,215,222,231));
            int y=area.Y+area.Height*5/7;g.DrawLine(&guide,area.X+22,y,area.GetRight()-22,y);
        }else{
            if(!(drag||moving)||!fastPreview(g,*sig,area,{0,0,W,H},paper)){
                g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
                g.DrawImage(sig.get(),area);
            }
        }
        int y=H-58;
        if(cursor)toolChip(*this,g,8,41,{W/2-36,y,34,36},false,3,false,true);
        if(cursor<int(strokes.size()))toolChip(*this,g,9,42,{W/2+2,y,34,36},false,3,false,true);
        toolChip(*this,g,6,82,{20,y,36,36},false,3,false,true);
        if(marked)toolChip(*this,g,1,9,{64,y,36,36},false,3,false,true);
        if(saved){
            toolChip(*this,g,4,33,{108,y,36,36},false,3,false,true);
            if(dirty||!marked)toolChip(*this,g,7,123,{152,y,36,36},false,3,false,true);
        }
        if(marked){
            if(dirty||!saved)toolChip(*this,g,3,21,{W-144,y,36,36},false,3,false,true);
            toolChip(*this,g,5,22,{W-100,y,36,36},false,3,false,true);
            toolChip(*this,g,2,87,{W-56,y,36,36},true,3);
        }
    }
    void click(int id)override{
        if(id==8||id==9){history(id==8?-1:1);return;}
        if(id==6){
            if(h)hideTip();
            auto paths=pick(false,true,L"Choose a signature image");
            if(paths.empty())return;
            importImage(paths.front());
        }
        if(id==7&&saved)restore(file);
        if(id==4&&saved){
            require(fs::remove(file),L"Could not delete signature.");saved=false;noteFailure=false;
            sig=canvas(860,280);marked=dirty=false;resetHistory(false);
        }
        if(id==1&&marked){newStroke();sig=canvas(860,280);marked=dirty=false;}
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
        if(m==WM_KEYDOWN&&GetKeyState(VK_CONTROL)<0&&(w=='Z'||w=='Y')){
            hideTip();history(w=='Y'||GetKeyState(VK_SHIFT)<0?1:-1);return 0;
        }
        track(m,l,w);
        if(m==WM_CAPTURECHANGED&&drag){drag=false;repaint();}
        if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK||m==WM_LBUTTONUP){
            auto area=pad();Point mouse(GET_X_LPARAM(l),GET_Y_LPARAM(l));
            if(area.Contains(mouse))SetCursor(LoadCursor(nullptr,IDC_CROSS));
            if((m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK)&&area.Contains(mouse)){
                newStroke();drag=true;SetCapture(h);
            }
            if(drag){
                append({MulDiv(mouse.X-area.X,860,area.Width),MulDiv(mouse.Y-area.Y,280,area.Height)});
                if(m==WM_LBUTTONUP){drag=false;ReleaseCapture();repaint();}
                return 0;
            }
        }
        return View::message(m,w,l);
    }
};
struct Placement:ToolView{
    Pic sig,preview;unique_ptr<PDF::Doc> doc;
    PDF::Stamp spot{0,.67,.8,.27};bool ok=false,moving=false;Rect page,stamp;Point grab;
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
        g.SetInterpolationMode(moving||View::moving?InterpolationModeBilinear:InterpolationModeHighQualityBicubic);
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
        if(m==WM_MOUSEWHEEL){
            int steps=wheelSteps(w);
            if(steps&&!moving){spot.width*=pow(.85,-clamp(steps,-12,12));position();repaint();}
            return 0;
        }
        if(m==WM_LBUTTONDOWN&&page.Contains(pt)){
            moving=true;SetCapture(h);hideTip();
            if(stamp.Contains(pt)){grab={pt.X-stamp.X,pt.Y-stamp.Y};return 0;}
            grab={stamp.Width/2,stamp.Height/2};
        }
        if(moving&&(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN||m==WM_LBUTTONUP)){
            Rect old=stamp;
            spot.x=double(pt.X-page.X-grab.X)/page.Width;
            spot.y=double(pt.Y-page.Y-grab.Y)/page.Height;
            position();
            if(m!=WM_LBUTTONUP){
                if(stamp.X!=old.X||stamp.Y!=old.Y){
                    RECT r{px(min(old.X,stamp.X)-3),px(header+min(old.Y,stamp.Y)-3),
                           px(max(old.GetRight(),stamp.GetRight())+3),px(header+max(old.GetBottom(),stamp.GetBottom())+3)};
                    dirty=true;InvalidateRect(h,&r,FALSE);
                }
                return 0;
            }
        }
        if(m==WM_CAPTURECHANGED&&moving){moving=false;repaint();}
        if(moving&&m==WM_LBUTTONUP){moving=false;ReleaseCapture();repaint();return 0;}
        return View::message(m,w,l);
    }
    bool placePage(Pic rendered,Pic image){
        sig=image;preview=rendered;
        create(L"Kitski Sign",740,620,false,0,0,true,L"Window.Sign",480,310);
        loop();return ok;
    }
    bool place(Path file,Pic image){
        sig=image;
        if(matchesType(file)==L"PDF"){doc=make_unique<PDF::Doc>(file);spot.page=doc->count()-1;preview=doc->render(spot.page,1400);}
        else preview=load(file);
        RECT r{};SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
        create(L"Kitski Sign  |  "+file.filename().wstring(),min(800L,r.right-r.left-36),min(786L,r.bottom-r.top-60),false,0,0,true,L"Window.Sign",480,310);
        loop();return ok;
    }
};
