// Only retain the low-pass grid while a Bubble surface is open. Search
// can reshape its edge without ever sampling the visible ring or its text.
std::vector<DWORD> filtered;
ComPtr<ID2D1Bitmap> bevelMap;
int edgeWidth=0,edgeHeight=0;
void clearLens(){
    std::vector<DWORD>().swap(filtered);bevelMap.Reset();
}
void panelEdge(D2D1_RECT_F rect,int radius,float opacity=1,int fixedHeight=0){
    int w=int(rect.right-rect.left+.5f),h=int(rect.bottom-rect.top+.5f);
    if(fixedHeight)h=fixedHeight;
    if(opaque||look.style!=Appearance::Liquid||filtered.empty()||w<2*radius||h<2*radius)return;
    // Build once per layout, never for intermediate animation heights.
    if(!bevelMap||edgeWidth!=w||edgeHeight!=h){
        std::vector<DWORD> pixels(w*h);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            if(x>=radius&&x<w-radius&&y>=radius&&y<h-radius)continue;
            float dx=x-std::clamp(x,radius,w-1-radius),dy=y-std::clamp(y,radius,h-1-radius);
            float len=sqrtf(dx*dx+dy*dy),depth=radius-len;
            if(depth<0||depth>7)continue;
            float nx=dx/len,ny=dy/len,t=1-depth/7;
            float shift=t*t*std::min(56.f,h*.45f);
            float u=std::clamp((x-nx*shift)*90.f/w,0.f,88.99f);
            float v=std::clamp((y-ny*shift)*90.f/h,0.f,88.99f);
            auto row=filtered.data()+int(v)*90+int(u);
            float fx=u-int(u),fy=v-int(v);
            float spec=std::clamp(1-fabsf(depth-1),0.f,1.f)*(.16f+.38f*fabsf(.55f*nx+.83f*ny));
            float a=t*t*.68f*(1-liquidTint)*std::clamp(depth+.35f,0.f,1.f);
            auto channel=[&](int bits){
                auto c=[&](int n){return float((row[n]>>bits)&255);};
                float value=(c(0)*(1-fx)+c(1)*fx)*(1-fy)+(c(90)*(1-fx)+c(91)*fx)*fy;
                return DWORD((value+(255-value)*spec)*a+.5f);
            };
            pixels[y*w+x]=(DWORD(255*a+.5f)<<24)|(channel(16)<<16)|(channel(8)<<8)|channel(0);
        }
        bevelMap.Reset();edgeWidth=w;edgeHeight=h;
        auto props=BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
        rt->CreateBitmap(SizeU(w,h),pixels.data(),w*4,props,&bevelMap);
    }
    if(!bevelMap)return;
    opacity=std::clamp(opacity,0.f,1.f);
    if(!fixedHeight){rt->DrawBitmap(bevelMap.Get(),rect,opacity);return;}
    // Preserve corner curvature when filtering a search shortens the results.
    float y[]={rect.top,rect.top+radius,rect.bottom-radius,rect.bottom};
    float src[]={0.f,float(radius),float(h-radius),float(h)};
    for(int i=0;i<3;i++)
        rt->DrawBitmap(bevelMap.Get(),RectF(rect.left,y[i],rect.right,y[i+1]),opacity,
            D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,RectF(0,src[i],w,src[i+1]));
}
// Optimize the one-shot pixel loop for speed, not binary size.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize("O3")
#endif
// Computed once on open. The Windows compositor supplies the live blur.
void prepare(const DWORD* source=nullptr,float tilt=.54f,bool gridOnly=false){
    if(opaque||finish)return;
    bool lens=look.style==Appearance::Liquid;
    bool grain=look.style==Appearance::Acrylic||look.style==Appearance::Frost;
    if(!lens&&!grain)return;
    // Prefilter to a 4-DIP grid. The rim should bend broad colours, not
    // reproduce small desktop text or alias high-frequency content.
    if(lens){
        alpha=liquidTint;
        if(source){
            filtered.resize(90*90);
            unsigned histogram[16]={};
            for(int y=0;y<90;y++)for(int x=0;x<90;x++){
                DWORD rb=0,g=0;
                for(int j=0;j<4;j++){
                    auto row=source+(y*4+j)*360+x*4;
                    for(int i=0;i<4;i++){rb+=row[i]&0xff00ff;g+=row[i]&0xff00;}
                }
                DWORD rgb=((rb>>4)&0xff00ff)|((g>>4)&0xff00);
                filtered[y*90+x]=rgb;
                int dx=x-45,dy=y-45;
                if(dx*dx+dy*dy<36*36){
                    int l=(54*(rgb>>16)+183*((rgb>>8)&255)+19*(rgb&255))>>8;
                    histogram[(light?255-l:l)>>4]++;
                }
            }
            if(look.adaptive){
                // One tint for the whole interior. Ignore isolated bright pixels.
                int bin=15;unsigned count=histogram[bin];
                while(bin>0&&count<400)count+=histogram[--bin];
                float l=(bin+1)/16.f;
                float guard=std::clamp(1-(light?.52f:.45f)/l,0.f,.64f);
                alpha+=guard*(1-alpha);
            }
        }else if(look.adaptive)alpha=std::max(alpha,.6f);
        if(gridOnly)return;
        if(motion&&!glint){
            D2D1_GRADIENT_STOP stops[]={{0,ColorF(0xffffff,.95f)},{.35f,ColorF(0xffffff,.5f)},{1,ColorF(0xffffff,0.f)}};
            ComPtr<ID2D1GradientStopCollection> ramp;
            if(SUCCEEDED(rt->CreateGradientStopCollection(stops,3,&ramp)))
                rt->CreateRadialGradientBrush(RadialGradientBrushProperties(Point2F(),Point2F(),62,62),ramp.Get(),&glint);
        }
    }
    std::vector<DWORD> pixels(360*360);
    unsigned seed=763;
    float up=sqrtf(1-tilt*tilt);
    for(int y=8;y<352;y++)for(int x=8;x<352;x++){
        float dx=x-179.5f,dy=y-179.5f,rr=dx*dx+dy*dy;
        if(lens&&rr<132.f*132.f)continue;
        float r=sqrtf(rr);
        if(r>171.5f)continue;
        float a=0,red=0,green=0,blue=0;
        auto over=[&](float rr,float gg,float bb,float opacity){
            red+=(rr-red)*opacity;green+=(gg-green)*opacity;blue+=(bb-blue)*opacity;
            a+=(1-a)*opacity;
        };
        if(grain){
            seed=1664525u*seed+1013904223u;
            float noise=(seed>>24)/255.f;
            over(noise,noise,noise,look.style==Appearance::Frost?.024f:.042f);
        }
        if(lens){
            float nx=dx/r,ny=dy/r,d=171.5f-r;
            float lit=-(nx*tilt+ny*up);
            float t=std::max(0.f,1-d/39.f);
            float roll=t*t*(3-2*t);
            // A rounded edge has an increasingly steep normal. Bend the ray
            // into the glass at n=1.5 and sample the scene behind its base.
            float sine=t*t;
            float cosine=sqrtf(std::max(0.f,1-sine*sine));
            float transmitted=sqrtf(1-sine*sine*(4.f/9));
            float tanDelta=sine*(transmitted-cosine*(2.f/3))/(cosine*transmitted+sine*sine*(2.f/3));
            float shift=148.f*tanDelta+91.f*sine*sine*sine*sine;
            if(source&&t>0){
                auto channel=[&](int bits,float delta){
                    float u=std::clamp(44.5f+nx*(r-shift+delta)*.25f,0.f,88.99f);
                    float v=std::clamp(44.5f+ny*(r-shift+delta)*.25f,0.f,88.99f);
                    int ix=int(u),iy=int(v);
                    float fx=u-ix,fy=v-iy;
                    auto p=filtered.data()+iy*90+ix;
                    auto read=[&](int i){return float((p[i]>>bits)&255);};
                    return ((read(0)*(1-fx)+read(1)*fx)*(1-fy)+(read(90)*(1-fx)+read(91)*fx)*fy)/255.f;
                };
                float dispersion=2.3f*sine*sine;
                float transmission=std::min(1.f,(1-liquidTint)*1.55f);
                float weight=roll*roll*roll*transmission*.95f;
                over(channel(16,dispersion),channel(8,0),channel(0,-dispersion),weight);
            }
            // Soft internal shadow, then two narrow opposing reflections.
            float bevel=std::max(0.f,1-d/10.f);
            float edge=std::max(0.f,1-fabsf(d-1.25f)/1.5f);
            float highlight=lit*lit;highlight*=highlight;
            float key=highlight*(lit>0?1.f:.78f);
            over(.015f,.02f,.055f,bevel*(1-bevel)*.37f);
            over(.91f,.97f,1.f,bevel*bevel*(.065f+.26f*key));
            over(1,1,1,edge*(.09f+.83f*key*highlight));
            float coverage=std::clamp(d-.1f,0.f,1.f);
            a*=coverage;red*=coverage;green*=coverage;blue*=coverage;
        }
        auto byte=[](float v){return DWORD(std::clamp(v,0.f,1.f)*255+.5f);};
        pixels[y*360+x]=(byte(a)<<24)|(byte(red)<<16)|(byte(green)<<8)|byte(blue);
    }
    auto props=BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
    rt->CreateBitmap(SizeU(360,360),pixels.data(),1440,props,&finish);
}
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
// Liquid only: sample once before showing, retain only the low-pass grid and rim until dismissal.
void refract(POINT at,float tilt,bool gridOnly=false){
    BITMAPINFO info={};auto& h=info.bmiHeader;
    h.biSize=sizeof h;h.biWidth=360;h.biHeight=-360;h.biPlanes=1;h.biBitCount=32;
    HDC screen=GetDC(nullptr),temp=CreateCompatibleDC(screen);void* src=nullptr;
    HBITMAP sample=CreateDIBSection(temp,&info,DIB_RGB_COLORS,&src,nullptr,0);
    if(sample&&temp&&screen){
        auto old=SelectObject(temp,sample);
        bool ok=StretchBlt(temp,0,0,360,360,screen,at.x,at.y,side,rows,SRCCOPY);
        GdiFlush();prepare(ok?(DWORD*)src:nullptr,tilt,gridOnly);
        SelectObject(temp,old);
    }else prepare();
    if(sample)DeleteObject(sample);
    if(temp)DeleteDC(temp);
    if(screen)ReleaseDC(nullptr,screen);
}
