#pragma once
#include "Capture.hpp"
#include "InkFit.hpp"
#include "PenCurve.hpp"
#include <deque>
#include <chrono>
struct Lecture:ToolView {
    static constexpr int barWidth=420,barHeight=46;
    int section=0;bool presenter=false,lens=false;
    Str shortcut;Point cursor{0,0};float magnification=2;
    void highlight(Graphics& g){
        if(lens&&still){
            int side=min(230,min(sw,sh)),source=int(side/magnification);
            int x=clamp(cursor.X-side/2,0,sw-side),y=clamp(cursor.Y-side/2,0,sh-side);
            auto state=g.Save();GraphicsPath circle;circle.AddEllipse(x,y,side,side);g.SetClip(&circle,CombineModeIntersect);
            g.DrawImage(still.get(),Rect(x,y,side,side),clamp(cursor.X-source/2,0,sw-source),clamp(cursor.Y-source/2,0,sh-source),source,source,UnitPixel);
            g.Restore(state);Pen outline(tint,2);g.DrawEllipse(&outline,x,y,side,side);
        }
        if(presenter){
            SolidBrush glow(Color(52,255,215,52));Pen edge(Color(200,255,218,58),2);
            g.FillEllipse(&glow,cursor.X-18,cursor.Y-18,36,36);g.DrawEllipse(&edge,cursor.X-18,cursor.Y-18,36,36);
            if(!shortcut.empty()){
                POINT p{cursor.X+ox,cursor.Y+oy};MONITORINFO mi{sizeof mi};
                GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
                Rect box(mi.rcWork.left-ox+30,mi.rcWork.bottom-oy-86,166,48);
                roundBox(g,box,9,bg);text(g,shortcut,box,18,ink,true,true);
            }
        }
    }
    const int widths[4]={2,4,7,12};
    static constexpr int SelectInk=45;
    struct Binding{int action;UINT key;const wchar_t* label;};
    inline static constexpr Binding bindings[]={
        {0,VK_SPACE,L"Cursor"},{SelectInk,'V',L"Select and resize"},{PenTool,'P',L"Pen"},
        {Marker,'H',L"Highlighter"},{8,'L',L"Laser"},{Arrow,'R',L"Arrow"},{9,'E',L"Eraser"},
        {CircleTool,'C',L"Ellipse"},{Type,'T',L"Text"},{12,'S',L"Spotlight"},
        {38,'K',L"Presenter highlights"},{39,'M',L"Magnifier"},{10,'B',L"Whiteboard"},
        {31,'Z',L"Undo"},{32,'Y',L"Redo"},{36,'F',L"Fading ink"},{37,'D',L"Freeze"}
    };
    Str toolName(int id)override{
        for(auto& b:bindings)if(b.action==id)
            return Str(b.label)+L" ("+(b.key==VK_SPACE?Str(L"Space"):Str(1,wchar_t(b.key)))+L")";
        if(id>=20&&id<26)return hexColor(swatches[id-20]);
        if(id>=70&&id<74)return to_wstring(widths[id-70])+L" px";
        switch(id){
            case 46:return L"Pen smoothing: "+PenCurve::name(smoothing);
            case 63:return L"Presentation and export";
            case 41:return dashed?L"Dashed strokes: On":L"Dashed strokes: Off";
            case 42:return both?L"Double arrows: On":L"Double arrows: Off";
            case 43:return partialErase?L"Partial eraser: On":L"Partial eraser: Off";
            case 40:return snapEnabled?L"Hold to snap: On":L"Hold to snap: Off";
            case 60:return L"Back (Esc)";case 61:return L"Tools";case 62:return L"Colour and stroke";
            case 11:return L"End (Esc)";
            case 30:return to_wstring(weight)+L" px";
            case 33:return L"Clear";case 34:return L"Copy screen";case 35:return L"Save";
        }
        return id<20?symbolName(id):Str{};
    }
    HWND overlay=nullptr;int ox,oy,sw,sh;
    HDC layer=nullptr;HBITMAP bitmap=nullptr,old=nullptr;void* pixels=nullptr;
    int mode=PenTool,weight=4,hue=0,smoothing=1;
    bool paper=false,pass=false,drawing=false,invalid=true;
    Color swatches[6]={Color(255,251,68,82),Color(255,30,135,255),Color(255,81,221,164),Color(255,254,202,42),Color::White,Color(255,28,32,42)};
    // Geometry is kept in stroke space. Dragging only changes four numbers.
    struct Pose{
        double u=1,v=0,x=0,y=0;
        Point map(Point p)const{
            return {int(round(x+u*p.X-v*p.Y)),int(round(y+v*p.X+u*p.Y))};
        }
        Point local(Point p)const{
            double d=u*u+v*v,a=p.X-x,b=p.Y-y;
            return {int(round((u*a+v*b)/d)),int(round((u*b-v*a)/d))};
        }
        bool identity()const{return u==1&&v==0&&x==0&&y==0;}
    };
    using Mask=shared_ptr<GraphicsPath>;
    int selected=-1,drag=-1;
    Pose origin;
    Point grab{},fixedEnd{},movingEnd{};
    struct Ink:Mark{
        Pose pose;
        vector<Mask> holes;
        bool dashed=false,both=false;
        float angle=0;
        vector<float> pressure;
        int smooth=1;
        Ink(Mark m={}):Mark(std::move(m)){}
    };
    static constexpr int Cut=127;
    bool dashed=false,both=false,partialErase=true,typing=false,freehand=false;
    UINT32 stylus=0;
    float force=0;
    vector<Ink> slides[2];Ink current{},base;
    void finishText(bool keep){
        if(!typing)return;
        typing=false;
        if(keep&&!current.label.empty()){
            slides[paper].push_back(std::move(current));
            history[paper].push_back({true,{}});redo[paper].clear();
        }
        schedule();
    }
    struct Edit{
        bool added=false;vector<pair<size_t,Ink>> removed;
        int index=-1;Pose pose;
        vector<pair<size_t,Mask>> masks;
    };
    ULONGLONG lastPen=0;
    bool joinCandidate=false,joined=false;
    vector<Edit> history[2],redo[2];
    UINT erasing=0;bool swept=false;Point previous{};
    void replay(bool forward){
        auto& from=forward?redo[paper]:history[paper];
        auto& to=forward?history[paper]:redo[paper];
        if(from.empty()||erasing||drawing)return;
        auto& marks=slides[paper];auto& e=from.back();
        lastPen=0;
        if(e.index>=0)swap(marks[e.index].pose,e.pose);
        else if(!e.masks.empty()){
            for(auto& entry:e.masks){
                auto& holes=marks[entry.first].holes;
                if(forward)holes.push_back(entry.second);else holes.pop_back();
            }
        }else if(e.added){
            if(forward){marks.push_back(std::move(e.removed.back().second));e.removed.clear();}
            else{e.removed.emplace_back(marks.size()-1,std::move(marks.back()));marks.pop_back();}
        }else if(forward){
            for(auto& [i,m]:e.removed){m=std::move(marks[i]);marks.erase(marks.begin()+i);}
        }else{
            for(auto it=e.removed.rbegin();it!=e.removed.rend();++it)
                marks.insert(marks.begin()+it->first,std::move(it->second));
        }
        to.push_back(std::move(e));from.pop_back();
    }
    void stopPointer(){
        cancelSnap();endDrag(false);
        if(erasing&&partialErase&&swept)finishCut();
        drawing=false;erasing=0;
        if(overlay&&GetCapture()==overlay)ReleaseCapture();
    }
    Point spot{0,0};int radius=155;bool temporary=false;
    struct Vanishing{Ink mark;ULONGLONG time;};deque<Vanishing> transient;
    Pic still;
    struct Dot{Point p;double time;};deque<Dot> trail;
    RECT lastEffect{};
    bool lensMoved=false;
    bool straight=false;
    Ink preview{};bool snapped=false;
    Point rest{};ULONGLONG deadline=0;
    static constexpr UINT holdTimer=71,holdMs=280;
    bool snapEnabled=true,persistSnap=false;
    void readSnap(){
        DWORD enabled=1,n=sizeof enabled;
        snapEnabled=RegGetValueW(HKEY_CURRENT_USER,Appearance::key,L"InkHoldToSnap",RRF_RT_REG_DWORD,nullptr,&enabled,&n)!=ERROR_SUCCESS||enabled;
    }
    void cancelSnap(){
        if(deadline&&overlay)KillTimer(overlay,holdTimer);
        deadline=0;snapped=joined=false;
    }
    void resolveHold(){
        if(deadline&&snapEnabled&&drawing&&!straight&&mode==PenTool){
            joined=joinCandidate&&!slides[paper].empty()&&InkFit::joinHead(slides[paper].back(),current,preview);
            if(joined||InkFit::fit(current,preview)){
                preview.dashed=current.dashed;preview.both=current.both;
                base=preview;rest=current.b;snapped=true;schedule();
            }
        }
        deadline=0;
    }
    // Always transform the original fit, so rounding never accumulates during a drag.
    void adjust(Point p){
        double dx=p.X-rest.X,dy=p.Y-rest.Y;
        if(hypot(dx,dy)<4){preview=base;return;}
        bool oval=base.tool==Box||base.tool==CircleTool;
        Point center=base.a,handle=base.b;
        if(oval){
            center={(base.a.X+base.b.X)/2,(base.a.Y+base.b.Y)/2};handle=rest;
        }else if(base.tool==InkTriangle){
            center={(base.a.X+base.b.X+base.points[2].X)/3,(base.a.Y+base.b.Y+base.points[2].Y)/3};handle=rest;
        }
        double x=handle.X-center.X,y=handle.Y-center.Y,d=x*x+y*y;
        if(d<4)return;
        double u=1+(dx*x+dy*y)/d,v=(dy*x-dx*y)/d;
        double scale=hypot(u,v);
        if(scale<.06||scale>16)return;
        if(oval){preview.angle=float(atan2(v,u)*57.2957795);u=scale;v=0;}
        auto map=[&](Point q){
            double a=q.X-center.X,b=q.Y-center.Y;
            return Point(center.X+int(round(a*u-b*v)),center.Y+int(round(a*v+b*u)));
        };
        preview.a=map(base.a);preview.b=map(base.b);
        transform(base.points.begin(),base.points.end(),preview.points.begin(),map);
    }
    static void sample(vector<Point>& pts,Point p){
        auto& b=pts.back();
        if(hypot(p.X-b.X,p.Y-b.Y)<=1.5)return;
        // Smooth only small deviations. Keep the tip and deliberate corners exact.
        if(pts.size()>1){
            Point a=pts[pts.size()-2];
            int x=a.X+p.X-2*b.X,y=a.Y+p.Y-2*b.Y;
            if(abs(x)<=8&&abs(y)<=8&&(b.X-a.X)*(p.X-b.X)+(b.Y-a.Y)*(p.Y-b.Y)>=0){
                // Blend a velocity prediction into the previous sample only
                // when the incoming point confirms the direction of travel.
                double dx=x*.25,dy=y*.25;
                if(pts.size()>2){
                    Point q=pts[pts.size()-3];
                    int vx=a.X-q.X,vy=a.Y-q.Y;
                    if(abs(p.X-a.X-2*vx)<=4&&abs(p.Y-a.Y-2*vy)<=4){
                        dx+=.15*(a.X+vx-b.X);dy+=.15*(a.Y+vy-b.Y);
                    }
                }
                b.X+=int(round(dx));b.Y+=int(round(dy));
            }
        }
        pts.push_back(p);
    }
    static bool endpoints(const Ink& s){
        return s.tool==Arrow||s.tool==InkArrow||(s.tool==PenTool&&s.points.size()==2);
    }
    Rect extent(const Ink& s){
        Rect r=bounds(s.a,s.b);
        if(s.tool==Type){
            int size=14+s.width*2;
            int w=typography?typography->widthOf(s.label,float(size),true):size*int(s.label.size());
            return {s.a.X,s.a.Y,w+14,size+14};
        }
        if(s.tool==Step){int d=12+s.width;return {s.a.X-d,s.a.Y-d,d*2,d*2};}
        if(s.angle){
            double t=s.angle*.01745329252,c=abs(cos(t)),b=abs(sin(t));
            int w=int(ceil(r.Width*c+r.Height*b)),h=int(ceil(r.Height*c+r.Width*b));
            r={r.X+(r.Width-w)/2,r.Y+(r.Height-h)/2,w,h};
        }
        for(auto p:s.points){
            int right=max(r.GetRight(),int(p.X)),bottom=max(r.GetBottom(),int(p.Y));
            r.X=min(r.X,int(p.X));r.Y=min(r.Y,int(p.Y));r.Width=right-r.X;r.Height=bottom-r.Y;
        }
        int pad=s.tool==Marker?6+2*s.width:s.width+2;
        r.Inflate(pad,pad);return r;
    }
    Rect grips(const Ink& s,Point* handles){
        if(endpoints(s)){
            handles[0]=s.pose.map(s.a);handles[1]=s.pose.map(s.b);
            return bounds(handles[0],handles[1]);
        }
        auto r=extent(s);
        auto box=bounds(s.pose.map({r.X,r.Y}),s.pose.map({r.GetRight(),r.GetBottom()}));
        box.Inflate(5,5);
        handles[0]={box.X,box.Y};handles[1]={box.GetRight(),box.Y};
        handles[2]={box.GetRight(),box.GetBottom()};handles[3]={box.X,box.GetBottom()};
        return box;
    }
    void paintSelection(Graphics& g){
        if(selected<0)return;
        auto& s=slides[paper][selected];Point pts[4];auto box=grips(s,pts);
        Pen edge(tint,1.5f),rim(Color(230,12,18,25),1.5f);SolidBrush fill(tint);
        if(!endpoints(s))g.DrawRectangle(&edge,box);
        for(int i=0;i<(endpoints(s)?2:4);++i){
            g.FillEllipse(&fill,pts[i].X-5,pts[i].Y-5,10,10);
            g.DrawEllipse(&rim,pts[i].X-5,pts[i].Y-5,10,10);
        }
    }
    void endDrag(bool commit){
        if(drag<0)return;
        auto& s=slides[paper][selected];
        if(!commit)s.pose=origin;
        else if(origin.x!=s.pose.x||origin.y!=s.pose.y||origin.u!=s.pose.u||origin.v!=s.pose.v){
            auto& e=history[paper].emplace_back();e.index=selected;e.pose=origin;redo[paper].clear();
        }
        drag=-1;schedule();
    }
    void selectAt(HWND wnd,UINT msg,Point p){
        auto& marks=slides[paper];
        if(msg==WM_MOUSEMOVE&&drag<0){
            auto cursorId=IDC_ARROW;
            if(selected>=0){
                auto& s=marks[selected];Point pts[4];auto box=grips(s,pts);
                if(box.Contains(p)&&!endpoints(s))cursorId=IDC_SIZEALL;
                for(int i=0;i<(endpoints(s)?2:4);++i)
                    if(hypot(pts[i].X-p.X,pts[i].Y-p.Y)<=10)
                        cursorId=endpoints(s)?IDC_CROSS:(i%2?IDC_SIZENESW:IDC_SIZENWSE);
            }
            SetCursor(LoadCursor(nullptr,cursorId));return;
        }
        if(msg==WM_LBUTTONDOWN){
            if(drag>=0)return;
            if(selected>=0){
                auto& s=marks[selected];Point pts[4];auto box=grips(s,pts);
                for(int i=0;i<(endpoints(s)?2:4);++i)
                    if(hypot(pts[i].X-p.X,pts[i].Y-p.Y)<=10){
                        movingEnd=pts[i];fixedEnd=pts[i^(endpoints(s)?1:2)];drag=1;break;
                    }
                if(drag<0&&!endpoints(s)&&box.Contains(p))drag=0;
            }
            if(drag<0){
                selected=pick(p,true);
                if(selected>=0)drag=0;
            }
            if(drag>=0){
                grab=p;origin=marks[selected].pose;SetCapture(wnd);
                if(!drag)SetCursor(LoadCursor(nullptr,IDC_SIZEALL));
            }
            schedule();return;
        }
        if(drag<0)return;
        auto& s=marks[selected];double dx=p.X-grab.X,dy=p.Y-grab.Y;
        if(!drag){s.pose.x=origin.x+dx;s.pose.y=origin.y+dy;}
        else if(dx||dy){
            double a=movingEnd.X-fixedEnd.X,b=movingEnd.Y-fixedEnd.Y,d=max(1.,a*a+b*b);
            double u=1+(dx*a+dy*b)/d,v=endpoints(s)?(dy*a-dx*b)/d:0;
            if(!endpoints(s))u=max(.01,u);
            double scale=hypot(u,v),relative=hypot(origin.u,origin.v);
            if(scale>.00001){
                double f=clamp(scale*relative,.1,12.)/(scale*relative);u*=f;v*=f;
                double x=origin.x-fixedEnd.X,y=origin.y-fixedEnd.Y;
                s.pose={u*origin.u-v*origin.v,v*origin.u+u*origin.v,fixedEnd.X+u*x-v*y,fixedEnd.Y+v*x+u*y};
            }
        }else s.pose=origin;
        if(msg==WM_LBUTTONUP){endDrag(true);ReleaseCapture();}
        schedule();
    }
    // Keep an eraser pass local to the ink it touched, even after a move.
    void finishCut(){
        auto& marks=slides[paper];
        if(marks.empty()||marks.back().tool!=Cut)return;
        Ink cut=std::move(marks.back());marks.pop_back();
        auto mask=make_shared<GraphicsPath>();
        if(cut.points.size()==1)mask->AddEllipse(cut.a.X-14,cut.a.Y-14,28,28);
        else{
            mask->AddLines(cut.points.data(),int(cut.points.size()));
            Pen pen(Color::Black,28.f);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);pen.SetLineJoin(LineJoinRound);
            if(mask->Widen(&pen)!=Ok)return;
        }
        Edit e;
        for(size_t i=0;i<marks.size();++i){
            auto& s=marks[i];auto local=mask;
            if(!s.pose.identity()){
                auto t=s.pose;Matrix m(t.u,t.v,-t.v,t.u,t.x,t.y);m.Invert();
                local.reset(mask->Clone());local->Transform(&m);
            }
            Rect area;local->GetBounds(&area);
            if(!area.IntersectsWith(extent(s)))continue;
            s.holes.push_back(local);e.masks.emplace_back(i,local);
        }
        if(!e.masks.empty()){history[paper].push_back(std::move(e));redo[paper].clear();}
    }
    void paintInk(Graphics& g,const Ink& s){
        if(s.pose.identity()&&s.holes.empty()){stroke(g,s);return;}
        auto saved=g.Save();auto t=s.pose;Matrix m(t.u,t.v,-t.v,t.u,t.x,t.y);g.SetTransform(&m);
        for(auto& path:s.holes)g.SetClip(path.get(),CombineModeExclude);
        stroke(g,s);g.Restore(saved);
    }
    void stroke(Graphics& g,const Ink& item){
        if(item.tool==Cut){
            // Restore the underlying canvas at this point in the stroke order.
            auto saved=g.Save();g.SetCompositingMode(CompositingModeSourceCopy);
            SolidBrush clear(paper?Color(255,248,248,246):Color(1,0,0,0));
            unique_ptr<TextureBrush> texture;
            if(!paper&&still)texture=make_unique<TextureBrush>(still.get());
            Brush* brush=texture?static_cast<Brush*>(texture.get()):&clear;
            Pen pen(brush,28.f);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);pen.SetLineJoin(LineJoinRound);
            if(item.points.size()>1)g.DrawLines(&pen,item.points.data(),int(item.points.size()));
            else g.FillEllipse(brush,item.a.X-14,item.a.Y-14,28,28);
            g.Restore(saved);return;
        }
        auto style=[&](Pen& pen){if(item.dashed){pen.SetDashStyle(DashStyleDash);pen.SetDashCap(DashCapRound);}};
        if(item.tool==InkTriangle||item.tool==InkArrow){
            auto before=g.GetSmoothingMode();g.SetSmoothingMode(SmoothingModeAntiAlias8x8);
            Pen pen(item.color,float(item.width));pen.SetLineJoin(LineJoinRound);
            pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
            style(pen);const auto& pts=item.points;
            if(item.tool==InkTriangle)g.DrawPolygon(&pen,pts.data(),3);
            else{
                // Draw a continuous curve with a swept, round-ended head.
                // The sampled centreline remains available to the eraser.
                int tip=int(pts.size())-7;
                auto xy=[&](int i){return PointF(float(pts[i].X),float(pts[i].Y));};
                auto a=xy(0),b=xy(tip);
                if(tip==1)g.DrawLine(&pen,a,b);
                else{
                    auto mid=xy(tip/2);
                    PointF control=mid+mid-PointF((a.X+b.X)/2,(a.Y+b.Y)/2);
                    auto handle=[&](PointF p){return PointF((p.X+2*control.X)/3,(p.Y+2*control.Y)/3);};
                    g.DrawBezier(&pen,a,handle(a),handle(b),b);
                }
                PointF head[]={xy(tip+2),xy(tip+1),b,xy(tip+5),xy(tip+6)};
                GraphicsPath path;
                for(int k:{0,2}){
                    auto p=head[k],q=head[k+1],r=head[k+2];
                    auto handle=[&](PointF t){return PointF((4*q.X-t.X)/3,(4*q.Y-t.Y)/3);};
                    path.AddBezier(p,handle(r),handle(p),r);
                }
                pen.SetDashStyle(DashStyleSolid);g.DrawPath(&pen,&path);
                if(item.both){
                    auto q=xy(max(1,tip/8));
                    double angle=atan2(q.Y-a.Y,q.X-a.X);
                    float len=hypot(head[0].X-b.X,head[0].Y-b.Y);
                    for(double t:{angle-.46,angle+.46})
                        g.DrawLine(&pen,a,PointF(a.X+len*cos(t),a.Y+len*sin(t)));
                }
            }
            g.SetSmoothingMode(before);return;
        }
        if(item.tool!=PenTool&&item.tool!=Marker){
            auto before=g.GetSmoothingMode();
            g.SetSmoothingMode(SmoothingModeAntiAlias8x8);
            if(item.angle){
                auto saved=g.Save();
                float x=(item.a.X+item.b.X)*.5f,y=(item.a.Y+item.b.Y)*.5f;
                g.TranslateTransform(x,y);g.RotateTransform(item.angle);g.TranslateTransform(-x,-y);
                item.paint(g,item.dashed);g.Restore(saved);
            }else item.paint(g,item.dashed,item.both);
            g.SetSmoothingMode(before);return;
        }
        const auto& pts=item.points;
        Color c=item.color;
        if(item.tool==Marker)c=Color(94,c.GetR(),c.GetG(),c.GetB());
        float thick=item.tool==Marker?float(12+item.width*3):float(item.width);
        Pen pen(c,thick);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);pen.SetLineJoin(LineJoinRound);
        style(pen);
        if(&item==&current&&straight)g.DrawLine(&pen,item.a,item.b);
        else if(item.tool==PenTool&&!item.dashed)
            PenCurve::draw(g,pts,item.pressure,c,thick,item.smooth);
        else if(pts.size()>2)g.DrawCurve(&pen,pts.data(),int(pts.size()),.35f);
        else if(pts.size()==2)g.DrawLine(&pen,pts[0],pts[1]);
        else{SolidBrush b(c);g.FillEllipse(&b,item.a.X-thick/2,item.a.Y-thick/2,thick,thick);}
    }
    void present(){
        if(!animationMessage())return;
        bool partial=!invalid&&!drawing&&!presenter&&mode!=12&&transient.empty();
        invalid=lensMoved=false;
        const double tick=frameTime();
        while(!trail.empty()&&tick-trail.front().time>525)trail.pop_front();
        // Include the old footprint so even the final faded frame erases cleanly.
        RECT currentEffect{},dirty{},screen{0,0,sw,sh};
        if(lens&&still){
            int side=min(230,min(sw,sh));
            int x=clamp(cursor.X-side/2,0,sw-side),y=clamp(cursor.Y-side/2,0,sh-side);
            currentEffect={x-3,y-3,x+side+3,y+side+3};
        }
        for(auto& dot:trail){
            RECT r{dot.p.X-10,dot.p.Y-10,dot.p.X+10,dot.p.Y+10};
            UnionRect(&currentEffect,&currentEffect,&r);
        }
        UnionRect(&dirty,&lastEffect,&currentEffect);
        lastEffect=currentEffect;
        partial=partial&&IntersectRect(&dirty,&dirty,&screen);
        if(!partial)dirty=screen;
        Rect region(dirty.left,dirty.top,dirty.right-dirty.left,dirty.bottom-dirty.top);
        if(partial)for(int y=dirty.top;y<dirty.bottom;y++){
            auto row=(DWORD*)pixels+size_t(y)*sw;
            std::fill(row+dirty.left,row+dirty.right,paper?0xfff8f8f6u:0x01000000u);
        }
        Bitmap b(sw,sh,sw*4,PixelFormat32bppPARGB,(BYTE*)pixels);
        {
            Graphics g(&b);g.SetSmoothingMode(SmoothingModeAntiAlias);
            if(partial)g.SetClip(region);
            else g.Clear(paper?Color(255,248,248,246):Color(1,0,0,0));
            if(!paper&&still)g.DrawImage(still.get(),region,region.X,region.Y,region.Width,region.Height,UnitPixel);
            for(auto& s:slides[paper])
                if(!joined||!snapped||&s!=&slides[paper].back())paintInk(g,s);
            paintSelection(g);
            if(drawing)stroke(g,snapped?preview:current);
            if(typing){
                current.label.push_back(L'|');stroke(g,current);current.label.pop_back();
            }
            if(mode==12&&!pass){
                GraphicsPath cut(FillModeAlternate);cut.AddRectangle(Rect(0,0,sw,sh));cut.AddEllipse(spot.X-radius,spot.Y-radius,2*radius,2*radius);
                SolidBrush dim(Color(170,4,7,13));g.FillPath(&dim,&cut);Pen edge(Color(190,255,255,255),2);
                g.DrawEllipse(&edge,spot.X-radius,spot.Y-radius,2*radius,2*radius);
            }
            highlight(g);
            auto now=GetTickCount64();
            while(!transient.empty()&&now-transient.front().time>2500)transient.pop_front();
            for(auto& item:transient){
                auto copy=item.mark;float fade=std::min(1.f,float(2500-(now-item.time))/600);
                copy.color=Color(BYTE(fade*255),copy.color.GetR(),copy.color.GetG(),copy.color.GetB());stroke(g,copy);
            }
            for(size_t i=1;i<trail.size();i++){
                auto t=trail[i];float amount=1-float(tick-t.time)/525;
                auto c=swatches[hue];Pen p(Color(BYTE(amount*240),c.GetR(),c.GetG(),c.GetB()),1+amount*5);
                p.SetStartCap(LineCapRound);p.SetEndCap(LineCapRound);g.DrawLine(&p,trail[i-1].p,t.p);
            }
            if(!trail.empty()){
                auto t=trail.back();float a=1-float(tick-t.time)/525;
                auto c=swatches[hue];SolidBrush dot(Color(BYTE(255*a),c.GetR(),c.GetG(),c.GetB())),core(Color(BYTE(255*a),255,255,255));
                g.FillEllipse(&dot,t.p.X-7,t.p.Y-7,14,14);g.FillEllipse(&core,t.p.X-3,t.p.Y-3,6,6);
            }
        }
        POINT origin{ox,oy},zero{};SIZE size{sw,sh};BLENDFUNCTION alpha{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        UPDATELAYEREDWINDOWINFO update{sizeof update,nullptr,&origin,&size,layer,&zero,0,&alpha,ULW_ALPHA,&dirty};
        if(!partial||!UpdateLayeredWindowIndirect(overlay,&update))
            UpdateLayeredWindow(overlay,nullptr,&origin,&size,layer,&zero,0,&alpha,ULW_ALPHA);
    }
    void exitFrame(BYTE opacity)override{
        if(closing){
            // Reuse the last ink surface; no stroke rasterization during the exit.
            POINT origin{ox,oy},zero{};SIZE size{sw,sh};
            BLENDFUNCTION blend{AC_SRC_OVER,0,opacity,AC_SRC_ALPHA};
            UpdateLayeredWindow(overlay,nullptr,&origin,&size,layer,&zero,0,&blend,ULW_ALPHA);
        }
    }
    void close()override{
        if(closing)return;
        if(!motion){View::close();return;}
        stopPointer();
        hideTip();
        KillTimer(h,5);
        SetWindowLongPtrW(overlay,GWL_EXSTYLE,GetWindowLongPtrW(overlay,GWL_EXSTYLE)|WS_EX_TRANSPARENT);
        transition(true);
    }
    UINT animationMessage()const override{return invalid||lensMoved||!trail.empty()||!transient.empty()?5:0;}
    void schedule(){invalid=true;}
    void draw(Graphics& g)override{
        Strip row{*this,g,12,6};
        if(section==62){
            row.x=12;row.pitch=32;
            row.icon(60);row.divider();row.palette(swatches,hue,20);row.divider();
            for(int i=0;i<4;i++)row.icon(70+i,widths[i]==weight,62,min(widths[i],10));
            row.divider();row.icon(46,smoothing!=0,185);row.icon(36,temporary);row.icon(38,presenter,97);
            return;
        }
        if(section==61){
            row.x=6;row.pitch=32;
            row.icon(60);row.divider();
            for(int id:{int(Box),int(CircleTool),int(Step),int(Type)})row.icon(id,!pass&&mode==id);
            row.icon(40,snapEnabled,124);
            row.icon(41,dashed,181);row.icon(42,both,182);row.icon(43,partialErase,183);
            row.divider();row.icon(10,paper);row.icon(32,false,42);row.icon(63,false,175);
            return;
        }
        if(section==63){
            row.x=26;row.pitch=51;
            row.icon(60);row.divider();row.icon(12,mode==12);row.icon(38,presenter,97);
            row.icon(37,!!still);row.divider();
            row.icon(34,false,22);row.icon(35,false,21);row.icon(39,lens,98);
            return;
        }
        row.x=6;row.pitch=32;
        const int tools[]={0,SelectInk,PenTool,Marker,8,Arrow,9};
        for(int id:tools)row.icon(id,pass?id==0:mode==id,id==SelectInk?184:id);
        hits.emplace_back(Rect(row.x,6,32,34),62);
        roundBox(g,{row.x+5,12,22,22},6,hover==62?ink:muted);
        roundBox(g,{row.x+6,13,20,20},5,swatches[hue]);row.x+=row.pitch;
        row.divider();row.icon(31,false,41);row.icon(33);row.divider();
        row.icon(61,paper||still||(!pass&&(mode==Box||mode==CircleTool||mode==Step||mode==Type||mode==12)));
        row.icon(11,false,44);
    }
    void switchStrip(int next){
        section=next;hover=-1;hits.clear();repaint();
    }
    void interaction(bool cursor){
        stopPointer();selected=-1;
        pass=cursor;if(cursor){paper=false;still.reset();lens=false;presenter=false;shortcut.clear();}
        LONG_PTR bits=GetWindowLongPtrW(overlay,GWL_EXSTYLE);
        SetWindowLongPtrW(overlay,GWL_EXSTYLE,cursor?bits|WS_EX_TRANSPARENT:bits&~LONG_PTR(WS_EX_TRANSPARENT));
        if(!cursor){SetForegroundWindow(overlay);SetFocus(overlay);}
        SetWindowPos(h,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);
        invalid=true;present();repaint();
    }
    void click(int id)override{
        if(drag>=0)stopPointer();
        if(selected>=0){selected=-1;schedule();present();}
        finishText(true);lastPen=0;
        if(id==46){hideTip();smoothing=PenCurve::choose(h,smoothing);repaint();return;}
        if(id>=41&&id<=43){
            bool& flag=id==41?dashed:id==42?both:partialErase;
            flag=!flag;hideTip();repaint();return;
        }
        if(id==40){
            cancelSnap();snapEnabled=!snapEnabled;hideTip();repaint();
            DWORD enabled=snapEnabled;
            if(persistSnap)RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"InkHoldToSnap",REG_DWORD,&enabled,sizeof enabled);
            return;
        }
        if(id>=60&&id<=63){switchStrip(id==60?(section==63?61:0):id);return;}
        if(id>=70&&id<74){weight=widths[id-70];switchStrip(0);interaction(false);return;}
        if(section==62||((section==61||section==63)&&(id==0||id==SelectInk||id==PenTool||id==Marker||id==Arrow||id==8||id==9||id==36)))switchStrip(0);
        if(id==11){close();return;}
        if(id==38||id==39){
            POINT p;GetCursorPos(&p);cursor={p.x-ox,p.y-oy};
            if(id==38){presenter=!presenter;shortcut.clear();}
            else{
                if(!still)click(37);
                lens=still&&!lens;paper=false;
            }
            interaction(false);return;
        }
        if(id==37){
            lens=false;
            if(still)still.reset();
            else{
                ShowWindow(h,SW_HIDE);ShowWindow(overlay,SW_HIDE);DwmFlush();
                safe([&]{still=freeze(ox,oy,sw,sh);});
                ShowWindow(overlay,SW_SHOWNOACTIVATE);ShowWindow(h,SW_SHOWNOACTIVATE);
            }
            paper=false;interaction(false);return;
        }
        if(id==12){POINT where;GetCursorPos(&where);spot={where.x-ox,where.y-oy};mode=12;interaction(false);return;}
        if(id==36){temporary=!temporary;mode=PenTool;interaction(false);return;}
        if(id==0){interaction(true);return;}
        if(id==10){lens=false;paper=!paper;if(paper&&hue==4)hue=1;interaction(false);return;}
        if((id>0&&id<10)||id==CircleTool||id==SelectInk){mode=id;interaction(false);return;}
        if(id>=20&&id<26){hue=id-20;interaction(false);}
        if(id==30)weight=weight==4?7:weight==7?12:weight==12?2:4;
        auto& marks=slides[paper];
        if(id==31||id==32)replay(id==32);
        if(id==33){
            stopPointer();transient.clear();trail.clear();
            if(!marks.empty()){
                redo[paper].clear();history[paper].emplace_back();
                while(!marks.empty()){
                    history[paper].back().removed.emplace_back(marks.size()-1,std::move(marks.back()));marks.pop_back();
                }
            }
        }
        if(id==34||id==35){
            ShowWindow(h,SW_HIDE);DwmFlush();
            safe([&]{auto shot=freeze(ox,oy,sw,sh);if(id==34)copyPic(overlay,shot);else exportPNG(overlay,shot);});
            ShowWindow(h,SW_SHOWNOACTIVATE);interaction(pass);
        }
        invalid=true;present();repaint();
    }
    int pick(Point pos,bool selecting=false){
        auto& marks=slides[paper];
        for(int i=int(marks.size())-1;i>=0;i--){
            auto& mark=marks[i];bool hit=false;Point p=pos;
            if(mark.tool==Cut)continue;
            p=mark.pose.local(pos);
            int tolerance=int(ceil((selecting?6.:14.)/hypot(mark.pose.u,mark.pose.v)));
            if(any_of(mark.holes.begin(),mark.holes.end(),[&](const Mask& hole){return hole->IsVisible(p);}))continue;
            if(mark.angle){
                double x=(mark.a.X+mark.b.X)*.5,y=(mark.a.Y+mark.b.Y)*.5,t=-mark.angle*.01745329252;
                double dx=p.X-x,dy=p.Y-y;
                p={int(round(x+dx*cos(t)-dy*sin(t))),int(round(y+dx*sin(t)+dy*cos(t)))};
            }
            if(mark.tool==PenTool||mark.tool==Marker||mark.tool==Arrow||mark.tool==InkTriangle||mark.tool==InkArrow){
                Point prev=mark.a;
                auto nearLine=[&](Point dot){
                    double dx=dot.X-prev.X,dy=dot.Y-prev.Y,x=p.X-prev.X,y=p.Y-prev.Y;
                    double t=clamp((x*dx+y*dy)/max(1.,dx*dx+dy*dy),0.,1.);
                    double radius=tolerance+(mark.tool==Marker?6+1.5*mark.width:mark.width);
                    prev=dot;
                    return (x-t*dx)*(x-t*dx)+(y-t*dy)*(y-t*dy)<=radius*radius;
                };
                hit=mark.tool==Arrow?nearLine(mark.b):any_of(mark.points.begin(),mark.points.end(),nearLine);
            }else if(mark.tool==Type){
                hit=extent(mark).Contains(p);
            }else if(mark.tool==Step)hit=hypot(p.X-mark.a.X,p.Y-mark.a.Y)<=12+tolerance+mark.width;
            else{
                Rect r=bounds(mark.a,mark.b);int reach=tolerance+mark.width/2;
                Rect outer=r;outer.Inflate(reach,reach);
                if(!outer.Contains(p))continue;
                Rect inner=r;inner.Inflate(-reach,-reach);
                auto inside=[&](Rect b){
                    if(b.Width<=0||b.Height<=0)return false;
                    if(mark.tool==Box)return !!b.Contains(p);
                    double x=2.*(p.X-b.X)/b.Width-1,y=2.*(p.Y-b.Y)/b.Height-1;
                    return x*x+y*y<=1;
                };
                hit=inside(outer)&&(selecting||!inside(inner));
            }
            if(hit)return i;
        }
        return -1;
    }
    void erase(Point pos){
        auto& marks=slides[paper];
        int i=pick(pos);
        if(i>=0){
            if(!swept){lastPen=0;history[paper].emplace_back();redo[paper].clear();swept=true;}
            history[paper].back().removed.emplace_back(i,std::move(marks[i]));
            marks.erase(marks.begin()+i);schedule();
        }
    }
    static LRESULT CALLBACK canvasProc(HWND wnd,UINT msg,WPARAM wp,LPARAM lp){
        if(msg==WM_NCCREATE)SetWindowLongPtrW(wnd,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCT*)lp)->lpCreateParams);
        auto self=(Lecture*)GetWindowLongPtrW(wnd,GWLP_USERDATA);
        if(msg==WM_NCDESTROY){
            SetWindowLongPtrW(wnd,GWLP_USERDATA,0);
            if(self)self->overlay=nullptr;
        }else if(self)return self->input(wnd,msg,wp,lp);
        return DefWindowProcW(wnd,msg,wp,lp);
    }
    LRESULT input(HWND wnd,UINT msg,WPARAM wp,LPARAM lp){
        if(closing&&msg==WM_CLOSE)return 0;
        if(closing)return DefWindowProcW(wnd,msg,wp,lp);
        if(msg==WM_SETCURSOR&&mode==SelectInk&&LOWORD(lp)==HTCLIENT)return TRUE;
        if(msg==WM_POINTERCAPTURECHANGED&&stylus&&GET_POINTERID_WPARAM(wp)==stylus){
            stylus=0;stopPointer();schedule();return 0;
        }
        if(msg==WM_POINTERDOWN||msg==WM_POINTERUPDATE||msg==WM_POINTERUP){
            POINTER_PEN_INFO info{};auto id=GET_POINTERID_WPARAM(wp);
            if(GetPointerPenInfo(id,&info)){
                if(msg==WM_POINTERDOWN&&!stylus)stylus=id;
                if(stylus!=id)return 0;
                POINT p=info.pointerInfo.ptPixelLocation;ScreenToClient(wnd,&p);
                if(info.pointerInfo.pointerFlags&POINTER_FLAG_CANCELED){
                    stylus=0;stopPointer();schedule();return 0;
                }
                bool erasePen=msg==WM_POINTERDOWN?(info.penFlags&(PEN_FLAG_ERASER|PEN_FLAG_BARREL|PEN_FLAG_INVERTED))!=0:erasing==MK_RBUTTON;
                UINT button=erasePen?MK_RBUTTON:MK_LBUTTON;
                UINT event=msg==WM_POINTERDOWN?(erasePen?WM_RBUTTONDOWN:WM_LBUTTONDOWN):
                    msg==WM_POINTERUP?(erasePen?WM_RBUTTONUP:WM_LBUTTONUP):WM_MOUSEMOVE;
                force=(info.penMask&PEN_MASK_PRESSURE)?.32f+1.12f*min(1.f,info.pressure/1024.f):0;
                if(msg==WM_POINTERUP)stylus=0;
                input(wnd,event,button|(GetKeyState(VK_SHIFT)<0?MK_SHIFT:0),MAKELPARAM(p.x,p.y));
                force=0;return 0;
            }
        }
        if(typing&&msg==WM_CHAR){
            if(wp==VK_BACK&&!current.label.empty()){
                auto c=current.label.back();current.label.pop_back();
                if(IS_LOW_SURROGATE(c)&&!current.label.empty()&&IS_HIGH_SURROGATE(current.label.back()))current.label.pop_back();
            }else if(wp>=32&&wp!=127&&current.label.size()<512)current.label+=wchar_t(wp);
            schedule();return 0;
        }
        if(typing&&(msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN||msg==Protocol::ToggleInk))finishText(true);
        if(section&&(msg==Protocol::ToggleInk||(section==62&&msg==WM_LBUTTONDOWN)))switchStrip(0);
        if(msg==Protocol::ToggleInk){interaction(!pass);return 0;}
        if(msg==WM_CLOSE){close();return 0;}
        if(msg==WM_TIMER&&wp==holdTimer){
            KillTimer(wnd,holdTimer);
            auto now=GetTickCount64();
            if(deadline>now){SetTimer(wnd,holdTimer,UINT(deadline-now),nullptr);return 0;}
            resolveHold();return 0;
        }
        if(msg==WM_MOUSEWHEEL&&lens){magnification=clamp(magnification+(GET_WHEEL_DELTA_WPARAM(wp)>0?.25f:-.25f),1.25f,6.f);schedule();return 0;}
        if(msg==WM_MOUSEWHEEL&&mode==12){radius=clamp(radius+(GET_WHEEL_DELTA_WPARAM(wp)>0?16:-16),44,640);schedule();return 0;}
        if(msg==WM_CAPTURECHANGED||msg==WM_CANCELMODE){stopPointer();schedule();return 0;}
        if(msg==WM_RBUTTONDOWN||(mode==9&&msg==WM_LBUTTONDOWN)){
            if(!drawing&&!erasing&&!pass&&drag<0){
                if(selected>=0){selected=-1;schedule();}
                erasing=msg==WM_RBUTTONDOWN?MK_RBUTTON:MK_LBUTTON;swept=false;
                SetCapture(wnd);previous={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
                if(partialErase){
                    lastPen=0;
                    if(!slides[paper].empty()){
                        slides[paper].emplace_back(Mark{Cut,previous,previous,{},28,{previous},{}});
                        swept=true;schedule();
                    }
                }else erase(previous);
            }
            return 0;
        }
        if(erasing){
            if(msg==WM_MOUSEMOVE){
                Point p(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
                if(partialErase){
                    if(swept){sample(slides[paper].back().points,p);schedule();}
                    return 0;
                }
                int dx=p.X-previous.X,dy=p.Y-previous.Y;
                int steps=int(ceil(hypot(dx,dy)/12));
                for(int i=1;i<=steps;++i)erase({previous.X+dx*i/steps,previous.Y+dy*i/steps});
                previous=p;
            }
            if((erasing==MK_RBUTTON&&msg==WM_RBUTTONUP)||(erasing==MK_LBUTTON&&msg==WM_LBUTTONUP))stopPointer();
            if(msg>=WM_MOUSEFIRST&&msg<=WM_MOUSELAST)return 0;
        }
        if(msg==WM_RBUTTONUP)return 0;
        if(msg==WM_MOUSEMOVE||msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP){
            Point p(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
            if(presenter||lens){cursor=p;if(presenter)schedule();else lensMoved=true;}
            if(mode==SelectInk){selectAt(wnd,msg,p);return 0;}
            if(mode==12){spot=p;schedule();return 0;}
            if(mode==8){
                trail.push_back({p,frameTime()});return 0;
            }
            if(mode==9)return 0;
            if(msg==WM_LBUTTONDOWN){
                if(mode==Type){
                    lastPen=0;typing=true;SetFocus(wnd);
                    current=Mark{Type,p,p,swatches[hue],weight,{},{}};
                    schedule();return 0;
                }
                SetCapture(wnd);drawing=true;freehand=false;
                joinCandidate=mode==PenTool&&lastPen&&GetTickCount64()-lastPen<2200;
                lastPen=0;
                current=Mark{mode,p,p,swatches[hue],weight,{p},L""};
                current.dashed=dashed;current.both=both;current.smooth=smoothing;
                if(force&&mode==PenTool)current.pressure.push_back(force);
                if(mode==Step)current.label=to_wstring(1+count_if(slides[paper].begin(),slides[paper].end(),[](auto& m){return m.tool==Step;}));
            }
            if(drawing){
                current.b=p;
                straight=(wp&MK_SHIFT)&&(mode==PenTool||mode==Marker);
                if(wp&MK_SHIFT){
                    int dx=p.X-current.a.X,dy=p.Y-current.a.Y;
                    if(mode==Arrow||straight){double angle=round(atan2(dy,dx)/.7853981634)*.7853981634;
                        current.b={current.a.X+int(round(hypot(dx,dy)*cos(angle))),current.a.Y+int(round(hypot(dx,dy)*sin(angle)))};}
                    if(mode==Box||mode==CircleTool){int n=max(abs(dx),abs(dy));current.b={current.a.X+(dx<0?-n:n),current.a.Y+(dy<0?-n:n)};}
                }
                if(mode==Marker||mode==PenTool){
                    if(mode==PenTool&&!current.smooth){
                        if(!current.points.back().Equals(p))current.points.push_back(p);
                    }else sample(current.points,p);
                }
                if(mode==PenTool){
                    if(!current.pressure.empty()&&current.pressure.size()<current.points.size())
                        current.pressure.push_back(.55f*current.pressure.back()+.45f*(force?force:1.f));
                    if(snapped){straight=false;adjust(p);}
                    else if(!snapEnabled||straight||temporary||freehand)cancelSnap();
                    else if(msg==WM_LBUTTONDOWN||hypot(p.X-rest.X,p.Y-rest.Y)>7){
                        rest=p;snapped=joined=false;
                        if(!deadline)SetTimer(wnd,holdTimer,holdMs,nullptr);
                        deadline=GetTickCount64()+holdMs;
                    }
                }
                if(msg==WM_LBUTTONUP){
                    // Mouse input can be delivered before an already-due WM_TIMER.
                    if(deadline&&GetTickCount64()>=deadline){KillTimer(wnd,holdTimer);resolveHold();}
                    bool replace=snapped&&joined;
                    if(snapped)current=std::move(preview);
                    cancelSnap();
                    if(straight){current.points={current.a,current.b};current.pressure.clear();}
                    ReleaseCapture();drawing=false;
                    if(temporary&&mode==PenTool){transient.push_back({std::move(current),GetTickCount64()});}
                    else{
                        auto& marks=slides[paper];redo[paper].clear();
                        if(replace){
                            // The shaft already has an add entry. Undo both parts together.
                            marks.back()=std::move(current);
                        }else{
                            if(current.tool==PenTool)lastPen=GetTickCount64();
                            marks.push_back(std::move(current));history[paper].push_back({true,{}});
                        }
                    }
                }
                schedule();
            }
            return 0;
        }
        return DefWindowProcW(wnd,msg,wp,lp);
    }
    bool pre(MSG& m)override{
        if(closing&&m.message==WM_KEYDOWN)return true;
        if(m.message!=WM_KEYDOWN)return false;
        if(typing){
            if(m.wParam==VK_ESCAPE||m.wParam==VK_RETURN){finishText(m.wParam==VK_RETURN);return true;}
            return false;
        }
        if(drawing&&m.wParam==VK_ESCAPE&&snapped){
            cancelSnap();freehand=true;schedule();return true;
        }
        if(drag>=0){
            if(m.wParam==VK_ESCAPE){endDrag(false);ReleaseCapture();}
            return true;
        }
        if(m.wParam==VK_ESCAPE&&selected>=0){selected=-1;schedule();return true;}
        if(drawing||erasing)return true;
        if(presenter&&(m.hwnd==h||m.hwnd==overlay)){
            wchar_t key[64]={};GetKeyNameTextW(LONG(m.lParam),key,64);
            shortcut=Str(GetKeyState(VK_CONTROL)<0?L"Ctrl + ":L"")+(GetKeyState(VK_SHIFT)<0?L"Shift + ":L"")+key;
            SetTimer(h,8,900,nullptr);schedule();
        }
        if(m.wParam==VK_ESCAPE){if(section)click(60);else close();return true;}
        for(auto& b:bindings)if(b.key==m.wParam){click(b.action);return true;}
        return false;
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_TIMER&&w==8){KillTimer(h,8);shortcut.clear();schedule();return 0;}
        if(m==WM_TIMER&&w==5){if(!closing)present();return 0;}
        if(closing&&m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST)return 0;
        track(m,l,w);
        if(m==WM_LBUTTONDOWN&&hit(GET_X_LPARAM(l),GET_Y_LPARAM(l))<0){ReleaseCapture();SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,l);return 0;}
        return View::message(m,w,l);
    }
    void start(bool verify=false,int initialMode=0){
        persistSnap=!verify;
        if(persistSnap)readSnap();
        ox=GetSystemMetrics(SM_XVIRTUALSCREEN);oy=GetSystemMetrics(SM_YVIRTUALSCREEN);sw=GetSystemMetrics(SM_CXVIRTUALSCREEN);sh=GetSystemMetrics(SM_CYVIRTUALSCREEN);
        WNDCLASSW c={};c.hInstance=instance;c.lpszClassName=L"Oryn.LiveInk";c.lpfnWndProc=canvasProc;c.hCursor=LoadCursor(nullptr,IDC_CROSS);RegisterClassW(&c);
        overlay=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_TOOLWINDOW,c.lpszClassName,L"Live Ink",WS_POPUP,ox,oy,sw,sh,nullptr,nullptr,instance,this);
        layer=CreateCompatibleDC(nullptr);BITMAPINFO bi{};bi.bmiHeader={sizeof(BITMAPINFOHEADER),sw,-sh,1,32,BI_RGB};
        bitmap=CreateDIBSection(layer,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);require(overlay&&layer&&bitmap,L"Couldn't create the annotation layer.");
        old=(HBITMAP)SelectObject(layer,bitmap);require(old!=nullptr,L"Annotation surface unavailable.");
        POINT p;GetCursorPos(&p);MONITORINFO mi={sizeof mi};GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
        create(L"Kitski Live Ink",barWidth,barHeight,true,(mi.rcWork.left+mi.rcWork.right-barWidth)/2,mi.rcWork.top+20);
        SetWindowLongPtrW(h,GWLP_HWNDPARENT,(LONG_PTR)overlay);
        SetWindowDisplayAffinity(h,0x11);

        forceMotion=verify;travel=8;
        present();ShowWindow(overlay,SW_SHOWNOACTIVATE);
        if(initialMode)click(initialMode);
        if(!verify)loop();
#ifdef ORYN_ENABLE_TESTS
        else{
            show();
            auto checkAnimation=[&](BYTE expected){
                auto limit=Clock::now()+std::chrono::seconds(2);
                while(animating&&Clock::now()<limit){
                    MSG m;
                    if(PeekMessageW(&m,nullptr,0,0,PM_REMOVE))DispatchMessageW(&m);
                    else MsgWaitForMultipleObjects(0,nullptr,FALSE,20,QS_ALLINPUT);
                }
                BYTE opacity=0;
                require(!animating&&sheet&&BYTE(visibility*255+.5f)==expected,L"Toolbar animation");
            };
            checkAnimation(255);
            click(8);
            input(overlay,WM_MOUSEMOVE,0,MAKELPARAM(130,120));present();
            require((((DWORD*)pixels)[120*sw+130]>>24)>200,L"Laser dot");
            trail.back().time-=600;present();
            require((((DWORD*)pixels)[120*sw+130]>>24)==1&&!animationMessage(),L"Laser cleanup");
            still=canvas(sw,sh);
            {Graphics g(still.get());g.Clear(Color::White);SolidBrush black(Color::Black);g.FillRectangle(&black,142,100,16,100);}
            lens=true;cursor={120,120};schedule();present();
            require((((DWORD*)pixels)[120*sw+150]&255)>200,L"Lens");
            cursor={sw-120,sh-120};lensMoved=true;present();
            require((((DWORD*)pixels)[120*sw+150]&255)<20,L"Lens cleanup");
            lens=false;still.reset();schedule();present();
            click(61);UpdateWindow(h);require(hit(75,20)==Box,L"Shape strip");click(Box);
            UpdateWindow(h);
            require(snapEnabled&&hit(192,20)==40&&hits.back().first.GetRight()<=barWidth,L"Hold to snap control");
            click(40);require(!snapEnabled&&section==61,L"Disable snapping");
            click(PenTool);
            input(overlay,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(80,110));
            input(overlay,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(160,110));
            require(!deadline,L"Disabled hold timer");stopPointer();
            click(61);click(40);
            for(int shape:{int(Box),int(CircleTool)}){
                click(shape);
                input(overlay,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(80,100));
                input(overlay,WM_LBUTTONUP,0,MAKELPARAM(200,220));
                require(section==61&&slides[0].back().tool==shape,L"Stay in shapes");
            }
            auto sweep=[&](int x,int y,int end){
                input(overlay,WM_RBUTTONDOWN,MK_RBUTTON,MAKELPARAM(x,y));
                input(overlay,WM_MOUSEMOVE,MK_RBUTTON,MAKELPARAM(end,y));
                input(overlay,WM_RBUTTONUP,0,MAKELPARAM(end,y));
            };
            require(partialErase,L"Partial eraser default");click(43);
            sweep(140,160,140);require(slides[0].size()==2,L"Empty interior");
            sweep(30,160,230);require(slides[0].empty()&&section==61&&mode==CircleTool&&!erasing,L"Temporary erase");
            click(31);require(slides[0].size()==2&&slides[0][0].tool==Box,L"Undo sweep");
            click(32);require(slides[0].empty(),L"Redo sweep");
            click(62);UpdateWindow(h);require(hit(70,20)==20,L"Colour strip");click(71);
            require(section==0&&weight==4,L"Stroke width");click(PenTool);
            for(int attempt:{0,1,2}){
                bool move=attempt!=0;
                input(overlay,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(80,110));
                for(Point p:vector<Point>{{180,110},{180,190},{80,190},{81,111}})
                    input(overlay,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(p.X,p.Y));
                auto due=deadline;
                input(overlay,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(84,113));
                require(due&&deadline==due&&!snapped,L"Tolerate small hold movements");
                if(move){deadline=1;input(overlay,WM_TIMER,holdTimer,0);}
                else{
                    MSG msg;
                    while(!snapped&&GetTickCount64()<due+300){
                        if(PeekMessageW(&msg,overlay,WM_TIMER,WM_TIMER,PM_REMOVE))DispatchMessageW(&msg);
                        else Sleep(2);
                    }
                    require(GetTickCount64()>=due,L"Premature snap");
                }
                require(snapped&&preview.tool==Box,L"Pen hold preview");
                if(move){
                    input(overlay,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(51,111));
                    require(snapped&&abs(preview.angle)>1,L"Rotate snapped box");
                    if(attempt==1){MSG escape{overlay,WM_KEYDOWN,VK_ESCAPE};pre(escape);}
                }
                input(overlay,WM_LBUTTONUP,0,MAKELPARAM(move?51:81,111));
                require(slides[0].back().tool==(attempt==1?PenTool:Box)&&!deadline,L"Pen hold release");
                if(attempt==2)require(abs(slides[0].back().angle)>1,L"Commit rotated box");
                click(31);
            }
            auto drawTest=[&]{
                input(overlay,WM_LBUTTONDOWN,0,MAKELPARAM(80,110));
                input(overlay,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(100,110));
                input(overlay,WM_LBUTTONUP,0,MAKELPARAM(120,110));present();
            };
            auto penStroke=[&](vector<Point> points,bool hold){
                input(overlay,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(points.front().X,points.front().Y));
                for(auto p:points)input(overlay,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(p.X,p.Y));
                if(hold){deadline=1;input(overlay,WM_TIMER,holdTimer,0);present();}
                input(overlay,WM_LBUTTONUP,0,MAKELPARAM(points.back().X,points.back().Y));present();
            };
            penStroke({{90,190},{130,160},{170,151},{210,160},{250,190}},false);
            penStroke({{220,180},{250,190},{240,160}},true);
            require(slides[0].size()==1&&slides[0].back().tool==InkArrow,L"Joined curved arrow");
            click(31);require(slides[0].empty(),L"Undo entire arrow");
            click(32);require(slides[0].back().tool==InkArrow,L"Redo head");
            sweep(170,151,170);require(slides[0].empty(),L"Erase curved shaft");
            penStroke({{100,100},{215,100},{188,86},{215,100},{188,114}},true);
            require(slides[0].back().tool==InkArrow,L"Single stroke arrow");click(31);
            penStroke({{137,322},{143,299},{154,265},{165,239},{174,221},{186,206},{205,194},{230,183},{253,177},{282,171},{312,167},{342,164},{370,162},{399,160},{308,133},{372,133},{391,135},{404,140},{404,157},{371,214}},true);
            require(slides[0].back().tool==InkArrow&&slides[0].back().b.X>385,L"Asymmetric hook");click(31);
            penStroke({{100,200},{155,105},{210,200},{100,200}},true);
            require(slides[0].back().tool==InkTriangle,L"Triangle");click(31);
            penStroke({{106,213},{117,202},{125,186},{134,160},{145,124},{154,107},{166,93},{176,84},{182,81},{184,96},{190,121},{198,145},{208,166},{222,193},{195,197},{157,203},{115,210},{90,214},{66,218}},true);
            require(slides[0].back().tool==InkTriangle,L"Triangle past the corner");click(31);
            penStroke({{100,150},{100,60},{220,60},{220,150},{62,150}},true);
            require(slides[0].back().tool==Box,L"Box past the corner");click(31);
            click(Type);input(overlay,WM_LBUTTONDOWN,0,MAKELPARAM(60,60));
            for(auto c:Str(L"Oryn!"))input(overlay,WM_CHAR,c,0);
            input(overlay,WM_CHAR,VK_BACK,0);
            MSG enter{overlay,WM_KEYDOWN,VK_RETURN};pre(enter);present();
            require(slides[0].back().label==L"Oryn",L"Text gesture");
            click(33);click(31);require(slides[0].size()==1,L"Undo clear");click(32);
            click(PenTool);click(41);click(42);
            penStroke({{100,100},{215,100},{188,86},{215,100},{188,114}},true);
            require(slides[0].back().dashed&&slides[0].back().both,L"Snap styles");
            click(31);click(41);click(42);
            force=.35f;drawTest();force=0;
            require(slides[0].back().pressure.size()==3,L"Pen pressure");click(31);
            drawTest();require(!slides[0].empty()&&(((DWORD*)pixels)[110*sw+100]>>24)>30,L"Stroke");
            click(43);sweep(100,110,101);present();
            require((((DWORD*)pixels)[110*sw+100]>>24)<5&&(((DWORD*)pixels)[110*sw+81]>>24)>20,L"Partial erase");
            require(toolName(9)==L"Eraser (E)"&&toolName(0)==L"Cursor (Space)"&&
                toolName(SelectInk)==L"Select and resize (V)",L"Annotate shortcuts");
            MSG key{overlay,WM_KEYDOWN,'E'};pre(key);require(mode==9,L"Eraser shortcut");
            key.wParam='V';pre(key);require(mode==SelectInk,L"Selection shortcut");UpdateWindow(h);
            require(hit(54,20)==SelectInk&&hits.back().first.GetRight()<=barWidth,L"Selection button");
            {
                Lecture toolbar;toolbar.look.highlight=false;
                Bitmap strip(barWidth,barHeight,PixelFormat32bppARGB);
                {Graphics g(&strip);g.Clear(Color(0,0,0,0));g.SetSmoothingMode(SmoothingModeAntiAlias);toolbar.draw(g);}
                int painted=0;
                for(int y=13;y<=33;++y)for(int x=44;x<=64;++x){
                    Color pixel;strip.GetPixel(x,y,&pixel);
                    if(pixel.GetA()>64)++painted;
                }
                require(painted>40,L"Visible Select and resize icon");
            }
            auto dragTo=[&](int x,int y,int x2,int y2){
                input(overlay,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
                input(overlay,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x2,y2));
                input(overlay,WM_LBUTTONUP,0,MAKELPARAM(x2,y2));present();
            };
            dragTo(81,110,81,170);
            require(selected==0&&slides[0][0].pose.y==60,L"Move cut stroke");
            click(60);present();
            require((((DWORD*)pixels)[170*sw+100]>>24)<5&&(((DWORD*)pixels)[170*sw+81]>>24)>20,L"Move with erasure");
            click(31);click(31);require((((DWORD*)pixels)[110*sw+100]>>24)>30,L"Restore partial erase");click(43);
            click(31);require(slides[0].empty(),L"Undo");click(32);require(!slides[0].empty(),L"Redo");
            click(Arrow);dragTo(50,75,200,75);click(SelectInk);
            dragTo(150,75,160,95);dragTo(210,95,160,155);
            auto& arrow=slides[0].back();
            require(arrow.pose.map(arrow.b).Y==155&&arrow.pose.map(arrow.a).X==60,L"Adjust arrow endpoint");
            click(31);require(arrow.pose.map(arrow.b).Y==95,L"Undo resize");
            click(32);require(arrow.pose.map(arrow.b).Y==155,L"Redo resize");
            click(31);click(31);click(31);
            click(Type);input(overlay,WM_LBUTTONDOWN,0,MAKELPARAM(50,200));input(overlay,WM_CHAR,'A',0);pre(enter);
            click(SelectInk);dragTo(60,210,100,250);
            Point handles[4];grips(slides[0].back(),handles);auto corner=handles[2];
            dragTo(corner.X,corner.Y,corner.X+50,corner.Y+50);
            require(slides[0].back().pose.u>1.5,L"Resize text");
            click(31);click(31);click(31);
            click(0);require(GetWindowLongPtrW(overlay,GWL_EXSTYLE)&WS_EX_TRANSPARENT,L"Cursor");
            click(12);click(36);drawTest();require(!transient.empty(),L"Fading pen");
            transient.front().time-=3000;present();require(transient.empty(),L"Expiry");
            click(36);click(10);require(paper&&slides[1].empty(),L"Board");
            drawTest();click(43);sweep(100,110,100);present();
            require(((DWORD*)pixels)[110*sw+100]==0xfff8f8f6u,L"Erase on board");
            click(10);still=canvas(sw,sh);
            {Graphics g(still.get());g.Clear(Color(255,12,34,56));}
            sweep(100,110,100);present();
            require(((DWORD*)pixels)[110*sw+100]==0xff0c2238u,L"Erase on frozen frame");
            close();checkAnimation(0);require(finished,L"Exit");
        }
#endif
    }
    ~Lecture() override{
        if(overlay)DestroyWindow(overlay);
        if(layer&&old)SelectObject(layer,old);
        if(bitmap)DeleteObject(bitmap);
        if(layer)DeleteDC(layer);
    }
};
