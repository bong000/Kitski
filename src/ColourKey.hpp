#pragma once
// A colour key is an alternative matte, not a filter on the predicted alpha.
// Keep gaps between branches even when they don't touch the image perimeter.
namespace ColourKey{
inline float distance(Color p,Color ref){
    int r=int(p.GetR())-ref.GetR(),g=int(p.GetG())-ref.GetG(),b=int(p.GetB())-ref.GetB();
    return max(float(max({r,g,b})-min({r,g,b})),abs(r+g+b)*.12f);
}
inline bool suggest(Pic src,Pic matte,Color& key){
    // Only offer the shortcut when a coloured backdrop covers most edges
    // and the model has discarded a substantial contrasting area.
    int w=src->GetWidth(),h=src->GetHeight();
    if(w<32||h<32||matte->GetWidth()!=w||matte->GetHeight()!=h)return false;
    vector<Color> edge;
    for(int i=0;i<64;++i)for(int side=0;side<4;++side){
        Color p;
        if(src->GetPixel(side<2?i*(w-1)/63:(side==2?0:w-1),side<2?(side?h-1:0):i*(h-1)/63,&p)!=Ok||p.GetA()<240)return false;
        edge.push_back(p);
    }
    auto median=[&](int shift){
        vector<int> v;for(auto p:edge)v.push_back((p.GetValue()>>shift)&255);
        nth_element(v.begin(),v.begin()+128,v.end());return v[128];
    };
    int r=median(16),g=median(8),b=median(0);
    if(max({r,g,b})-min({r,g,b})<32)return false;
    key=Color(255,r,g,b);
    if(count_if(edge.begin(),edge.end(),[&](Color p){return distance(p,key)<20;})<175)return false;
    int similar=0,fg=0,distinct=0,lost=0;
    for(int i=0;i<1024;i++){
        int x=(i%32)*(w-1)/31,y=(i/32)*(h-1)/31;Color p,a;
        if(src->GetPixel(x,y,&p)!=Ok||matte->GetPixel(x,y,&a)!=Ok)return false;
        float d=distance(p,key);
        similar+=d<20;
        if(a.GetA()>216){++fg;distinct+=d>45;}
        lost+=a.GetA()<26&&d>45;
    }
    return similar>=410&&fg>=5&&distinct>=fg*.94&&lost>=82;
}
inline Pic apply(Pic src,Color key){
    int w=src->GetWidth(),h=src->GetHeight();
    auto out=canvas(w,h);Rect area(0,0,w,h);BitmapData bits{};
    {Graphics g(out.get());g.SetCompositingMode(CompositingModeSourceCopy);
     require(g.DrawImage(src.get(),0,0,w,h)==Ok,L"Could not read image.");}
    require(out->LockBits(&area,ImageLockModeRead|ImageLockModeWrite,PixelFormat32bppARGB,&bits)==Ok,L"Could not edit image.");
    int channels[]={key.GetB(),key.GetG(),key.GetR()};
    int lo=int(min_element(channels,channels+3)-channels);
    int hi=int(max_element(channels,channels+3)-channels);
    float chroma=float(channels[hi]-channels[lo]);
    for(int y=0;y<h;y++){
        auto p=(BYTE*)bits.Scan0+y*bits.Stride;
        for(int x=0;x<w;x++,p+=4){
            float d=distance(Color(255,p[2],p[1],p[0]),key);
            p[3]=BYTE(.5f+p[3]*clamp((d-17.f)/38.f,0.f,1.f));
            if(!p[3])p[0]=p[1]=p[2]=0;
            else if(chroma>=32&&d<90&&p[hi]>p[lo]){
                // Suppress reflected backdrop colour at mixed edges. Fade the
                // correction out well before reaching clean foreground tones.
                float spill=min(1.f,(p[hi]-p[lo])/chroma)*min(1.f,(90.f-d)/32.f);
                for(int k=0;k<3;k++)
                    p[k]=BYTE(max(0.f,p[k]-spill*(channels[k]-channels[lo]))+.5f);
            }
        }
    }
    out->UnlockBits(&bits);return out;
}
}
