// Part of AppearancePanel. Slot IDs 10..17, command IDs 20..51,55..62.
bool editing=false;
int chosen=0,section=0,grab=-1;
Home::Layout layout=Home::current;
void editor(bool enable){
    if(picking)endColor(false);
    editing=enable;hot=focusId=grab=-1;
    update(false);
    if(window){
        SetWindowTextW(window,enable?L"Oryn Home ring":L"Oryn Appearance");
        InvalidateRect(window,nullptr,FALSE);
    }
}
void change(Home::Layout next){
    if(next==layout)return;
    if(window&&!Home::save(next)){note(L"Could not save home ring.");return;}
    layout=next;
    if(window){
        dismiss();pristine=false;prime(false);
    }
}
static int tailId(int tab,int i){
    static constexpr int ids[2][4]={{55,56,60,61},{57,58,59,62}};
    return ids[tab][i-16];
}
int editorHit(float x,float y){
    float a=x-652,b=y-257,r=a*a+b*b;
    if(r>=69*69&&r<=172*172)return 10+(int(roundf(atan2f(a,-b)*8/6.2831853f))+8)%8;
    if(x<20||x>=404)return -1;
    if(y<63)return x<60?9:x>=328?52:-1;
    if(y>=68&&y<108)return x<212?53:54;
    if(y>=118&&y<498){
        int i=int((y-118)/38)*2+int(x>=212);
        if(i>=20)return -1;
        return i<16?20+section*16+i:tailId(section,i);
    }
    return -1;
}
void editAction(int id){
    if(id==9){editor(false);return;}
    if(id>=10&&id<18)chosen=id-10;
    else if((id>=20&&id<52)||(id>=55&&id<=62)){
        auto next=layout;Home::assign(next,chosen,BYTE(id>=55?id-23:id-20));change(next);
    }else if(id==52)change(Home::defaults);
    else if(id==53||id==54)section=id-53;
    else return;
    update(false);if(window)InvalidateRect(window,nullptr,FALSE);
}
void drawEditor(){
    auto rt=canvas.rt.Get();
    ColorF fg(0xf7f8fc),muted(0xbabcc7),accent(0x86cfff);
    if(preview.light){fg=ColorF(0x101923);muted=ColorF(0x445063);accent=ColorF(0x00539f);}
    auto text=[&](wstring s,float x,float y,ColorF c,bool title=false){
        rt->DrawText(s.data(),UINT32(s.size()),title?heading.Get():body.Get(),RectF(x,y-17,406,y+17),canvas.color(c));
    };
    auto over=[&](int id){return hot==id||focusId==id;};
    accent=preview.accent;
    canvas.symbol(outline(L"Back"),37,40,.82f,over(9)?accent:fg);
    text(L"Home ring",62,39,fg,true);
    text(L"Reset",350,40,over(52)?fg:accent);
    for(int i=0;i<20;i++){
        int k=i<16?section*16+i:tailId(section,i)-23;
        auto& t=Home::catalog[k];
        float x=21+(i%2)*192,y=137+i/2*38.f;
        auto found=std::find(layout.begin(),layout.end(),k);
        bool active=layout[chosen]==k;
        if(active||over(k<32?k+20:k+23))rt->FillRoundedRectangle(RoundedRect(RectF(x,y-17,x+188,y+17),5,5),canvas.color(accent,active?.18f:.08f));
        canvas.symbol(outline(t.icon),x+19,y,.79f,active?accent:fg);
        text(t.title,x+39,y,active?accent:fg);
        if(found!=layout.end())canvas.label(std::to_wstring(found-layout.begin()+1),x+170,y,active?accent:muted,20);
    }
    for(int i=0;i<2;i++){
        float x=i*192+20;
        canvas.label(i?L"More tools":L"Everyday",x+96,87,i==section?accent:over(i+53)?fg:muted,170);
        float size=i==section?2.f:1.f;
        rt->FillRectangle(RectF(x,107-size,x+192,107),canvas.color(i==section?accent:muted,i==section?1.f:.2f));
    }
    for(int i=0;i<8;i++){
        if(i!=chosen&&hot!=10+i)continue;
        float angle=i*6.2831853f/8,x=652+116*sinf(angle),y=257-116*cosf(angle);
        rt->DrawRoundedRectangle(RoundedRect(RectF(x-44,y-33,x+44,y+33),17,17),
            canvas.color(preview.accent,i==chosen?.93f:.52f),1.4f);
    }
}
bool editKey(WPARAM key){
    if(key==VK_ESCAPE){editor(false);return true;}
    if(key>='1'&&key<='8'){editAction(10+key-'1');return true;}
    if(key==VK_TAB||key==VK_NEXT||key==VK_PRIOR){focusId=-1;editAction(54-section);return true;}
    if(key==VK_RETURN||key==VK_SPACE){editAction(focusId);return true;}
    if(key<VK_LEFT||key>VK_DOWN)return false;
    int base=20+section*16;
    int step=key==VK_LEFT?-1:key==VK_RIGHT?1:key==VK_UP?-2:2;
    int count=20;
    int i=focusId-base;
    for(int j=16;j<20;j++)if(focusId==tailId(section,j))i=j;
    i=i<0||i>=count?0:(i+step+count)%count;
    focusId=i<16?base+i:tailId(section,i);
    InvalidateRect(window,nullptr,FALSE);return true;
}
