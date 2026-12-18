#pragma once
#include "Scrub.hpp"
struct CropEditor:ToolView{
    CropPlan plan;
    Path source;
    Temp scratch;
    Pic preview,scaled;
    int scaledWidth=0,scaledHeight=0;
    thread worker;
    mutex guard;
    condition_variable changed;
    atomic<bool> stopping{false};
    bool wanted=false,ready=false,precise=false,resolved=false;
    Pic latest;
    Rect frame{},initial{};
    Point origin;
    int drag=0,ratio=0;
    double cursor=0,requested=0,requestedEdge=0;
    bool accepted=false,miss=false;
    static constexpr LPCWSTR ratios[]={L"Free",L"Original",L"1:1",L"4:3",L"16:9",L"9:16",L"4:5"};
    int unit()const{return plan.duration?2:1;}
    double aspect()const{
        const double a[]={0,double(plan.w())/plan.h(),1,4./3,16./9,9./16,.8};
        return a[ratio];
    }
    static Str stamp(double s){
        auto ms=llround(s*1000);
        wchar_t buf[48];
        swprintf_s(buf,L"%02lld:%02lld.%03lld",ms/60000,(ms/1000)%60,ms%1000);
        return buf;
    }
    Str toolName(int id)override{
        switch(id){
            case 1:return L"Aspect ratio";case 2:return L"Set pixel dimensions";
            case 3:return L"Rotate clockwise";case 4:return L"Flip horizontally";
            case 5:return L"Reset";case 6:return L"Review output   Enter";
            case 7:return L"Start time in seconds";case 8:return L"End time in seconds";
        }
        return {};
    }
    Pic decode(double at){
        auto file=scratch.root/L"frame.bmp";
        auto args=CropPlan::input(source,max(0.,min(at,plan.duration-.05)));
        double scale=min({1.,1024./plan.width,720./plan.height});
        Str filter=L"scale="+to_wstring(max(1,int(plan.width*scale)))+L":"+to_wstring(max(1,int(plan.height*scale)))+L":flags=bilinear";
        args.insert(args.begin(),{L"-nostdin",L"-y"});
        args.insert(args.end(),{L"-map",L"0:V:0",L"-frames:v",L"1",L"-an",L"-vf",
            filter,L"-threads",L"1",file});
        error_code ec;fs::remove(file,ec);
        require(!run(L"ffmpeg",args,{},{},15000)&&fs::is_regular_file(file),L"Cannot preview this frame.");
        auto result=wicLoad(file);require(bool(result),L"Cannot decode video preview.");return result;
    }
    void scrubbing(){
        CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        struct End{~End(){CoUninitialize();}} end;
        ScrubReader reader;
        bool native=false;
        try{native=reader.open(source,plan);}catch(...){native=false;}
        while(!stopping){
            unique_lock<mutex> lock(guard);
            changed.wait(lock,[&]{return wanted||stopping;});
            if(stopping)return;
            double at=requested;bool exact=precise;wanted=false;lock.unlock();
            Pic frame;
            try{
                if(native&&!exact)frame=reader.frame(min(at,max(0.,plan.duration-.04)),stopping);
                if(!frame&&!stopping)frame=decode(at);
            }catch(...){}
            lock.lock();
            if(stopping)return;
            latest=std::move(frame);resolved=exact;
            if(!ready)ready=PostMessageW(h,Protocol::ScrubReady,0,0)!=FALSE;
        }
    }
    void seek(){
        if(!worker.joinable())worker=thread([this]{scrubbing();});
        lock_guard<mutex> lock(guard);
        // Fast scrubs may have a codec-specific timestamp offset. Resolve the
        // final position with the same input seek used for export.
        requested=cursor;precise=drag==0;wanted=true;changed.notify_one();
    }
    void stopSeeking(){
        if(!worker.joinable())return;
        {lock_guard<mutex> lock(guard);stopping=true;cancelled=true;}
        changed.notify_one();
    }
    void close()override{stopSeeking();ToolView::close();}
    ~CropEditor(){
        if(worker.joinable()){stopSeeking();worker.join();cancelled=false;}
    }
    void fitBox(int width,int height,int anchorX,int anchorY,int sx=0,int sy=0){
        int u=unit(),mw=plan.w(),mh=plan.h();
        if(sx)mw=sx<0?anchorX:mw-anchorX;
        if(sy)mh=sy<0?anchorY:mh-anchorY;
        mw-=mw%u;mh-=mh%u;
        double a=aspect();
        if(a){
            if(sy&&!sx)width=int(min(double(mw),round(height*a)));
            else if(!sx&&!sy)width=min(width,int(round(height*a)));
            width=min({mw,width,int(min(double(mw),round(mh*a)))});
            height=int(min(double(mh),round(width/a)));
        }
        width=clamp(width-width%u,u,mw);height=clamp(height-height%u,u,mh);
        int x=anchorX-(sx==0?width/2:sx<0?width:0);
        int y=anchorY-(sy==0?height/2:sy<0?height:0);
        plan.box={clamp(x,0,plan.w()-width),clamp(y,0,plan.h()-height),width,height};
    }
    void resetBox(){fitBox(plan.w(),plan.h(),plan.w()/2,plan.h()/2);}
    Rect screenBox()const{
        auto b=plan.box;
        return {frame.X+MulDiv(b.X,frame.Width,plan.w()),frame.Y+MulDiv(b.Y,frame.Height,plan.h()),
            max(1,MulDiv(b.Width,frame.Width,plan.w())),max(1,MulDiv(b.Height,frame.Height,plan.h()))};
    }
    int handle(int x,int y)const{
        auto b=screenBox();auto outer=b;outer.Inflate(9,9);
        if(!outer.Contains(x,y))return 0;
        int a=abs(x-b.X)<=8?1:abs(x-b.GetRight())<=8?2:0;
        int c=abs(y-b.Y)<=8?4:abs(y-b.GetBottom())<=8?8:0;
        return a+c?a+c:16;
    }
    int timeX(double time)const{return 38+int(round((W-76)*time/plan.duration));}
    void draw(Graphics& g)override{
        auto& b=plan.box;
        int area=H-(plan.duration?164:76);
        double scale=min(double(W-52)/plan.w(),double(area-32)/plan.h());
        int w=max(1,int(round(plan.w()*scale))),hgt=max(1,int(round(plan.h()*scale)));
        frame={(W-w)/2,(area-hgt)/2+4,w,hgt};
        SolidBrush surface(Color(255,15,16,20)),shade(Color(156,0,0,0));
        g.FillRectangle(&surface,0,0,W,area+8);
        // Resample once per decoded frame or DPI change, not once per drag event.
        int pw=px(w),ph=px(hgt);
        if(!scaled||scaledWidth!=pw||scaledHeight!=ph){
            scaled=canvas(pw,ph);
            Graphics buffer(scaled.get());
            buffer.SetInterpolationMode(InterpolationModeBilinear);
            buffer.SetPixelOffsetMode(PixelOffsetModeHalf);
            buffer.DrawImage(preview.get(),Rect(0,0,pw,ph),0,0,preview->GetWidth(),preview->GetHeight(),UnitPixel);
            scaledWidth=pw;scaledHeight=ph;
        }
        g.DrawImage(scaled.get(),frame,0,0,pw,ph,UnitPixel);
        auto r=screenBox();
        auto saved=g.Save();g.ExcludeClip(r);g.FillRectangle(&shade,frame);g.Restore(saved);
        Pen border(Color(224,255,255,255)),corner(Color::White,3),guide(Color(128,255,255,255));
        g.DrawRectangle(&border,r);
        for(int i=0;i<2;i++)for(int j=0;j<2;j++){
            int x=r.X+i*r.Width,y=r.Y+j*r.Height;
            g.DrawLine(&corner,x,y,x+(1-2*i)*min(17,r.Width/2),y);
            g.DrawLine(&corner,x,y,x,y+(1-2*j)*min(17,r.Height/2));
        }
        if(drag&&drag<20)for(int i=1;i<=2;i++){
            int x=r.X+i*r.Width/3,y=r.Y+i*r.Height/3;
            g.DrawLine(&guide,x,r.Y,x,r.GetBottom());g.DrawLine(&guide,r.X,y,r.GetRight(),y);
        }
        if(plan.duration){
            int y=H-96,left=timeX(plan.start),right=timeX(plan.end);
            btn(g,7,stamp(plan.start),{24,y-46,122,28});
            btn(g,8,stamp(plan.end),{W-146,y-46,122,28});
            text(g,miss?L"Frame unavailable":stamp(cursor),{W/2-105,y-46,210,28},14,muted,false,true);
            roundBox(g,{38,y-3,W-76,6},3,panel);
            roundBox(g,{left,y-3,max(6,right-left),6},3,tint);
            roundBox(g,{left-9,y-13,10,26},4,tint);roundBox(g,{right,y-13,10,26},4,tint);
            Pen line(ink,2);g.DrawLine(&line,timeX(cursor),y-9,timeX(cursor),y+9);
        }
        int y=H-52;
        btn(g,1,Str(ratios[ratio])+L"   \u2304",{22,y,110,36});
        btn(g,2,to_wstring(b.Width)+L" \u00d7 "+to_wstring(b.Height),{144,y,152,36});
        btn(g,3,L"Rotate",{316,y,78,36});btn(g,4,L"Flip",{402,y,68,36});
        toolChip(*this,g,5,41,{W-112,y,36,36},false,3);
        toolChip(*this,g,6,87,{W-62,y,40,36},true,3);
    }
    void click(int id)override{
        auto& b=plan.box;
        if(id==1){
            auto m=CreatePopupMenu();
            for(int i=0;i<7;i++)AppendMenuW(m,MF_STRING|(i==ratio?MF_CHECKED:0),i+1,ratios[i]);
            POINT pt{px(22),px(H-52+header)};ClientToScreen(h,&pt);
            int n=OrynMenu::show(m,h,pt);DestroyMenu(m);
            if(n>0&&n<=7){ratio=n-1;if(ratio)resetBox();}
        }
        if(id==2){
            auto s=Prompt().ask(plan.duration?L"Even width x height":L"Width x height",to_wstring(b.Width)+L"x"+to_wstring(b.Height));
            auto p=split(lower(s),'x');require(p.size()==2,L"Use width x height.");
            for(auto& part:p){
                part.erase(remove(part.begin(),part.end(),L' '),part.end());
                require(!part.empty()&&part.find_first_not_of(L"0123456789")==Str::npos,L"Enter whole pixel dimensions.");
            }
            int w=int(number(p[0],unit(),plan.w())),ht=int(number(p[1],unit(),plan.h()));
            require(!(w%unit()||ht%unit()),L"Use even dimensions for video.");
            ratio=0;fitBox(w,ht,b.X+b.Width/2,b.Y+b.Height/2);
        }
        if(id>=3&&id<=5)scaled.reset();
        if(id==3){
            int h0=plan.h();
            plan.turns=(plan.turns+(plan.mirror?3:1))%4;
            preview->RotateFlip(Rotate90FlipNone);
            b={h0-b.GetBottom(),b.X,b.Height,b.Width};
            if(ratio>2)ratio=0;
        }
        if(id==4){plan.mirror=!plan.mirror;preview->RotateFlip(RotateNoneFlipX);b.X=plan.w()-b.GetRight();}
        if(id==5){
            if(plan.mirror)preview->RotateFlip(RotateNoneFlipX);
            preview->RotateFlip(RotateFlipType((4-plan.turns)%4));
            plan.reset();ratio=0;resetBox();cursor=0;if(plan.duration)seek();
        }
        if(id==6){plan.validate();accepted=true;close();return;}
        if(id==7||id==8){
            auto& v=id==7?plan.start:plan.end;
            auto value=Prompt().ask(id==7?L"Start in seconds":L"End in seconds",to_wstring(v));
            v=number(value,id==7?0:plan.start+.01,id==7?plan.end-.01:plan.duration);
            cursor=v;seek();
        }
        repaint();
    }
    void move(int x,int y){
        if(drag>=20){
            int px=x+(drag==20||drag==21?timeX(requestedEdge)-origin.X:0);
            cursor=clamp((px-38.)/(W-76)*plan.duration,0.,plan.duration);
            if(drag==20)cursor=plan.start=min(cursor,plan.end-.01);
            if(drag==21)cursor=plan.end=max(cursor,plan.start+.01);
            seek();repaint();return;
        }
        int dx=MulDiv(x-origin.X,plan.w(),frame.Width),dy=MulDiv(y-origin.Y,plan.h(),frame.Height);
        auto snap=[](int value,int maxVal,int pixels,int total){
            value=clamp(value,0,maxVal);
            for(int dest:{0,maxVal,maxVal/2})if(abs(value-dest)*double(pixels)<4*total)return dest;
            return value;
        };
        if(drag==16){
            plan.box.X=snap(initial.X+dx,plan.w()-initial.Width,frame.Width,plan.w());
            plan.box.Y=snap(initial.Y+dy,plan.h()-initial.Height,frame.Height,plan.h());
        }else{
            int sx=drag&1?-1:drag&2?1:0,sy=drag&4?-1:drag&8?1:0;
            int ax=initial.X+(sx<0?initial.Width:sx?0:initial.Width/2);
            int ay=initial.Y+(sy<0?initial.Height:sy?0:initial.Height/2);
            int w=initial.Width,hg=initial.Height;
            if(sx)w=sx*(snap(ax+sx*w+dx,plan.w(),frame.Width,plan.w())-ax);
            if(sy)hg=sy*(snap(ay+sy*hg+dy,plan.h(),frame.Height,plan.h())-ay);
            if(ratio&&sx&&sy&&abs(dy)>abs(dx))w=int(min(double(plan.w()),max(0,hg)*aspect()));
            fitBox(max(unit(),w),max(unit(),hg),ax,ay,sx,sy);
        }
        repaint();
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
        if(m==Protocol::ScrubReady){
            Pic p;
            {lock_guard<mutex> lock(guard);if(!ready||stopping)return 0;p=std::move(latest);ready=false;}
            miss=!p;
            if(p){plan.orient(p);preview=std::move(p);scaled.reset();}
            repaint();return 0;
        }
        if(m==WM_KEYDOWN&&w==VK_RETURN){click(6);return 0;}
        if(m==WM_LBUTTONDBLCLK&&handle(x,y)){click(6);return 0;}
        if(m==WM_LBUTTONDOWN){
            drag=handle(x,y);
            if(plan.duration&&abs(y-(H-96))<=16){
                int left=timeX(plan.start),right=timeX(plan.end);
                drag=abs(x-left+4)<11&&x<=(left+right)/2?20:abs(x-right-4)<11?21:22;
            }
            if(drag){
                SetCapture(h);origin={x,y};initial=plan.box;
                requestedEdge=drag==20?plan.start:plan.end;
                if(drag==22)move(x,y);else repaint();
                return 0;
            }
        }
        if(m==WM_CAPTURECHANGED){drag=0;repaint();}
        if(m==WM_LBUTTONUP&&drag){
            bool timeline=drag>=20;
            move(x,y);drag=0;ReleaseCapture();
            if(timeline&&plan.nativePreview)seek();
            repaint();return 0;
        }
        if(m==WM_MOUSEMOVE){
            if(drag)move(x,y);
            int a=drag?drag:handle(x,y);
            if(a||plan.duration&&abs(y-(H-96))<16){
                SetCursor(LoadCursor(nullptr,a==16?IDC_SIZEALL:a==5||a==10?IDC_SIZENWSE:a==6||a==9?IDC_SIZENESW:a==4||a==8?IDC_SIZENS:IDC_SIZEWE));return 0;
            }
        }
        return ToolView::message(m,w,l);
    }
    bool edit(Items files,CropPlan& result){
        require(!files.empty(),L"Select an image or video.");
        source=files.front();bool video=matchesType(source)==L"Video";
        require(!video||files.size()==1,L"Trim one video at a time.");
        if(!video)for(auto& file:files)require(matchesType(file)==L"Images",L"Select only images for a batch.");
        Transfer().run(L"Opening preview",[&]{
            CoInitializeEx(nullptr,COINIT_MULTITHREADED);
            struct End{~End(){CoUninitialize();}} end;
            if(video){plan.probe(source,scratch.root);preview=decode(0);}
            else{
                if(lower(source.extension().wstring())!=L".svg"&&(preview=wicLoad(source,&plan)))return;
                preview=load(source,true);plan.width=preview->GetWidth();plan.height=preview->GetHeight();
                plan.reset();plan.validate();
                double scale=min(1024./plan.width,768./plan.height);
                if(scale<1)preview=resizePic(preview,max(1,int(plan.width*scale)),max(1,int(plan.height*scale)));
            }
        });
        create(L"Oryn Crop",820,video?628:548);loop();
        if(accepted)result=plan;
        return accepted;
    }
};
