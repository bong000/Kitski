// Part of AppearancePanel. Keep unsaved colours local to the live preview.
bool picking=false,replaceHex=true;
Appearance original;
int colorDrag=0;
float huePos=0,saturation=0,value=1;
wstring digits;
ComPtr<ID2D1Bitmap> spectrum;
static DWORD hsv(float hue,float sat,float brightness){
    auto channel=[&](float offset){
        float k=fmodf(hue*6+offset,6);
        return DWORD(255*brightness*(1-sat*std::clamp(std::min(k,4-k),0.f,1.f))+.5f);
    };
    return channel(5)<<16|channel(3)<<8|channel(1);
}
void setRGB(DWORD rgb){
    float r=float(rgb>>16),g=float(rgb>>8&255),b=float(rgb&255);
    float hi=std::max({r,g,b}),delta=hi-std::min({r,g,b});
    value=hi/255;saturation=hi?delta/hi:0;
    if(delta)huePos=fmodf(6+(hi==r?(g-b)/delta:hi==g?2+(b-r)/delta:4+(r-g)/delta),6)/6;
    prefs.hue=8;prefs.custom=rgb;
}
void formatHex(){
    wchar_t s[7];swprintf(s,7,L"%06lX",prefs.custom);digits=s;replaceHex=true;
}
void startColor(){
    original=prefs;picking=true;setRGB(prefs.custom);formatHex();
    if(!spectrum){
        std::vector<DWORD> pixels(361*81);
        for(int y=0;y<=80;y++)for(int x=0;x<=360;x++)
            pixels[y*361+x]=0xff000000|hsv(x/360.f,1-y/80.f,1);
        bitmap(spectrum,pixels.data(),361,81);
    }
    update(false);if(window)InvalidateRect(window,nullptr,FALSE);
}
void endColor(bool apply){
    if(apply&&digits.size()!=6)return;
    picking=false;colorDrag=0;hot=-1;focusId=18;spectrum.Reset();
    if(!apply)prefs=original;
    update(false);
    if(window){if(apply)commit();else InvalidateRect(window,nullptr,FALSE);}
}
void sampleColor(float x,float y){
    if(colorDrag==70){huePos=std::clamp((x-32)/360,0.f,1.f);saturation=std::clamp((426-y)/80,0.f,1.f);}
    else value=std::clamp((x-32)/360,0.f,1.f);
    prefs.custom=hsv(huePos,saturation,value);formatHex();update(false);
    InvalidateRect(window,nullptr,FALSE);
}
void colorKey(WPARAM key){
    if(key==VK_ESCAPE){endColor(false);return;}
    if(key==VK_RETURN){endColor(true);return;}
    if(GetKeyState(VK_CONTROL)<0){
        if(key=='A')replaceHex=true;
        if(key=='V'&&OpenClipboard(window)){
            auto mem=GetClipboardData(CF_UNICODETEXT);
            if(mem){
                auto t=(const wchar_t*)GlobalLock(mem);
                if(t){
                    size_t n=std::min<size_t>(GlobalSize(mem)/sizeof(wchar_t),8);
                    wstring s(t,wcsnlen(t,n));
                    GlobalUnlock(mem);
                    if(!s.empty()&&s.front()=='#')s.erase(0,1);
                    if(s.size()==6&&s.find_first_not_of(L"0123456789abcdefABCDEF")==wstring::npos){
                        setRGB(wcstoul(s.c_str(),nullptr,16));formatHex();update(false);
                    }
                }
            }
            CloseClipboard();
        }
    }else if(key==VK_BACK||key==VK_DELETE){
        if(replaceHex||key==VK_DELETE)digits.clear();
        else if(!digits.empty())digits.pop_back();
        replaceHex=false;
    }else{
        if(key>=VK_NUMPAD0&&key<=VK_NUMPAD9)key=key-VK_NUMPAD0+'0';
        if((key>='0'&&key<='9')||(key>='A'&&key<='F')){
            if(replaceHex)digits.clear();
            replaceHex=false;
            if(digits.size()<6)digits+=wchar_t(key);
            if(digits.size()==6){setRGB(wcstoul(digits.c_str(),nullptr,16));update(false);}
        }
    }
    InvalidateRect(window,nullptr,FALSE);
}
void drawColor(ColorF fg,ColorF muted){
    auto rt=canvas.rt.Get();
    if(spectrum)rt->DrawBitmap(spectrum.Get(),RectF(32,346,392,426));
    auto marker=[&](float x,float y){
        rt->DrawEllipse(Ellipse(Point2F(x,y),6,6),canvas.color(ColorF(0x101012)),3);
        rt->DrawEllipse(Ellipse(Point2F(x,y),6,6),canvas.color(ColorF(0xffffff)),1.6f);
    };
    marker(32+huePos*360,426-saturation*80);
    D2D1_GRADIENT_STOP stops[]={{0,ColorF(0x000000)},{1,ColorF(hsv(huePos,saturation,1))}};
    ComPtr<ID2D1GradientStopCollection> colors;
    ComPtr<ID2D1LinearGradientBrush> ramp;
    if(SUCCEEDED(rt->CreateGradientStopCollection(stops,2,&colors))&&
       SUCCEEDED(rt->CreateLinearGradientBrush(LinearGradientBrushProperties(Point2F(32,444),Point2F(392,444)),colors.Get(),&ramp)))
        rt->FillRoundedRectangle(RoundedRect(RectF(32,440,392,448),4,4),ramp.Get());
    marker(32+value*360,444);
    rt->FillRoundedRectangle(RoundedRect(RectF(30,464,150,496),6,6),canvas.color(fg,replaceHex?.14f:.075f));
    auto hex=L"#"+digits+(replaceHex?L"":L"|");
    rt->DrawText(hex.c_str(),UINT32(hex.size()),body.Get(),RectF(44,464,148,496),canvas.color(fg));
    canvas.symbol(outline(L"Copy"),171,480,.78f,hot==73?fg:muted);
    canvas.symbol("M5 5L19 19 M5 19L19 5",334,480,.8f,hot==74?fg:muted);
    canvas.symbol("M3 12L9 18L21 5",378,480,.91f,digits.size()==6?fg:muted);
}
