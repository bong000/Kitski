#pragma once
// The editor owns page references only. PDFium imports original pages on export.
struct PageEditor:ToolView{
    using Sheet=Conversion::Sheet;
    using Order=vector<Sheet>;
    Conversion& job;
    Order& pages;
    vector<Order> past,future;
    vector<int> counts;
    map<pair<int,int>,Pic> thumbs;
    unique_ptr<PDF::Doc> doc;
    int source=-1,scroll=0,anchor=-1,down=-1,x0=0,y0=0,slot=-1;
    bool accepted=false,dragging=false,scrolling=false,signing=false;
    int focus=-1;
    Pic large;
    bool onlySelected=false;
    // One outstanding PDFium operation. Drain it before opening a second
    // document on the UI thread or releasing the editor's cached document.
    std::future<Pic> rendering;
    pair<int,int> renderingKey{};
    void collectThumb(){
        if(!rendering.valid())return;
        thumbs[renderingKey]=rendering.get();
    }
    static constexpr const wchar_t* formats[]={L"PDF",L"Split",L"Searchable",L"Compress",L"PNG",L"JPG",L"Text"};
    static constexpr const wchar_t* labels[]={L"PDF",L"Split PDF",L"Searchable PDF",L"Compress PDF",L"PNG images",L"JPEG images",L"Plain text"};
    int target()const{
        if(focus>=0)return focus;
        for(int i=0;i<int(pages.size());++i)if(pages[i].selected)return i;
        return min(int(pages.size())-1,scroll/row*cols());
    }
    Pic renderPage(int at){
        collectThumb();
        auto& p=pages.at(at);
        auto pic=PDF::Doc(job.files[p.file]).render(p.page,1800);
        if(p.turns)pic->RotateFlip(RotateFlipType(p.turns));
        return pic;
    }
    void inspect(int index){
        if(index<0){focus=-1;large.reset();repaint();return;}
        index=min(index,int(pages.size())-1);
        large=renderPage(index);focus=index;
        scroll=clamp(index/cols()*row,0,limit());repaint();
    }
    void sign(){
        if(signing)return;
        signing=true;
        struct Resume {bool& flag;~Resume(){flag=false;}} resume{signing};
        int i=target();auto& p=pages[i];
        hideTip();
        collectThumb();
        SignPad pad;pad.start({job.files[p.file]});if(!pad.ok)return;
        Placement view;
        if(p.mark&&p.mark->turns==p.turns)view.spot=p.mark->spot;
        if(!view.placePage(large?large:renderPage(i),pad.sig))return;
        remember();p.mark=make_shared<Conversion::Mark>(Conversion::Mark{pad.sig,view.spot,p.turns});repaint();
    }
    void drawMark(Graphics& g,const Sheet& p,Pic pic,Rect box,int turns){
        if(!p.mark||!pic)return;
        auto& mark=*p.mark;
        double scale=min(double(box.Width)/pic->GetWidth(),double(box.Height)/pic->GetHeight());
        int w=int(scale*pic->GetWidth()),h=int(scale*pic->GetHeight());
        auto state=g.Save();g.TranslateTransform(float(box.X+box.Width/2),float(box.Y+box.Height/2));
        g.RotateTransform(90.f*turns);if(turns%2)swap(w,h);
        int width=max(1,int(mark.spot.width*w));
        g.DrawImage(mark.image.get(),int(w*(mark.spot.x-.5)),int(h*(mark.spot.y-.5)),width,max(1,int(width*mark.image->GetHeight()/mark.image->GetWidth())));
        g.Restore(state);
    }
    void chooseFormat(){
        auto menu=CreatePopupMenu();
        for(int i=0;i<7;++i)AppendMenuW(menu,MF_STRING|(job.pdfMode==formats[i]?MF_CHECKED:0),i+1,labels[i]);
        POINT pt{px(W-309),px(H-50+header)};ClientToScreen(h,&pt);
        int id=OrynMenu::show(menu,h,pt);DestroyMenu(menu);
        if(id>0&&id<=7){job.pdfMode=formats[id-1];if(job.pdfMode==L"Split"){inspect(-1);onlySelected=false;}repaint();}
    }
    explicit PageEditor(Conversion& c):job(c),pages(c.layout){}
    int cols()const{return max(1,(W-24)/156);}
    int width()const{return max(1,(W-24)/cols());}
    static constexpr int row=200,top=52;
    int limit()const{return max(0,((int(pages.size())+cols()-1)/cols())*row-H+top+48);}
    Rect tile(int i)const{return {12+i%cols()*width(),top+i/cols()*row-scroll,width(),row};}
    void reset(){anchor=-1;onlySelected=false;scroll=clamp(scroll,0,limit());repaint();}
    void remember(){
        if(past.size()>=32)past.erase(past.begin());
        past.push_back(pages);future.clear();
    }
    void history(vector<Order>& from,vector<Order>& to){
        if(from.empty())return;
        to.push_back(move(pages));pages=move(from.back());from.pop_back();reset();
    }
    void append(const Items& paths,bool extra){
        collectThumb();
        Order added;vector<int> sizes;
        for(auto& path:paths){
            require(matchesType(path)==L"PDF",L"Choose PDF files.");
            int n=PDF::Doc(path).count();
            require(n>0&&pages.size()+added.size()+n<=50000,L"Choose PDFs with 1 to 50,000 pages in total.");
            for(int p=0;p<n;p++)added.push_back({int(counts.size()+sizes.size()),p});
            sizes.push_back(n);
        }
        if(extra){
            remember();job.files.insert(job.files.end(),paths.begin(),paths.end());
            for(auto& p:pages)p.selected=false;
            for(auto& p:added)p.selected=true;
        }
        counts.insert(counts.end(),sizes.begin(),sizes.end());
        pages.insert(pages.end(),added.begin(),added.end());
        if(extra){scroll=limit();reset();}
    }
    int selected()const{return int(count_if(pages.begin(),pages.end(),[](auto p){return p.selected;}));}
    void drop(int at){
        Order rest,group;int pos=0;
        for(int i=0;i<int(pages.size());++i){
            if(pages[i].selected)group.push_back(pages[i]);
            else{rest.push_back(pages[i]);if(i<at)pos++;}
        }
        remember();rest.insert(rest.begin()+pos,group.begin(),group.end());pages=move(rest);reset();
    }
    Str toolName(int id)override{
        switch(id){
        case 1:return L"Add PDFs";
        case 2:return L"Undo (Ctrl+Z)";
        case 3:return L"Redo (Ctrl+Y)";
        case 4:return L"Rotate clockwise (R)";
        case 5:return L"Duplicate (Ctrl+D)";
        case 6:return L"Remove (Delete)";
        case 7:return L"Keep selected pages only";
        case 8:return L"Save an edited copy (Ctrl+S)";
        case 9:return L"Export format";
        case 10:return focus>=0?L"Page grid (Esc)":L"View page (Enter)";
        case 11:return L"Place signature";
        case 12:return L"Previous page (Left)";
        case 13:return L"Next page (Right)";
        case 14:return L"Export selected pages only";
        }
        if(id>=60000)return L"Toggle split before this page";
        if(id>=100&&id-100<int(pages.size())){
            auto p=pages[id-100];return job.files[p.file].filename().wstring()+L"   "+to_wstring(p.page+1);
        }
        return {};
    }
    void draw(Graphics& g)override{
        int n=selected();
        text(g,job.files.front().filename().wstring(),{19,3,max(1,W-416),40},16,ink,true);
        toolChip(*this,g,10,focus>=0?154:113,{W-393,5,36,36},false,3,false,true);
        toolChip(*this,g,11,153,{W-351,5,36,36},false,3,false,true);
        if(focus>=0){
            toolChip(*this,g,12,80,{W-205,5,36,36},false,3,false,true);
            text(g,to_wstring(focus+1)+L" / "+to_wstring(pages.size()),{W-166,5,102,36},13,muted,false,true);
            toolChip(*this,g,13,81,{W-58,5,36,36},false,3,false,true);
            Rect box(14,top,W-28,H-top-55);fit(g,large,box);
            auto& p=pages[focus];if(p.mark)drawMark(g,p,large,box,p.turns-p.mark->turns);
        }else{
        int buttons[]={86,41,42,150,22,33,152};
        for(int i=0;i<7;i++){
            bool on=i==0||i==1&&!past.empty()||i==2&&!future.empty()||i>=3&&n>0&&(i<5||n<int(pages.size()));
            if(on)toolChip(*this,g,i+1,buttons[i],{W-306+i*42,5,36,36},false,3,false,true);
            else{
                toolChip(*this,g,-2,buttons[i],{W-306+i*42,5,36,36},false,3,true,true);
                hits.pop_back();
            }
        }
        int bottom=H-48;
        SolidBrush paper(Color(24,0,0,0));g.FillRectangle(&paper,0,top-4,W,max(1,bottom-top+4));
        auto state=g.Save();g.SetClip(Rect(0,top-4,W,max(1,bottom-top+4)));
        int first=scroll/row*cols(),last=min(int(pages.size()),first+((max(H,1)/row)+2)*cols());
        bool missing=false;
        for(int i=first;i<last;i++){
            auto r=tile(i);auto p=pages[i];
            if(r.Y>=bottom)break;
            hits.emplace_back(Rect(r.X,max(top-4,r.Y),r.Width,min(bottom,r.GetBottom())-max(top-4,r.Y)),100+i);
            auto key=make_pair(p.file,p.page);
            auto it=thumbs.find(key);
            if(it==thumbs.end())missing=true;
            else if(it->second){
                auto save=g.Save();g.TranslateTransform(float(r.X+r.Width/2),float(r.Y+86));g.RotateTransform(90.f*p.turns);
                int a=r.Width/2-16,b=74;if(p.turns%2)swap(a,b);
                fit(g,it->second,{-a,-b,2*a,2*b});
                if(p.mark)drawMark(g,p,it->second,{-a,-b,2*a,2*b},-p.mark->turns);
                g.Restore(save);
            }else text(g,L"Unavailable",{r.X,r.Y+60,r.Width,40},12,muted,false,true);
            if(p.selected||hover==100+i){
                Pen edge(p.selected?tint:muted,p.selected?2.f:1.f);
                g.DrawRectangle(&edge,r.X+8,r.Y+5,r.Width-16,row-11);
            }
            text(g,to_wstring(i+1),{r.X,r.Y+161,r.Width,30},13,p.selected?tint:muted,p.selected,true);
        }
        if(job.pdfMode==L"Split")for(int i=max(1,first);i<last;i++){
            auto r=tile(i);int y=r.Y+86;
            if(y<top||y>=bottom)continue;
            bool active=pages[i].splitBefore||hover==60000+i;
            Pen line(active?tint:muted,active?2.f:1.f);line.SetDashStyle(DashStyleDash);
            g.DrawLine(&line,r.X,y-65,r.X,y-12);g.DrawLine(&line,r.X,y+12,r.X,y+65);
            toolChip(*this,g,60000+i,active?85:86,{r.X-11,y-11,22,22},active,3,true,true);
        }
        if(missing&&!dragging&&!closing&&!pending&&h&&!rendering.valid()){pending=true;PostMessageW(h,loadThumb,0,0);}
        if(slot>=0){
            auto r=tile(min(slot,int(pages.size())-1));int x=slot==int(pages.size())?r.GetRight():r.X;
            Pen edge(tint,3);g.DrawLine(&edge,x,r.Y+8,x,r.Y+row-8);
            if(down>=0&&down<int(pages.size())){
                auto p=pages[down];auto it=thumbs.find({p.file,p.page});
                if(it!=thumbs.end()&&it->second){
                    auto save=g.Save();g.TranslateTransform(float(x0+34),float(y0+31));
                    g.RotateTransform(90.f*p.turns-5);
                    fit(g,it->second,{-25,-25,50,50});g.Restore(save);
                    if(n>1){
                        SolidBrush disk(tint);g.FillEllipse(&disk,x0+43,y0+36,26,26);
                        text(g,to_wstring(n),{x0+43,y0+36,26,26},11,bg,true,true);
                    }
                }
            }
        }
        if(limit()>0){
            int len=max(18,(bottom-top)*(bottom-top)/(bottom-top+limit()));
            roundBox(g,{W-6,top+(bottom-top-len)*scroll/limit(),3,len},1,muted);
        }
        g.Restore(state);
        }
        int bottom=H-48;
        bool split=job.pdfMode==L"Split";
        Str status=to_wstring(pages.size())+(pages.size()==1?L" page":L" pages");
        if(split){
            int cuts=count_if(pages.begin()+1,pages.end(),[](auto& p){return p.splitBefore;});
            status+=cuts?L"    "+to_wstring(cuts+1)+L" files":L"    One file per page";
        }else if(n&&n<int(pages.size())){
            status=onlySelected?to_wstring(n)+L" selected only":status+L"    "+to_wstring(n)+L" selected";
            hits.emplace_back(Rect(12,bottom,184,46),14);
        }
        text(g,status,{19,bottom,W-328,46},13,onlySelected||hover==14?tint:muted);
        for(int i=0;i<7;i++)if(job.pdfMode==formats[i])
            text(g,labels[i],{W-297,bottom,125,46},14,hover==9?tint:ink,false,true);
        Pen arrow(hover==9?tint:muted,1.5f);
        softGlyph(g,arrow,{{W-168,bottom+21},{W-163,bottom+26},{W-158,bottom+21}});
        hits.emplace_back(Rect(W-300,bottom,158,46),9);
        text(g,job.pdfMode==L"Compress"?L"Preview":split?L"Split":L"Save copy",{W-136,bottom,83,46},14,tint,true,true);
        toolChip(*this,g,8,21,{W-58,bottom+5,36,36},true,3,false,true);
        hits.emplace_back(Rect(W-130,bottom,112,46),8);
    }
    static constexpr UINT loadThumb=WM_APP+704;
    bool pending=false;
    void nextThumb(){
        pending=false;if(closing||dragging||focus>=0)return;
        int first=scroll/row*cols();
        for(int i=first;i<int(pages.size())&&tile(i).Y<H-48;i++){
            auto p=pages[i];auto key=make_pair(p.file,p.page);
            if(thumbs.count(key))continue;
            if(thumbs.size()>=max(48,cols()*(H/row+3))){
                map<pair<int,int>,Pic> visible;
                for(int j=first;j<int(pages.size())&&tile(j).Y<H-48;j++){
                    auto k=make_pair(pages[j].file,pages[j].page);
                    if(thumbs.count(k))visible[k]=thumbs[k];
                }
                thumbs.swap(visible);
            }
            if(rendering.valid())return;
            renderingKey=key;
            rendering=async(launch::async,[this,key,path=job.files[p.file],width=clamp(px(156),160,360)]()->Pic{
                try{
                    if(source!=key.first){doc=make_unique<PDF::Doc>(path);source=key.first;}
                    return doc->render(key.second,width);
                }catch(...){return {};}
            });
            if(!h||!SetTimer(h,704,16,nullptr)){collectThumb();repaint();}
            return;
        }
    }
    void click(int id)override{
        if(id>=60000&&id-60000<int(pages.size())){remember();auto& p=pages[id-60000];p.splitBefore=!p.splitBefore;repaint();return;}
        if(id==9){chooseFormat();return;}
        if(id==10){inspect(focus>=0?-1:target());return;}
        if(id==11){sign();return;}
        if(id==12||id==13){inspect(max(0,focus+(id==12?-1:1)));return;}
        if(id==14){onlySelected=!onlySelected;repaint();return;}
        if(id==8){
            job.comparePage=target();
            if(onlySelected&&selected()&&job.pdfMode!=L"Split"){
                job.comparePage=0;pages.erase(remove_if(pages.begin(),pages.end(),[](auto& p){return !p.selected;}),pages.end());
            }
            accepted=true;close();return;
        }
        if(id==1){auto paths=pick(false,false,L"Add PDFs",h);if(!paths.empty())append(paths,true);return;}
        if(id==2){history(past,future);return;}
        if(id==3){history(future,past);return;}
        int n=selected();
        if(!n||id<4||id>7||(id>=6&&n==int(pages.size()))||(id==5&&pages.size()+n>50000))return;
        remember();
        if(id==4){for(auto& p:pages)if(p.selected)p.turns=(p.turns+1)%4;}
        else if(id==5){
            Order copies;int pos=0;
            for(int i=0;i<int(pages.size());i++)if(pages[i].selected){
                copies.push_back(pages[i]);pages[i].selected=false;pos=i+1;
            }
            pages.insert(pages.begin()+pos,copies.begin(),copies.end());
        }else pages.erase(remove_if(pages.begin(),pages.end(),[id](auto p){return p.selected==(id==6);}),pages.end());
        reset();
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(signing){
            if(m==WM_DROPFILES){DragFinish((HDROP)w);return 0;}
            if(m==WM_CLOSE||m==WM_KEYDOWN||(m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST)||m==loadThumb){
                if(m==loadThumb)pending=false;
                return 0;
            }
        }
        if(m==WM_GETMINMAXINFO){((MINMAXINFO*)l)->ptMinTrackSize={px(532),px(350)};return 0;}
        if(m==loadThumb){nextThumb();return 0;}
        if(m==WM_TIMER&&w==704){
            if(rendering.valid()&&rendering.wait_for(chrono::milliseconds(0))!=future_status::ready)return 0;
            KillTimer(h,704);collectThumb();repaint();return 0;
        }
        track(m,l,w);
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l),i=hit(x,y)-100;
        bool ctrl=GetKeyState(VK_CONTROL)<0;
        if(m==WM_DROPFILES){
            HDROP handle=(HDROP)w;Items paths;
            UINT count=DragQueryFileW(handle,0xffffffff,nullptr,0);
            for(UINT j=0;j<count&&j<50000;j++){
                vector<wchar_t> name(DragQueryFileW(handle,j,nullptr,0)+1);
                if(DragQueryFileW(handle,j,name.data(),UINT(name.size())))paths.emplace_back(name.data());
            }
            DragFinish(handle);if(!paths.empty()&&down<0){inspect(-1);append(paths,true);}return 0;
        }
        if(focus>=0){
            if(m==WM_KEYDOWN&&w==VK_ESCAPE){inspect(-1);return 0;}
            if(m==WM_MOUSEWHEEL){click(GET_WHEEL_DELTA_WPARAM(w)>0?12:13);return 0;}
            if(m==WM_KEYDOWN){
                if(w==VK_LEFT||w==VK_RIGHT)click(w==VK_LEFT?12:13);
                if(ctrl&&w=='S')click(8);
                return 0;
            }
            return View::message(m,w,l);
        }
        if(m==WM_LBUTTONDBLCLK&&i>=0&&i<int(pages.size())){inspect(i);return 0;}
        if(m==WM_KEYDOWN&&w==VK_RETURN&&down<0){inspect(target());return 0;}
        if(m==WM_SIZE){auto result=View::message(m,w,l);scroll=clamp(scroll,0,limit());repaint();return result;}
        if(m==WM_MOUSEWHEEL){scroll=clamp(scroll-GET_WHEEL_DELTA_WPARAM(w)*row/240,0,limit());repaint();return 0;}
        if(m==WM_KEYDOWN&&down<0){
            if(ctrl&&w=='A'){for(auto& p:pages)p.selected=true;repaint();return 0;}
            int id=ctrl?(w=='Z'?2:w=='Y'?3:w=='D'?5:w=='S'?8:0):w==VK_DELETE?6:w=='R'?4:0;
            if(id){click(id);return 0;}
        }
        if(m==WM_LBUTTONDOWN&&i>=0&&i<int(pages.size())){
            onlySelected=false;
            if(GetKeyState(VK_SHIFT)<0&&anchor>=0){
                for(int j=0;j<int(pages.size());j++)pages[j].selected=j>=min(anchor,i)&&j<=max(anchor,i);
            }else{
                if(ctrl)pages[i].selected=!pages[i].selected;
                else if(!pages[i].selected){for(auto& p:pages)p.selected=false;pages[i].selected=true;}
                anchor=i;
            }
            if(pages[i].selected){down=i;x0=x;y0=y;SetCapture(h);}
            repaint();return 0;
        }
        if(m==WM_CAPTURECHANGED){down=slot=-1;dragging=scrolling=false;KillTimer(h,72);repaint();}
        if(down>=0&&(m==WM_MOUSEMOVE||(m==WM_TIMER&&w==72))){
            if(m==WM_TIMER){x=x0;y=y0;scroll=clamp(scroll+(y<top+20?-24:24),0,limit());}
            if(!dragging&&abs(x-x0)+abs(y-y0)<5)return 0;
            dragging=true;x0=x;y0=y;
            if(y<top+20||y>H-68){if(!scrolling)scrolling=SetTimer(h,72,32,nullptr)!=0;}
            else if(scrolling){KillTimer(h,72);scrolling=false;}
            slot=min(int(pages.size()),max(0,y-top+scroll)/row*cols()+clamp((x-12+width()/2)/width(),0,cols()));
            SetCursor(LoadCursor(nullptr,IDC_SIZEALL));repaint();return 0;
        }
        if(down>=0&&m==WM_LBUTTONUP){
            if(dragging&&slot>=0&&x>=0&&x<W&&y>=0&&y<H)drop(slot);
            else if(!dragging&&!ctrl&&GetKeyState(VK_SHIFT)>=0){for(auto& p:pages)p.selected=false;pages[down].selected=true;}
            ReleaseCapture();repaint();return 0;
        }
        return View::message(m,w,l);
    }
    bool edit(Str entry=L"Pages"){
        append(job.files,false);
        if(entry==L"Rotate")for(auto& p:pages)p.selected=true;
        if(entry==L"Split"||entry==L"Searchable"||entry==L"Text"||entry==L"PNG"||entry==L"JPG")job.pdfMode=entry;
        if(entry==L"CompressPDF"||entry==L"Compress")job.pdfMode=L"Compress";
        create(L"Kitski PDF",824,536,false,0,0,true,L"Window.PDF",532,350);DragAcceptFiles(h,TRUE);loop();collectThumb();return accepted;
    }
};
