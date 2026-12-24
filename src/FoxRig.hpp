#pragma once
// Joint coordinates in a 320-unit square. Each limb follows its own foot
// target, so a stretch can keep the front paws planted while the hips rise.
struct FoxRig {
    using Pt=D2D1_POINT_2F;
    using Mat=Matrix3x2F;
    Painter& p;
    ComPtr<ID2D1LinearGradientBrush> coat,face,tail,legs,socks;
    bool gradient(ComPtr<ID2D1LinearGradientBrush>& brush,UINT a,UINT b,UINT c,bool feather=false){
        D2D1_GRADIENT_STOP stops[]={{0,ColorF(a,feather?0.f:1.f)},{.52f,ColorF(b,feather?.48f:1.f)},{1,ColorF(c)}};
        ComPtr<ID2D1GradientStopCollection> colors;
        return SUCCEEDED(p.rt->CreateGradientStopCollection(stops,3,&colors))&&
            SUCCEEDED(p.rt->CreateLinearGradientBrush(LinearGradientBrushProperties({0,0},{0,1}),colors.Get(),brush.ReleaseAndGetAddressOf()));
    }
    UINT shadowInk=0x183d98,earInk=0x183669;
    struct Fur {UINT light,mid,deep,cream,cheek,chin,shade,inner;};
    static constexpr Fur colours[]={
            {0xdbfeff,0x75ceff,0x465aff,0xe2ffff,0x99e1ff,0x5caaff,0x183d98,0x183669},
            {0xffe7ac,0xff9959,0xcb412f,0xfff6dc,0xffbf7c,0xf46a32,0x922e27,0x5e2831},
            {0xffedf9,0xe8a1db,0x9862dd,0xfff6ff,0xffc6ea,0xcd83ce,0x73378d,0x482345},
            {0xe0fff5,0x6bd8c7,0x2173a3,0xf4fffb,0xaaefdc,0x4fbaaf,0x165875,0x164256},
            {0xf9fbff,0xbac6da,0x627496,0xffffff,0xe2edf9,0x9aaccc,0x475776,0x263555},
            {0xfff0db,0xff94af,0xb23772,0xfff9e9,0xffc4cd,0xef7797,0x952853,0x65243f},
            {0xbee9ff,0x6075bb,0x252556,0xe4f6ff,0x9bb3e5,0x5866ae,0x191c46,0x202044},
            {0xffffcb,0xffca45,0xe26b22,0xfffdec,0xffe7a3,0xf6a136,0xad4a16,0x67331a},
            {0xffefd3,0xbf8766,0x603737,0xfffaeb,0xeccba6,0xb07255,0x593036,0x462434},
            {0xc8ffdf,0x47e3df,0x8148ec,0xeafffb,0x8df6e6,0x6b97ef,0x433694,0x26356f}
        };
    bool init(int colour=0){
        auto c=colours[std::clamp(colour,0,int(std::size(colours))-1)];
        shadowInk=c.shade;earInk=c.inner;
        return gradient(coat,c.light,c.mid,c.deep)&&gradient(face,c.cream,c.cheek,c.chin)&&
            gradient(tail,c.light,c.mid,c.deep)&&
            (colour?gradient(legs,c.shade,c.deep,c.mid):gradient(legs,0x294bab,0x466cdb,0x76a6fc))&&
            (colour?gradient(socks,c.mid,c.cheek,c.cream,true):gradient(socks,0x69beff,0x89deff,0xd7faff,true));
    }
    static auto shade(ID2D1LinearGradientBrush* b,Pt a,Pt z){b->SetStartPoint(a);b->SetEndPoint(z);return b;}
    auto solid(UINT c){p.brush->SetColor(ColorF(c));return p.brush.Get();}
    // First point, then groups of two controls and an endpoint.
    void shape(ID2D1Brush* b,std::initializer_list<Pt> points,ID2D1Brush* glaze=nullptr){
        ComPtr<ID2D1PathGeometry> path;ComPtr<ID2D1GeometrySink> g;
        if(FAILED(p.factory->CreatePathGeometry(&path))||FAILED(path->Open(&g)))return;
        auto q=points.begin();g->BeginFigure(*q++,D2D1_FIGURE_BEGIN_FILLED);
        for(;points.end()-q>=3;q+=3)g->AddBezier(BezierSegment(q[0],q[1],q[2]));
        g->EndFigure(D2D1_FIGURE_END_CLOSED);
        if(FAILED(g->Close()))return;
        p.rt->FillGeometry(path.Get(),b);
        if(glaze)p.rt->FillGeometry(path.Get(),glaze);
    }
    struct Pose {
        float awake=0,stand=0,hang=0,swing=0,archBack=0,stretch=0,stride=0,phase=0;
        float ear=0,nod=0,lift=0,squash=0,x=0,y=0,turn=1,anger=0,stomp=0;
        float tuckIn=0,rub=0;
        float wiggle=0,jiggle=0,shakeTurn=0,leaf=0,fall=0,puff=0,peek=0;
        float run=0,shoulders=0,hips=0,swish=0;
        float yawn=0,listen=0,heart=0,snow=0,reach=0,perch=0,rock=0,spin=0,chase=0;
        bool operator==(const Pose& b)const{
            return yawn==b.yawn&&listen==b.listen&&heart==b.heart&&snow==b.snow&&reach==b.reach&&
                perch==b.perch&&rock==b.rock&&spin==b.spin&&chase==b.chase&&
                run==b.run&&shoulders==b.shoulders&&hips==b.hips&&swish==b.swish&&
                wiggle==b.wiggle&&jiggle==b.jiggle&&shakeTurn==b.shakeTurn&&leaf==b.leaf&&fall==b.fall&&
                puff==b.puff&&peek==b.peek&&tuckIn==b.tuckIn&&rub==b.rub&&awake==b.awake&&stand==b.stand&&hang==b.hang&&swing==b.swing&&
                archBack==b.archBack&&stretch==b.stretch&&stride==b.stride&&phase==b.phase&&ear==b.ear&&
                nod==b.nod&&lift==b.lift&&squash==b.squash&&x==b.x&&y==b.y&&turn==b.turn&&anger==b.anger&&stomp==b.stomp;
        }
    };
    static float smooth(float x){
        x=std::clamp(x,0.f,1.f);
        return x*x*(3-2*x);
    }
    // Contours in a common 320-unit drawing space. The same landmarks
    // (root, belly, tuft, tip and crest) follow the brush through each pose.
    struct Plume {Pt root,belly1,belly2,inner,barb,tip,outer,notch,crest1,crest2,back;};
    static Plume between(Plume a,Plume b,float f){
        auto pt=[f](Pt x,Pt y){return Point2F(x.x+(y.x-x.x)*f,x.y+(y.y-x.y)*f);};
        return {pt(a.root,b.root),pt(a.belly1,b.belly1),pt(a.belly2,b.belly2),pt(a.inner,b.inner),
            pt(a.barb,b.barb),pt(a.tip,b.tip),pt(a.outer,b.outer),pt(a.notch,b.notch),
            pt(a.crest1,b.crest1),pt(a.crest2,b.crest2),pt(a.back,b.back)};
    }
    void plume(Pose v,Mat base){
        // Curl, loosen, sweep over the toes, sit, stand, play bow and dangle.
        constexpr Plume curl={{29,179},{29,120},{113,150},{201,196},{201,196},{270,147},{268,247},{255,236},{199,347},{29,310},{29,179}};
        constexpr Plume loose={{55,239},{45,147},{142,182},{202,212},{257,230},{281,226},{277,254},{220,285},{149,315},{67,300},{55,239}};
        constexpr Plume sweep={{107,213},{166,180},{206,225},{180,263},{151,291},{120,302},{80,298},{65,261},{53,236},{74,221},{107,213}};
        constexpr Plume sit={{168,244},{163,285},{105,300},{64,281},{32,251},{12,243},{28,232},{65,226},{98,222},{137,255},{141,220}};
        constexpr Plume walk={{168,212},{117,264},{73,204},{52,186},{27,168},{12,166},{24,145},{66,127},{131,107},{119,202},{156,196}};
        constexpr Plume bow={{128,171},{71,166},{86,119},{64,80},{41,50},{23,40},{42,32},{95,37},{165,48},{172,115},{123,155}};
        constexpr Plume hang={{145,152},{192,205},{143,234},{121,259},{97,286},{91,303},{73,290},{54,240},{44,185},{118,195},{119,142}};
        float w=v.stand,d=v.hang,s=v.stretch;
        auto t=between(curl,loose,smooth(w/.28f));
        t=between(t,sweep,smooth((w-.20f)/.28f));
        t=between(t,sit,smooth((w-.39f)/.28f));
        t=between(t,walk,smooth((w-.58f)/.42f));
        t=between(t,bow,s);
        t=between(t,hang,d);
        constexpr Plume stream={{158,210},{97,232},{86,192},{58,195},{37,191},{14,201},{27,170},{69,153},{110,139},{126,197},{151,183}};
        t=between(t,stream,v.run);
        // The tuft lags behind the hips as he chases it.
        // Move both ends of the tuft's tangents together so the split can't
        // cross the upper contour when the tail curls forward.
        t.tip.y-=22*v.chase;t.barb.y-=22*v.chase;t.outer.y-=22*v.chase;
        t.tip.x+=13*v.chase;t.barb.x+=13*v.chase;t.outer.x+=13*v.chase;
        t.notch.y-=14*v.chase;t.crest1.y-=9*v.chase;
        float hug=v.tuckIn*(1-smooth(w/.35f));
        t.belly2.y-=10*hug;
        t.tip.y-=13*hug;t.tip.x-=6*hug;
        t.outer.y-=6*hug;t.outer.x-=3*hug;
        float ground=15*smooth(w/.2f)*(1-smooth((w-.2f)/.28f));
        float drift=sinf(v.phase*.5f-.9f)*v.stride;
        float ripple=sinf(v.phase*.5f)*v.stride;
        t.crest1.y+=ripple*13;t.crest2.y+=ripple*9;
        t.belly2.y+=ripple*8;
        float swing=drift*6+v.ear*.09f*(1-v.tuckIn)+v.swing*d*.44f+v.wiggle*9+17*v.swish;
        swing+=v.run*7*sinf(v.phase-.8f);
        ground+=v.run*(-10*sinf(v.phase)-14*cosf(v.phase)+7);
        t.root.x+=v.run*12;t.back.x+=v.run*16;
        float projection=1-smooth(w/.65f)*(1-fabsf(v.turn));
        p.rt->SetTransform(Mat::Rotation(swing,t.root)*Mat::Scale(.08f+.92f*projection,1,{160,180})*Mat::Translation(0,ground)*base);
        // The tip lags the root during a stride rather than rotating as a unit.
        float lag=8*cosf(v.phase*.5f-.9f)*v.stride;
        t.tip.y+=lag;t.barb.y+=lag*.8f;t.outer.y+=lag*.8f;
        auto mid=[](Pt a,Pt b){return Point2F((a.x+b.x)*.5f,(a.y+b.y)*.5f);};
        // Only the sleeping silhouette has arrow corners. Fold them into
        // tangent handles as the tail uncurls, leaving one continuous brush.
        float soft=smooth(w/.28f);
        auto tangent=[soft](Pt join,Pt handle){
            return Point2F(join.x+(join.x-handle.x)*.4f*soft,join.y+(join.y-handle.y)*.4f*soft);
        };
        auto corner=[soft](Pt join,Pt control){
            return Point2F(control.x+(join.x-control.x)*soft,control.y+(join.y-control.y)*soft);
        };
        Pt a=corner(t.inner,t.barb),b=corner(t.notch,t.outer);
        // Keep illumination above the fox even when the tip passes
        // underneath the body. The second gradient travels with the tuft.
        float top=std::min({t.tip.y,t.crest1.y,t.belly1.y,t.root.y});
        float bottom=std::max({t.tip.y,t.crest1.y,t.belly1.y,t.root.y});
        float center=(t.root.x+t.tip.x)*.5f;
        Pt bright={center-37,top-5},deep={center+30,bottom-20};
        float curled=1-soft;
        // The sleeping back and tail share one light field at their join.
        auto match=[curled](Pt v,Pt target){
            return Point2F(v.x+(target.x-v.x)*curled,v.y+(target.y-v.y)*curled);
        };
        bright=match(bright,{48,102});deep=match(deep,{151,312});
        auto start=mid(t.root,t.tip);
        start.x+=20*curled;start.y+=48*curled;
        auto ice=shade(socks.Get(),start,t.tip);
        ice->SetOpacity(.94f*tail->GetOpacity());
        // Split the end into two locks that rotate with the brush.
        float split=smooth((w-.51f)/.35f);
        float angle=.16f+.46f*s-1.43f*d-.17f*v.chase;
        float ux=split*cosf(angle),uy=split*sinf(angle);
        auto tuft=[&](float x,float y){return Point2F(t.tip.x+x*ux-y*uy,t.tip.y+x*uy+y*ux);};
        shape(shade(tail.Get(),bright,deep),{t.root,t.belly1,t.belly2,t.inner,
            t.inner,a,a,
            tangent(a,t.belly2),{t.barb.x+12*ux-18*uy,t.barb.y+12*uy+18*ux},tuft(7,20),
            tuft(8,10),tuft(15,1),tuft(25,-6),
            tuft(16,-6),tuft(7,-3),t.tip,
            {t.outer.x-6*ux+6*uy,t.outer.y-6*uy-6*ux},tangent(b,t.crest1),b,
            b,t.notch,t.notch,t.crest1,t.crest2,t.back},ice);
        if(curled>0){
            // Let the light roll off the cursor into the curled brush.
            auto edge=shade(socks.Get(),{98,341},{234,198});
            edge->SetOpacity(.94f*curled*curled);
            // Share the first half of the outer cubic with the tail silhouette.
            Pt q=mid(t.notch,t.crest1),l=mid(t.crest1,t.crest2),r=mid(t.crest2,t.back);
            Pt u=mid(q,l),end=mid(u,mid(l,r));
            shape(edge,{t.inner,t.inner,a,a,tangent(a,t.belly2),t.barb,t.tip,
                t.outer,tangent(b,t.crest1),b,b,t.notch,t.notch,
                q,u,end,{181,278},{196,256},{203,216},
                {203,216},{173,216},{173,216},{173,216},t.inner,t.inner});
        }
        p.rt->SetTransform(base);
    }
    struct Paper {
        Mat local=Mat::Identity();
        bool contains(float x,float y)const{
            auto pt=local.TransformPoint({x,y});
            return pt.x>=-5&&pt.x<=61&&pt.y>=-4&&pt.y<=73;
        }
    };
    void holdPaper(const Pose& v,Pt bite,float scale,Paper& paper){
        // Keep the bite fixed. Let the free edge swing under gravity, even
        // as the muzzle crosses the centre during a turn.
        float direction=std::clamp((bite.x/scale-160)/65.f,-1.f,1.f);
        float angle=direction*(10+.22f*v.nod+5*v.stride*sinf(v.phase))+.28f*v.swing;
        float x=bite.x/scale,y=bite.y/scale;
        float grip=std::clamp(28+14*direction,4.f,52.f);
        grip=std::clamp(std::clamp(grip,x-261,x-3),1.f,55.f);
        float size=std::clamp((316-y)/80.f,.4f,1.f)*scale;
        auto transform=Mat::Translation(-grip,0)*Mat::Rotation(angle)*Mat::Scale(size,size)*Mat::Translation(bite.x,bite.y);
        paper.local=transform;paper.local.Invert();
        p.rt->SetTransform(transform);
        auto page=[&](UINT colour,float pad){
            float a=-pad,b=56+pad,c=68+pad;
            shape(solid(colour),{{a,4},{a,a},{a,a},{4,a},{4,a},{b-4,a},{b-4,a},
                {b,a},{b,a},{b,4},{b,4},{b,51},{b,51},{b,51},{39,c},{39,c},
                {39,c},{4,c},{4,c},{a,c},{a,c},{a,c-4},{a,c-4},{a,4},{a,4}});
        };
        page(0x152643,3);page(0xfffaf0,0);
        shape(solid(0x83b8e6),{{39,68},{39,68},{39,51},{39,51},{39,51},{56,51},{56,51}});
        auto ink=solid(0x376096);
        p.rt->DrawLine({10,19},{46,19},ink,4);
        p.rt->DrawLine({10,31},{46,31},ink,4);
        p.rt->DrawLine({10,43},{33,43},ink,4);
    }
    void render(Pose v,float sizeDip=0,Mat parent=Matrix3x2F::Identity(),Paper* paper=nullptr){
        float a=v.awake,w=v.stand,d=v.hang,s=v.stretch,k=v.stride;
        float yaw=fabsf(v.turn),front=1-yaw,side=v.turn<0?-1.f:1.f;
        float scale=(sizeDip>0?sizeDip:p.side)/320.f;
        float fullness=.85f+.15f*smooth(w/.78f);
        // A dangling fox stretches from the scruff. Leave room for the
        // swinging brush on either side of the small layered window.
        auto carry=Mat::Scale(1-.15f*d,1-.15f*d,{160,160});
        auto base=Mat::Rotation(d*v.swing*.78f,{171,62})*Mat::Rotation(v.spin,{160,171})*Mat::Scale(side*(1-v.squash*.4f)*fullness,(1+v.squash)*fullness,{160,301-239*d})*carry*
            Mat::Translation(0,-v.lift)*Mat::Scale(scale,scale)*parent;
        p.rt->SetTransform(base);
        float seated=smooth(w/.61f),rise=smooth((w-.51f)/.49f);
        float bob=4*k*cosf(2*v.phase),headLift=smooth(a)*(1-v.tuckIn);
        float hx=118+45*seated-30*d-36*s,hy=179+72*seated-31*rise-65*d-51*s+bob;
        hx+=v.wiggle*6;hy-=v.wiggle*5;
        float cx=162+(60*seated-67*d-5*s)*yaw,cy=175+42*seated-110*d+45*s-bob;
        float sitting=smooth((w-.45f)/.2f)*(1-smooth((w-.65f)/.3f));
        hx-=18*sitting;hy+=3*sitting;
        float nx=174+(70*seated-71*d-6*s)*yaw-14*front,ny=130+43*seated-94*d+57*s-bob-14*headLift;
        nx-=45*v.reach;ny-=13*v.reach;
        float extension=cosf(v.phase)*v.run,pitch=sinf(v.phase)*v.run;
        float flight=v.run*smooth((cosf(v.phase)+.04f)/1.04f);
        hx+=9*v.hips-12*extension-8*v.run;hy-=5*v.hips+12*extension+10*pitch+9*v.run;
        cx+=12*v.shoulders+8*extension;cy+=6*v.shoulders+13*pitch-11*extension-8*v.run;
        nx+=5*extension-4*v.run-14*flight;ny+=27*v.run+10*pitch-24*extension;
        float settle=19*smooth(w/.27f)*(1-smooth((w-.27f)/.29f));
        hy+=settle;cy+=settle*.5f;ny+=settle*.15f+36*v.archBack;
        float r=89-43*seated-10*rise+5*s;
        Pt sun={hx-35,hy-r-9},shadow={hx+21,hy+r+22};
        float coil=1-smooth(w/.28f);
        sun.x+=(48-sun.x)*coil;sun.y+=(102-sun.y)*coil;
        shadow.x+=(151-shadow.x)*coil;shadow.y+=(312-shadow.y)*coil;
        auto fur=shade(coat.Get(),sun,shadow);
        auto paw=[&](bool fore,float depth,bool raised=false){
            float grow=smooth((w-(fore?.10f:.31f))/(fore?.37f:.35f));
            if(!grow)return;
            float x=(fore?cx:hx)-depth*(10+3*d);
            float y=fore?cy:hy;
            float phase=v.phase+(fore?2.96f:0)+(depth<0?3.141593f:0);
            float stride=sinf(phase)*k,lift=std::max(0.f,cosf(phase))*k;
            float stamp=fore&&depth>0?v.stomp:0;
            float fx=x+36*stride+(fore?3.f:-12.f)*(1-d)+d*(11-v.swing*.38f)+(fore?(47-6*depth)*s:0)+16*stamp;
            float fy=301-23*lift-(fore?96:79)*d-42*stamp;
            fx+=d*(v.swing*(fore?.56f:1.f)-depth*4);
            fy-=d*(depth*7+std::abs(v.swing)*.32f);
            if(!fore&&depth<0)x-=13*s*s;
            float knee=x+(fore?-7:9)+stride*15-15*lift+(fore?28*s:0);
            if(fore){
                fx+=v.perch*(v.rock*10-depth*17);
                fy+=v.perch*(31+depth*6*v.rock);
                knee-=v.perch*depth*9;
            }
            // Front feet catch the landing first. The hind pair sweep
            // forward under the belly and push off half a cycle later.
            if(v.run>0){
                float foot=v.phase+(fore?0:3.141593f)+depth*.24f;
                float sweep=cosf(foot),contact=sinf(foot);
                float reachX=(fore?224.f:149.f)+56*sweep-6*depth;
                float reachY=301-std::max(0.f,.66f-contact)*16
                                  -std::max(0.f,extension)*27;
                reachX+=flight*((fore?294.f:57.f)-reachX-5*depth);
                reachY+=flight*((fore?225.f:233.f)-reachY+8*depth);
                fx+=v.run*(reachX-fx);fy+=v.run*(reachY-fy);
                knee+=v.run*(fx-x)*.55f+v.run*(fore?-14:13);
            }
            // Legs brace against the rolling shoulders and hips.
            fx-=fore?12*v.shoulders:9*v.hips;
            float heel=fx-6+(fore?0:-3)*(1-d)+v.run*(fore?-3:9);
            float reach=fore?s+.62f*v.run:0;
            p.rt->SetTransform(Mat::Scale(grow,grow,{x,y})*base);
            auto local=[&](Pt pt){return Point2F(x+(pt.x-x)/grow,y+(pt.y-y)/grow);};
            auto b=depth<0?shade(legs.Get(),{x,y},{fx,fy+16}):shade(fur,local(sun),local(shadow));
            auto cuff=shade(socks.Get(),{knee,y+.38f*(fy-y)},{fx,fy});
            cuff->SetOpacity(grow*(depth<0?.76f:1.f));
            if(raised){
                // Bend at the wrist rather than dragging a planted foot through his face.
                float u=v.reach;
                float tx=std::clamp(160+160*v.x*side,239.f,300.f),ty=std::clamp(160+160*v.y,137.f,215.f);
                float px=x+6+(tx-x-6)*u+21*sinf(u*3.141593f),py=fy-14+(ty-fy+14)*u;
                float angle=u*2.55f,dx=cosf(angle)*14,dy=-sinf(angle)*14;
                auto mitt=shade(face.Get(),{px,py},{x-10,y+35});
                mitt->SetOpacity(smooth(u/.23f));
                shape(mitt,{{x-18,y},{x-12,y-23},{x+21,y-21},{x+19,y+3},
                    {x+22+16*u,y+25-13*u},{px+dx+dy*1.7f,py+dy-dx*1.7f},{px+dx,py+dy},
                    {px+dx-dy,py+dy+dx},{px-dx-dy,py-dy+dx},{px-dx,py-dy},
                    {px-dx+dy*3,py-dy-dx*3},{x-24,y+36+35*u},{x-18,y}});
                p.rt->FillEllipse(Ellipse({px,py},15,15),mitt);
                mitt->SetOpacity(1);
                p.rt->SetTransform(base);
                return;
            }
            // Keep the same joints as the planted paw rolls into a gallop.
            float sign=fore?1.f:-1.f;
            float ax=sign*flight,ay=1-flight;
            if(flight>0){float len=std::hypot(ax,ay);ax/=len;ay/=len;}
            auto joint=[&](float px,float py,float rx,float ry){
                return Point2F(px+v.run*(rx-px),py+v.run*(ry-py));
            };
            auto toe=[&](float px,float py,float along,float across){
                return joint(px,py,fx+along*ax+across*ay,fy+along*ay-across*ax);
            };
            if(fore&&depth>0&&v.reach>0){
                float opacity=1-smooth(v.reach/.23f);
                b->SetOpacity(opacity);cuff->SetOpacity(grow*opacity);
            }
            shape(b,{{x-19,y-2},{x-14,y-29},{x+21,y-22},{x+21,y+1},
                joint(x+20,y+32-17*reach,x+21+sign*flight*13,y+27-24*flight),
                toe(knee+6,y+23-10*reach,-38,13),toe(heel+12-6*reach,fy-21+4*reach,-14,12),
                toe(heel+11,fy-9,-7,12),toe(fx+15-5*d,fy-15,-2,10),toe(fx+14-5*d,fy-6,0,6),
                toe(fx+14-5*d,fy+2,2,3),toe(fx+8,fy,2,-2),toe(fx,fy,0,-5),
                toe(fx-15,fy,-2,-9),toe(fx-15,fy-3,-7,-11),toe(heel-8-12*reach,fy-17+16*reach,-13,-11),
                toe(heel-11-23*reach,fy-32+32*reach,-38,-13),
                joint(x-24,y+26,x-24+sign*flight*20,y+25-14*flight),{x-19,y-2}},cuff);
            b->SetOpacity(1);
            p.rt->SetTransform(base);
        };
        // Draw the far side first, then let the rump cover the root as
        // the brush slides behind the hind leg.
        float tuck=smooth((w-.4f)/.31f);
        tail->SetOpacity(1);
        if(tuck>0)plume(v,base);
        paw(false,-1);paw(true,-1);
        float arch=s*s,hump=v.archBack;
        shape(shade(fur,sun,shadow),{{hx-r,hy},
            {hx-r,hy-r*.87f+14*coil},{hx-30-7*coil,hy-r-13-6*hump},
            {hx+4,hy-r-10*coil-36*hump},
            {hx+46+7*arch,hy-r+3-5*arch-60*hump},
            {cx+25-73*arch-15*hump,cy-r-10+43*arch-48*hump},
            {cx+30+33*(1-seated),cy-8},
            {cx+51+32*(1-seated),cy+48},
            {cx-1-61*arch,cy+40-36*hump},
            {hx+12-8*arch,hy+r-8*hump+10*arch},
            {hx-r*.5f,hy+r+6+9*arch},{hx-r,hy+r*.52f},{hx-r,hy}});
        float shoulder=rise*(1-s)*(1-d)*yaw;
        if(shoulder>0){
            // Round the saddle into the nape, even at the top of a stride.
            // Retract the saddle into the chest before the spine dips below it.
            float bow=smooth(s/.78f);
            float x=hx+(cx-34-hx)*bow,y=(hy-r+6)*(1-bow)+(cy-24)*bow;
            shape(fur,{{x+12,y+8},{x+20,y-13*shoulder},{nx-48,ny+36},{nx-29,ny-3},
                {nx-25,ny-9},{nx-21,ny+10},{nx-20,ny+20},
                {cx,cy+8},{x+24,hy+8+(cy-hy)*bow},{x+12,y+8}});
        }
        shape(fur,{{cx-30-15*shoulder,cy},{cx-33-9*shoulder,cy-26},{nx-29,ny+24},{nx-18,ny},
            {nx-14,ny-8},{nx-1,ny-8},{nx+3,ny+4},
            {nx+9,ny+12},{cx+34,cy-3},{cx+16,cy+11},
            {cx-8,cy+14},{cx-26,cy+8},{cx-30-15*shoulder,cy}});
        p.rt->SetTransform(base);
        if(sitting>0){
            p.rt->FillEllipse(Ellipse({hx-3*sitting,hy+2*sitting},46*sitting,42*sitting),shade(fur,sun,shadow));
        }
        paw(false,1);
        if(v.reach<.23f)paw(true,1);
        float ruff=smooth((w-.12f)/.41f)*(1-.5f*v.run);
        if(ruff>0){
            p.rt->SetTransform(Mat::Rotation(18*v.shoulders,{cx,cy})*Mat::Scale(ruff,ruff,{cx,cy})*base);
            shape(shade(face.Get(),{nx,ny+7},{cx,cy+53}),{{nx-22,ny+7},
                {nx+26,ny+4},{cx+54,cy-21},{cx+43,cy+7},
                {cx+39,cy+3},{cx+34,cy+1},{cx+30,cy},
                {cx+31,cy+17},{cx+22+10*v.shoulders,cy+33},{cx+13+19*v.shoulders,cy+42},
                {cx+8,cy+16},{cx-25,cy+16},{nx-22,ny+7}});
            p.rt->SetTransform(base);
        }
        if(tuck<1){tail->SetOpacity(1-tuck);plume(v,base);}
        float size=1.12f-.32f*seated-.09f*d;
        // Sink into the ruff, then slide the cheek along the brush.
        nx-=v.tuckIn*(21-9*seated)+v.rub*9-13*v.jiggle;
        ny+=v.tuckIn*(12+3*seated)-v.rub*2;
        // Turn only the head through the front view; the feet stay planted.
        float look=yaw*(1-v.shakeTurn)+.72f*v.jiggle*v.shakeTurn;
        nx-=19*v.shakeTurn;
        auto head=Mat::Translation(-132,-90)*Mat::Scale(look<0?-size:size,size)*Mat::Rotation((-11*headLift-10*w+6*d+19*s+v.nod)*yaw*(1-v.shakeTurn))*Mat::Translation(nx,ny)*base;
        yaw=fabsf(look);front=1-yaw;
        // Project the muzzle toward the centre during a turn. At zero yaw
        // both cheeks and ears are symmetric, so the profile can switch sides.
        auto ear=[&](float dir){
            float twitch=std::max(0.f,dir*v.listen)*dir*24;
            p.rt->SetTransform(Mat::Rotation(v.ear*dir-14*v.run+twitch,{132+dir*26,56})*head);
            float x=132+dir*39+(dir<0?21:-9)*yaw;
            shape(shade(face.Get(),{x,22},{x,76}),{{x-dir*25,47},
                {x-dir*18,38},{x+dir*11,19},{x+dir*22,19},
                {x+dir*25,34},{x+dir*25,58},{x+dir*6,83}});
            shape(solid(earInk),{{x-dir*9,48},{x+dir*1,40},{x+dir*7,38},{x+dir*11,35},
                {x+dir*12,42},{x+dir*11,51},{x+dir*8,57}});
        };
        ear(-1);ear(1);
        p.rt->SetTransform(head);
        auto pt=[&](float x,float y,float X,float Y){return Point2F(x*yaw+X*front,y*yaw+Y*front);};
        if(coil>0){
            // A tapered crescent of shade separates the cheek from the curl.
            auto shadeBlue=solid(shadowInk);shadeBlue->SetOpacity(.72f*coil);
            shape(shadeBlue,{{58,128},{78,93},{118,113},{151,126},
                {167,133},{184,138},{194,140},{156,166},{101,102},{58,128}});
            shadeBlue->SetOpacity(1);
        }
        shape(shade(face.Get(),{113,24},{187,148}),{pt(58+14*seated,128-8*seated,61,111),
            pt(78-5*seated,115-17*seated,74,78),pt(74,88,71,39),pt(106,70,132,39),
            pt(112,53,158,39),pt(127,43,173,47),pt(145,42,182,67),
            pt(175,43,190,85),pt(207,76,193,96),pt(198,106,203,111),
            pt(196,118,179,112),pt(198,123,162,136),pt(200,128,145,140),
            pt(199,134,141,141),pt(197,138,136,141),pt(194,140,132,141),
            pt(182,146,110,141),pt(165,141,99,124),pt(145,131,86,118),
            pt(113,114,80,115),pt(88,98,69,111),pt(58+14*seated,128-8*seated,61,111)});
        float nose=132+62*yaw;
        if(paper){
            holdPaper(v,head.TransformPoint({nose-8*yaw,136}),scale,*paper);
            p.rt->SetTransform(head);
            v.yawn=v.leaf=0;
        }
        shape(solid(0x091224),{{nose+9,127},{nose+8,122},{nose-8,122},{nose-9,127},
            {nose-8,132},{nose-3,136},{nose,136},{nose+4,136},{nose+8,132},{nose+9,127}});
        if(v.yawn>0){
            float h=v.yawn;
            p.rt->FillEllipse(Ellipse({nose-20,131},14*h,17*h),face.Get());
            p.rt->FillEllipse(Ellipse({nose-20,131},9*h,12*h),solid(0x13234b));
            p.rt->FillEllipse(Ellipse({nose-20,131+7*h},6*h,3*h),solid(0xff98ad));
        }
        float eye=a*(1-s)*(1-smooth(v.tuckIn/.53f))*(1-v.yawn),ey=106+(4*v.y-6)*eye-9*front;
        auto pupil=[&](float ex,float amount){
            float rx=(15-5*eye)*amount,arc=17*s*s+11*v.tuckIn;
            p.rt->SetTransform(Mat::Scale(amount,amount*(1-.57f*v.peek),{ex,ey})*head);
            shape(solid(0),{{ex-rx,ey-8+8*eye},{ex-rx+9-9*eye,ey+1-17*eye-arc},{ex+rx-9+9*eye,ey+4-20*eye-arc},{ex+rx,ey-1+eye},
                {ex+rx-5+5*eye,ey+12+4*eye-arc},{ex-rx+7-7*eye,ey+9+7*eye-arc},{ex-rx,ey-8+8*eye}});
        };
        auto ex=161+6*yaw+5*v.x*eye*v.turn;
        pupil(ex,1);
        if(v.peek>0){
            p.rt->SetTransform(head);
            auto lid=solid(0x091224);lid->SetOpacity(v.peek);
            shape(lid,{{ex-15,93},{ex-10,96},{ex+6,97},{ex+14,97},
                {ex+15,101},{ex-14,100},{ex-15,93}});
            lid->SetOpacity(1);
        }
        if(front>.15f)pupil(103-20*yaw+5*v.x*eye*v.turn,std::min(1.f,(front-.15f)*1.7f));
        if(v.reach>0)paw(true,1,true);
        if(v.heart>0&&v.heart<1){
            float f=v.heart,z=smooth(f/.24f)*(1-smooth((f-.7f)/.30f));
            p.rt->SetTransform(Mat::Scale(z,z)*Mat::Translation(72+9*sinf(6*f),101-66*f)*base);
            shape(solid(0xff87a8),{{0,18},{-37,-5},{-13,-29},{0,-13},{13,-29},{37,-5},{0,18}});
        }
        if(v.snow>0&&v.snow<1){
            float f=v.snow,z=smooth(f/.2f)*(1-smooth((f-.65f)/.35f));
            auto flake=solid(0xe0ffff);
            for(int i=0;i<6;i++){
                p.rt->SetTransform(Mat::Rotation(i*60+110*f)*Mat::Scale(z,z)*
                    Mat::Translation(252+44*f,186+58*f-25*sinf(3.14159f*f))*base);
                p.rt->DrawLine({0,0},{0,-18},flake,4);
                p.rt->DrawLine({-7,-15},{0,-9},flake,3);
                p.rt->DrawLine({7,-15},{0,-9},flake,3);
            }
        }
        if(v.anger>0){
            p.rt->SetTransform(head);
            auto ink=solid(0x091224);ink->SetOpacity(v.anger);
            shape(ink,{{149,78},{151,75},{173,85},{179,90},{173,96},{149,86},{149,78}});
            ink->SetOpacity(1);
            float z=v.anger*(1+.15f*v.stomp);
            for(int i=0;i<4;i++){
                p.rt->SetTransform(Mat::Rotation(12+90.f*i)*Mat::Scale(z,z)*Mat::Translation(156,78)*base);
                shape(solid(0xff4959),{{4,-6},{12,-9},{9,-26},{17,-25},
                    {23,-22},{15,-12},{15,-12},{15,-12},{26,-16},{26,-9},
                    {25,-4},{15,-10},{4,-6}});
            }
        }
        p.rt->SetTransform(base);
        if(v.puff>0){
            for(int i=-1;i<=1;i++){
                p.rt->SetTransform(Mat::Rotation(22.f*i)*Mat::Scale(v.puff,v.puff)*
                    Mat::Translation(265+18*(1-v.puff),205.f+i*6)*base);
                shape(solid(0xdeffff),{{0,0},{8,-1},{20,-4},{32,-4},
                    {35,-2},{35,2},{32,4},{21,4},{8,1},{0,0}});
            }
            p.rt->SetTransform(base);
        }
        if(v.leaf>0){
            Pt mouth=head.TransformPoint({nose-3,134});
            Pt ground=base.TransformPoint({268,292});
            float f=v.fall;
            auto stem=Point2F(mouth.x+(ground.x-mouth.x)*f, mouth.y+(ground.y-mouth.y)*f);
            p.rt->SetTransform(Mat::Rotation(14+55*f+12*sinf(f*6))*Mat::Scale(side*v.leaf*scale,v.leaf*scale)*Mat::Translation(stem.x,stem.y));
            shape(solid(0xffaa40),{{0,0},{-4,15},{-26,19},{0,52},{25,22},{8,16},{0,0}});
            shape(solid(0xe66527),{{0,0},{6,14},{25,22},{0,52},{3,28},{1,17},{0,0}});
            p.rt->SetTransform(base);
        }
    }
};
