// Painter extension. Generate only the selected material, independent of monitor DPI.
// No readbacks for contrast: bound the brightest/darkest possible composite behind text.
void prepare(const DWORD* source=nullptr,float tilt=.54f){
    if(opaque||finish)return;
    bool lens=look.style==Appearance::Liquid;
    bool grain=look.style==Appearance::Acrylic||look.style==Appearance::Frost;
    float floor=light?.56f:(look.style==Appearance::Smoke?.665f:look.style==Appearance::Frost?.85f:.73f);
    float guard=look.adaptive&&alpha<floor?(floor-alpha)/(1-alpha):0;
    if(!lens&&!grain&&!guard)return;
    std::vector<DWORD> pixels(360*360);
    unsigned seed=763;
    float up=sqrtf(1-tilt*tilt);
    for(int y=8;y<352;y++)for(int x=8;x<352;x++){
        float dx=x-179.5f,dy=y-179.5f,r=sqrtf(dx*dx+dy*dy);
        if(r>171.5f)continue;
        float fade=std::clamp((168-r)/24,0.f,1.f);
        // Protect both the central action and the outer arc, leave clear space between.
        float band=std::clamp((fabsf(r-56)-2)/32,0.f,1.f);
        float a=guard*fade*fade*(3-2*fade)*(.36f+.64f*band*band*(3-2*band));
        float red=base.r*a,green=base.g*a,blue=base.b*a;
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
            float nx=dx/172,ny=dy/172,d=172-r;
            float lightDir=-(nx*tilt+ny*up),peak=lightDir*lightDir;peak*=peak;
            float t=std::max(0.f,1-d/19);
            if(source&&t>0){
                float shift=5+46*t*t*t;
                DWORD c=source[int(y+.5f-ny*shift)*360+int(x+.5f-nx*shift)];
                over(((c>>16)&255)/255.f,((c>>8)&255)/255.f,(c&255)/255.f,t*t*(1-alpha));
            }
            float shine=std::max(0.f,1-d/9),line=std::max(0.f,1-fabsf(d-1.9f)/1.2f);
            over(1,1,1,.021f*(1+lightDir)*(1+lightDir)+shine*shine*(.09f+.32f*peak)+line*(.07f+.46f*peak*peak));
        }
        auto byte=[](float v){return DWORD(std::clamp(v,0.f,1.f)*255+.5f);};
        pixels[y*360+x]=(byte(a)<<24)|(byte(red)<<16)|(byte(green)<<8)|byte(blue);
    }
    auto props=BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
    rt->CreateBitmap(SizeU(360,360),pixels.data(),1440,props,&finish);
}
// Liquid only: sample once before showing, retain just the refracted edge until dismissal.
void refract(POINT at,float tilt){
    BITMAPINFO info={};auto& h=info.bmiHeader;
    h.biSize=sizeof h;h.biWidth=360;h.biHeight=-360;h.biPlanes=1;h.biBitCount=32;
    HDC screen=GetDC(nullptr),temp=CreateCompatibleDC(screen);void* src=nullptr;
    HBITMAP sample=CreateDIBSection(temp,&info,DIB_RGB_COLORS,&src,nullptr,0);
    if(sample&&temp&&screen){
        auto old=SelectObject(temp,sample);
        bool ok=StretchBlt(temp,0,0,360,360,screen,at.x,at.y,side,side,SRCCOPY);
        GdiFlush();prepare(ok?(DWORD*)src:nullptr,tilt);
        SelectObject(temp,old);
    }else prepare();
    if(sample)DeleteObject(sample);
    if(temp)DeleteDC(temp);
    if(screen)ReleaseDC(nullptr,screen);
}
