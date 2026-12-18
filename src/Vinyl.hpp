// Composite the rotating record directly over a clean, cached patch of the card.
// Only the cover changes angle; rim, spindle, and reflection stay in place.
struct Vinyl {
    double last=0,phase=0;
    float speed=0,cx=0,cy=0,r=0;
    RECT rect{};
    std::vector<DWORD> fallback,under,half,quarter;
    static DWORD lerpPixel(DWORD a,DWORD b,unsigned f){
        unsigned u=256-f;
        return ((((a&0xff00ff)*u+(b&0xff00ff)*f)>>8)&0xff00ff)|
               ((((a&0xff00)*u+(b&0xff00)*f)>>8)&0xff00);
    }
    static void reduce(const std::vector<DWORD>& src,std::vector<DWORD>& dst,int n){
        dst.resize(n*n);
        for(int y=0;y<n;y++)for(int x=0;x<n;x++){
            auto a=&src[4*n*y+x*2],b=a+2*n;
            dst[y*n+x]=lerpPixel(lerpPixel(a[0],a[1],128),lerpPixel(b[0],b[1],128),128);
        }
    }
    void prepare(const std::vector<DWORD>& src){
        reduce(src,half,96);reduce(half,quarter,48);
    }
    static DWORD sample(const DWORD* data,int n,float u,float v){
        int x=int(u),y=int(v);auto row=data+y*n+x;
        unsigned fx=unsigned((u-x)*256),fy=unsigned((v-y)*256);
        return lerpPixel(lerpPixel(row[0],row[1],fx),lerpPixel(row[n],row[n+1],fx),fy);
    }
    void capture(Player& player){
        auto& p=player.p;
        rect={std::max(0L,LONG(cx-r-1)),std::max(0L,LONG(cy-r-1)),
              std::min(LONG(p.side),LONG(cx+r+2)),std::min(LONG(p.rows),LONG(cy+r+2))};
        int w=rect.right-rect.left,h=rect.bottom-rect.top;
        under.resize(w*h);
        for(int y=0;y<h;y++)memcpy(under.data()+y*w,(DWORD*)p.bits+(rect.top+y)*p.side+rect.left,w*4);
    }
    void paint(Player& player,double now,RECT* dirty=nullptr){
        if(player.mode!=Card&&player.mode!=Pill&&player.mode!=Ball)return;
        float dt=float(std::clamp(now-last,0.,.06));last=now;
        bool playing=player.track.playing&&player.p.motion;
        speed=std::clamp(speed+dt*(playing?2.5f:-1.85f),0.f,1.f);
        phase=fmod(phase+dt*(speed*speed*(3-2*speed))*6.283185307/8.,6.283185307);
        auto& data=player.track.cover?*player.track.cover:fallback;
        if(data.size()!=192*192||under.empty())return;
        if(dirty)UnionRect(dirty,dirty,&rect);
        // Trilinear sampling keeps small cover lettering stable as the record rotates.
        int n=r<48?96:192;
        auto hi=n==96?half.data():data.data(),lo=n==96?quarter.data():half.data();
        unsigned mix=unsigned(std::clamp(n/(2*r)-1.f,0.f,1.f)*256);
        float cs=float(cos(phase))*(n*.5f-1.8f)/r,sn=float(sin(phase))*(n*.5f-1.8f)/r;
        auto bits=(DWORD*)player.p.bits;
        auto smooth=[](float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);};
        float outer=r+.85f,inner=r-2.f,hub=.085f*r;
        for(int y=rect.top;y<rect.bottom;y++){
            float dy=y+.5f-cy;
            float span=sqrtf(std::max(0.f,outer*outer-dy*dy));
            int start=std::max(int(rect.left),int(ceilf(cx-span-.5f)));
            int end=std::min(int(rect.right)-1,int(cx+span-.5f));
            float dx=start+.5f-cx,u=(n-1)*.5f+dx*cs+dy*sn,v=(n-1)*.5f-dx*sn+dy*cs;
            for(int x=start;x<=end;x++,dx++,u+=cs,v-=sn){
                float rr=dx*dx+dy*dy;
                if(rr>outer*outer)continue;
                // Clamp in the subpixel fringe even at the smallest pill size.
                float a=std::clamp(u,1.f,n-2.f),b=std::clamp(v,1.f,n-2.f);
                DWORD col=mix==256?0:sample(hi,n,a,b);
                if(mix)col=lerpPixel(col,sample(lo,n/2,a*.5f-.25f,b*.5f-.25f),mix);
                if(rr<.05f*r*r){
                    float dist=sqrtf(rr);
                    col=lerpPixel(col,0,unsigned(54*smooth(.174f*r-dist+.5f)));
                    col=lerpPixel(col,0x101017,unsigned(256*smooth((hub-dist+.75f)/1.5f)));
                }else if(player.mode==Card){
                    float spec=dx*.8f-dy*.6f;spec=spec*spec/rr;spec*=spec;spec*=spec;
                    col=lerpPixel(col,0xffffff,unsigned(spec*18));
                }
                DWORD pixel=0xff000000|col;
                if(rr>inner*inner){
                    float depth=r-sqrtf(rr);
                    float rim=smooth(1.45f-depth);
                    col=lerpPixel(col,0xffffff,unsigned(rim*(42-22*dy/r)));
                    unsigned coverage=unsigned(256*smooth((depth+.85f)/1.7f)+.5f);
                    DWORD base=under[(y-rect.top)*(rect.right-rect.left)+x-rect.left];
                    unsigned alpha=((base>>24)*(256-coverage)+255*coverage+128)>>8;
                    pixel=(alpha<<24)|lerpPixel(base,col,coverage);
                }
                bits[y*player.p.side+x]=pixel;
            }
        }
    }
} vinyl;
