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
    int hit(int x,int y){
        auto inside=[&](int a,int b,int r){return (x-a)*(x-a)+(y-b)*(y-b)<=r*r;};
        if(inside(158,54,19))return 18;
        if(inside(202,54,19))return 17;
        if(inside(143,263,27))return 9;
        if(inside(217,263,27)&&clock.duration)return 8;
        if(editing()&&y>=85&&y<222&&x>=54&&x<306){
            int i=(x-54)/84;return y<119?11+i:y>=193?14+i:i;
        }
        return -1;
    }
    void place(HWND h){
        if(!frosted)return;
        RECT b{};GetWindowRect(h,&b);
        int inset=MulDiv(p.side,9,360);
        timerGlass.show(h,b.left+inset,b.top+inset);
    }
    void material(HWND opening=nullptr){
        if(!p.opaque)timerGlass.init();
        frosted=!p.opaque&&timerGlass.resize(p.side-2*MulDiv(p.side,9,360));
        if(frosted)timerGlass.reveal(1,1);else timerGlass.hide();
        if(frosted&&opening&&p.look.style==Appearance::Liquid){
            RECT b{};GetWindowRect(opening,&b);
            p.refract({b.left,b.top},.54f);
            p.clearLens(); // The timer never morphs into Search.
        }else p.prepare();
    }
    void draw(){
        drawOnce();if(p.recovered){p.prepare();drawOnce();}
    }
    void drawOnce(){
        auto r=p.rt.Get();p.begin(frosted);
        auto left=clock.remaining(GetTickCount64());int secs=int((left+999)/1000);
        bool running=clock.state==Clock::Running,done=clock.state==Clock::Finished;
        auto text=[&](wstring s,float x,float y,IDWriteTextFormat* font,ColorF c,float alpha=1){
            r->DrawText(s.c_str(),UINT32(s.size()),font,RectF(x-135,y-54,x+135,y+54),p.color(c,alpha));
        };
        auto disk=[&](float x,float y,float radius,float alpha){
            r->FillEllipse(Ellipse(Point2F(x,y),radius,radius),p.color(p.ink,alpha));
        };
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
        if(hot==17||hot==18)disk(hot==17?202:158,54,17,.1f);
        p.symbol("M5 12H19",158,54,.92f,p.ink,hot==18?1:.68f);
        p.symbol("M6 6L18 18 M6 18L18 6",202,54,.92f,p.ink,hot==17?1:.68f);
        if(editing()){
            for(int i=0;i<3;i++){
                int x=96+i*84;bool active=selected==i;
                wchar_t n[4];swprintf(n,4,L"%02d",secs/units[i]%(i?60:100));
                text(n,x,145,digits.Get(),active?p.accent:p.ink);
                text(i==0?L"hr":i==1?L"min":L"sec",x,184,p.font.Get(),active?p.accent:p.ink,active?.92f:.62f);
                if(i)for(int y:{141,155})disk(x-42,y,2.2f,.38f);
                for(int sign:{-1,1}){
                    int id=(sign<0?11:14)+i,y=sign<0?103:209;
                    if(hot==id)disk(x,y,14,.1f);
                    p.symbol(sign<0?"M7 14L12 9L17 14":"M7 10L12 15L17 10",x,y,1,p.ink,hot==id?1:active||hot==i?.67f:.28f);
                }
            }
        }else{
            wchar_t time[12];
            if(secs>=3600)swprintf(time,12,L"%d:%02d:%02d",secs/3600,secs/60%60,secs%60);
            else swprintf(time,12,L"%02d:%02d",secs/60,secs%60);
            text(time,180,146,secs>=3600?digits.Get():large.Get(),done?p.accent:p.ink);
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
            text(status,180,202,p.font.Get(),p.ink,.7f);
        }
        for(int id:{9,8}){
            float x=id==9?143:217;
            disk(x,263,26,hot==id?.19f:.09f);
            r->DrawEllipse(Ellipse(Point2F(x,263),25.5f,25.5f),p.color(p.ink,hot==id?.23f:.10f),1);
            auto path=id==9?"M6 6A8 8 0 1 1 4 14 M6 1L6 7L12 7":running?"M8 5V19 M16 5V19":"M6 4L19 12L6 20L6 4";
            p.symbol(path,x,263,1.02f,id==9?p.ink:p.accent,id==8&&!clock.duration?.35f:1);
        }
        if(hot==8||hot==9||hot==17||hot==18)
            text(hot==9?L"Reset":hot==18?L"Minimize to pill":hot==17?L"Close timer":running?L"Pause":done?L"Restart":editing()?L"Start":L"Resume",180,306,p.font.Get(),p.ink,.8f);
        p.end();
    }
    void display(HWND h){
        RECT b{};GetWindowRect(h,&b);draw();if(opening)SendMessageW(h,WM_TIMER,7,0);else p.present(h,{b.left,b.top});
    }

