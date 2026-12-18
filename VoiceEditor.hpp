// Included inside Notes::Editor
Voice voice;
bool attached()const{return book.audio.count(book.index)!=0;}
void voiceLayout(){
    auto bottom=attached()||voice.mic?194:236;
    int top=book.pages.size()>1?72:40;
    MoveWindow(edit,0,px(top),px(width),px(bottom)-px(top),TRUE);
    RECT body{px(18),px(9),px(width-18),px(bottom-top-8)};
    SendMessageW(edit,EM_SETRECT,0,(LPARAM)&body);
}
void stopVoice(){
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
        DWORD status=1;GetExitCodeProcess(voice.job,&status);
        auto result=transcript(voice.textBase.wstring()+L".txt");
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
        if(voice.mic){stopVoice();return;}
        if(attached()){
            if(voice.playing){voice.command(L"pause orynvoice");voice.playing=false;KillTimer(h,3);}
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
        voice.resetPlay();voice.textBase=voice.path;voice.textBase+=L".speech";
        voice.job=transcribe(voice.path,voice.textBase);
        if(voice.job)SetTimer(h,3,140,nullptr);
        else note(L"Install Offline transcription in Languages and components > General.");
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
    auto glyph=[&](int id,float x,float y,const char* path,ColorF c){
        if(hot==id)r->FillEllipse(Ellipse(Point2F(x,y),14,14),p.color(p.ink,.1f));
        p.symbol(path,x,y,.84f,c);
    };
    if(!attached()){glyph(7,59,257,micIcon,gold);return;}
    auto red=ColorF(0xff626c);
    glyph(7,25,215,recording?"M6 6H18V18H6Z":voice.playing?"M8 5V19 M16 5V19":"M6 4L19 12L6 20Z",recording?red:gold);
    unsigned n=(recording||!voice.playing&&!voice.pos?voice.bytes/32:voice.pos)/1000;
    wchar_t stamp[32];swprintf(stamp,32,L"%u:%02u",n/60,n%60);
    p.label(stamp,227,215,p.ink,58,.82f);
    for(int j=0;j<48;j++){
        float size=1+10*sqrtf(voice.peaks[j]),x=46+3*j;
        bool played=voice.bytes&&double(j)/48<voice.pos*32./voice.bytes;
        r->DrawLine(Point2F(x,215-size),Point2F(x,215+size),p.color(recording?red:played?gold:p.ink,recording||played?.95f:.5f),1.75f,p.stroke.Get());
    }
    if(!recording){
        glyph(8,268,215,voice.job?"M6 6H18V18H6Z":"M3 12V6 M7 16V2 M11 12V6 M8 17H21 M8 21H17",voice.job?red:gold);
        glyph(9,301,215,"M6 6L18 18 M6 18L18 6",p.ink);
    }
}

