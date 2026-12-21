#pragma once
struct CutoutEditor:ToolView{
    Pic source,small,preview,backdrop;
    int w=0,hgt=0,mode=1,radius=18,background=0;
    Rect box;Point cursor{-100,-100},last;
    bool painting=false,accepted=false,trim=false;
    vector<BYTE> base,alpha;
    vector<vector<BYTE>> history;
    SubjectPoints points{-1,-1};
    bool extend=false,subtract=false;
    future<vector<BYTE>> task;
    Str toolName(int id)override{
        static const wchar_t* names[]={L"",L"Keep subject. Shift adds, right-click excludes",L"Erase",L"Restore",L"Feather edges",L"Trim transparent margins",L"Background",L"Undo (Ctrl+Z)",L"Keep all subjects",L"Apply",L"Smaller brush",L"Larger brush"};
        return id>0&&id<12?names[id]:L"";
    }
    void prepare(Pic original,Pic matte){
        source=original;
        double scale=min(1.,1024./max(original->GetWidth(),original->GetHeight()));
        w=max(1,int(original->GetWidth()*scale));hgt=max(1,int(original->GetHeight()*scale));
        small=resizePic(original,w,hgt);auto reduced=resizePic(matte,w,hgt);
        Matte::Pixels a(small,ImageLockModeRead),m(reduced,ImageLockModeRead);
        base.resize(w*hgt);
        for(int y=0;y<hgt;y++)for(int x=0;x<w;x++){
            int opacity=a.row(y)[4*x+3];
            base[y*w+x]=opacity?min(255,m.row(y)[4*x+3]*255/opacity):0;
        }
        alpha=base;
    }
    void saveState(){if(history.size()>=12)history.erase(history.begin());history.push_back(alpha);}
    // Retain the full-resolution matte outside the strokes, including fine hair.
    Pic touchUp(Pic matte){
        int width=matte->GetWidth(),height=matte->GetHeight();
        Pic out(matte->Clone(0,0,width,height,PixelFormat32bppARGB));
        require(out&&out->GetWidth()==width,L"Could not edit cutout.");
        Matte::Pixels src(source,ImageLockModeRead),dst(out,ImageLockModeRead|ImageLockModeWrite);
        for(int y=0;y<height;y++){
            float v=(y+.5f)*hgt/height-.5f;
            auto p=dst.row(y),s=src.row(y);
            for(int x=0;x<width;x++,p+=4,s+=4){
                float u=(x+.5f)*w/width-.5f;
                int a=Matte::sample(base,w,hgt,u,v),b=Matte::sample(alpha,w,hgt,u,v);
                if(a==b)continue;
                if(b<a)p[3]=BYTE((p[3]*b+a/2)/a);
                else{
                    if(!p[3])for(int c=0;c<3;c++)p[c]=s[c];
                    p[3]=BYTE(p[3]+(int(s[3])-p[3])*(b-a)/(255-a));
                }
            }
        }
        return out;
    }
    void refresh(){
        // The working mask is already pixel-aligned with the preview.
        if(!preview)preview=canvas(w,hgt);
        Matte::Pixels src(small,ImageLockModeRead),dst(preview,ImageLockModeWrite);
        for(int y=0;y<hgt;y++){
            auto p=src.row(y),q=dst.row(y);
            for(int x=0;x<w;x++,p+=4,q+=4){
                q[3]=BYTE((p[3]*alpha[y*w+x]+127)/255);
                for(int c=0;c<3;c++)q[c]=q[3]?p[c]:0;
            }
        }
        repaint();
    }
    void select(Point at,bool exclude){
        if(exclude&&points.x<0)return;
        extend=!exclude&&points.x>=0&&GetKeyState(VK_SHIFT)<0;
        int x=at.X*320/w,y=at.Y*320/hgt;
        subtract=exclude;
        SubjectPoints request{x,y};
        if(exclude){request.excludeX=points.x;request.excludeY=points.y;}
        else points=request;
        task=async(launch::async,[pic=small,p=request]{
            vector<BYTE> mask;DWORD code=1;
            Vision::paddle(pic,&code,nullptr,&mask,false,&p);
            return mask;
        });
        SetTimer(h,63,20,nullptr);repaint();
    }
    void finishSelection(){
        if(!task.valid()||task.wait_for(chrono::milliseconds(0))!=future_status::ready)return;
        KillTimer(h,63);auto m=task.get();repaint();
        require(m.size()==320*320,L"Could not select subject.");
        saveState();
        for(int y=0;y<hgt;y++)for(int x=0;x<w;x++){
            int i=y*w+x;auto value=BYTE((base[i]*Matte::sample(m,320,320,(x+.5f)*320/w-.5f,(y+.5f)*320/hgt-.5f)+127)/255);
            alpha[i]=subtract?min(alpha[i],BYTE(base[i]-value)):extend?max(alpha[i],value):value;
        }
        refresh();
    }
    void brush(Point at){
        int r=max(1,radius*w/max(1,box.Width)),dx=at.X-last.X,dy=at.Y-last.Y;
        int steps=1+max(abs(dx),abs(dy))/max(1,r/3);
        {
            Matte::Pixels rgb(small,ImageLockModeRead);
            for(int j=1;j<=steps;j++){
                int u=last.X+dx*j/steps,v=last.Y+dy*j/steps;
                auto center=rgb.row(v)+4*u;
                for(int y=max(0,v-r);y<=min(hgt-1,v+r);y++)for(int x=max(0,u-r);x<=min(w-1,u+r);x++){
                    float dist=hypotf(float(x-u),float(y-v))/r;if(dist>=1)continue;
                    auto px=rgb.row(y)+4*x;
                    int delta=max({abs(px[0]-center[0]),abs(px[1]-center[1]),abs(px[2]-center[2])});
                    float amount=min(1.f,(1-dist)*5);
                    if(dist>.22f&&GetKeyState(VK_SHIFT)>=0)amount*=clamp((105-delta)/75.f,0.f,1.f);
                    auto& a=alpha[y*w+x];a=BYTE(.5f+a+((mode==2?0:255)-a)*amount);
                }
            }
        }
        last=at;refresh();
    }
    void feather(){
        saveState();auto& original=history.back();
        for(int y=1;y+1<hgt;y++)for(int x=1;x+1<w;x++){
            int i=y*w+x,sum=0;
            for(int off:{-w,0,w})sum+=(off?1:2)*(original[i+off-1]+2*original[i+off]+original[i+off+1]);
            alpha[i]=BYTE((sum+8)/16);
        }
        refresh();
    }
    void paintBackground(Graphics& g,Rect area){
        if(!background)return;
        if(backdrop){
            double scale=max(double(area.Width)/backdrop->GetWidth(),double(area.Height)/backdrop->GetHeight());
            int a=max(area.Width,int(backdrop->GetWidth()*scale)),b=max(area.Height,int(backdrop->GetHeight()*scale));
            auto state=g.Save();g.SetClip(area);g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
            ImageAttributes attr;attr.SetWrapMode(WrapModeTileFlipXY);
            g.DrawImage(backdrop.get(),Rect(area.X+(area.Width-a)/2,area.Y+(area.Height-b)/2,a,b),0,0,backdrop->GetWidth(),backdrop->GetHeight(),UnitPixel,&attr);g.Restore(state);
        }else{SolidBrush fill(background==1?Color::White:Color::Black);g.FillRectangle(&fill,area);}
    }
    Pic result(){
        auto cut=Matte::composite(source,alpha,w,hgt,trim&&!background);
        if(!background)return cut;
        int a=cut->GetWidth(),b=cut->GetHeight();auto out=canvas(a,b);
        Graphics g(out.get());paintBackground(g,{0,0,a,b});g.DrawImage(cut.get(),0,0,a,b);return out;
    }
    void draw(Graphics& g)override{
        double s=min((W-24.)/w,(H-72.)/hgt);
        int a=max(1,int(w*s)),b=max(1,int(hgt*s));box={(W-a)/2,(H-56-b)/2,a,b};
        if(background)paintBackground(g,box);
        else{
            SolidBrush tile(Color(255,66,68,74)),alt(Color(255,53,55,62));
            g.FillRectangle(&alt,box);
            for(int j=0;j<b;j+=14)for(int i=(j/14%2)*14;i<a;i+=28)
                g.FillRectangle(&tile,box.X+i,box.Y+j,min(a-i,14),min(b-j,14));
        }
        drawMask(g);
        toolbar(g);
    }
    void drawMask(Graphics& g){
        auto state=g.Save();g.SetClip(box,CombineModeIntersect);
        if(mode==3){
            ImageAttributes attr;ColorMatrix m={};for(int i=0;i<5;i++)m.m[i][i]=i==3?.24f:1.f;
            attr.SetColorMatrix(&m);g.DrawImage(small.get(),box,0,0,w,hgt,UnitPixel,&attr);
        }
        g.DrawImage(preview.get(),box);
        if(mode!=1&&box.Contains(cursor)){
            Pen outline(Color::Black,3),fine(Color::White,1.5f);
            for(auto pen:{&outline,&fine})g.DrawEllipse(pen,cursor.X-radius,cursor.Y-radius,radius*2,radius*2);
        }
        g.Restore(state);
    }
    void toolbar(Graphics& g){
        if(task.valid()){text(g,L"Selecting subject…",{15,H-52,W-30,42},14,tint,true,true);return;}
        int icons[]={51,9,86,103,43,52,41,150};
        for(int i=0;i<8;i++){
            if(i==4&&background)continue;
            toolChip(*this,g,i+1,icons[i],{14+i*42,H-48,36,36},mode==i+1||(i==4&&trim)||(i==5&&background),3,false,true);
        }
        if(mode!=1){
            toolChip(*this,g,10,85,{W-228,H-48,36,36},false,3,false,true);
            text(g,to_wstring(radius*2)+L" px",{W-191,H-48,66,36},13,muted,false,true);
            toolChip(*this,g,11,86,{W-124,H-48,36,36},false,3,false,true);
        }
        toolChip(*this,g,9,87,{W-55,H-48,36,36},true,3,false,true);
    }
    void click(int id)override{
        if(task.valid())return;
        if(id>=1&&id<=3)mode=id;
        if(id==4)feather();
        if(id==5)trim=!trim;
        if(id==6){
            auto menu=CreatePopupMenu();int i=0;
            for(auto title:{L"Transparent",L"White",L"Black",L"Blur original",L"Choose image…"}){
                AppendMenuW(menu,MF_STRING|(background==i?MF_CHECKED:0),i+1,title);i++;
            }
            POINT pt;GetCursorPos(&pt);int n=OrynMenu::show(menu,h,pt)-1;DestroyMenu(menu);
            if(n<0)return;
            Pic pic;
            if(n==3)pic=resizePic(small,max(1,w/28),max(1,hgt/28));
            if(n==4){
                auto files=pick(false,true,L"Choose a background",h);
                if(files.empty())return;pic=load(files.front(),true);
            }
            background=n;backdrop=pic;
        }
        if(id==7&&!history.empty()){alpha=move(history.back());history.pop_back();points={-1,-1};refresh();}
        if(id==8){saveState();alpha=base;points={-1,-1};refresh();}
        if(id==9){accepted=true;close();return;}
        if(id==10||id==11)radius=clamp(radius+(id==10?-3:3),2,100);
        repaint();
    }
    LRESULT message(UINT m,WPARAM wp,LPARAM lp)override{
        track(m,lp,wp);
        if(m==WM_GETMINMAXINFO){((MINMAXINFO*)lp)->ptMinTrackSize={px(600),px(360)};return 0;}
        if(m==WM_TIMER&&wp==63){finishSelection();return 0;}
        if(m==WM_CAPTURECHANGED)painting=false;
        if(!task.valid()){
            if(m==WM_KEYDOWN&&wp=='Z'&&GetKeyState(VK_CONTROL)<0&&!painting){click(7);return 0;}
            if(m==WM_MOUSEWHEEL&&mode!=1){click(GET_WHEEL_DELTA_WPARAM(wp)>0?11:10);return 0;}
            if(m==WM_LBUTTONUP&&painting){painting=false;ReleaseCapture();return 0;}
            if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN){
                cursor={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
                if(mode!=1)repaint();
                if(box.Contains(cursor)){
                    SetCursor(LoadCursor(nullptr,IDC_CROSS));
                    Point at((cursor.X-box.X)*w/box.Width,(cursor.Y-box.Y)*hgt/box.Height);
                    if(mode==1&&m!=WM_MOUSEMOVE)select(at,m==WM_RBUTTONDOWN);
                    if(mode!=1&&m==WM_LBUTTONDOWN){saveState();SetCapture(h);painting=true;last=at;}
                    if(painting)brush(at);
                }
            }
        }
        return View::message(m,wp,lp);
    }
    Pic edit(Pic original,Pic matte){
        prepare(original,matte);refresh();
        create(L"Kitski Cutout",800,556,false,0,0,true,L"Window.Cutout",600,360);loop();
        return accepted?result():Pic{};
    }
};
