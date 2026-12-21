#pragma once
struct Choices:ToolView{
    Str toolName(int id)override{
        if(id<0||id>=int(rows.size()))return {};
        auto& title=rows[id].first;auto split=title.find(L"    Ctrl+");
        return title.substr(0,split)+L" ("+(split==Str::npos?L"Enter":title.substr(split+4))+L")";
    }
    vector<pair<Str,int>> rows;int selected=-1,cursor=0;Str caption;optional<Color> swatch;
    void draw(Graphics& g)override{
        if(swatch)roundBox(g,{15,12,26,26},4,*swatch);
        text(g,caption,{swatch?50:16,4,W-(swatch?64:30),42},14,muted);
        for(int i=0;i<int(rows.size());i++){
            Rect r(8,46+i*39,W-16,38);
            if(look.highlight&&cursor==i){
                SolidBrush wash(Color(20,tint.GetR(),tint.GetG(),tint.GetB()));
                g.FillRectangle(&wash,r);
                Pen mark(tint,2);mark.SetStartCap(LineCapRound);mark.SetEndCap(LineCapRound);
                g.DrawLine(&mark,r.X+1,r.Y+10,r.X+1,r.Y+28);
            }
            toolChip(*this,g,i,rows[i].second,{14,r.Y+2,32,34},false,3,false,true);
            hits.emplace_back(r,i);
            auto& title=rows[i].first;
            auto split=title.find(L"    Ctrl+");
            text(g,title.substr(0,split),{54,r.Y,W-(split==Str::npos?68:138),38},15,i==cursor?tint:ink,i==cursor);
            if(split!=Str::npos)text(g,title.substr(split+4),{W-82,r.Y,66,38},13,muted,false,true);
        }
    }
    void click(int id)override{selected=id;close();}
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        track(m,l,w);
        if(m==WM_MOUSEMOVE){int i=hit(GET_X_LPARAM(l),GET_Y_LPARAM(l));if(i>=0&&i!=cursor){cursor=i;repaint();}}
        if(m==WM_KEYDOWN&&(w==VK_UP||w==VK_DOWN)){cursor=(cursor+rows.size()+(w==VK_UP?-1:1))%rows.size();repaint();return 0;}
        if(m==WM_KEYDOWN&&w==VK_RETURN){click(cursor);return 0;}
        return View::message(m,w,l);
    }
    int choose(Str title,Str summary,vector<pair<Str,int>> options){
        caption=summary;rows=std::move(options);require(!rows.empty(),L"No actions available.");
        create(L"Kitski "+title,322,54+39*rows.size());loop();return selected;
    }
};
static Str compressionPreset(Str summary){
    int n=Choices().choose(L"Compress",summary,
        {{L"University     2 MB",21},{L"Discord     10 MB",21},{L"Email     20 MB",21},{L"Custom size",87}});
    require(n>=0,L"");
    if(n==3)return Prompt().ask(L"Maximum MB per file",L"5");
    return n==0?L"2":n==1?L"10":L"20";
}
static Str compressionTarget(Path src){
    return compressionPreset(src.filename().wstring()+L"    "+sizeText(fs::file_size(src)));
}
struct Compare:View{
    Pic left,right;Str a,b;int cut=440;
    Pic previews[2];
    int cacheW=0,cacheH=0;
    void prepare(Rect area){
        int w=px(area.Width),h=px(area.Height);
        if(cacheW==w&&cacheH==h)return;
        for(int i=0;i<2;i++){
            auto image=i?right:left;
            double scale=min(double(w)/image->GetWidth(),double(h)/image->GetHeight());
            previews[i]=resizePic(image,max(1,int(image->GetWidth()*scale)),max(1,int(image->GetHeight()*scale)));
        }
        cacheW=w;cacheH=h;
    }
    void draw(Graphics& g)override{
        text(g,a,{14,2,W/2-20,38},14);text(g,b,{W/2+12,2,W/2-24,38},14,tint);
        Rect area(0,42,W,H-42);SolidBrush dark(Color(255,12,14,16));
        // Resize each image once at monitor resolution. A drag only
        // changes the clipping boundary, not the underlying bitmaps.
        prepare(area);
        g.FillRectangle(&dark,area);
        for(int i=0;i<2;i++){
            auto state=g.Save();
            g.SetClip(Rect(i?cut:0,42,i?W-cut:cut,H-42));
            g.SetInterpolationMode(InterpolationModeNearestNeighbor);
            g.SetPixelOffsetMode(PixelOffsetModeHalf);
            auto& p=previews[i];
            float w=p->GetWidth()*96.f/viewDpi,h=p->GetHeight()*96.f/viewDpi;
            g.DrawImage(p.get(),(W-w)*.5f,area.Y+(area.Height-h)*.5f,w,h);
            g.Restore(state);
        }
        Pen edge(ink,2);g.DrawLine(&edge,cut,42,cut,H);
        roundBox(g,{cut-18,H/2,36,26},6,bg);text(g,L"‹   ›",{cut-18,H/2,36,24},17,ink,true,true);
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_LBUTTONDOWN)SetCapture(h);
        if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN){SetCursor(LoadCursor(nullptr,IDC_SIZEWE));if(w&MK_LBUTTON){cut=clamp(int(GET_X_LPARAM(l)),0,W);repaint();}return 0;}
        if(m==WM_LBUTTONUP){ReleaseCapture();return 0;}
        if(m==WM_KEYDOWN&&(w==VK_LEFT||w==VK_RIGHT)){cut=clamp(cut+(w==VK_LEFT?-12:12),0,W);repaint();return 0;}
        return View::message(m,w,l);
    }
    void start(const Items& paths){
        require(paths.size()==2,L"Select two images.");left=load(paths[0]);right=load(paths[1]);
        a=paths[0].filename().wstring();b=paths[1].filename().wstring();create(L"Kitski Compare",880,558,false,0,0,true,L"Window.Compare",470,300);loop();
    }
};
static Str replaceAll(Str s,const Str& from,const Str& to){
    if(from.empty())return s;
    size_t i=0;while((i=s.find(from,i))!=Str::npos){s.replace(i,from.size(),to);i+=to.size();require(s.size()<32768,L"Name too long.");}return s;
}
static Str today(){
    SYSTEMTIME t;GetLocalTime(&t);wchar_t date[24];swprintf(date,24,L"%04d-%02d-%02d",t.wYear,t.wMonth,t.wDay);return date;
}
static Str plannedStem(const Path& p,int index,const Str& pattern,const Str& from,const Str& to,int casing){
    auto no=to_wstring(index+1);if(no.size()<2)no=L"0"+no;
    Str name=replaceAll(replaceAll(replaceAll(pattern,L"{date}",today()),L"{n}",no),L"{name}",replaceAll(p.stem().wstring(),from,to));
    if(casing==1)name=lower(name);
    if(casing==2)CharUpperBuffW(name.data(),DWORD(name.size()));
    return name;
}
static Items renamePlan(const Items& src,Str pattern,Str from,Str to,int casing,const map<int,Str>& overrides={}){
    Items dest;set<Str> seen;
    for(auto& p:src){
        require(!fs::is_directory(p),L"Choose files, not folders.");
        int index=int(dest.size());
        auto it=overrides.find(index);
        Str name=it==overrides.end()?plannedStem(p,index,pattern,from,to,casing):it->second;
        require(!name.empty()&&name.back()!=L'.'&&name.back()!=L' '&&name.find_first_of(L"\\/:*?\"<>|\r\n")==Str::npos,L"Invalid filename");
        auto f=p.parent_path()/(name+p.extension().wstring());
        require(f.filename().wstring().size()<=255&&seen.insert(lower(f.wstring())).second,L"Duplicate or long filename");
        if(lower(p.wstring())!=lower(f.wstring()))require(!fs::exists(f),L"Already exists: "+f.filename().wstring());
        dest.push_back(f);
    }
    return dest;
}
static void moveBatch(const Items& src,const Items& dst){
    size_t i=0;
    for(;i<src.size();i++){
        if(src[i].native()==dst[i].native())continue;
        if(!MoveFileW(src[i].c_str(),dst[i].c_str())){
            bool restored=true;
            while(i){--i;if(src[i].native()!=dst[i].native()&&!MoveFileW(dst[i].c_str(),src[i].c_str()))restored=false;}
            throw Str(restored?L"Rename failed. No changes kept.":L"Some files moved. Check the folder before continuing.");
        }
    }
}
struct Batch:ToolView{
    HFONT editFont=nullptr;

    ~Batch(){
        if(h&&IsWindow(h))DestroyWindow(h);
        if(editFont)DeleteObject(editFont);

    }
    // Reuse one edit control per visible row.
    map<int,Str> overrides;
    int rows=0;
    bool syncing=false;
    int rowY(int j)const{return (src.size()==1?8:88)+j*40;}
    Items src,dest;HWND edits[10]{};int casing=0,top=0;bool applied=false,ready=false;Str error;
    Str toolName(int id)override{return id>=10?L"Use pattern again":id==1?(applied?L"Undo rename":L"Apply rename (Enter)"):id==2?L"Close (Esc)":L"Change case";}
    Str field(int i){wchar_t buf[512]{};GetWindowTextW(edits[i],buf,512);return buf;}
    void syncRows(){
        syncing=true;
        auto pattern=field(0),from=field(1),to=field(2);
        for(int j=0;j<rows;j++){
            int i=top+j;
            auto it=overrides.find(i);
            auto value=it==overrides.end()?plannedStem(src[i],i,pattern,from,to,casing):it->second;
            if(value!=field(j+3))SetWindowTextW(edits[j+3],value.c_str());
        }
        syncing=false;
    }
    void changeRow(int j){
        int i=top+j;
        auto value=field(j+3);
        if(value==plannedStem(src[i],i,field(0),field(1),field(2),casing))overrides.erase(i);
        else overrides[i]=value;
    }
    void scrollTo(int offset){
        int next=clamp(offset,0,int(src.size())-rows);
        if(top==next)return;
        top=next;
        syncRows();repaint();
    }
    void update(){
        if(!ready)return;error.clear();dest.clear();
        try{syncRows();dest=renamePlan(src,field(0),field(1),field(2),casing,overrides);}
        catch(const Str& e){error=e;}catch(...){error=L"File unavailable";}
        repaint();
    }
    void draw(Graphics& g)override{
        if(src.size()>1){
            text(g,L"Pattern",{18,9,270,26},13,muted);text(g,L"Find",{300,9,120,26},13,muted);text(g,L"Replace",{451,9,120,26},13,muted);
        }
        for(auto edit:edits)if(edit&&GetFocus()==edit){
            RECT r;GetWindowRect(edit,&r);MapWindowPoints(nullptr,h,(POINT*)&r,2);
            Pen focus(tint,1.5f);g.DrawLine(&focus,logical(r.left),logical(r.bottom)-header+1,logical(r.right),logical(r.bottom)-header+1);
        }
        for(int j=0;j<rows;j++){
            int i=top+j,y=rowY(j);
            text(g,src[i].filename().wstring(),{18,y,246,39},15,ink);
            text(g,L"→",{268,y,30,39},14,muted,false,true);
            text(g,src[i].extension().wstring(),{540,y,68,39},13,muted);
            if(!applied&&overrides.count(i))toolChip(*this,g,10+j,41,{610,y+3,32,32},false,3);
        }
        Str hint=applied?L"Renamed":error;
        if(!applied&&error.empty()&&src.size()>1){
            int k=0;
            for(auto token:{L"{name}",L"{date}",L"{n}"}){
                Rect box(12+k*72,H-49,72,34);hits.emplace_back(box,30+k);
                text(g,token,box,14,hover==30+k?tint:muted,false,true);++k;
            }
            if(src.size()>7)text(g,to_wstring(top+1)+L" - "+to_wstring(top+rows)+L" of "+to_wstring(src.size()),{243,H-49,180,34},13,muted);
        }
        text(g,hint,{18,H-54,W-217,42},14,error.empty()?muted:Color(255,255,136,121));
        if(!applied&&src.size()>1){
            Rect box(W-176,H-49,54,34);hits.emplace_back(box,3);
            text(g,casing==0?L"Aa":casing==1?L"aa":L"AA",box,15,hover==3?tint:ink,true,true);
        }
        toolChip(*this,g,2,44,{W-104,H-49,36,34},false,3,false,true);
        if(error.empty()&&ready&&dest!=src)toolChip(*this,g,1,applied?41:87,{W-57,H-49,36,34},true,3);
    }
    void click(int id)override{
        if(id==2){close();return;}
        if(id>=30&&id<=32&&!applied){
            SetFocus(edits[0]);SendMessageW(edits[0],EM_REPLACESEL,TRUE,(LPARAM)(id==30?L"{name}":id==31?L"{date}":L"{n}"));return;
        }
        if(id>=10&&id<10+rows&&!applied){overrides.erase(top+id-10);update();return;}
        if(id==3&&!applied){casing=(casing+1)%3;update();return;}
        if(id!=1||!error.empty()||dest.size()!=src.size()||dest==src)return;
        if(applied)moveBatch(dest,src);else moveBatch(src,dest);
        applied=!applied;for(auto e:edits)if(e)EnableWindow(e,!applied);repaint();
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        track(m,l,w);
        if(m==WM_CTLCOLOREDIT||m==WM_CTLCOLORSTATIC){
            COLORREF field=Color(0xff000000u|look.surfaceRGB(light)).ToCOLORREF();
            SetTextColor((HDC)w,light?RGB(18,23,30):RGB(248,248,250));SetBkColor((HDC)w,field);
            SetDCBrushColor((HDC)w,field);return (LRESULT)GetStockObject(DC_BRUSH);
        }
        if(m==WM_COMMAND&&(HIWORD(w)==EN_SETFOCUS||HIWORD(w)==EN_KILLFOCUS))repaint();
        if(m==WM_COMMAND&&HIWORD(w)==EN_CHANGE&&ready&&!syncing&&!applied){
            for(int j=0;j<rows;j++)if((HWND)l==edits[j+3])changeRow(j);
            update();return 0;
        }
        if(m==WM_MOUSEWHEEL){scrollTo(top-wheelSteps(w));return 0;}
        return View::message(m,w,l);
    }
    bool pre(MSG& m)override{
        if(m.message==WM_KEYDOWN&&m.wParam==VK_ESCAPE){close();return true;}
        if(m.message==WM_KEYDOWN&&!applied){
            if(m.wParam==VK_RETURN){safe([&]{click(1);});return true;}
            if(m.wParam==VK_TAB){
                int step=GetKeyState(VK_SHIFT)<0?-1:1;
                for(int i=0;i<rows+3;i++)if(edits[i]==m.hwnd){
                    int next=i+step;
                    if(next==rows+3&&top+rows<int(src.size())){scrollTo(top+1);next=i;}
                    else if(next==2&&step<0&&top>0){scrollTo(top-1);next=i;}
                    else if(next<0)next=rows+2;
                    else if(next==rows+3)next=0;
                    HWND target=edits[src.size()==1?3:next];
                    SetFocus(target);SendMessageW(target,EM_SETSEL,0,-1);return true;
                }
            }
        }
        return false;
    }
    void prepare(Items files){
        src=std::move(files);require(!src.empty(),L"Choose files first.");
        opaqueEditor=true;rows=min(7,int(src.size()));create(L"Kitski Rename",660,rowY(rows)+70);
        editFont=CreateFontW(-px(16),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        for(int i=0;i<3+rows;i++){
            int x=i>=3?300:i?149*i+151:18;
            int y=i>=3?rowY(i-3)+5:38;
            int width=i>=3?232:i?137:265;
            DWORD visible=i>=3||src.size()>1?WS_VISIBLE:0;
            edits[i]=CreateWindowW(L"EDIT",i?L"":L"{name}",WS_CHILD|visible|ES_AUTOHSCROLL,px(x),px(header+y),px(width),px(30),h,nullptr,instance,nullptr);
            require(edits[i]!=nullptr,L"Could not open filename editor.");
            SendMessageW(edits[i],EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(6,6));
            SendMessageW(edits[i],EM_SETLIMITTEXT,255,0);SendMessageW(edits[i],WM_SETFONT,(WPARAM)editFont,TRUE);
        }
        ready=true;update();
    }
    Items start(Items files){
        prepare(std::move(files));show();
        SetFocus(edits[3]);SendMessageW(edits[3],EM_SETSEL,0,-1);
        loop();return applied?dest:src;
    }
};
