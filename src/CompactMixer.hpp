// Included by QuickPanel::Panel. Cache only the icons used while this mixer is open.
bool names=false;
static constexpr int compactWidth=246;
int width()const{return keys?360:compactWidth;}
int firstY()const{return keys?top:outputs?42:7;}
int footer()const{return keys?46:7;}
int volumeLeft(int i)const{return i&&names?96:43;}
int volumeRight(int i)const{return i?227:203;}
float slider(int i,int x)const{return float(x-volumeLeft(i))/(volumeRight(i)-volumeLeft(i));}
std::map<wstring,ComPtr<ID2D1Bitmap>> icons;
ComPtr<IWICImagingFactory> wic;
ID2D1Bitmap* appIcon(const wstring& file){
    if(file.empty()||file.rfind(L"\\\\",0)==0)return nullptr;
    auto [it,fresh]=icons.try_emplace(file);
    if(fresh){
        int n=int(18*p.scale+.5f);
        HICON icon=nullptr;
        if(PrivateExtractIconsW(file.c_str(),0,n,n,&icon,nullptr,1,0)==1&&icon){
            if(!wic)CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic));
            ComPtr<IWICBitmap> src;ComPtr<IWICFormatConverter> converted;
            if(wic&&SUCCEEDED(wic->CreateBitmapFromHICON(icon,&src))&&SUCCEEDED(wic->CreateFormatConverter(&converted))&&
               SUCCEEDED(converted->Initialize(src.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))
                p.rt->CreateBitmapFromWicBitmap(converted.Get(),nullptr,&it->second);
            DestroyIcon(icon);
        }
    }
    return it->second.Get();
}
void drawMixer(){
    auto rt=p.rt.Get();auto ink=p.ink,sub=ColorF(p.light?0x545967:0xa5abba),accent=p.accent;
    auto dot=[&](float x,float y,float r,ColorF c,float a=1){rt->FillEllipse(Ellipse(Point2F(x,y),r,r),p.color(c,a));};
    auto line=[&](float x,float y,float right,float w,ColorF c,float a=1){
        rt->DrawLine(Point2F(x,y),Point2F(right,y),p.color(c,a),w,p.stroke.Get());
    };
    auto text=[&](const wstring& s,float x,float y,float w,ColorF c,bool center=false){
        p.font->SetTextAlignment(center?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_LEADING);
        rt->DrawText(s.data(),UINT(s.size()),p.font.Get(),RectF(x,y-12,x+w,y+12),p.color(c),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    };
    constexpr auto speaker="M3 9H7L12 5V19L7 15H3Z M15 9Q18 12 15 15 M18 6Q24 12 18 18";
    constexpr auto muted="M3 9H7L12 5V19L7 15H3Z M16 10L21 15 M21 10L16 15";
    constexpr auto device="M3 4H21V17H3Z M8 21H16 M12 17V21";
    if(outputs){
        p.symbol(outline(L"Back"),21,21,.75f,hot==3?accent:ink);
        text(L"Playback device",42,21,171,ink);
        p.symbol("M5 5L19 19M19 5L5 19",225,21,.66f,hot==1?ink:sub);
        line(13,40,233,1,ink,.12f);
    }
    if(!count())text(L"No output available",12,firstY()+17,222,sub,true);
    for(int j=0;j<rows;j++){
        int i=outputs||j?scroll+j:0;
        if(i>=count())break;
        float y=firstY()+rowHeight()*(j+.5f);
        if(outputs){
            auto& a=sound.outputs[i];bool selected=a.first==sound.current;
            if(p.look.highlight&&(hot==300+i||selected))rt->FillRoundedRectangle(RoundedRect(RectF(7,y-16,239,y+16),6,6),p.color(selected?accent:ink,.1f));
            text(a.second,14,y,191,selected||hot==300+i?accent:ink);
            if(selected)p.symbol("M4 12L10 18L21 6",222,y,.78f,accent);
            continue;
        }
        auto& a=sound.rows[i];
        bool over=hot==400+i,sliding=hot==500+i||drag==i;
        if(!i){
            if(count()>1)line(13,y+17,233,1,ink,.12f);
            p.symbol(device,225,y,.73f,hot==2?accent:sub);
        }
        if(over&&(!names||!i))dot(21,y,14,ink,.09f);
        if(i&&names){
            text(a.label==L"System sounds"?L"System":a.label.size()>9?a.label.substr(0,8)+L"\u2026":a.label,13,y,79,a.muted?sub:over?accent:ink);
            if(a.muted)line(13,y,81,1,sub);
        }else if(!i||over){
            p.symbol(a.muted?muted:speaker,21,y,.82f,a.muted?sub:over?accent:ink);
        }else if(auto bitmap=appIcon(a.path)){
            rt->DrawBitmap(bitmap,RectF(12,y-9,30,y+9),a.muted?.5f:1.f);
        }else if(a.label==L"System sounds")p.symbol(outline(L"Music"),21,y,.79f,sub);
        else{
            dot(21,y,10,ink,.12f);text(a.label.substr(0,1),11,y,20,ink,true);
        }
        if(i&&!names&&!over&&a.muted){
            dot(29,y+6,6,p.base);
            p.symbol("M6 6L18 18M18 6L6 18",29,y+6,.46f,ink);
        }
        float left=float(volumeLeft(i)),right=float(volumeRight(i)),x=left+(right-left)*a.volume;
        auto c=a.muted?sub:accent;
        if(over&&!names){
            text(a.label,42,y,right-76,ink);
            text(std::to_wstring(int(a.volume*100+.5f))+L"%",right-32,y,40,sub);
        }else{
            line(left,y,right,3,ink,.17f);
            if(x>left)line(left,y,x,3,c,a.muted?.5f:.95f);
            if(sliding)dot(x,y,9,c,.13f);
            dot(x,y,sliding?5.1f:4.3f,c);
        }
    }
    if(limit())line(241,firstY()+float(rows*rowHeight())*(scroll+.5f)/float(limit()+1),242,3,sub,.8f);
}
void mixerMenu(){
    HMENU menu=CreatePopupMenu();POINT pt;GetCursorPos(&pt);
    AppendMenuW(menu,names?MF_CHECKED:0,1,L"Show names instead of icons");
    AppendMenuW(menu,0,2,L"Music settings");
    HWND owner=h;
    int choice=OrynMenu::show(menu,owner,pt);
    DestroyMenu(menu);
    if(!IsWindow(owner)||GetWindowLongPtrW(owner,GWLP_USERDATA)!=(LONG_PTR)this)return;
    if(choice==1){
        names=!names;DWORD pref=names;
        RegSetKeyValueW(HKEY_CURRENT_USER,Appearance::key,L"MixerNames",REG_DWORD,&pref,4);invalidate();
    }
    if(choice==2)click(4,0);
}
