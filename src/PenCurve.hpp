#pragma once
// Keep the input points for undo, hit testing and shape recognition. Only the
// displayed centreline is filtered. Distance, rather than event rate, sets the
// noise threshold so slow handwriting and quick flourishes behave alike.
namespace PenCurve {
inline Str name(int amount){
    return amount==2?L"Strong":amount?L"Light":L"Off";
}
inline int choose(HWND window,int amount){
    HMENU menu=CreatePopupMenu();
    if(!menu)return amount;
    for(int i=0;i<3;i++)
        AppendMenuW(menu,MF_STRING|(amount==i?MF_CHECKED:0),i+1,name(i).c_str());
    POINT p{};GetCursorPos(&p);
    int id=OrynMenu::show(menu,window,p);DestroyMenu(menu);
    return id?id-1:amount;
}
inline PointF mix(PointF a,PointF b,float t){
    return {a.X+(b.X-a.X)*t,a.Y+(b.Y-a.Y)*t};
}
template<class P>
void draw(Graphics& g,const vector<P>& raw,const vector<float>& pressure,
          Color color,float width,int smoothing,float unit=1){
    if(raw.empty())return;
    auto point=[&](size_t i){return PointF(float(raw[i].X),float(raw[i].Y));};
    bool variable=pressure.size()==raw.size();
    auto weight=[&](size_t i){return width*(variable?pressure[i]:1.f);};
    auto prior=g.GetSmoothingMode();g.SetSmoothingMode(SmoothingModeAntiAlias);
    if(raw.size()==1){
        auto p=point(0);float w=weight(0);SolidBrush dot(color);
        g.FillEllipse(&dot,p.X-w*.5f,p.Y-w*.5f,w,w);
        g.SetSmoothingMode(prior);return;
    }
    Pen pen(color,weight(0));pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);pen.SetLineJoin(LineJoinRound);
    GraphicsPath path;
    PointF start=point(0),control=start;
    float spacing=(smoothing==2?4.8f:smoothing?2.6f:0.f)*unit;
    float active=weight(0);
    for(size_t i=1;i<raw.size();++i){
        auto next=point(i);
        bool end=i+1==raw.size();
        float dx=next.X-control.X,dy=next.Y-control.Y;
        if(!end&&dx*dx+dy*dy<spacing*spacing)continue;
        float w=weight(i);
        if(variable&&fabsf(w-active)>.18f*unit){
            if(path.GetPointCount())g.DrawPath(&pen,&path);
            path.Reset();active=w;pen.SetWidth(active);
        }
        if(!smoothing){
            path.AddLine(start,next);start=control=next;continue;
        }
        // Round through successive midpoints. Bound the rounding radius on
        // long segments so angular strokes and tight reversals keep their tips.
        auto mid=mix(control,next,.5f);
        float radius=(smoothing==2?8.f:4.f)*unit;
        float span=max(hypotf(start.X-control.X,start.Y-control.Y),hypotf(mid.X-control.X,mid.Y-control.Y));
        float fraction=span>radius?radius/span:1.f;
        auto a=mix(control,start,fraction),b=mix(control,mid,fraction);
        if(fraction<1)path.AddLine(start,a);
        path.AddBezier(a,mix(a,control,2.f/3),mix(b,control,2.f/3),b);
        if(fraction<1)path.AddLine(b,mid);
        start=mid;control=next;
    }
    if(smoothing)path.AddLine(start,control);
    g.DrawPath(&pen,&path);g.SetSmoothingMode(prior);
}
}
