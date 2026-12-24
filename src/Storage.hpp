#pragma once
#include "StorageData.hpp"
#include "StorageRecycle.hpp"
namespace Storage {
static Str format(Size n){
    const wchar_t* units[]={L"B",L"KB",L"MB",L"GB",L"TB",L"PB"};
    double x=n;int i=0;while(x>=1000&&i<5){x/=1000;i++;}
    wchar_t s[48];swprintf(s,48,L"%.*f %ls",i&&x<100?1:0,x,units[i]);return s;
}
static Str number(Size n){
    Str a=to_wstring(n);for(int i=int(a.size())-3;i>0;i-=3)a.insert(i,L",");return a;
}
struct MapView:ToolView {
    Request req{L"",true};
    Progress progress;
    Report data,next;
    struct Saved {Request request;Report result;ULONGLONG at;size_t bytes;};
    vector<Saved> cache;
    ULONGLONG measuredAt=0;
    thread worker;
    atomic<bool> ready{false};
    unsigned job=0;
    int filter=-1;
    int mode=Contents,scroll=0;
    Size total=0,freeBytes=0;
    bool loading=false;
    Str status;
    vector<Str> crumbs;
    ~MapView(){++progress.epoch;if(worker.joinable())worker.join();}
    List& list(){return filter>=0?data.byType[filter]:data.lists[mode];}
    int rows()const{return max(1,(H-119)/45);}
    void startJob(){
        job=progress.epoch;progress.visited=0;progress.measured=0;ready=false;
        worker=thread([this,copy=req,id=job]{
            try{next=run(copy,progress,id);}
            catch(...){next={};next.error=L"Could not read this folder.";}
            ready=true;
        });
    }
    void reload(){
        clearSelection();
        layer.reset();++progress.epoch;hover=-1;scroll=0;status.clear();loading=true;
        capacity();
        if(!worker.joinable())startJob();
        SetTimer(h,87,32,nullptr);repaint();
    }
    void poll(){
        if(!ready){
            Str s=number(progress.visited)+L" files checked     "+format(progress.measured);
            if(s!=status){status=s;repaint();}
            return;
        }
        worker.join();
        if(job!=progress.epoch){startJob();return;}
        layer.reset();KillTimer(h,87);loading=false;data=move(next);measuredAt=GetTickCount64();arrived();
    }
    void capacity(){
        ULARGE_INTEGER t{},f{};GetDiskFreeSpaceExW(req.root.c_str(),nullptr,&t,&f);
        total=t.QuadPart;freeBytes=f.QuadPart;
    }
    void change(Request dest){
        constexpr size_t budget=4*1024*1024;
        auto now=GetTickCount64();
        Saved hit{};
        size_t used=0;
        for(auto it=cache.begin();it!=cache.end();){
            if(now-it->at>=30000)it=cache.erase(it);
            else if(it->request.disk==dest.disk&&it->request.root==dest.root){
                hit=move(*it);it=cache.erase(it);
            }else{used+=it->bytes;++it;}
        }
        if(!loading&&data.error.empty()&&now-measuredAt<30000){
            size_t bytes=data.retainedBytes()+(req.root.capacity()+1)*sizeof(wchar_t);
            if(bytes<=budget){
                while(cache.size()>=4||used+bytes>budget){
                    used-=cache.front().bytes;cache.erase(cache.begin());
                }
                cache.push_back({req,move(data),measuredAt,bytes});
            }
        }
        req=move(dest);
        if(!loading&&hit.bytes){
            data=move(hit.result);measuredAt=hit.at;capacity();arrived();return;
        }
        data={};
        reload();
    }
    void navigate(Str path){
        if(path.empty())return;
        path[0]=towupper(path[0]);if(path.back()!='\\')path+='\\';
        if(!safeLocal(path)){report(L"Choose a local NTFS drive or folder.");return;}
        if(req.root==path)return;
        prepareMove(path);
        change({path,req.disk,req.useIndex});
    }
    void up(){
        if(zoom){zoom=0;layer.reset();hover=-1;repaint();}
        else if(filter>=0){filter=-1;mode=Types;resetView();}
        else if(req.root.size()>3)navigate(req.root.substr(0,req.root.rfind('\\',req.root.size()-2)+1));
    }
    struct Arc {float start,length;int id;};
    vector<Arc> arcs,prior;
    int cx=0,cy=0,radius=0,band=0,divider=0;
    Size remaining=0,shownSize=0;
    vector<int> order;
    bool alphabetical=false,reverse=false;
    int zoom=0,focus=0,firstSmall=0,zoomEnd=0,zoomStart=0,zoomWheel=0;
    Str returning;
    double transitionAt=0;
    UINT animationMessage()const override{return transitionAt?88:0;}
    int anchorId=-1,pressed=-1;
    Point down;
    void resetView(){
        clearSelection();
        scroll=zoom=focus=zoomWheel=0;hover=pressed=-1;
        layer.reset();hits.clear();order.clear();
        repaint();
    }
    void stopMotion(){
        transitionAt=0;prior.clear();returning.clear();
    }
    void prepareMove(const Str& dest){
        stopMotion();
        if(!motion||loading||arcs.empty())return;
        auto& items=list().items;
        if(dest.find(req.root)==0){
            int n=0;
            for(auto& a:items){
                if(a.folder&&dest==a.path+L"\\"){
                    anchorId=100+n;
                    prior=arcs;reverse=false;return;
                }
                ++n;
            }
        }else if(req.root.find(dest)==0){
            returning=req.root.substr(0,req.root.find('\\',dest.size()));
            prior=arcs;reverse=true;
        }
    }
    void arrived(){
        resetView();
        if(prior.empty()||!motion||!h||list().items.empty()){stopMotion();return;}
        if(reverse){
            auto& items=list().items;
            auto found=find_if(items.begin(),items.end(),[&](auto& a){return a.path==returning;});
            if(found==items.end()){stopMotion();return;}
            anchorId=100+int(found-items.begin());
        }
        transitionAt=frameTime();
    }
    int hit(int x,int y)override{
        int id=View::hit(x,y);
        if(!review.empty()||id>=0||loading||arcs.empty()||transitionAt)return id;
        float d=hypotf(float(x-cx),float(y-cy));
        if(d<radius-band)return req.root.size()>3||filter>=0||zoom?9:-1;
        if(d>radius+6)return -1;
        float a=atan2f(float(x-cx),float(cy-y))*57.29577951f;
        if(a<0)a+=360;
        for(auto& piece:arcs)if(a>=piece.start&&a<piece.start+piece.length)return piece.id;
        return -1;
    }
    Color shade(int i){
        if(i<0)return Color(light?0xff868d9bu:0xff505b6bu);
        // Rotate the accent around the grey axis and stagger neighbouring lightness.
        static const float angle[]={0,39,-38,16,-15,56,-57,30,-26,6,-46,46};
        float a=angle[i%12]*.017453293f;
        float r=tint.GetR(),g=tint.GetG(),b=tint.GetB(),mid=(r+g+b)/3;
        float co=cosf(a),si=sinf(a)*.57735027f;
        float level=(light?128.f:175.f)+(i%3==1?-28.f:i%3==2?20.f:0.f);
        auto channel=[&](float x,float y,float z){
            return clamp(int(level+((x-mid)*co+(y-z)*si)*(i%2?.75f:.96f)),26,248);
        };
        return Color(255,channel(r,g,b),channel(g,b,r),channel(b,r,g));
    }
    void fill(Graphics& g,Rect r,Color c){
        if(r.Width<=0||r.Height<=0)return;
        SolidBrush b(c);g.FillRectangle(&b,r);
    }
    void buildArcs(){
        auto& a=list();int n=int(a.items.size());
        zoomStart=0;zoomEnd=n;shownSize=a.size;
        if(zoom&&n){
            // Focus on this segment and the next smaller entries. Including
            // a huge neighbour can otherwise hide the selected segment again.
            int span=min(max(1,n>>zoom),zoom==1?9:zoom==2?4:2);
            zoomStart=clamp(focus,0,n-1);zoomEnd=min(zoomStart+span,n);
            shownSize=0;for(int j=zoomStart;j<zoomEnd;j++)shownSize+=a.items[j].size;
        }
        remaining=shownSize;firstSmall=zoomStart;
        if(!remaining)return;
        double at=0;
        for(int j=zoomStart;j<min(zoomStart+12,zoomEnd);j++){
            double angle=360.*a.items[j].size/shownSize;
            if(angle<1.3)break;
            arcs.push_back({float(at),float(angle),100+j});
            at+=angle;remaining-=a.items[j].size;firstSmall=j+1;
        }
        if(remaining)arcs.push_back({float(at),float(360-at),99});
    }
    void paintArcs(Graphics& g,const vector<Arc>& parts,float start,float extent,float opacity){
        if(extent<.1f||opacity<=0)return;
        float r=float(radius),inside=r-band;
        for(auto piece:parts){
            float sweep=piece.length*extent/360.f;
            float gap=parts.size()==1?0.f:min(.68f,sweep*.24f);
            float angle=start+piece.start*extent/360.f-90+gap/2,len=sweep-gap;
            if(len<.05f)continue;
            auto c=shade(piece.id-100);
            BYTE alpha=BYTE(255*opacity);
            Color top(alpha,c.GetR(),c.GetG(),c.GetB()),end(alpha,c.GetR()*78/100,c.GetG()*83/100,c.GetB()*88/100);
            LinearGradientBrush wash(Rect(cx-radius,cy-radius,2*radius,2*radius),top,end,66.f);
            GraphicsPath p;
            float bend=len>=359.999f?0.f:min(.92f,len*.18f);
            auto point=[&](float distance,float deg){
                float u=deg*.017453293f;return PointF(cx+distance*cosf(u),cy+distance*sinf(u));
            };
            auto turn=[&](PointF a,PointF b,PointF c){p.AddBezier(a,b,b,c);};
            float last=angle+len,k=bend*r*.017453293f;
            p.AddArc(cx-r,cy-r,2*r,2*r,angle+bend,len-2*bend);
            turn(point(r,last-bend),point(r,last),point(r-k,last));
            turn(point(inside+k,last),point(inside,last),point(inside,last-bend));
            p.AddArc(cx-inside,cy-inside,2*inside,2*inside,last-bend,2*bend-len);
            turn(point(inside,angle+bend),point(inside,angle),point(inside+k,angle));
            turn(point(r-k,angle),point(r,angle),point(r,angle+bend));
            p.CloseFigure();g.FillPath(&wash,&p);
        }
    }
    void animateRing(Graphics& g){
        float t=min(1.f,float(frameTime()-transitionAt)/220);
        t=t*t*(3-2*t);
        if(reverse)t=1-t;
        auto& parent=reverse?arcs:prior;
        auto& child=reverse?prior:arcs;
        Arc anchor{0,0,anchorId};
        for(auto a:parent){
            if(a.id==anchorId){anchor=a;break;}
            if(a.id==99)anchor=a;
        }
        float left=anchor.start*(1-t),width=anchor.length+(360-anchor.length)*t;
        for(auto a:parent){
            if(a.id==anchor.id)continue;
            a.start=a.start*(1-t)+(a.start>anchor.start?360*t:0);
            a.length*=1-t;
            paintArcs(g,{a},0,360,1-t);
        }
        paintArcs(g,{{left,width,anchor.id}},0,360,1-t);
        paintArcs(g,child,left,width,t);
    }
    void magnify(int step,int id){
        if(loading||list().items.size()<2)return;
        int z=clamp(zoom+step,0,3);
        if(z==zoom)return;
        int i=id==99?firstSmall:id-100;
        if(step>0&&i>=0&&i<int(list().items.size()))focus=i;
        else if(!zoom&&!order.empty())focus=order[scroll];
        stopMotion();zoom=z;hover=-1;layer.reset();repaint();
    }
    void center(Graphics& g){
        auto& a=list();
        int i=hover-100,w=(radius-band)*2-14;
        bool extra=hover==99;
        auto item=i>=0&&i<int(a.items.size())?&a.items[i]:nullptr;
        const wchar_t* labels[]={L"All items",L"All files",L"Added in 7 days",L"All types",L"Unchanged for a year",L"Folders"};
        Str label=extra?L"Remaining":item?item->name:filter>=0?Storage::labels[filter]:labels[mode];
        if(zoom&&!extra&&!item)label=L"Zoomed selection";
        Size amount=extra?remaining:item?item->size:shownSize;
        Str sub=zoom?to_wstring(zoomEnd-zoomStart)+(zoomEnd-zoomStart==1?L" item":L" items"):number(a.count)+(a.count==1?L" file":L" files");
        if(item||extra){
            wchar_t pc[32];double share=100.*amount/(zoom&&(extra||(i>=zoomStart&&i<zoomEnd))?shownSize:a.size);
            swprintf(pc,32,L"%.1f%%",share);
            sub=share<.1?L"<0.1%":pc;
        }
        Color c=extra?muted:item?shade(i):muted;
        if(hover==9){
            Pen arrow(tint,1.8f);
            softGlyph(g,arrow,{{cx-3,cy-51},{cx-10,cy-44},{cx-3,cy-37}});
            g.DrawLine(&arrow,cx-10,cy-44,cx+10,cy-44);
        }else text(g,label,{cx-w/2,cy-54,w,24},14,c,true,true);
        text(g,format(amount),{cx-w/2,cy-29,w,54},float(min(37,w/5)),ink,true,true);
        if(item&&item->showBoth()){
            text(g,L"On disk    "+sub,{cx-w/2,cy+21,w,21},13,muted,false,true);
            text(g,L"File size    "+format(item->logical),{cx-w/2,cy+43,w,21},13,muted,false,true);
        }else text(g,sub,{cx-w/2,cy+27,w,24},14,muted,false,true);
        if(item||extra){
            for(auto arc:arcs)if(arc.id==hover){
                Pen p(c,3.f);int r=radius+6;
                g.DrawArc(&p,cx-r,cy-r,2*r,2*r,arc.start-90+.35f,max(.1f,arc.length-.7f));
            }
            if(item){
                if(selected.empty())text(g,item->path.empty()?item->name:item->path,{24,H-43,divider-48,30},13,muted,false,true);
                auto j=int(find(order.begin(),order.end(),i)-order.begin());
                if(j>=scroll&&j<scroll+rows())fill(g,{divider+5,114+(j-scroll)*45,3,18},c);
            }
        }else if(data.skipped&&selected.empty()){
            text(g,number(data.skipped)+L" folders skipped",{24,H-43,divider-48,30},13,muted,false,true);
        }
    }
    void tab(Graphics& g,Str name,int x,int y,int w,int id,bool on){
        Rect box(x,y,w,31);hits.emplace_back(box,id);
        text(g,name,box,14,on||hover==id?tint:muted,on,true);
        if(on)fill(g,{x+w/2-11,y+31,22,2},tint);
    }
    void symbol(Graphics& g,const Item& row,int x,int y,Color c){
        auto state=g.Save();g.TranslateTransform(float(x),float(y));
        Pen p(c,1.55f);p.SetStartCap(LineCapRound);p.SetEndCap(LineCapRound);p.SetLineJoin(LineJoinRound);
        int type=row.type>=0?row.type:category(ix::utf8(row.name));
        if(row.folder){
            softGlyph(g,p,{{-9,-7},{-3,-7},{0,-4},{9,-4},{9,7},{-9,7}},true,2);
            g.DrawLine(&p,-8,-2,8,-2);
        }else if(type==0||type==1){
            glyphBox(g,p,-8,-7,16,14);
            if(!type)softGlyph(g,p,{{-2,-3},{3,0},{-2,3}},true,1);
            else{softGlyph(g,p,{{-7,4},{-2,-1},{1,2},{4,-1},{8,3}});g.DrawEllipse(&p,-5,-4,2,2);}
        }else if(type==2){
            softGlyph(g,p,{{-4,5},{-4,-5},{6,-7},{6,3}});
            g.DrawEllipse(&p,-9,3,5,4);g.DrawEllipse(&p,1,1,5,4);
        }else if(type==5){
            for(int a:{-7,1})for(int b:{-7,1})glyphBox(g,p,a,b,6,6);
        }else if(type==6){glyphBox(g,p,-9,-6,18,12);g.DrawLine(&p,-8,1,8,1);g.DrawLine(&p,4,4,5,4);}
        else{
            softGlyph(g,p,{{-6,-8},{2,-8},{7,-3},{7,8},{-6,8}},true,1.6f);
            softGlyph(g,p,{{2,-8},{2,-3},{7,-3}});
            if(type==4){for(int j=-5;j<5;j+=3)g.DrawLine(&p,-3,j,-1,j);}
            if(type==3){g.DrawLine(&p,-3,1,4,1);g.DrawLine(&p,-3,4,2,4);}
        }
        g.Restore(state);
    }
    void layout(Graphics& g){
        divider=W-clamp(W*45/100,370,510);
        int rail=W-divider;
        cx=divider/2;cy=(H+57)/2;radius=min(cx-37,(H-165)/2);band=radius*29/100;
        Color rule(36,ink.GetR(),ink.GetG(),ink.GetB());
        text(g,L"Storage",{26,0,100,36},23,ink,true);
        tab(g,req.root.substr(0,2),126,3,40,1,false);
        Pen arrow(hover==1?tint:muted,1.5f);softGlyph(g,arrow,{{163,17},{167,21},{171,17}});
        hits.emplace_back(Rect(126,3,54,32),1);
        if(total){
            int w=min(235,W-510);
            fill(g,{193,17,w,4},rule);
            fill(g,{193,17,int(w*(1.-double(freeBytes)/total)),4},tint);
            text(g,format(freeBytes)+L" free of "+format(total),{205+w,2,192,33},13,muted);
        }
        toolChip(*this,g,4,82,{W-90,1,34,34},false,3,false,true);
        toolChip(*this,g,5,150,{W-51,1,34,34},false,3,false,true);
        int x=24;
        if(req.root.size()>3||filter>=0){toolChip(*this,g,6,80,{15,56,30,30},false,3,false,true);x=49;}
        for(size_t p=2;p<req.root.size();){
            auto n=req.root.find('\\',p);if(n==Str::npos)break;
            crumbs.push_back(req.root.substr(0,n+1));p=n+1;
        }
        int used=0,start=int(crumbs.size());
        auto label=[&](int i){return i?crumbs[i].substr(crumbs[i-1].size(),crumbs[i].size()-crumbs[i-1].size()-1):crumbs[0].substr(0,2);};
        auto width=[&](int i){return min(189,16+int(label(i).size())*9);};
        int room=divider-x-(filter>=0?118:8);
        while(start>0&&used+width(start-1)+16<=room)used+=width(--start)+16;
        for(int i=start;i<int(crumbs.size());i++){
            Rect box(x,55,width(i),33);int id=30+i-start;hits.emplace_back(box,id);
            bool current=i+1==int(crumbs.size());
            text(g,label(i),box,current?17:14,hover==id?tint:current?ink:muted,current);
            x+=box.Width;if(i+1<int(crumbs.size())){Pen p(muted,1.2f);softGlyph(g,p,{{x,67},{x+4,71},{x,75}});x+=16;}
        }
        crumbs.erase(crumbs.begin(),crumbs.begin()+start);
        if(filter>=0)tab(g,Str(labels[filter])+L"  ×",x,55,115,6,false);
        int active=mode==Folders?Contents:mode==Old||mode==Recent?FilesBySize:mode;
        int tw=(rail-87)/3;
        tab(g,mode==Folders?L"Folders":L"Overview",divider+4,55,tw,10,active==Contents);
        tab(g,mode==Old?L"Older":mode==Recent?L"Recent":L"Files",divider+4+tw,55,tw,11,active==FilesBySize);
        tab(g,L"Types",divider+4+2*tw,55,tw,13,active==Types);
        hits.emplace_back(Rect(W-61,54,36,34),8);
        Pen sliders(hover==8||alphabetical||active!=mode?tint:muted,1.6f);
        sliders.SetStartCap(LineCapRound);sliders.SetEndCap(LineCapRound);
        for(int y:{67,75}){
            int x=W-(y==67?46:40);
            g.DrawLine(&sliders,W-52,y,x-3,y);g.DrawEllipse(&sliders,x-2,y-2,4,4);g.DrawLine(&sliders,x+3,y,W-34,y);
        }
        if(loading)return;
        auto& a=list();
        if(order.size()!=a.items.size()){
            order.clear();for(int j=0;j<int(a.items.size());j++)order.push_back(j);
            if(alphabetical)stable_sort(order.begin(),order.end(),[&](int x,int y){
                return StrCmpLogicalW(a.items[x].name.c_str(),a.items[y].name.c_str())<0;
            });
        }
        if(!a.items.empty()){buildArcs();if(!transitionAt)paintArcs(g,arcs,0,360,1);}
        else text(g,data.error.empty()?L"No matching files":data.error,{0,H/2-14,W,28},16,muted,false,true);
        scroll=clamp(scroll,0,max(0,int(a.items.size())-rows()));
        for(int j=scroll;j<min(scroll+rows(),int(a.items.size()));j++){
            int y=101+(j-scroll)*45,id=100+order[j];
            auto& row=a.items[order[j]];
            hits.emplace_back(Rect(divider+10,y,rail-27,44),id);
            symbol(g,row,divider+25,y+22,shade(order[j]));
            text(g,row.name,{divider+44,y,rail-156,44},15,ink);
            Str size=format(row.size);
            int width=typography?typography->widthOf(size,14)+2:0;
            if(!width)width=int(size.size())*8;
            text(g,size,{W-32-width,y,width,44},14,muted);
        }
        if(int(a.items.size())>rows()){
            fill(g,{W-11,102+scroll*(H-126)/int(a.items.size()),2,max(9,rows()*(H-126)/int(a.items.size()))},muted);
            hits.emplace_back(Rect(W-17,100,12,H-122),7);
        }
    }
    Pic layer;
    vector<pair<Rect,int>> regions;
    int lastMode=-1,lastFilter=-1,lastScroll=-1,lastTool=-1;
    DWORD lastInk=0,lastTint=0;
    void draw(Graphics& g)override{
        if(W<560||H<285)return;
        if(!review.empty()){drawReview(g);return;}
        int tool=hover>=99||hover==9?-1:hover;
        int w=px(W),h=px(H);
        bool cacheable=int64_t(w)*h<=2400000;
        if(!layer||layer->GetWidth()!=unsigned(w)||layer->GetHeight()!=unsigned(h)||lastMode!=mode||
            lastScroll!=scroll||lastTool!=tool||lastFilter!=filter||lastInk!=ink.GetValue()||lastTint!=tint.GetValue()){
            layer.reset();arcs.clear();crumbs.clear();
            if(cacheable){
                layer=make_shared<Bitmap>(w,h,PixelFormat32bppPARGB);
                Graphics target(layer.get());target.Clear(Color(0,0,0,0));
                target.SetSmoothingMode(SmoothingModeAntiAlias);
                target.ScaleTransform(viewDpi/96.f,viewDpi/96.f);
                layout(target);
                regions=hits;lastMode=mode;lastScroll=scroll;lastTool=tool;lastFilter=filter;
                lastInk=ink.GetValue();lastTint=tint.GetValue();
            }else layout(g);
        }else hits=regions;
        if(layer)g.DrawImage(layer.get(),Rect(0,0,W,H),0,0,w,h,UnitPixel);
        if(loading){
            if(!prior.empty()){paintArcs(g,prior,0,360,.7f);
                text(g,L"Reading folder",{cx-radius/2,cy-18,radius,36},15,muted,false,true);return;}
            text(g,L"Measuring allocated space",{0,H/2-18,W,30},18,ink,true,true);
            text(g,status,{0,H/2+16,W,23},14,muted,false,true);
        }else if(list().size){
            if(transitionAt)animateRing(g);
            center(g);drawSelection(g);
        }
    }
    Str toolName(int id)override{
        switch(id){
            case 1:return L"Change drive";
            case 20:return L"Cancel (Esc)";
            case 24:return L"Move selection to Recycle Bin (Delete)";
            case 4:return L"Choose folder";
            case 5:return L"Refresh (F5)";
            case 8:return L"Filter and sort";
            case 6:return zoom?L"Reset zoom (Backspace)":filter>=0?L"Clear filter (Backspace)":L"Up one folder (Backspace)";
            case 12:return L"Files created in the last 7 days";
            case 14:return L"Files last modified at least a year ago";
        }
        if(id==99)return L"Smaller items";
        if(id>=100&&!loading&&id-100<int(list().items.size())){
            auto& item=list().items[id-100];
            if(!item.folder&&item.type<0&&safeLocal(item.path))
                return selectable(id-100)?L"Quick Look (Space)   Recycle (Delete)":L"Quick Look (Space)";
            if(selectable(id-100))return L"Recycle (Delete)";
        }
        return {};
    }
    int menu(const vector<Str>& entries){
        auto m=CreatePopupMenu();
        for(int i=0;i<int(entries.size());i++)if(!entries[i].empty())AppendMenuW(m,MF_STRING,i+1,entries[i].c_str());
        POINT p;GetCursorPos(&p);int n=OrynMenu::show(m,h,p);DestroyMenu(m);return n;
    }
    set<int> selected;
    int pivot=-1,reviewOffset=0,confirmDown=-1;
    bool busy=false;
    vector<RecycleGuard::Target> review;
    int reviewRows()const{return max(1,(H-210)/46);}
    bool selectable(int index){
        return !loading&&index>=0&&index<int(list().items.size())&&!list().items[index].path.empty();
    }
    void selectRange(int i,bool range,bool additive){
        if(!selectable(i))return;
        if(range&&pivot>=0){
            auto from=find(order.begin(),order.end(),pivot),to=find(order.begin(),order.end(),i);
            if(from!=order.end()&&to!=order.end()){
                if(!additive)selected.clear();
                if(from>to)swap(from,to);
                selected.insert(from,to+1);
            }
        }else{
            if(!selected.erase(i))selected.insert(i);
            pivot=i;
        }
        repaint();
    }
    void clearSelection(){
        selected.clear();pivot=-1;confirmDown=-1;
    }
    void beginReview(int i){
        if(loading||busy||!review.empty()||GetCapture()==h)return;
        vector<Item> items;
        if(selected.empty()){
            if(!selectable(i))return;
            items.push_back(list().items[i]);
        }else for(int n:order)if(selected.count(n)&&selectable(n))items.push_back(list().items[n]);
        if(items.empty())return;
        stopMotion();layer.reset();reviewOffset=0;confirmDown=-1;
        auto targets=RecycleGuard().prepare(items);
        review=move(targets);
        hover=-1;hits.clear();repaint();
    }
    void endReview(bool approve){
        if(busy||review.empty())return;
        if(approve){
            busy=true;
            bool ok=false;
            ULONG completed=0;
            try{ok=toBin(h,review,&completed);}catch(...){}
            busy=false;review.clear();clearSelection();cache.clear();reload();
            if(!ok)report(to_wstring(completed)+L" moved to the Recycle Bin. Check the refreshed list.");
        }else{
            review.clear();layer.reset();hover=-1;hits.clear();repaint();
        }
    }
    void drawReview(Graphics& g){
        int width=min(W-72,680),x=(W-width)/2;
        int rows=min(reviewRows(),int(review.size()));
        reviewOffset=min(reviewOffset,int(review.size())-rows);
        int y=(H-178-rows*46)/2;
        Size bytes=0,files=0;bool folders=false;
        for(auto& target:review){
            bytes+=target.item.size;files+=target.item.count;folders|=target.item.folder;
        }
        text(g,L"Move to Recycle Bin?",{x,y,width,34},23,ink,true);
        Str summary=number(files)+(files==1?L" file":L" files")+L"    "+format(bytes)+L" on disk";
        if(folders)summary=L"Shown in Storage: "+summary;
        text(g,summary,{x,y+38,width,23},14,tint);
        if(folders)text(g,L"Folders include hidden and unindexed files.",{x,y+62,width,24},14,ink);
        for(int j=0;j<rows;j++){
            auto& a=review[reviewOffset+j].item;
            int top=y+92+j*46;
            symbol(g,a,x+12,top+20,muted);
            text(g,a.name,{x+36,top,width-150,21},15,ink,true);
            Str path=Path(a.path).parent_path().wstring();
            if(typography&&typography->widthOf(path,12)>width-160){
                int n=min(int(path.size()),(width-200)/8);
                path=path.substr(0,3)+L"…"+path.substr(path.size()-n);
            }
            text(g,path,{x+36,top+20,width-152,19},12,muted);
            text(g,format(a.size),{x+width-106,top,100,40},14,muted,false,true);
        }
        int by=y+107+rows*46;
        if(rows<int(review.size())){
            text(g,to_wstring(reviewOffset+1)+L"–"+to_wstring(reviewOffset+rows)+L" of "+to_wstring(review.size()),{x,by,135,36},13,muted);
            toolChip(*this,g,22,80,{x+136,by,36,36},false,3,true,true);
            toolChip(*this,g,23,81,{x+175,by,36,36},false,3,true,true);
        }
        Rect cancel(x+width-255,by,90,36),yes(x+width-155,by,155,36);
        hits.emplace_back(cancel,20);hits.emplace_back(yes,21);
        text(g,L"Cancel",cancel,14,hover==20?tint:ink,true,true);
        roundBox(g,yes,5,hover==21?Color(255,187,50,63):Color(255,159,43,56));
        text(g,L"Move to Bin",yes,14,Color::White,true,true);
    }
    void drawSelection(Graphics& g){
        if(selected.empty())return;
        for(auto& box:hits)if(box.second>=100&&selected.count(box.second-100)){
            auto r=box.first;
            fill(g,r,Color(25,tint.GetR(),tint.GetG(),tint.GetB()));
            Pen pen(tint,1.6f);
            softGlyph(g,pen,{{r.GetRight()-13,r.Y+21},{r.GetRight()-10,r.Y+24},{r.GetRight()-4,r.Y+17}});
        }
        for(auto& a:arcs)if(selected.count(a.id-100)){
            Pen p(tint,2.f);int r=radius-band-5;
            g.DrawArc(&p,cx-r,cy-r,2*r,2*r,a.start-89.7f,max(.1f,a.length-.6f));
        }
        Size sum=0;for(int i:selected)sum+=list().items[i].size;
        text(g,to_wstring(selected.size())+L" selected    "+format(sum),{24,H-43,divider-90,30},14,tint,true,true);
        toolChip(*this,g,24,33,{divider-65,H-46,35,35},false,3,false,true);
    }
    void itemAction(Item a,bool context,int index){
        if(a.type>=0){mode=FilesBySize;filter=a.type;stopMotion();resetView();return;}
        if(a.folder&&!context){navigate(a.path);return;}
        if(!safeLocal(a.path)){report(L"Item no longer available. Refresh Storage.");return;}
        auto ext=lower(Path(a.path).extension().wstring());
        static const Str formats=L" .mp4 .mov .mkv .webm .avi .mpg .mpeg .m4v .wmv .mp3 .wav .ogg .m4a .flac .aac .png .jpg .jpeg .webp .bmp .avif .gif .tif .tiff .heic .pdf ";
        bool supported=!ext.empty()&&ext.find(L' ')==Str::npos&&formats.find(L" "+ext+L" ")!=Str::npos;
        auto kind=supported?matchesType(a.path):L"";
        bool media=kind==L"Images"||kind==L"Video"||kind==L"Audio"||kind==L"PDF";
        int n=menu({a.folder||media?L"Open":L"",L"Show in Explorer",media&&!a.folder?L"Compress":L"",L"Move to Recycle Bin"});
        if(!n||!safeLocal(a.path))return;
        if(n==1)ShellExecuteW(h,L"open",a.path.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
        if(n==2)revealFile(a.path);
        if(n==3&&!computing){
            computing=true;safe([&]{ConvertPanel().start({a.path},kind==L"PDF"?L"CompressPDF":L"Compress");});computing=false;
        }
        if(n==4)beginReview(index);
    }
    void options(){
        auto m=CreatePopupMenu();
        auto entry=[&](int id,const wchar_t* label,bool selected){
            AppendMenuW(m,MF_STRING|(selected?MF_CHECKED:0),id,label);
        };
        entry(1,L"Overview",mode==Contents);
        entry(2,L"Folders only",mode==Folders);
        entry(3,L"All files",mode==FilesBySize&&filter<0);
        entry(4,L"Added in the last 7 days",mode==Recent);
        entry(5,L"Unchanged for a year",mode==Old);
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        entry(6,L"Largest first",!alphabetical);entry(7,L"Name",alphabetical);
        POINT pt;GetCursorPos(&pt);int n=OrynMenu::show(m,h,pt);DestroyMenu(m);
        if(n<=0||n>7)return;
        if(n<=5){
            int modes[]={Contents,Folders,FilesBySize,Recent,Old};
            mode=modes[n-1];filter=-1;
        }else alphabetical=n==7;
        stopMotion();resetView();
    }
    void click(int id)override{
        if(busy||!review.empty())return;
        if(id==24){beginReview(-1);return;}
        if(id==1){
            vector<Str> options;
            for(auto d:LocalSearch::Index::drives())options.push_back(Str(1,d)+L":\\");
            int n=menu(options);if(n){navigate(options[n-1]);}
        }
        if(id==4){auto a=pick(true,false,L"Choose folder",h);if(!a.empty()){navigate(a[0].wstring());}}
        if(id==5){stopMotion();cache.clear();reload();}
        if(id==6||id==9)up();
        if(id==8)options();
        if(id==7){
            POINT p;GetCursorPos(&p);ScreenToClient(h,&p);
            scroll=clamp((logical(p.y)-header-100)*int(list().items.size())/max(1,H-122)-rows()/2,0,max(0,int(list().items.size())-rows()));
            repaint();
        }
        if(id==99){scroll=int(find(order.begin(),order.end(),firstSmall)-order.begin());hover=-1;repaint();}
        if(id>=10&&id<=15){filter=-1;mode=id-10;stopMotion();resetView();}
        if(id>=30&&id-30<int(crumbs.size()))navigate(crumbs[id-30]);
        if(!loading&&id>=100&&id-100<int(list().items.size())){
            int i=id-100;
            if(!selected.empty()){
                clearSelection();if(selectable(i)){selected.insert(i);pivot=i;}
                repaint();return;
            }
            pivot=i;itemAction(list().items[i],false,i);
        }
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(busy&&(m==WM_CLOSE||m==WM_KEYDOWN||(m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST)))return 0;
        if(m==WM_GETMINMAXINFO){((MINMAXINFO*)l)->ptMinTrackSize={px(750),px(480)};return 0;}
        if(confirmDown!=-1&&(m==WM_CAPTURECHANGED||m==WM_CANCELMODE||m==WM_KILLFOCUS||
            m==WM_SIZE||(m==WM_ACTIVATE&&LOWORD(w)==WA_INACTIVE)||(m==WM_KEYDOWN&&w==VK_ESCAPE))){
            confirmDown=-1;
            if(GetCapture()==h&&m!=WM_CAPTURECHANGED)ReleaseCapture();
        }
        track(m,l,w);
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
        if(!review.empty()){
            int last=max(0,int(review.size())-reviewRows());
            reviewOffset=min(reviewOffset,last);
            if(m==WM_KEYDOWN){
                if(w==VK_ESCAPE)endReview(false);
                if(w==VK_UP||w==VK_DOWN){reviewOffset=clamp(reviewOffset+(w==VK_UP?-1:1),0,last);repaint();}
                return 0;
            }
            if(m==WM_MOUSEWHEEL){
                reviewOffset=clamp(reviewOffset-GET_WHEEL_DELTA_WPARAM(w)/40,0,last);repaint();return 0;
            }
            if(m==WM_LBUTTONDOWN){
                confirmDown=hit(x,y);
                if(confirmDown!=-1)SetCapture(h);
                return 0;
            }
            if(m==WM_LBUTTONUP){
                int id=hit(x,y);bool same=id==confirmDown&&GetCapture()==h;confirmDown=-1;
                if(GetCapture()==h)ReleaseCapture();
                if(same&&(id==21||id==20))endReview(id==21);
                else if(same&&(id==22||id==23)){reviewOffset=clamp(reviewOffset+(id==22?-1:1)*reviewRows(),0,last);repaint();}
                return 0;
            }
            return View::message(m,w,l);
        }
        if(m==WM_KEYDOWN&&w==VK_DELETE){
            if(!(l&(1ll<<30)))beginReview(hover-100);
            return 0;
        }
        if(m==WM_KEYDOWN&&w==VK_ESCAPE&&!selected.empty()){clearSelection();repaint();return 0;}
        if(m==WM_TIMER&&w==88){
            if(!transitionAt||frameTime()-transitionAt>=220){stopMotion();layer.reset();}
            repaint();return 0;
        }
        if(m==WM_KEYDOWN&&w==VK_SPACE&&!loading){
            int i=hover-100;
            if(!(l&(1ll<<30))&&!previewWindow&&i>=0&&i<int(list().items.size())){
                auto item=list().items[i];
                if(!item.folder&&item.type<0&&safeLocal(item.path))Look().start(item.path);
            }
            return 0;
        }
        if(m==WM_LBUTTONDOWN&&!loading){
            pressed=hit(x,y);down={x,y};
            if(pressed>=100)SetCapture(h);
            else if(pressed<0&&!selected.empty()){clearSelection();repaint();}
        }
        if(m==WM_CAPTURECHANGED)pressed=-1;
        if(m==WM_MOUSEMOVE&&(w&MK_LBUTTON)&&pressed>=100&&hypot(x-down.X,y-down.Y)>5){
            int i=pressed-100;pressed=-1;ReleaseCapture();
            if(!loading&&i<int(list().items.size())){
                auto item=list().items[i];
                if(!item.folder&&item.type<0&&safeLocal(item.path))dragPath(item.path);
            }
            return 0;
        }
        if(m==WM_LBUTTONUP&&GetCapture()==h){
            int action=pressed;pressed=-1;ReleaseCapture();
            if(action>=100&&action==hit(x,y)){
                if(w&(MK_CONTROL|MK_SHIFT))selectRange(action-100,w&MK_SHIFT,w&MK_CONTROL);
                else click(action);
            }
            return 0;
        }
        if(m==WM_TIMER&&w==87){poll();return 0;}
        if(m==WM_KEYDOWN&&w==VK_F5){click(5);return 0;}
        if((m==WM_KEYDOWN&&w==VK_BACK)||(m==WM_XBUTTONUP&&GET_XBUTTON_WPARAM(w)==XBUTTON1)){up();return 0;}
        if(m==WM_RBUTTONUP&&!loading){
            int n=hit(GET_X_LPARAM(l),GET_Y_LPARAM(l))-100;
            if(selectable(n)){
                if(!selected.count(n)){clearSelection();repaint();}
                if(selected.size()>1){
                    if(menu({L"Move "+to_wstring(selected.size())+L" items to Recycle Bin"})==1)beginReview(n);
                }else itemAction(list().items[n],true,n);
            }
            return 0;
        }
        if(m==WM_MOUSEWHEEL&&(w&MK_CONTROL)){
            zoomWheel+=GET_WHEEL_DELTA_WPARAM(w);
            int step=zoomWheel/WHEEL_DELTA;zoomWheel%=WHEEL_DELTA;
            if(step){
                POINT p{x,y};ScreenToClient(h,&p);
                magnify(step,hit(logical(p.x),logical(p.y)-header));
            }
            return 0;
        }
        if(m==WM_MOUSEWHEEL){
            wheel+=GET_WHEEL_DELTA_WPARAM(w);
            int old=scroll;
            scroll=clamp(scroll-wheel/40,0,max(0,int(list().items.size())-rows()));
            wheel%=40;
            if(old!=scroll){hover=-1;repaint();}
            return 0;
        }
        return View::message(m,w,l);
    }
    int wheel=0;
    void start(Str op,const Items& paths){
        wchar_t sys[MAX_PATH]{};GetWindowsDirectoryW(sys,MAX_PATH);
        Str root=Str(1,*sys)+L":\\";
        if(op.size()>=9&&op[8]>='0'&&op[8]<='5'){
            mode=op[8]-'0';
            if(op.size()==10&&op[9]=='*'){
                PWSTR p=nullptr;
                require(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads,0,nullptr,&p)),L"Downloads unavailable.");
                root=p;CoTaskMemFree(p);
            }else if(op.size()==10)root[0]=op[9];
        }else if(paths.size()==1&&fs::is_directory(paths[0]))root=paths[0].wstring();
        root[0]=towupper(root[0]);if(root.back()!='\\')root+='\\';
        require(safeLocal(root),L"Choose a local NTFS drive or folder.");
        req.root=root;
        DWORD source=0,disabled=0,n=4;
        auto status=RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"SearchSource",RRF_RT_REG_DWORD,nullptr,&source,&n);
        n=4;RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"SearchDisabled",RRF_RT_REG_DWORD,nullptr,&disabled,&n);
        if(status||source>2)source=(disabled&4)?2:0;
        req.useIndex=!source&&!(disabled&2);
        create(L"Kitski Storage",960,592,false,0,0,true,L"Window.Storage",750,480);reload();loop();
    }
};
}
