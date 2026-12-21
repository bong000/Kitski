// Included inside Notes::Editor
Voice voice;
double retractStart=0;
float voiceControls=1;
void retractTick(){
    float t=std::clamp(float(DockMotion::now()-retractStart)/165.f,0.f,1.f);
    voiceControls=DockMotion::ease(t);
    if(t>=1)DockMotion::end(h,4);
    RECT strip{0,px(height-86),px(width),px(height-44)};
    InvalidateRect(h,&strip,FALSE);
}
bool attached()const{return book.audio.count(book.index)!=0;}
void voiceLayout(){
    auto bottom=attached()||voice.mic?(height-86):(height-44);
    int top=book.pages.size()>1?72:40;
    MoveWindow(edit,0,px(top),px(width),px(bottom)-px(top),FALSE);
    RECT body{px(18),px(9),px(width-18),px(bottom-top-8)};
    SendMessageW(edit,EM_SETRECTNP,0,(LPARAM)&body);
    InvalidateRect(edit,nullptr,TRUE);
}
void stopVoice(){
    if(voiceControls<1){DockMotion::end(h,4);voiceControls=1;}
    if(voice.mic){
        if(!voice.stop(h)){book.audio.erase(book.index);note(L"Could not save audio.");}
        else voice.load(book.audio.at(book.index));
        dirty=true;flush();voiceLayout();
    }
    voice.resetPlay();if(!voice.job)KillTimer(h,3);
    InvalidateRect(h,nullptr,FALSE);
}
void voiceTick(){
    if(voice.job&&WaitForSingleObject(voice.job,0)==WAIT_OBJECT_0){
        DWORD status=1;GetExitCodeThread(voice.job,&status);
        auto result=voice.transcript();
        voice.clearJob();
        if(status||result.empty())note(L"No transcript returned. Your recording is saved.");
        else if(result.size()+GetWindowTextLengthW(edit)+2>32767)note(L"Not enough room in this note for the transcript.");
        else{
            if(GetWindowTextLengthW(edit))result=L"\r\n"+result;
            SendMessageW(edit,EM_SETSEL,-1,-1);
            SendMessageW(edit,EM_SETSEL,GetWindowTextLengthW(edit),GetWindowTextLengthW(edit));
            SendMessageW(edit,EM_REPLACESEL,TRUE,(LPARAM)result.c_str());flush();
        }
    }
    if(voice.playing)voice.update();
    if(!voice.job&&!voice.playing)KillTimer(h,3);
    InvalidateRect(h,nullptr,FALSE);
}
void voiceAction(int id){
    if(id==8&&voice.job){voice.clearJob();voiceTick();return;}
    if(voice.job){note(L"Transcribing. Click the stop icon to cancel.");return;}
    if(id==7){
        if(voice.mic){
            stopVoice();
            if(attached()&&p.motion&&DockMotion::begin(h,4)){
                retractStart=DockMotion::now();voiceControls=0;
            }
            return;
        }
        if(attached()){
            if(voice.playing){auto at=voice.pos;voice.resetPlay();voice.pos=at;KillTimer(h,3);}
            else if(voice.play())SetTimer(h,3,50,nullptr);
            else note(L"Recording unavailable.");
        }else{
            GUID guid{};wchar_t value[40]{};
            if(FAILED(CoCreateGuid(&guid))||!StringFromGUID2(guid,value,40)||!voice.start(h,value)){
                note(L"Could not open the microphone. Check your Windows microphone settings.");return;
            }
            book.audio[book.index]=value;dirty=true;
            if(!flush()){stopVoice();return;}
            voiceLayout();
        }
    }
    if(id==8&&attached()&&!voice.mic){
        voice.transcribe();
        if(voice.job)SetTimer(h,3,140,nullptr);
        else if(!Components::offer(Components::speech))note(Components::speech);
    }
    if(id==9&&attached()&&!voice.mic){
        stopVoice();auto id=book.audio.at(book.index);book.audio.erase(book.index);
        if(!book.save()){book.audio[book.index]=id;note(L"Could not update note.");return;}
        DeleteFileW(voice.path.c_str());voice.load(L"");voiceLayout();
    }
    InvalidateRect(h,nullptr,FALSE);SetFocus(edit);
}
void voicePaint(ColorF gold){
    auto r=p.rt.Get();bool recording=voice.mic!=nullptr;
    const char* micIcon="M9 6A3 3 0 0 1 15 6V12A3 3 0 0 1 9 12Z M5 11V12A7 7 0 0 0 19 12V11 M12 19V22";
    auto glyph=[&](int id,float x,float y,const char* path,ColorF c,float alpha=1){
        if(p.look.highlight&&hot==id)r->FillEllipse(Ellipse(Point2F(x,y),14,14),p.color(p.ink,.1f));
        p.symbol(path,x,y,.84f,hot==id?p.accent:c,alpha);
    };
    if(!attached()){glyph(7,59,(height-23),micIcon,gold);return;}
    auto red=ColorF(0xff626c);
    glyph(7,25,(height-65),recording?"M6 6H18V18H6Z":voice.playing?"M8 5V19 M16 5V19":"M6 4L19 12L6 20Z",recording?red:gold);
    unsigned n=(recording||!voice.playing&&!voice.pos?voice.bytes/32:voice.pos)/1000;
    wchar_t stamp[32];swprintf(stamp,32,L"%u:%02u",n/60,n%60);
    float reveal=recording?0.f:voiceControls;
    float extra=62.f*(1-reveal);
    p.label(stamp,(width-99+extra),(height-65),p.ink,58,.82f);
    for(int j=0;j<48;j++){
        float size=1+10*sqrtf(voice.peaks[j]),x=46+(width-185.f+extra)*j/47;
        bool played=voice.bytes&&double(j)/48<voice.pos*32./voice.bytes;
        r->DrawLine(Point2F(x,(height-65)-size),Point2F(x,(height-65)+size),p.color(recording?red:played?gold:p.ink,recording||played?.95f:.5f),1.75f,p.stroke.Get());
    }
    if(reveal>.55f){
        float alpha=(reveal-.55f)/.45f;
        glyph(8,(width-58),(height-65),voice.job?"M6 6H18V18H6Z":"M2 10V14 M5 5V19 M8 9V15 M12 8V6H22V8 M17 6V18 M15 18H19",voice.job?red:gold,alpha);
        glyph(9,(width-25),(height-65),"M6 6L18 18 M6 18L18 6",p.ink,alpha);
    }
}

