// Only repaint the tiny equalizer over a saved clean tile, not the artwork or text.
// Ease real band levels at display cadence. The decorative fallback has no capture.
struct Wave {
    RECT rect{};
    std::vector<DWORD> base;
    float gain=0,cx=0,cy=0,level[5]{};
    double last=0;
    bool running=false;
    void capture(Player& player){
        auto& p=player.p;
        float s=player.scale;
        cx=(player.mode==Tab?(player.right?player.width-player.tabSpan()+DockMotion::center:player.tabSpan()-DockMotion::center):player.mode==Pill?207:(player.right?317:211))*s;
        cy=(player.mode==Tab?DockMotion::center:player.mode==Pill?30:58)*s;
        int rx=int(14*s+1),ry=int(12*s+1);
        rect={std::max(0,int(cx)-rx),std::max(0,int(cy)-ry),std::min(p.side,int(cx)+rx),std::min(p.rows,int(cy)+ry)};
        int w=rect.right-rect.left,h=rect.bottom-rect.top;
        if(w<=0||h<=0){base.clear();return;}
        base.resize(w*h);
        for(int y=0;y<h;y++)memcpy(base.data()+y*w,(DWORD*)p.bits+(y+rect.top)*p.side+rect.left,w*4);
    }
    bool paint(Player& player,double now){
        if(base.empty())return false;
        bool changed=false;
        auto& p=player.p;
        float s=player.scale,dt=float(std::clamp(now-last,0.,.1));last=now;
        bool moving=player.track.playing&&p.motion;
        gain=std::clamp(gain+dt*(moving?4.5f:-4.f),0.f,1.f);
        float t=float(fmod(now,4.))*1.570796327f;
        int w=rect.right-rect.left,h=rect.bottom-rect.top;
        auto c=player.mode==Tab?player.p.accent:player.accent;
        float bars[5];
        auto* tap=player.visualizer.tap.get();
        bool reactive=tap&&tap->connected.load();
        bool recent=reactive&&GetTickCount64()-tap->lastData.load()<150;
        float attack=1-expf(-dt/.024f),release=1-expf(-dt/.145f);
        for(int i=0;i<5;i++){
            float target=0;
            if(moving){
                if(reactive)target=recent?tap->levels[i].load(std::memory_order_relaxed):0.f;
                else target=.5f+.27f*sinf(5*t-1.48f*i)+.16f*sinf(9*t+2.25f*i)+.07f*sinf(13*t+i);
            }
            level[i]+=(target-level[i])*(target>level[i]?attack:release);
            float crest=level[i];
            float rest=3.f-abs(i-2)*.89f;
            float height=player.mode==Card?8.3f:10.5f;
            bars[i]=s*(rest+gain*((height-rest)*crest));
        }
        for(int y=0;y<h;y++){
            DWORD* dst=(DWORD*)p.bits+(rect.top+y)*p.side+rect.left;
            for(int x=0;x<w;x++){
                auto bg=base[y*w+x];
                float dx=x+rect.left+.5f-cx;
                int k=int(roundf(dx/(4*s)));
                if(abs(k)>2){dst[x]=bg;continue;}
                float xx=dx-k*4*s,yy=std::max(0.f,abs(y+rect.top+.5f-cy)-bars[k+2]);
                float a=std::clamp(1.13f*s+.5f-sqrtf(xx*xx+yy*yy),0.f,1.f);
                auto ch=[&](int shift,float f){return DWORD(((bg>>shift)&255)*(1-a)+255*f*a+.5f)<<shift;};
                DWORD pixel=ch(24,1)|ch(16,c.r)|ch(8,c.g)|ch(0,c.b);
                changed|=dst[x]!=pixel;dst[x]=pixel;
            }
        }
        return changed;
    }
    void schedule(Player& player){
        bool active=player.mode!=Ball&&player.p.motion&&(player.track.playing||gain>0||((player.mode==Card||player.mode==Pill)&&player.vinyl.speed>0));
        if(!player.h||running==active)return;
        running=active;
        player.schedule();
    }
    void tick(Player& player){
        if(!running||player.mode==Ball)return;
        RECT update=rect;double now=nowMs()*.001;
        bool changed=paint(player,now);player.vinyl.paint(player,now,&update);schedule(player);
        if(player.slide<1)return;
        if(player.mode==Tab){if(changed)player.show();return;}
        SIZE size{player.p.side,player.p.rows};POINT zero{};
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        UPDATELAYEREDWINDOWINFO info{sizeof(info)};
        info.pptDst=&player.origin;info.psize=&size;info.hdcSrc=player.p.dc;info.pptSrc=&zero;
        info.pblend=&blend;info.dwFlags=ULW_ALPHA;info.prcDirty=&update;
        if(!UpdateLayeredWindowIndirect(player.h,&info))player.show();
    }
} wave;
