#pragma once
// Run inside the short-lived OCR host. No inference sessions in the tray.
static vector<float> chooseSubject(OCRData& d){
    SubjectPoints p;memcpy(&p,d.lines,sizeof p);
    constexpr int n=320,area=n*n;
    if(unsigned(p.x)>=n||unsigned(p.y)>=n||p.excludeX>=n||p.excludeY>=n)throw 6;
    vector<float> input(area*3),marks(area*4);
    float mean[]={.485f,.456f,.406f},sd[]={.229f,.224f,.225f};
    for(int i=0;i<area;++i)for(int c=0;c<3;++c)
        input[c*area+i]=(d.pixels()[i*4+c]/255.f-mean[c])/sd[c];
    Model click(L"cutout-select");
    float nearWeight[n],farWeight[n];
    for(int i=0;i<n;++i){
        nearWeight[i]=expf(-float(i*i)/360);
        farWeight[i]=expf(-float(i*i)/7200);
    }
    auto run=[&](int x,int y,int ex,int ey){
        for(int k=0;k<2;k++)for(int i=0;i<area;i++){
            int u=k?ex:x,v=k?ey:y;
            if(u<0||v<0){marks[k*2*area+i]=marks[(k*2+1)*area+i]=0;continue;}
            int dx=i%n-u,dy=i/n-v;
            marks[k*2*area+i]=nearWeight[abs(dx)]*nearWeight[abs(dy)];
            marks[(k*2+1)*area+i]=farWeight[abs(dx)]*farWeight[abs(dy)];
        }
        auto result=click.infer(input,3,n,n,&marks);
        if(result.size()!=area)throw 7;
        for(float& v:result)v=1/(1+expf(-clamp(v,-60.f,60.f)));
        return result;
    };
    auto prob=run(p.x,p.y,p.excludeX,p.excludeY);
    auto smooth=[](float v,float a,float b){float t=clamp((v-a)/(b-a),0.f,1.f);return t*t*(3-2*t);};
    if(p.excludeX>=0&&p.excludeY>=0){
        auto other=run(p.excludeX,p.excludeY,p.x,p.y);
        for(int i=0;i<area;i++){
            prob[i]=prob[i]*.65f+.35f*(1-other[i]);
            prob[i]*=smooth(prob[i],.28f,.5f);
        }
    }
    for(auto& v:prob)v=smooth(v,.26f,.7f);
    return prob;
}
struct CutoutSessions{unique_ptr<Model> core,detail;};
static vector<float> cutoutLight(OCRData& d,CutoutSessions& nets,bool batch){
    if(!nets.core)nets.core=make_unique<Model>(L"cutout12");
    auto core=nets.core->run(d,{0,0,1024,1024},640,640);
    if(!batch)nets.core.reset();
    if(core.size()!=640*640)throw 7;
    constexpr int n=1024,t=320,area=t*t;
    vector<float> baseMask(n*n);
    for(int y=0;y<n;y++){
        float v=clamp((y+.5f)*640/n-.5f,0.f,639.f);int b=int(v);v-=b;
        for(int x=0;x<n;x++){
            float u=clamp((x+.5f)*640/n-.5f,0.f,639.f);int a=int(u);u-=a;
            auto row=[&](int j){return core[j*640+a]*(1-u)+core[j*640+min(a+1,639)]*u;};
            baseMask[y*n+x]=clamp(row(b)*(1-v)+row(min(639,b+1))*v,0.f,1.f);
        }
    }
    vector<float> result=baseMask,input(4*area);
    auto& detail=nets.detail;
    for(int y=0;y<n;y+=256)for(int x=0;x<n;x+=256){
        float lo=1,hi=0;
        for(int j=0;j<256;j++)for(int i=0;i<256;i++){
            float a=baseMask[(y+j)*n+x+i];lo=min(lo,a);hi=max(hi,a);
        }
        if(hi<=3.f/255||lo>=252.f/255)continue;
        int l=clamp(x-32,0,n-t),top=clamp(y-32,0,n-t);
        for(int j=0;j<t;j++){
            int at=(top+j)*n+l;
            auto src=d.pixels()+4*at;
            auto dst=input.data()+j*t;
            copy_n(baseMask.data()+at,t,dst+3*area);
            for(int i=0;i<t;i++){
                dst[i]=src[4*i]*(2.f/255)-1;
                dst[area+i]=src[4*i+1]*(2.f/255)-1;
                dst[2*area+i]=src[4*i+2]*(2.f/255)-1;
            }
        }
        if(!detail)detail=std::make_unique<Model>(L"cutout-detail");
        auto tile=detail->infer(input,4,t,t);
        if(tile.size()!=area)throw 7;
        for(int j=0;j<256;j++)copy_n(tile.data()+(j+y-top)*t+x-l,256,result.data()+(y+j)*n+x);
    }
    return result;
}
static void segment(OCRData& d,CutoutSessions& nets,bool batch){
    int n=d.count==-3?320:1024;
    if(d.width!=n||d.height!=n)throw 6;
    auto px=d.pixels();
    for(int i=0;i<n*n;i++)swap(px[i*4],px[i*4+2]);
    vector<float> mask;
    try{mask=n==320?chooseSubject(d):cutoutLight(d,nets,batch);}
    catch(...){for(int i=0;i<n*n;i++)swap(px[i*4],px[i*4+2]);throw;}
    for(int i=0;i<n*n;i++)px[i]=std::isfinite(mask[i])?uint8_t(255*clamp(mask[i],0.f,1.f)+.5f):0;
    d.count=-2;
}
