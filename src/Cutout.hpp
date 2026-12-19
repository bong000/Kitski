#pragma once
// The helper sees only a 320px RGB proxy. Preserve full resolution and existing alpha.
static Pic removeBackground(Pic pic){
    vector<BYTE> mask;DWORD status=1;
    Vision::paddle(pic,&status,nullptr,&mask);
    require(!status&&mask.size()==320*320,status==8?L"No distinct foreground found.":L"Background removal failed. Check Oryn.OCR and the U2-Net model.");
    int w=pic->GetWidth(),h=pic->GetHeight();
    auto out=canvas(w,h);
    {Graphics g(out.get());g.SetCompositingMode(CompositingModeSourceCopy);g.DrawImage(pic.get(),0,0,w,h);}
    BitmapData data{};Rect area(0,0,w,h);
    require(out->LockBits(&area,ImageLockModeRead|ImageLockModeWrite,PixelFormat32bppARGB,&data)==Ok,L"Cannot edit pixels.");
    struct Unlock {Bitmap* pic; BitmapData* data; ~Unlock(){pic->UnlockBits(data);} } unlock{out.get(),&data};
    // Seed local colour estimates on the model grid. Keep scratch space
    // independent of the source resolution, even for large batch photos.
    struct RGB {float b,g,r;};
    struct Edge {RGB bg,fg;float strength=0;};
    vector<RGB> colors(mask.size());
    vector<Edge> edges(mask.size());
    auto dist=[](RGB a,RGB b){
        float x=a.b-b.b,y=a.g-b.g,z=a.r-b.r;
        return x*x+y*y+z*z;
    };
    for(int i=0;i<320*320;i++){
        int x=((i%320)*2+1)*w/640,y=((i/320)*2+1)*h/640;
        auto p=(BYTE*)data.Scan0+y*data.Stride+x*4;
        colors[i]={float(p[0]),float(p[1]),float(p[2])};
    }
    for(int i=0;i<320*320;i++){
        int x=i%320,y=i/320;
        auto& e=edges[i];
        float nearest=2400,contrast=0;
        for(int dy=-46;dy<=46;dy+=4)for(int dx=-46;dx<=46;dx+=4){
            if(unsigned(x+dx)>=320||unsigned(y+dy)>=320)continue;
            int j=i+dy*320+dx,d=dx*dx+dy*dy;
            if(mask[j]<12&&d<nearest){nearest=float(d);e.bg=colors[j];}
        }
        if(nearest>=2116)continue;
        for(int dy=-24;dy<=24;dy+=3)for(int dx=-24;dx<=24;dx+=3){
            if(unsigned(x+dx)>=320||unsigned(y+dy)>=320)continue;
            int j=i+dy*320+dx;
            if(mask[j]<235)continue;
            float score=dist(e.bg,colors[j])/(1+.005f*(dx*dx+dy*dy));
            if(score>contrast){contrast=score;e.fg=colors[j];}
        }
        e.strength=clamp((sqrtf(contrast)-65)/55,0.f,1.f)*clamp((2116-nearest)/900,0.f,1.f);
    }
    // Only key colours connected to the outside. An isolated highlight
    // inside the subject can be the same colour as the background.
    vector<BYTE> outside(mask.size());
    vector<int> queue;
    for(int i=0;i<320*320;i++)if(mask[i]<16){
        outside[i]=1;queue.push_back(i);
    }
    for(size_t k=0;k<queue.size();k++){
        int i=queue[k];
        for(int step:{-320,320,-1,1}){
            int j=i+step;
            if(unsigned(j)>=320*320||abs(i%320-j%320)>1||outside[j])continue;
            auto& e=edges[j];
            if(mask[j]>120&&(!e.strength||dist(colors[j],e.bg)>.12f*dist(e.fg,e.bg)))continue;
            outside[j]=1;queue.push_back(j);
        }
    }
    for(int i=0;i<320*320;i++)if(!outside[i]){
        bool nearEdge=false;
        for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++){
            if(unsigned(i%320+dx)<320&&unsigned(i/320+dy)<320&&outside[i+320*dy+dx])nearEdge=true;
        }
        if(!nearEdge)edges[i].strength=0;
    }
    for(int y=0;y<h;y++){
        float sy=clamp((y+.5f)*320/h-.5f,0.f,319.f);int row=int(sy);
        auto u=&mask[row*320],v=&mask[min(319,row+1)*320];
        float fy=sy-row;
        auto dst=(BYTE*)data.Scan0+y*data.Stride;
        for(int x=0;x<w;x++){
            float sx=clamp((x+.5f)*320/w-.5f,0.f,319.f);int a=int(sx),b=min(a+1,319);
            float fx=sx-a;
            float m=((u[a]*(1-fx)+u[b]*fx)*(1-fy)+(v[a]*(1-fx)+v[b]*fx)*fy);
            auto pixel=dst+x*4;
            float alpha=clamp((m-7)/241.f,0.f,1.f);
            if(alpha<=0){pixel[0]=pixel[1]=pixel[2]=pixel[3]=0;continue;}
            float refined=alpha,spill[3]{};
            auto sample=[&](const Edge& e,float weight){
                weight*=e.strength;
                if(weight<=0)return;
                RGB c{float(pixel[0]),float(pixel[1]),float(pixel[2])};
                float d=sqrtf(dist(c,e.bg)),sep=sqrtf(dist(e.fg,e.bg));
                // A high-contrast feature (e.g. a dark hood) must not set
                // the rejection threshold for a softer neighbouring edge.
                float range=min(sep,150.f);
                float local=clamp((d-.235f*range)/(.48f*range),0.f,1.f);
                local=local*local*(3-2*local);
                float target=min(alpha,local);
                if(alpha<1&&dist(c,e.fg)<.09f*sep*sep)
                    target=max(target,min(1.f,alpha*3));
                refined+=weight*(target-alpha);
                // Remove reflected background colour from partially covered pixels.
                if(target<1){
                    float amount=(1-target)*weight*.65f;
                    for(int k=0;k<3;k++){
                        float background=k==0?e.bg.b:k==1?e.bg.g:e.bg.r;
                        spill[k]+=amount*(pixel[k]-background);
                    }
                }
            };
            int top=row*320,bottom=min(319,row+1)*320;
            sample(edges[top+a],(1-fx)*(1-fy));sample(edges[top+b],fx*(1-fy));
            sample(edges[bottom+a],(1-fx)*fy);sample(edges[bottom+b],fx*fy);
            for(int k=0;k<3;k++)pixel[k]=BYTE(clamp(pixel[k]+spill[k],0.f,255.f));
            pixel[3]=BYTE(pixel[3]*clamp(refined,0.f,1.f)+.5f);
            if(!pixel[3])pixel[0]=pixel[1]=pixel[2]=0;
        }
    }
    return out;
}
