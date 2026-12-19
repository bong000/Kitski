#pragma once
// Prefer the common page angle on long lines. Independently tilted
// captions still use their own fit when there is enough vertical drift.
static void deskew(vector<Box>& boxes){
    vector<float> slopes;
    for(auto& b:boxes)if(b.band>0&&b.w>=6*b.h)slopes.push_back(b.slope);
    sort(slopes.begin(),slopes.end());
    float page=slopes.size()>=3?slopes[slopes.size()/2]:0;
    for(auto& b:boxes){
        if(!b.band)continue;
        bool consistent=abs(page)>.006f&&abs(page-b.slope)<.009f;
        if(consistent)b.slope=page;
        float drift=abs(b.slope)*b.w;
        if(drift<max(3.f,b.h*(consistent?.09f:.17f))||b.band>=b.h*.96f)b.band=0;
        else b.band=clamp(b.band,b.h*.3f,float(b.h));
    }
}
static bool besideLabel(Box b,const vector<Box>& boxes){
    for(auto& v:boxes){
        int gap=v.x-b.x-b.w;
        if(v.w>=2*v.h&&gap>=-b.w/2&&gap<=v.h&&abs(2*(v.y-b.y)+v.h-b.h)<v.h)return true;
    }
    return false;
}
static bool iconColumn(Box b,const vector<Box>& boxes){
    if(b.w*3<b.h*2||b.w>1.75*b.h||!besideLabel(b,boxes))return false;
    // Repeated square leading marks on aligned rows, not trailing values.
    int others=0;
    for(auto& v:boxes){
        if(abs(v.y-b.y)<b.h||abs(v.x-b.x)>b.h/2||v.w*3<v.h*2||v.w>1.75*v.h||
           abs(v.h-b.h)>b.h/3)continue;
        if(besideLabel(v,boxes)&&++others>=2)return true;
    }
    return false;
}
struct InkSpan {int x,y,w,h;};
static vector<InkSpan> inkRuns(OCRData& d,Box b,int gap){
    auto light=[&](int x,int y){
        auto p=d.pixels()+4*((b.y+y)*d.width+b.x+x);
        return (int(p[0])+2*p[1]+p[2])/4;
    };
    int edge=0,lo=255,hi=0;
    for(int x=0;x<b.w;++x){
        edge+=light(x,0)+light(x,b.h-1);
        for(int y=0;y<b.h;++y){auto v=light(x,y);lo=min(lo,v);hi=max(hi,v);}
    }
    vector<InkSpan> runs;
    bool white=edge/(2*b.w)>(lo+hi)/2;
    if(hi-lo<30)return runs;
    for(int x=0;x<b.w;++x){
        int top=b.h,end=-1;
        for(int y=0;y<b.h;++y){
            int v=light(x,y);
            if((white?hi-v:v-lo)*3>hi-lo){top=min(top,y);end=y;}
        }
        if(end<top)continue;
        if(runs.empty()||x-runs.back().x-runs.back().w>=gap)runs.push_back({x,top,1,end-top+1});
        else{
            auto& r=runs.back();r.w=x-r.x+1;end=max(end,r.y+r.h-1);
            r.y=min(r.y,top);r.h=end-r.y+1;
        }
    }
    return runs;
}
