#pragma once
enum {InkArrow=125,InkTriangle=126};

// Called once at rest. Equal distances give fast and slow parts of a stroke
// the same influence, regardless of the mouse or pen's reporting rate.
namespace InkFit {
struct XY { double x,y; };
static XY operator-(XY a,XY b){return {a.x-b.x,a.y-b.y};}
static XY operator+(XY a,XY b){return {a.x+b.x,a.y+b.y};}
static XY operator*(XY a,double s){return {a.x*s,a.y*s};}
static double dot(XY a,XY b){return a.x*b.x+a.y*b.y;}
static double cross(XY a,XY b){return a.x*b.y-a.y*b.x;}
static double norm2(XY p){return dot(p,p);}
static Point pixel(XY p){return {int(round(p.x)),int(round(p.y))};}
static constexpr int N=64;

// A long shaft ending at a reversal, with two shorter wings on opposite
// sides of the local tangent. Test both stroke directions.
static bool arrow(const XY* path,bool reverse,const Mark& in,Mark& out,int candidate=0){
    auto p=[&](int i){return path[reverse?N-1-i:i];};
    XY a=p(0);int tip=candidate;
    for(int i=1;!candidate&&i<N;++i)
        if(norm2(p(i)-a)>norm2(p(tip)-a))tip=i;
    // A V head often retraces the tip a few pixels beyond the first turn.
    for(int i=21;!candidate&&i<=N-5;++i){
        XY incoming=p(i)-p(i-4),outgoing=p(i+3)-p(i);
        if(dot(incoming,outgoing)<-.54*sqrt(norm2(incoming)*norm2(outgoing))){
            tip=i;
            if(dot(p(i+1)-p(i),incoming)>0)++tip;
            break;
        }
    }
    if(tip<18||tip>N-4)return false;
    XY b=p(tip),axis=b-a;
    double length=sqrt(norm2(axis));
    if(length<26)return false;
    XY u=axis*(1/length),v{-u.y,u.x};
    // Least squares fit of the bend with fixed endpoints.
    double sum=0,weight=0,progress=0;
    for(int i=1;i<tip;++i){
        XY d=p(i)-a;double t=dot(d,u)/length,f=4*t*(1-t);
        if(t<progress-.09)return false;
        progress=max(progress,t);sum+=f*dot(d,v);weight+=f*f;
    }
    if(weight<1)return false;
    double bend=sum/weight;
    if(abs(bend)>.45*length)return false;
    if(abs(bend)<max(3.,.048*length))bend=0;
    double error=0;
    for(int i=1;i<tip;++i){
        XY d=p(i)-a;double t=dot(d,u)/length;
        double e=dot(d,v)-4*bend*t*(1-t);error+=e*e;
    }
    // A hook that straightens into the tip has its control point nearer
    // the tail. Fit both coordinates without touching the user's endpoints.
    double offset=0;
    if(bend&&error>tip*max(4.,length*length*.00022)){
        double best=error;
        for(double shift:{-.2,.2,-.4,.4,-.6,.6,-.8,.8}){
            double fs[N],total=0,denom=0;
            for(int i=1;i<tip;++i){
                XY d=p(i)-a;
                double x=clamp(dot(d,u)/length,0.,1.);
                // Invert x = t + shift*t*(1-t).
                double t=2*x/(1+shift+sqrt((1+shift)*(1+shift)-4*shift*x));
                fs[i]=4*t*(1-t);total+=fs[i]*dot(d,v);denom+=fs[i]*fs[i];
            }
            if(denom<1)continue;
            double h=total/denom,loss=0;
            for(int i=1;i<tip;++i){
                double e=dot(p(i)-a,v)-fs[i]*h;loss+=e*e;
            }
            double score=loss+tip*length*length*.00012*shift*shift;
            if(score<best){best=score;offset=shift;bend=h;error=loss;}
        }
    }
    if(sqrt(error/tip)>max(3.,.055*length))return false;
    XY tangent=axis*(1-offset)-v*(4*bend);
    tangent=tangent*(1/sqrt(norm2(tangent)));
    // Check the head independently of the fitted bend. A hand-drawn V
    // often points a little off the shaft's mathematical tangent.
    bool found=false;
    for(double shift:{0.,-.23,.23,-.46,.46,-.65,.65}){
        XY dir=tangent*cos(shift)+XY{-tangent.y,tangent.x}*sin(shift);
        double wing[2]={},depth[2]={},reach=0;
        bool plausible=true;
        for(int i=tip+1;i<N;++i){
            XY d=b-p(i);
            double along=dot(d,dir),side=cross(d,dir);
            if(along< -max(5.,.08*length)||along>.62*length){plausible=false;break;}
            reach=max(reach,along);
            int k=side>0;
            if(abs(side)>wing[k]){wing[k]=abs(side);depth[k]=along;}
        }
        if(!plausible||reach<6||min(wing[0],wing[1])<max(2.5,.20*max(wing[0],wing[1])))continue;
        for(int k:{0,1})
            if(depth[k]<.18*reach||wing[k]<.105*depth[k]||wing[k]>3*depth[k])plausible=false;
        if(plausible){found=true;break;}
    }
    if(!found)return false;
    // Sample the same curve for rendering and erasing. Finish with an open
    // swept head, proportional to stroke weight and capped on short arrows.
    double size=min(.32*length,clamp(.14*length+in.width*1.5,13.,34.));
    vector<Point> line;line.reserve(40);
    int steps=bend?32:1;
    for(int i=0;i<=steps;++i){
        double t=double(i)/steps;
        line.push_back(pixel(a+axis*(t+offset*t*(1-t))+v*(4*bend*t*(1-t))));
    }
    XY normal{-tangent.y,tangent.x};
    for(double direction:{-1.,1.}){
        line.push_back(pixel(b-tangent*(size*.53)+normal*(size*.21*direction)));
        line.push_back(pixel(b-tangent*size+normal*(size*.52*direction)));
        if(direction<0){
            line.push_back(line[line.size()-2]);line.push_back(pixel(b));
        }
    }
    out={InkArrow,pixel(a),pixel(b),in.color,in.width,std::move(line),{}};return true;
}

static bool triangle(const XY* path,double length,const Mark& in,Mark& out){
    int i=0,j=0,k=0;
    // The diameter of a triangle joins its two most distant vertices.
    double d=0;
    for(int a=0;a<N;a++)for(int b=a+1;b<N;b++){
        double x=norm2(path[b]-path[a]);if(x>d){i=a;j=b;d=x;}
    }
    XY a=path[i],b=path[j];
    double height=0;
    for(int t=0;t<N;t++){
        double x=abs(cross(path[t]-a,b-a));if(x>height){height=x;k=t;}
    }
    double span=sqrt(d);
    if(span<25||height<span*max(14.,.21*span)||norm2(path[0]-path[N-1])>.037*d)return false;
    XY c=path[k];
    double perimeter=span+sqrt(norm2(a-c))+sqrt(norm2(b-c));
    if(length<.8*perimeter||length>1.28*perimeter)return false;
    auto dist=[](XY p,XY u,XY v){
        XY s=v-u;
        return norm2(p-u-s*clamp(dot(p-u,s)/norm2(s),0.,1.));
    };
    double err=0,peak=0;
    for(int t=0;t<N;t++){
        XY p=path[t];double e=min({dist(p,a,b),dist(p,b,c),dist(p,c,a)});
        peak=max(peak,e);err+=e;
    }
    double tolerance=norm2(path[0]-path[N-1])<.008*d ? .046 : .038;
    if(sqrt(err/N)>max(2.3,tolerance*span)||sqrt(peak)>max(5.,.10*span))return false;
    out={InkTriangle,pixel(a),pixel(b),in.color,in.width,{pixel(a),pixel(b),pixel(c),pixel(a)},{}};
    return true;
}
static double resample(const vector<Point>& pts,XY* path,int samples){
    double length=0;
    for(size_t i=1;i<pts.size();++i)
        length+=hypot(pts[i].X-pts[i-1].X,pts[i].Y-pts[i-1].Y);
    if(length<23)return 0;
    double at=0;
    int count=0;
    for(size_t i=1;i<pts.size();++i){
        auto a=pts[i-1],b=pts[i];
        double dx=b.X-a.X,dy=b.Y-a.Y,len=hypot(dx,dy);
        if(!len)continue;
        while(count<samples&&length*count/(samples-1)<=at+len){
            double t=(length*count/(samples-1)-at)/len;
            path[count++]={a.X+t*dx,a.Y+t*dy};
        }
        at+=len;
    }
    while(count<samples)path[count++]={double(pts.back().X),double(pts.back().Y)};
    return length;
}
static bool closedShape(const XY (&path)[N],double length,const Mark& input,Mark& out){
    double gap=sqrt(norm2(path[N-1]-path[0]));
    if(gap<=length*.13&&triangle(path,length,input,out))return true;
    double xs[N],ys[N];
    for(int i=0;i<N;++i){xs[i]=path[i].x;ys[i]=path[i].y;}
    sort(xs,xs+N);sort(ys,ys+N);
    // Trim isolated overshoots, then estimate each side from nearby ink.
    auto edge=[](const double* v,bool high){
        double total=0;
        for(int i=1;i<=5;++i)total+=v[high?N-1-i:i];
        return total/5;
    };
    double left=edge(xs,false),right=edge(xs,true),top=edge(ys,false),bottom=edge(ys,true);
    double w=right-left,h=bottom-top;
    if(min(w,h)<17||gap>max(13.,min(.55*min(w,h),.16*length))||
       length>2.95*(w+h)||length<1.16*(w+h))return false;
    double cx=(left+right)/2,cy=(top+bottom)/2;
    double box=0,ellipse=0,area=0,travel=0;
    auto norm=[&](XY p){return XY{2*(p.x-cx)/w,2*(p.y-cy)/h};};
    XY prev=norm(path[N-1]);
    for(auto p:path){
        auto q=norm(p);
        double cross=prev.x*q.y-prev.y*q.x;
        area+=cross;travel+=abs(cross);
        double r=hypot(q.x,q.y),s=max(abs(q.x),abs(q.y));
        box+=min(.5,abs(s-1))/N;ellipse+=min(.5,abs(r-1))/N;
        prev=q;
    }
    // One perimeter, without a large reversal or a second loop.
    if(abs(area)<5.05||abs(area)>9.5||travel>abs(area)*1.20||
       min(box,ellipse)>.125)return false;
    int shape=box<ellipse?Box:CircleTool;
    if(shape==CircleTool){w*=1.015;h*=1.015;}
    if(abs(w-h)<.14*max(w,h))w=h=(w+h)/2;
    Point lo(int(round(cx-w/2)),int(round(cy-h/2)));
    Point hi(lo.X+int(round(w)),lo.Y+int(round(h)));
    out={shape,lo,hi,input.color,input.width,{},{}};
    return true;
}
static bool fit(const Mark& input,Mark& out){
    const auto& pts=input.points;
    XY path[N];
    double length=resample(pts,path,N);
    if(!length)return false;
    auto a=pts.front(),b=pts.back();
    double gap=hypot(b.X-a.X,b.Y-a.Y);
    if(gap>length*.12&&gap<length*.96){
        if(arrow(path,false,input,out)||arrow(path,true,input,out))return true;
        // The first sharp turn can be a wobble. Retry at other reversals.
        for(bool rev:{false,true}){
            auto p=[&](int i){return path[rev?N-1-i:i];};
            for(int i=18;i<=N-4;++i){
                XY before=p(i)-p(i-4),after=p(i+3)-p(i);
                if(dot(before,after)<-.35*sqrt(norm2(before)*norm2(after))&&
                   arrow(path,rev,input,out,i))return true;
            }
        }
    }

    if(gap>=22&&gap>=length*.30){
        // Fit a line through the stroke rather than trusting its two tips.
        double x=0,y=0,xx=0,xy=0,yy=0;
        for(auto p:path){x+=p.x/N;y+=p.y/N;}
        for(auto p:path){
            xx+=(p.x-x)*(p.x-x);xy+=(p.x-x)*(p.y-y);yy+=(p.y-y)*(p.y-y);
        }
        double angle=.5*atan2(2*xy,xx-yy),dx=cos(angle),dy=sin(angle);
        double error=0,peak=0,furthest=0;
        for(auto p:path){
            double progress=((p.x-a.X)*(b.X-a.X)+(p.y-a.Y)*(b.Y-a.Y))/gap;
            if(progress<furthest-max(6.,gap*.12)||progress>gap+max(5.,gap*.08))return false;
            furthest=max(progress,furthest);
            double d=(p.x-x)*dy-(p.y-y)*dx;
            error+=d*d/N;peak=max(peak,abs(d));
        }
        if(sqrt(error)>max(2.1,gap*.04)||peak>max(5.,gap*.095))return false;
        if(abs(dy)<.06){dx=1;dy=0;}
        else if(abs(dx)<.06){dx=0;dy=1;}
        auto project=[&](Point p){
            double t=(p.X-x)*dx+(p.Y-y)*dy;
            return Point(int(round(x+t*dx)),int(round(y+t*dy)));
        };
        a=project(a);b=project(b);
        out={PenTool,a,b,input.color,input.width,{a,b},{}};return true;
    }
    // A stroke can cross its starting edge before the pen lifts. Find the
    // return nearest the start, allowing a short lead-in or trailing stroke.
    // Only trim a loop if it independently passes the closed-shape tests.
    if(gap>length*.24)return false;
    double tolerance=clamp(length*.024,3.,16.);
    double best=tolerance*tolerance,first=0,last=N-1;
    for(int i=0;i<13;++i){
        XY a=path[i],u=path[i+1]-a;
        for(int j=N-2;j>=N-14+i;--j){
            XY b=path[j],v=path[j+1]-b;
            auto consider=[&](double t,double s){
                double d=norm2(a+u*t-b-v*s);
                // Prefer the longest loop for overlapping edges.
                double cost=d+.002*tolerance*tolerance*(N-1-(j+s-i-t));
                if(cost<best){best=cost;first=i+t;last=j+s;}
            };
            double det=cross(u,v);
            if(abs(det)>1e-6){
                double t=cross(b-a,v)/det,s=cross(b-a,u)/det;
                if(t>=0&&t<=1&&s>=0&&s<=1)consider(t,s);
            }
            if(norm2(v)>0)consider(0,clamp(dot(a-b,v)/norm2(v),0.,1.));
            if(norm2(u)>0)consider(clamp(dot(b+v-a,u)/norm2(u),0.,1.),1);
        }
    }
    if(first+(N-1-last)>.8){
        XY loop[N];
        for(int i=0;i<N;++i){
            double t=first+(last-first)*i/(N-1);
            int j=min(N-2,int(t));
            loop[i]=path[j]+(path[j+1]-path[j])*(t-j);
        }
        if(closedShape(loop,length*(last-first)/(N-1),input,out))return true;
    }
    return closedShape(path,length,input,out);
}
static bool joinHead(const Mark& shaft,const Mark& head,Mark& out){
    if(shaft.tool!=PenTool||shaft.points.size()<2||head.points.size()<3||shaft.width!=head.width)return false;
    auto tip=shaft.points.back(),tail=shaft.points.front();
    double length=hypot(tip.X-tail.X,tip.Y-tail.Y);
    if(length<26)return false;
    auto dist=[&](Point p){return hypot(p.X-tip.X,p.Y-tip.Y);};
    double radius=max(dist(head.points.front()),dist(head.points.back()));
    if(radius<6||radius>length*.75)return false;
    bool meets=false;
    for(auto p:head.points){
        double d=dist(p);
        if(d>length*.75)return false;
        if(d<=max(10.,radius*.55))meets=true;
    }
    if(!meets)return false;
    Mark combined=shaft;
    combined.points.insert(combined.points.end(),head.points.begin(),head.points.end());
    if(fit(combined,out)&&out.tool==InkArrow)return true;
    // Treat the V as an independent stroke. Its vertex may fall a few
    // pixels either side of the shaft endpoint, particularly on a tablet.
    auto l=head.points.front(),r=head.points.back();
    if(min(dist(l),dist(r))<4)return false;
    auto xy=[](Point p){return XY{double(p.X),double(p.Y)};};
    XY base=xy(l),edge=xy(r)-base;
    double span=sqrt(norm2(edge));
    if(span<6)return false;
    double height=0;Point vertex=l;
    for(auto pt:head.points){
        double d=abs(cross(xy(pt)-base,edge))/span;
        if(d>height){height=d;vertex=pt;}
    }
    if(height<4||dist(vertex)>max(11.,radius*.57))return false;
    XY left=xy(vertex)-base,right=xy(vertex)-xy(r);
    double a=sqrt(norm2(left)),b=sqrt(norm2(right));
    if(min(a,b)<max(5.,.27*max(a,b)))return false;
    double angle=dot(left,right)/(a*b);
    if(angle<-.72||angle>.94)return false;
    XY axis=left*(1/a)+right*(1/b);
    axis=axis*(1/sqrt(norm2(axis)));
    XY direction=xy(tip)-xy(tail);
    if(dot(axis,direction)<length*.36)return false;
    // Align the V with the tip and resample the shaft separately so even
    // a short arrowhead on a long line retains both of its corners.
    XY samples[N];int n=N-4;
    double total=resample(shaft.points,samples,n+1);
    if(!total||total>length*1.55)return false;
    samples[n]=samples[n+2]=xy(tip);
    samples[n+1]=xy(tip)-left;samples[n+3]=xy(tip)-right;
    return arrow(samples,false,shaft,out,n);
}
}
