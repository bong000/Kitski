#pragma once
#include "Sensitive.hpp"
#include "PenCurve.hpp"
struct SignPad:ToolView{
    Str toolName(int id)override{
        switch(id){
            case 10:return L"Pen width";
            case 11:return L"Smoothing: "+PenCurve::name(smoothing);
            case 1:return L"Clear drawing";case 2:return targets.empty()?L"Insert into a document":L"Insert into selection";case 3:return L"Save on this PC";
            case 8:return L"Undo (Ctrl+Z)";case 9:return L"Redo (Ctrl+Y)";
            case 6:return L"Browse for a signature image";case 7:return L"Restore saved signature";
            case 4:return L"Forget saved signature";case 5:return L"Copy transparent signature";default:return L"";}
    }
    Pic sig=canvas(860,280);PointF last;bool drag=false,marked=false,ok=false,saved=false,dirty=false;
    Items targets;
    // Empty strokes represent Clear. Only imported or restored ink needs a raster base.
    int smoothing=1,width=4;
    UINT32 stylus=0;
    struct Stroke:vector<PointF>{
        int smooth=1,weight=4;
        vector<float> pressure;
    };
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
    static void inkStroke(Graphics& g,const Stroke& stroke){
        if(stroke.empty()){g.Clear(Color::Transparent);return;}
        PenCurve::draw(g,stroke,stroke.pressure,Color::Black,float(stroke.weight),stroke.smooth,2.f);
    }
    Pic replay(int count,int scale){
        auto result=canvas(860*scale,280*scale);
        Graphics g(result.get());g.Clear(Color::Transparent);
        g.ScaleTransform(float(scale),float(scale));
        if(base){
            g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            g.DrawImage(base.get(),0,0,860,280);
        }
        for(int i=0;i<count;i++)inkStroke(g,strokes[i]);
        return result;
    }
    Pic output(){
        // Re-rasterize original curves only when exporting, never during a drag.
        return cursor?replay(cursor,3):base?base:sig;
    }
    void finishStroke(){
        if(!drag)return;
        drag=false;stylus=0;
        if(cursor&&!strokes[cursor-1].empty()){
            Graphics g(sig.get());inkStroke(g,strokes[cursor-1]);
        }
        if(h&&GetCapture()==h)ReleaseCapture();
        repaint();
    }
    void newStroke(){
        if(cursor<savedAt)savedAt=-1;
        strokes.resize(cursor);
        if(cursor==128){
            auto buffer=replay(1,1);
            base=strokes.front().empty()?Pic{}:buffer;
            strokes.erase(strokes.begin());--cursor;if(savedAt>=0)--savedAt;
        }
        if(base==sig)sig=crop(base,{0,0,860,280});
        auto& s=strokes.emplace_back();s.smooth=smoothing;s.weight=width;++cursor;
    }
    void history(int delta){
        int next=cursor+delta;if(next<0||next>int(strokes.size()))return;
        finishStroke();
        auto buffer=replay(next,1);
        cursor=next;sig=buffer;marked=cursor?!strokes[cursor-1].empty():bool(base);
        dirty=marked&&cursor!=savedAt;repaint();
    }
    void append(PointF pt,float force=0){
        auto& stroke=strokes[cursor-1];
        pt.X=clamp(pt.X,0.f,860.f);pt.Y=clamp(pt.Y,0.f,280.f);
        if(!stroke.empty()&&last.X==pt.X&&last.Y==pt.Y)return;
        if(stroke.empty()&&force>0)stroke.pressure.push_back(force);
        else if(!stroke.pressure.empty()){
            auto prev=stroke.pressure.back();
            stroke.pressure.push_back(force>0?.55f*prev+.45f*force:prev);
        }
        stroke.push_back(pt);
        if(stroke.size()==1||!h)repaint();
        else{
            auto area=pad();
            // Include the last curved join when invalidating the live stroke.
            float low=min(last.Y,pt.Y),high=max(last.Y,pt.Y);
            for(size_t i=stroke.size()-2;i>0&&fabsf(stroke[i].Y-last.Y)<12;--i){
                low=min(low,stroke[i-1].Y);high=max(high,stroke[i-1].Y);
                if(i+12<stroke.size())break;
            }
            int lo=max(0,int(low)-24),hi=min(280,int(high)+25);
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
            if((image->GetWidth()==860&&image->GetHeight()==280)||(image->GetWidth()==2580&&image->GetHeight()==840)){
                sig=image;marked=true;dirty=noteFailure=false;resetHistory(true);
                if(image->GetWidth()!=860)sig=replay(0,1);
            }else noteFailure=true;
        }catch(...){noteFailure=true;}
    }
    bool noteFailure=false;
    void save(){
        ClipEntry item;item.encode(output());auto data=protect(std::move(item.png),true,true);
        require(data.size()<=2*1024*1024,L"Signature is too large to save.");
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
        if(!targets.empty())text(g,targets.size()==1?targets[0].filename().wstring():to_wstring(targets.size())+L" files",{206,5,W-316,40},13,muted);
        toolChip(*this,g,10,62,{W-96,7,36,36},false,max(1,width/2),false,true);
        toolChip(*this,g,11,185,{W-56,7,36,36},smoothing!=0,3,false,true);
        auto area=pad();
        Color paper(255,249,250,252);
        SolidBrush background(paper);g.FillRectangle(&background,area);
        if(!marked){
            Pen guide(Color(255,215,222,231));
            int y=area.Y+area.Height*5/7;g.DrawLine(&guide,area.X+22,y,area.GetRight()-22,y);
        }else{
            int first=cursor;
            while(first&&!strokes[first-1].empty())--first;
            if(!first&&base){
                g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
                g.DrawImage(base.get(),area);
            }
            auto state=g.Save();g.SetClip(area,CombineModeIntersect);
            g.TranslateTransform(float(area.X),float(area.Y));
            g.ScaleTransform(area.Width/860.f,area.Height/280.f);
            for(int i=first;i<cursor;++i)inkStroke(g,strokes[i]);
            g.Restore(state);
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
        if(id==11){hideTip();smoothing=PenCurve::choose(h,smoothing);repaint();return;}
        if(id==10){
            hideTip();auto menu=CreatePopupMenu();if(!menu)return;
            for(int w:{2,4,6,8})AppendMenuW(menu,MF_STRING|(w==width?MF_CHECKED:0),w,(to_wstring(w/2)+L" px").c_str());
            POINT at{};GetCursorPos(&at);int value=OrynMenu::show(menu,h,at);DestroyMenu(menu);
            if(value)width=value;repaint();return;
        }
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
            sig=output();ok=true;close();return;
        }
        if(id==3&&marked)save();
        if(id==5&&marked){auto pic=output();ClipEntry item;item.encode(pic);copyPic(h,pic,&item.png,true);}
        repaint();
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_KEYDOWN&&GetKeyState(VK_CONTROL)<0&&(w=='Z'||w=='Y')){
            hideTip();history(w=='Y'||GetKeyState(VK_SHIFT)<0?1:-1);return 0;
        }
        auto area=pad();
        if((m==WM_POINTERDOWN||m==WM_POINTERUPDATE||m==WM_POINTERUP)){
            auto id=GET_POINTERID_WPARAM(w);POINTER_PEN_INFO pen{};
            if(GetPointerPenInfo(id,&pen)){
                POINT pt=pen.pointerInfo.ptPixelLocation;ScreenToClient(h,&pt);
                float x=pt.x*96.f/viewDpi,y=pt.y*96.f/viewDpi-header;
                if(m==WM_POINTERDOWN&&!drag&&area.Contains(int(x),int(y))){
                    hideTip();newStroke();stylus=id;drag=true;
                }
                if(id==stylus&&drag){
                    if(!(pen.pointerInfo.pointerFlags&POINTER_FLAG_CANCELED)){
                        float force=(pen.penMask&PEN_MASK_PRESSURE)&&pen.pressure?.32f+1.12f*min(1.f,pen.pressure/1024.f):0;
                        append({(x-area.X)*860/area.Width,(y-area.Y)*280/area.Height},force);
                    }
                    if(m==WM_POINTERUP||pen.pointerInfo.pointerFlags&POINTER_FLAG_CANCELED)finishStroke();
                    return 0;
                }
            }
        }
        if(m==WM_POINTERCAPTURECHANGED&&stylus&&GET_POINTERID_WPARAM(w)==stylus)finishStroke();
        track(m,l,w);
        if(m==WM_CAPTURECHANGED&&drag&&!stylus)finishStroke();
        if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK||m==WM_LBUTTONUP){
            Point mouse(GET_X_LPARAM(l),GET_Y_LPARAM(l));
            if(area.Contains(mouse))SetCursor(LoadCursor(nullptr,IDC_CROSS));
            if(!drag&&(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK)&&area.Contains(mouse)){
                newStroke();drag=true;SetCapture(h);
            }
            if(drag){
                if(!stylus){
                    auto point=precise(mouse);
                    append({(point.X-area.X)*860.f/area.Width,(point.Y-area.Y)*280.f/area.Height});
                    if(m==WM_LBUTTONUP)finishStroke();
                }
                return 0;
            }
        }
        return View::message(m,w,l);
    }
};
struct Placement:ToolView{
    Pic sig,preview;unique_ptr<PDF::Doc> doc;
    PDF::Stamp spot{0,.67,.8,.27};bool ok=false,moving=false;Rect page,stamp;Point grab;
    Pic sheet,inkCache;
    Rect deviceStamp()const{
        return {int(lround((page.X+spot.x*page.Width)*viewDpi/96.)),
                int(lround((page.Y+spot.y*page.Height)*viewDpi/96.)),
                px(stamp.Width),px(stamp.Height)};
    }
    void blit(Graphics& g,const Pic& source,Pic& cache,Rect dest){
        if(cache&&(int(cache->GetWidth())!=dest.Width||int(cache->GetHeight())!=dest.Height))cache.reset();
        if(!cache&&!View::moving&&1LL*dest.Width*dest.Height<=4194304){
            auto scaled=canvas(dest.Width,dest.Height);
            Graphics layer(scaled.get());
            layer.SetInterpolationMode(InterpolationModeHighQualityBicubic);
            if(layer.DrawImage(source.get(),0,0,dest.Width,dest.Height)==Ok)cache=scaled;
        }
        auto image=(cache?cache:source).get();
        g.SetInterpolationMode(cache?InterpolationModeNearestNeighbor:View::moving?InterpolationModeBilinear:InterpolationModeHighQualityBicubic);
        g.DrawImage(image,dest,0,0,image->GetWidth(),image->GetHeight(),UnitPixel);
    }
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
        auto state=g.Save();
        PointF origin(0,0);g.TransformPoints(CoordinateSpaceDevice,CoordinateSpaceWorld,&origin,1);
        g.ResetTransform();g.TranslateTransform(roundf(origin.X),roundf(origin.Y));
        Rect placed=deviceStamp();
        blit(g,preview,sheet,{px(page.X),px(page.Y),px(page.Width),px(page.Height)});
        blit(g,sig,inkCache,placed);
        Pen border(tint,viewDpi/96.f);g.DrawRectangle(&border,placed);
        g.Restore(state);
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
            auto rendered=doc->render(next,1400);if(!rendered)return;
            preview=rendered;sheet.reset();spot.page=next;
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
        auto finger=precise(pt);
        int x=int(lround(finger.X*viewDpi/96)),y=int(lround(finger.Y*viewDpi/96));
        if(m==WM_LBUTTONDOWN&&page.Contains(pt)){
            moving=true;SetCapture(h);hideTip();
            auto bounds=deviceStamp();
            if(bounds.Contains(x,y)){grab={x-bounds.X,y-bounds.Y};return 0;}
            grab={bounds.Width/2,bounds.Height/2};
        }
        if(moving&&(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN||m==WM_LBUTTONUP)){
            Rect old=stamp,prior=deviceStamp();
            spot.x=((x-grab.X)*96./viewDpi-page.X)/page.Width;
            spot.y=((y-grab.Y)*96./viewDpi-page.Y)/page.Height;
            position();
            if(m!=WM_LBUTTONUP){
                if(!prior.Equals(deviceStamp())){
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
