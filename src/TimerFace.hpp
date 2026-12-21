// Oryn's own ring surface, with a thin elapsed-time track just inside the rim.
    bool frosted=false;
    ComPtr<IDWriteTextFormat> large;
    bool face(){
        if(FAILED(p.dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_LIGHT,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,68,L"en-us",&large)))return false;
        large->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        large->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        large->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        return true;
    }
    bool options=false;
    float glassOpacity()const{
        return p.look.style==Appearance::Liquid?1.f-.34f*(1-p.alpha):1.f;
    }
    int hit(int x,int y){
        auto inside=[&](int a,int b,int r){return (x-a)*(x-a)+(y-b)*(y-b)<=r*r;};
        if(inside(158,51,18))return 18;
        if(inside(202,51,18))return 17;
        if(options){
            if(inside(180,270,25))return 25;
            if(x<69||x>291)return -1;
            if(y>=92&&y<139)return 23;
            if(y>=139&&y<186)return 24;
            if(y>=186&&y<233&&alarm.mode)return 22;
            return -1;
        }
        if(inside(143,265,26))return 9;
        if(inside(217,265,26)&&(alarm.mode||clock.duration))return 8;
        if(!editing())return -1;
        if(inside(248,213,17))return 25;
        if(y>=196&&y<231&&x>=97&&x<227)return x<162?20:21;
        if(y>=73&&y<196){
            int offset=alarm.mode?96:54;
            if(x<offset||x>=360-offset)return -1;
            int i=(x-offset)/84;
            return y<108?11+i:y>=162?14+i:i;
        }
        return -1;
    }
    void place(HWND h){
        if(!frosted)return;
        RECT b{};GetWindowRect(h,&b);
        int inset=MulDiv(p.side,9,360);
        timerGlass.show(h,b.left+inset,b.top+inset);
    }
    void material(HWND openingWindow=nullptr){
        if(!p.opaque)timerGlass.init();
        frosted=!p.opaque&&timerGlass.resize(p.side-2*MulDiv(p.side,9,360));
        if(frosted)timerGlass.reveal(1,glassOpacity());else timerGlass.hide();
        // The timer can move or stay open over video. Let the compositor
        // supply the live background; cache only the material finish.
        if(openingWindow&&frosted&&p.look.style==Appearance::Liquid){
            RECT rect{};GetWindowRect(openingWindow,&rect);
            p.refract({rect.left,rect.top},.54f,false,true);
        }else p.prepare();
    }
    void draw(){
        drawOnce();if(p.recovered){p.prepare();drawOnce();}
    }
    void drawOnce(){
        auto r=p.rt.Get();p.begin(frosted);
        auto left=displayLeft();int secs=int((left+999)/1000);
        bool running=clock.state==Clock::Running,done=clock.state==Clock::Finished;
        auto text=[&](wstring s,float x,float y,IDWriteTextFormat* font,ColorF c,float alpha=1){
            r->DrawText(s.c_str(),UINT32(s.size()),font,RectF(x-135,y-54,x+135,y+54),p.color(c,alpha));
        };
        auto disk=[&](float x,float y,float radius,float alpha){
            r->FillEllipse(Ellipse(Point2F(x,y),radius,radius),p.color(p.ink,alpha));
        };
        p.symbol("M5 12H19",158,51,.92f,p.ink,hot==18?1:.64f);
        p.symbol("M6 6L18 18 M6 18L18 6",202,51,.92f,p.ink,hot==17?1:.64f);
        if(options&&editing()){
            auto row=[&](int id,int y,const wchar_t* title,wstring value){
                auto c=hot==id||(id==24&&naming)?p.accent:p.ink;
                text(title,102,y,p.font.Get(),p.ink,.72f);
                text(value,223,y,p.font.Get(),c);
            };
            row(23,116,L"Sound",tones[tone]);
            auto name=alarm.label;
            if(name.size()>15)name=naming?name.substr(name.size()-15):name.substr(0,14)+L"\u2026";
            row(24,163,L"Label",naming?name+L"|":name.empty()?L"Add label":name);
            if(alarm.mode)row(22,210,L"Repeat",alarm.repeat==1?L"Daily":alarm.repeat==2?L"Weekdays":L"Once");
            p.symbol(checkMark,180,270,1.15f,p.accent,hot==25?1:.86f);
            p.end();return;
        }
        if(!editing()){
            float f=clock.duration?float(left)/clock.duration:0;
            auto circle=Ellipse(Point2F(180,180),163,163);
            r->DrawEllipse(circle,p.color(p.ink,.11f),2.6f);
            if(done||f>.99995f)r->DrawEllipse(circle,p.color(p.accent),2.6f);
            else if(f>0){
                ComPtr<ID2D1PathGeometry> arc;ComPtr<ID2D1GeometrySink> sink;
                if(SUCCEEDED(p.factory->CreatePathGeometry(&arc))&&SUCCEEDED(arc->Open(&sink))){
                    sink->BeginFigure(Point2F(180,17),D2D1_FIGURE_BEGIN_HOLLOW);
                    sink->AddArc(ArcSegment(Point2F(180+163*sinf(Pill::tau*f),180-163*cosf(Pill::tau*f)),SizeF(163,163),0,
                        D2D1_SWEEP_DIRECTION_CLOCKWISE,f>.5f?D2D1_ARC_SIZE_LARGE:D2D1_ARC_SIZE_SMALL));
                    sink->EndFigure(D2D1_FIGURE_END_OPEN);sink->Close();
                    r->DrawGeometry(arc.Get(),p.color(p.accent),2.6f,p.stroke.Get());
                }
            }
        }
        if(editing()){
            if(alarm.mode)secs=alarm.minutes*60;
            for(int i=0;i<(alarm.mode?2:3);i++){
                int x=(alarm.mode?138:96)+i*84;bool active=selected==i;
                wchar_t n[4];swprintf(n,4,L"%02d",secs/units[i]%(i?60:100));
                text(n,x,134,digits.Get(),active?p.accent:p.ink);
                if(i)for(int y:{129,143})disk(x-42,y,2.f,.45f);
                for(int sign:{-1,1}){
                    int id=(sign<0?11:14)+i,y=sign<0?91:178;
                    p.symbol(sign<0?"M7 14L12 9L17 14":"M7 10L12 15L17 10",x,y,.9f,p.ink,hot==id?1:active||hot==i?.67f:.31f);
                }
            }
            for(int i=0;i<2;i++){
                bool current=alarm.mode==bool(i);
                text(i?L"Alarm":L"Timer",131+i*63,213,p.font.Get(),current?p.accent:p.ink,current||hot==20+i?1:.58f);
            }
            p.symbol(outline(L"Edit"),248,213,.77f,p.ink,hot==25?1:.62f);
        }else{
            wchar_t time[12];
            if(secs>=3600)swprintf(time,12,L"%d:%02d:%02d",secs/3600,secs/60%60,secs%60);
            else swprintf(time,12,L"%02d:%02d",secs/60,secs%60);
            text(alarm.mode?alarm.timeText():wstring(time),180,146,!alarm.mode&&secs>=3600?digits.Get():large.Get(),done?p.accent:p.ink);
            wstring status=done?L"Time’s up":L"Paused";
            if(running){
                FILETIME utc,local;GetSystemTimeAsFileTime(&utc);
                ULARGE_INTEGER end;end.LowPart=utc.dwLowDateTime;end.HighPart=utc.dwHighDateTime;
                end.QuadPart+=left*10000;utc={end.LowPart,end.HighPart};
                SYSTEMTIME stamp{};wchar_t label[40]={};status.clear();
                if(FileTimeToLocalFileTime(&utc,&local)&&FileTimeToSystemTime(&local,&stamp)&&
                   GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT,TIME_NOSECONDS,&stamp,nullptr,label,40))
                    status=wstring(L"Ends at ")+label;
            }
            if(alarm.mode&&running)status=alarm.snoozed?L"Snoozed":alarm.repeat==1?L"Daily":alarm.repeat==2?L"Weekdays":L"Alarm set";
            if(!alarm.label.empty())status=alarm.label.size()>24?alarm.label.substr(0,23)+L"\u2026":alarm.label;
            text(status,180,202,p.font.Get(),p.ink,.7f);
        }
        for(int id:{9,8}){
            float x=id==9?143:217;
            if(hot==id||p.contrast)disk(x,265,24,.11f);
            auto path=done?(id==9?snoozeIcon:checkMark):alarm.mode&&id==8?(running?"M6 6H18V18H6Z":checkMark):id==9?"M6 6A8 8 0 1 1 4 14 M6 1L6 7L12 7":running?"M8 5V19 M16 5V19":"M6 4L19 12L6 20L6 4";
            p.symbol(path,x,265,1.14f,id==9?p.ink:p.accent,id==8&&!alarm.mode&&!clock.duration?.35f:1);
        }
        wstring hint=hot==25?L"Settings":hot==9?(done?L"Snooze 5 min":L"Reset"):
            hot>=0&&hot<3?(hot==0?L"Hours":hot==1?L"Minutes":L"Seconds"):
            hot==18?L"Minimize to pill":hot==17?L"Close":hot==8?(done?L"Dismiss":alarm.mode?(running?L"Cancel alarm":L"Set alarm"):
            running?L"Pause":editing()?L"Start":L"Resume"):editing()?alarm.label:L"";
        if(hint.size()>17)hint=hint.substr(0,16)+L"\u2026";
        if(!naming&&!options){
            if(hot==8)hint+=L" (Space)";
            if(hot==9)hint+=L" (R)";
            if(hot==18)hint+=L" (Esc)";
            if(hot>=0&&hot<3)hint+=L" (Up/Down)";
        }
        text(hint,180,306,p.font.Get(),naming?p.accent:p.ink,.88f);
        p.end();
    }
    void display(HWND h){
        RECT b{};GetWindowRect(h,&b);draw();if(opening)SendMessageW(h,WM_TIMER,7,0);else p.present(h,{b.left,b.top});
    }

