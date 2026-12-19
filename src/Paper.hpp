#pragma once
namespace Paper {
struct PointD {double x,y;};
struct Pixels {
    Pic pic;BitmapData bits{};
    Pixels(Pic p,UINT flags):pic(p){
        Rect area(0,0,p->GetWidth(),p->GetHeight());
        require(p->LockBits(&area,flags,PixelFormat32bppARGB,&bits)==Ok,L"Cannot access image pixels.");
    }
    ~Pixels(){pic->UnlockBits(&bits);}
    BYTE* at(int x,int y){return (BYTE*)bits.Scan0+ptrdiff_t(y)*bits.Stride+4*x;}
    int gray(int x,int y){auto p=at(x,y);return (p[0]+2*p[1]+p[2])/4;}
};
inline double distance(PointD a,PointD b){return hypot(a.x-b.x,a.y-b.y);}
inline Pic clean(Pic source){
    int w=source->GetWidth(),h=source->GetHeight();
    require(min(w,h)>=32,L"Choose a larger document image.");
    double scale=min(1.,2800./max(w,h));
    if(scale<1){w=max(1,int(w*scale));h=max(1,int(h*scale));source=resizePic(source,w,h,true);}
    Pixels src(source,ImageLockModeRead);
    int step=max(1,max(w,h)/440),nx=w/step,ny=h/step;
    require(min(nx,ny)>8,L"Choose a full document page.");
    // Estimate the light paper boundary at thumbnail resolution. Reject
    // small or non-convex contours and keep the entire frame instead.
    int peak=0;long long border=0;int count=0;
    vector<BYTE> small(nx*ny);
    for(int y=0;y<ny;y++)for(int x=0;x<nx;x++){
        int v=src.gray(x*step,y*step);small[y*nx+x]=BYTE(v);peak=max(peak,v);
        if(!x||!y||x==nx-1||y==ny-1){border+=v;++count;}
    }
    PointD a{0,0},b{double(w-1),0},c{double(w-1),double(h-1)},d{0,double(h-1)};
    int bg=int(border/count);
    if(peak>bg+42){
        int cut=bg+(peak-bg)*45/100;
        vector<int> queue;size_t largest=0;
        for(int i=0;i<nx*ny;i++){
            if(small[i]<cut)continue;
            queue.clear();queue.push_back(i);small[i]=0;
            for(size_t j=0;j<queue.size();j++){
                int k=queue[j];
                for(int n:{k-nx,k+nx,k-1,k+1})if(n>=0&&n<nx*ny&&abs(k%nx-n%nx)<=1&&small[n]>=cut){
                    small[n]=0;queue.push_back(n);
                }
            }
            if(queue.size()<nx*ny*.20||queue.size()<=largest)continue;
            PointD corners[4]{};double best[4]={-1e6,-1e6,-1e6,-1e6};
            for(int k:queue){
                double x=(k%nx)*step,y=(k/nx)*step;
                double scores[]={-x-y,x-y,x+y,y-x};
                for(int z=0;z<4;z++)if(scores[z]>best[z]){best[z]=scores[z];corners[z]={x,y};}
            }
            bool ok=true;double area=0;
            for(int z=0;z<4;z++){
                auto p=corners[z],q=corners[(z+1)%4],r=corners[(z+2)%4];
                area+=p.x*q.y-p.y*q.x;
                if((q.x-p.x)*(r.y-q.y)-(q.y-p.y)*(r.x-q.x)<.08*w*h)ok=false;
            }
            double fill=queue.size()*2.*step*step;
            if(ok&&area>.44*w*h&&fill>area*.50&&fill<area*1.16){
                largest=queue.size();a=corners[0];b=corners[1];c=corners[2];d=corners[3];
            }
        }
    }
    int W=min(2800,1+int(max(distance(a,b),distance(c,d)))),H=min(2800,1+int(max(distance(a,d),distance(b,c))));
    auto out=canvas(W,H);
    // Inverse planar homography: map the output rectangle to the four
    // detected corners. Sample once, without intermediate full-size warps.
    double x1=b.x-c.x,x2=d.x-c.x,x3=a.x-b.x+c.x-d.x;
    double y1=b.y-c.y,y2=d.y-c.y,y3=a.y-b.y+c.y-d.y;
    double det=x1*y2-y1*x2;
    require(abs(det)>1&&W>1&&H>1,L"Cannot identify a page.");
    double g=(x3*y2-y3*x2)/det,k=(x1*y3-y1*x3)/det;
    int block=32,cols=(W+31)/32,rows=(H+31)/32;
    vector<int> light(cols*rows,64);
    Pixels dst(out,ImageLockModeRead|ImageLockModeWrite);
    for(int y=0;y<H;y++){
        checkpoint();double v=double(y)/(H-1);
        for(int x=0;x<W;x++){
            double u=double(x)/(W-1),den=1+g*u+k*v;
            double sx=clamp((a.x+u*(b.x*(1+g)-a.x)+v*(d.x*(1+k)-a.x))/den,0.,double(w-1));
            double sy=clamp((a.y+u*(b.y*(1+g)-a.y)+v*(d.y*(1+k)-a.y))/den,0.,double(h-1));
            int i=min(w-2,int(sx)),j=min(h-2,int(sy));sx-=i;sy-=j;
            auto sample=[&](int row){return (1-sx)*src.gray(i,row)+sx*src.gray(i+1,row);};
            int n=int(sample(j)*(1-sy)+sample(j+1)*sy+.5);
            auto& level=light[(y/block)*cols+x/block];level=max(level,n);
            dst.at(x,y)[0]=BYTE(n);
        }
    }
    // Interpolate local paper brightness across tiles to remove shadows.
    for(int y=0;y<H;y++){
        checkpoint();
        double fy=max(0.,double(y)/block-.5);int j=int(fy);fy-=j;
        for(int x=0;x<W;x++){
            double fx=max(0.,double(x)/block-.5);int i=int(fx);fx-=i;
            auto sample=[&](int r){return (1-fx)*light[r*cols+i]+fx*light[r*cols+min(cols-1,i+1)];};
            double white=sample(j)*(1-fy)+sample(min(rows-1,j+1))*fy;
            auto p=dst.at(x,y);p[0]=p[1]=p[2]=BYTE(clamp(int(306*p[0]/white-42),0,255));p[3]=255;
        }
    }
    return out;
}
}
