// Part of AppearancePanel. Slot IDs 10..17, command IDs 20..51,55 and up.
bool editing=false;
int chosen=0,section=0,grab=-1;
Home::Layout layout=Home::current;
Home::Layout secondary=Home::tools;
const Home::Layout& ringLayout()const{return editing&&section?secondary:layout;}
wstring toolQuery;
bool selectText=false;
int scrollRow=0;
float thumbOffset=0;
static constexpr int visibleRows=9;
std::vector<BYTE> choices;
int choiceCount()const{return int(choices.size());}
int maxScroll()const{return std::max(0,(choiceCount()+1)/2-visibleRows);}
float thumbHeight()const{return 342.f*visibleRows/(visibleRows+maxScroll());}
float thumbTop()const{return 154+(342-thumbHeight())*scrollRow/std::max(1,maxScroll());}
int choiceId(int i)const{
    int k=choices[i];return k<32?k+20:k+23;
}
void filterTools(){
    choices.clear();scrollRow=0;hot=focusId=-1;
    auto q=Palette::terms(toolQuery);
    auto prefix=L" "+q,whole=prefix+L" ";
    int scores[_countof(Home::catalog)]{};
    for(int i=0;i<int(_countof(Home::catalog));i++){
        if(section&&!Home::allowed(BYTE(i),layout))continue;
        auto& t=Home::catalog[i];
        if(!q.empty()){
            auto label=Palette::fold(t.title);
            auto all=label+L" "+Palette::fold(t.op)+L" "+t.keywords+L" ";
            scores[i]=Palette::rank(q,label,all,prefix,whole);
            if(scores[i]<0)continue;
        }
        choices.push_back(BYTE(i));
    }
    std::sort(choices.begin(),choices.end(),[&](BYTE a,BYTE b){
        if(scores[a]!=scores[b])return scores[a]<scores[b];
        return lstrcmpiW(Home::catalog[a].title,Home::catalog[b].title)<0;
    });
    if(!q.empty()&&!choices.empty())focusId=choiceId(0);
    invalidate();
}
void editor(bool enable){
    if(picking)endColor(false);
    page=enable?HomePage:Look;editing=enable;hot=focusId=grab=-1;
    section=0;toolQuery.clear();selectText=false;
    if(enable)filterTools();
    update(false);
    if(window){SetWindowTextW(window,L"Kitski Settings");invalidate();}
}
void change(Home::Layout next){
    if(next==ringLayout())return;
    if(window&&!Home::save(next,section!=0)){note(L"Could not save ring.");return;}
    (section?secondary:layout)=next;
    if(window){dismiss();pristine=false;prime(false);}
}
void scrollTools(int row){
    int next=std::clamp(row,0,maxScroll());
    if(next!=scrollRow){scrollRow=next;hot=focusId=-1;invalidate();}
}
void dragScroll(float y){
    scrollTools(int(roundf((y-154-thumbOffset)*maxScroll()/std::max(1.f,342-thumbHeight()))));
}
int editorHit(float x,float y){
    float a=x-652,b=y-257,r=a*a+b*b;
    if(r>=69*69&&r<=172*172)return 10+(int(roundf(atan2f(a,-b)*8/6.2831853f))+8)%8;
    if(x<20||x>=414)return -1;
    if(y<63)return x<60?9:x>=328?52:-1;
    if(y>=68&&y<108)return x<212?53:54;
    if(y>=110&&y<151)return x>=365&&!toolQuery.empty()?19:18;
    if(y>=154&&y<496){
        if(x>=398&&maxScroll())return 8;
        int i=(scrollRow+int((y-154)/38))*2+int(x>=210);
        return i<choiceCount()?choiceId(i):-1;
    }
    return -1;
}
void editAction(int id){
    if(id==9){editor(false);return;}
    if(id==19){toolQuery.clear();selectText=false;filterTools();return;}
    if(id==18){selectText=!toolQuery.empty();if(selectText&&!choices.empty())focusId=choiceId(scrollRow*2);invalidate();return;}
    if(id>=10&&id<18)chosen=id-10;
    else if((id>=20&&id<52)||(id>=55&&id<int(_countof(Home::catalog))+23)){
        BYTE k=BYTE(id>=55?id-23:id-20);
        if(section&&!Home::allowed(k,layout))return;
        auto next=ringLayout();Home::assign(next,chosen,k);change(next);
    }else if(id==52)change(section?Home::resolve(Home::toolDefaults,layout):Home::defaults);
    else if(id==53||id==54){
        section=id-53;
        if(section)secondary=Home::resolve(window?Home::tools:secondary,layout);
        filterTools();
    }else return;
    if(preview.rt)drawRing();
    invalidate();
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
    text(L"Customize rings",62,39,fg,true);
    text(L"Reset",350,40,over(52)?fg:accent);
    auto& layout=ringLayout();
    canvas.symbol(outline(L"Reveal"),39,130,.72f,selectText?accent:muted);
    auto display=toolQuery.empty()?wstring(L"Search tools"):toolQuery;
    if(display.size()>37)display=L"\u2026"+display.substr(display.size()-34);
    rt->PushAxisAlignedClip(RectF(57,111,366,150),D2D1_ANTIALIAS_MODE_ALIASED);
    text(display,59,130,selectText?accent:toolQuery.empty()?muted:fg);
    rt->PopAxisAlignedClip();
    if(!toolQuery.empty())canvas.label(L"\u00d7",385,130,over(19)?accent:muted,26);
    if(choices.empty())text(section?L"No matches outside Main":L"No matching tools",30,179,muted);
    if(maxScroll()){
        float y=thumbTop();
        rt->FillRoundedRectangle(RoundedRect(RectF(402,y,405,y+thumbHeight()),1.5f,1.5f),canvas.color(over(8)||grab==8?accent:muted,.65f));
    }
    constexpr float row=38;
    for(int i=scrollRow*2;i<std::min(choiceCount(),(scrollRow+visibleRows)*2);i++){
        int k=choices[i];
        auto& t=Home::catalog[k];
        float x=21+(i%2)*188,y=154+(i/2-scrollRow+.5f)*row;
        auto found=std::find(layout.begin(),layout.end(),k);
        bool active=layout[chosen]==k;
        if(prefs.highlight&&(active||over(choiceId(i))))rt->FillRoundedRectangle(RoundedRect(RectF(x,y-row/2,x+188,y+row/2),5,5),canvas.color(accent,active?.18f:.08f));
        active=active||over(choiceId(i));
        canvas.symbol(outline(t.icon),x+19,y,.79f,active?accent:fg);
        text(t.title,x+39,y,active?accent:fg);
        if(found!=layout.end())canvas.label(std::to_wstring(found-layout.begin()+1),x+170,y,active?accent:muted,20);
    }
    for(int i=0;i<2;i++){
        float x=i*192+20;
        canvas.label(i?L"Tools":L"Main",x+96,87,i==section||over(i+53)?accent:muted,170);
        float size=i==section?2.f:1.f;
        rt->FillRectangle(RectF(x,107-size,x+192,107),canvas.color(i==section?accent:muted,i==section?1.f:.2f));
    }
    if(!prefs.highlight&&!preview.contrast)return;
    for(int i=0;i<8;i++){
        if(i!=chosen&&hot!=10+i)continue;
        float angle=i*6.2831853f/8,x=652+116*sinf(angle),y=257-116*cosf(angle);
        rt->DrawRoundedRectangle(RoundedRect(RectF(x-44,y-33,x+44,y+33),17,17),
            canvas.color(preview.accent,i==chosen?.93f:.52f),1.4f);
    }
}
bool editKey(WPARAM key){
    if(key==VK_ESCAPE){if(!toolQuery.empty())editAction(19);else editor(false);return true;}
    if(key==VK_TAB){editAction(54-section);return true;}
    if(key==VK_NEXT||key==VK_PRIOR){scrollTools(scrollRow+(key==VK_NEXT?1:-1)*visibleRows);return true;}
    if(key==VK_BACK){if(selectText)toolQuery.clear();else if(!toolQuery.empty())toolQuery.pop_back();selectText=false;filterTools();return true;}
    if(GetKeyState(VK_CONTROL)<0){
        if(key=='A'){selectText=!toolQuery.empty();invalidate();}
        if(key=='V'&&OpenClipboard(window)){
            auto mem=GetClipboardData(CF_UNICODETEXT);
            if(auto data=static_cast<const wchar_t*>(GlobalLock(mem))){
                if(selectText)toolQuery.clear();
                auto n=wcsnlen(data,std::min<size_t>(96-toolQuery.size(),GlobalSize(mem)/sizeof(wchar_t)));
                toolQuery.append(data,n);GlobalUnlock(mem);selectText=false;filterTools();
            }
            CloseClipboard();
        }
        return true;
    }
    if(key==VK_RETURN){editAction(focusId);return true;}
    if(key<VK_LEFT||key>VK_DOWN||choices.empty())return false;
    int step=key==VK_LEFT?-1:key==VK_RIGHT?1:key==VK_UP?-2:2;
    int count=choiceCount(),i=0;
    while(i<count&&choiceId(i)!=focusId)++i;
    if(i==count)i=scrollRow*2;
    else if(abs(step)==2){
        int column=i%2,n=(count+1-column)/2;
        i=2*((i/2+step/2+n)%n)+column;
    }else i=(i+step+count)%count;
    scrollTools(std::clamp(scrollRow,i/2-visibleRows+1,i/2));
    focusId=choiceId(i);
    invalidate();return true;
}
