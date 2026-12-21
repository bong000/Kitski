#pragma once
struct PipeHandle{
    HANDLE v=nullptr;
    void reset(){if(v)CloseHandle(v);v=nullptr;}
    ~PipeHandle(){reset();}
};
static Str runTranslation(const Str& input,Str pair,atomic<bool>& stop){
    SECURITY_ATTRIBUTES sa{sizeof sa,nullptr,TRUE};
    PipeHandle childIn,childOut,writer,reader,process;
    require(CreatePipe(&childIn.v,&writer.v,&sa,65536)&&CreatePipe(&reader.v,&childOut.v,&sa,65536),L"Translation pipe unavailable.");
    auto body=utf8(input);require(body.size()<32000,L"Choose a shorter passage.");
    DWORD n=0;PROCESS_INFORMATION pi{};
    auto path=home/L"Oryn.Translate.exe";
    Str cmd=L"\""+path.wstring()+L"\" "+pair;
    BOOL ok=Child::start(path.c_str(),cmd,nullptr,pi,childIn.v,childOut.v);
    require(ok,L"Translator unavailable.");process.v=pi.hProcess;CloseHandle(pi.hThread);childIn.reset();childOut.reset();
    if(!WriteFile(writer.v,body.data(),DWORD(body.size()),&n,nullptr)||n!=body.size()){
        TerminateProcess(process.v,5);throw Str(L"Cannot send text.");
    }
    writer.reset();
    string result;auto start=GetTickCount64();
    for(;;){
        if(stop||result.size()>1024*1024||GetTickCount64()-start>60000){TerminateProcess(process.v,5);throw Str(L"Translation cancelled.");}
        DWORD bytes=0;
        if(PeekNamedPipe(reader.v,nullptr,0,nullptr,&bytes,nullptr)&&bytes){
            char data[4096];if(ReadFile(reader.v,data,min<DWORD>(bytes,sizeof data),&n,nullptr))result.append(data,n);
        }else if(WaitForSingleObject(process.v,15)==WAIT_OBJECT_0){
            if(PeekNamedPipe(reader.v,nullptr,0,nullptr,&bytes,nullptr)&&bytes)continue;
            break;
        }
    }
    DWORD code=1;GetExitCodeProcess(process.v,&code);
    require(!code&&!result.empty(),L"Could not translate. Try a shorter passage.");
    while(!result.empty()&&result.back()=='\n')result.pop_back();
    Str out=wide(result);
    require(!out.empty(),L"No translation found.");return out;
}
static bool arabicText(const Str& s){
    int ar=0,latin=0;
    for(auto c:s)if(c>=0x600&&c<=0x6ff)ar++;else if((c>='a'&&c<='z')||(c>='A'&&c<='Z'))latin++;
    return ar>latin;
}
static void translatedText(Graphics& g,const Str& s,Rect box,int sz,Color color,bool rtl,bool wrap=true){
    if(typography){
        auto line=typography->layout(s,float(sz),box.Width,box.Height,false,false,wrap,rtl);
        if(typography->draw(g,line.Get(),box,color))return;
    }
    Font font(L"Segoe UI",float(sz),FontStyleRegular,UnitPixel);
    StringFormat fmt;fmt.SetFormatFlags((rtl?StringFormatFlagsDirectionRightToLeft:0)|(wrap?0:StringFormatFlagsNoWrap));
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);fmt.SetLineAlignment(wrap?StringAlignmentNear:StringAlignmentCenter);
    SolidBrush brush(color);g.DrawString(s.c_str(),int(s.size()),&font,RectF(float(box.X),float(box.Y),float(box.Width),float(box.Height)),&fmt,&brush);
}
static const wchar_t* offlinePairs[]={L"en-ar",L"ar-en",L"en-es",L"es-en",L"en-fr",L"fr-en",L"en-de",L"de-en"};
static Str langName(Str code){
    if(code==L"en")return L"English";
    if(code==L"ar")return L"Arabic";
    if(code==L"fr")return L"French";
    if(code==L"de")return L"German";
    return L"Spanish";
}
static bool availablePair(const Str& key){
    return fs::exists(home/key/L"tokenizer.json")&&fs::exists(home/key/L"encoder_model_quantized.onnx")&&fs::exists(home/key/L"decoder_model_merged_quantized.onnx");
}
static Str defaultPair(bool arabic){
    if(arabic)return L"ar-en";
    DWORD id=0,size=sizeof(id);
    if(!RegGetValueW(HKEY_CURRENT_USER,AppPaths::key,L"TranslationDirection",RRF_RT_REG_DWORD,nullptr,&id,&size)&&id<_countof(offlinePairs)&&id!=1&&availablePair(offlinePairs[id]))return offlinePairs[id];
    for(auto code:offlinePairs)if(Str(code)!=L"ar-en"&&availablePair(code))return code;
    return L"en-ar";
}
// Keep ambiguous phrases on the user's preferred pair. Recognize only
// distinctive words or several independent clues from supported languages.
static Str suggestPair(const Str& body,Str preferred){
    if(arabicText(body))return L"ar-en";
    Str text=body.substr(0,1600);
    CharLowerBuffW(text.data(),DWORD(text.size()));
    for(auto& c:text)if(!IsCharAlphaW(c))c=' ';
    struct Rule{const wchar_t *code,*strong,*words;};
    static const Rule rules[]={
        {L"es",L" hola gracias adiós buenos buenas español cómo dónde ",L" el los las del con para que una por está es esto de "},
        {L"fr",L" bonjour bonsoir merci salut français où êtes ",L" les des est que avec pour dans une vous nous je de le "},
        {L"de",L" hallo danke guten tschüss deutsch straße bitte ",L" der das die mit im ist und ein eine ich wie sie nicht "},
        {L"en",L" hello thanks please english ",L" the this that with is and you are how for where what of "}};
    int best=1;Str language;
    for(auto& rule:rules){
        int score=0;wistringstream words(text);Str word;
        while(words>>word){
            auto token=L" "+word+L" ";
            if(wcsstr(rule.strong,token.c_str()))score+=3;
            else if(wcsstr(rule.words,token.c_str()))++score;
        }
        if(score>best){best=score;language=rule.code;}
        else if(score==best)language.clear();
    }
    if(language.empty())return preferred;
    if(language!=L"en")return language+L"-en";
    return preferred.substr(0,2)==L"en"?preferred:L"en-"+preferred.substr(0,2);
}
struct Translation:ToolView{
    Translation(){opaqueEditor=true;}
    Vision::Readout original;Str output,error,pair;HWND target=nullptr;
    atomic<bool> stop{false};thread job;bool busy=false,missing=false,paste=false;
    HWND edit=nullptr;
    int wheelCarry=0,lineHeight=1;
    void refreshInputBar(){
        RECT bar{px(W-12),px(header+53),px(W),px(header+divider()-8)};
        dirty=true;InvalidateRect(h,&bar,FALSE);
    }
    Str readyText,readyError,preferred;
    bool manual=false,setting=false,pending=false;
    static constexpr double initialSplit=1./3.;
    double splitAt=initialSplit;
    bool dragging=false;
    int grabOffset=0,nextDivider=-1;
    static constexpr UINT splitFrame=173;
    UINT animationMessage()const override{return dragging&&nextDivider>=0?splitFrame:0;}
    int paneSpace()const{return max(120,H-138);}
    int divider()const{return 61+clamp(int(round(paneSpace()*splitAt)),54,paneSpace()-66);}
    bool onDivider(int x,int y)const{return x>=16&&x<W-16&&abs(y-divider())<=8;}
    void layoutEditor(){
        if(!edit)return;
        RECT before{};GetClientRect(edit,&before);
        int width=px(W-40),height=px(divider()-61);
        bool retain=(dragging||View::moving)&&before.right==width&&!GetWindowTextLengthW(edit)&&!GetUpdateRect(edit,nullptr,FALSE);
        SetWindowPos(edit,nullptr,px(20),px(header+53),width,height,
                     SWP_NOACTIVATE|SWP_NOZORDER|(retain?SWP_NOREDRAW:0));
        // The hint and caret never move during a vertical drag. Only expose
        // new rows; the parent repaints the space left behind when shrinking.
        if(retain){
            // EDIT invalidates itself on WM_SIZE even with SWP_NOREDRAW.
            ValidateRect(edit,&before);
            if(height>before.bottom){
                RECT added{0,before.bottom,width,height};InvalidateRect(edit,&added,FALSE);
            }
        }
    }
    void moveDivider(int y){
        double fraction=double(clamp(y-61,54,paneSpace()-66))/paneSpace();
        if(splitAt==fraction)return;
        int old=divider();splitAt=fraction;
        if(old==divider())return;
        layoutEditor();
        refreshInputBar();
        int end=online<0&&output.empty()&&!busy&&!missing&&error.empty()?max(old,divider())+4:H-52;
        RECT area{0,px(header+min(old,divider())-10),px(W),px(header+end)};
        dirty=true;InvalidateRect(h,&area,FALSE);
    }
    static constexpr UINT debounce=172;
    struct Pane{
        ComPtr<IDWriteTextLayout> lines;
        int scroll=0,limit=0,remainder=0;
        Rect bounds;
        void layout(Rect box,int overflow){
            bounds=box;limit=max(0,overflow);scroll=clamp(scroll,0,limit);
        }
        bool wheel(int delta){
            if(!limit)return false;
            int previous=scroll;
            remainder+=delta;
            scroll=clamp(scroll-remainder/3,0,limit);remainder%=3;
            return scroll!=previous;
        }
    }sourcePane,resultPane;
    int x=0,y=0,online=-1;Pic image;
    ~Translation(){
        stop=true;if(job.joinable())job.join();
        if(edit){RemoveWindowSubclass(edit,input,1);DestroyWindow(edit);}
    }
    Str toolName(int id)override{
        if(id==1)return L"Copy translation (Ctrl+C)";
        if(id==2)return L"Paste translation";
        if(id==3)return L"Overlay on capture";
        if(id==4)return L"Choose a Google Translate language";
        if(id==10)return L"Send text to Google in your browser";
        if(id==11)return L"Return to offline translation";
        if(id==5)return L"Language packs";
        if(id==9)return L"Capture text";
        if(id==7||id==8)return L"Choose translation languages";
        return L"Switch direction";
    }
    void resetResult(){
        KillTimer(h,debounce);stop=true;pending=busy=missing=false;
        resultPane={};output.clear();error.clear();repaint();
    }
    void begin(){
        resetResult();
        if(online>=0||closing||original.body.find_first_not_of(L" \r\n\t")==Str::npos)return;
        if(!manual)pair=suggestPair(original.body,preferred);
        missing=!availablePair(pair);
        if(missing)return;
        busy=true;
        if(job.joinable()){pending=true;return;}
        stop=false;readyText.clear();readyError.clear();
        job=thread([this,body=original.body,direction=pair]{
            try{readyText=runTranslation(body,direction,stop);}
            catch(const Str& e){readyError=e;}catch(...){readyError=L"Translation failed.";}
            PostMessageW(h,Protocol::TranslationDone,0,0);
        });
    }
    void changed(){
        Str body(GetWindowTextLengthW(edit)+1,0);
        body.resize(GetWindowTextW(edit,body.data(),int(body.size())));
        body.erase(remove(body.begin(),body.end(),L'\r'),body.end());
        if(original.body.empty()!=body.empty())InvalidateRect(edit,nullptr,FALSE);
        original={std::move(body)};image.reset();resetResult();
        if(original.body.empty()){if(!manual)pair=preferred;return;}
        if(!SetTimer(h,debounce,320,nullptr))begin();
    }
    void setSource(){
        wheelCarry=0;
        Str text;
        for(auto c:original.body){
            if(c==L'\r')continue;
            if(c==L'\n')text+=L'\r';
            text+=c;
        }
        setting=true;SetWindowTextW(edit,text.c_str());setting=false;
        SendMessageW(edit,EM_SETSEL,0,0);
    }
    void readImage(Pic shot,int left=0,int top=0){
        Vision::Readout read;Transfer task;
        task.run(L"Reading text",[&]{read=Vision::read(shot);});task.check();
        require(!read.body.empty(),L"No text recognized.");
        require(read.body.size()<=5000,L"Select a shorter passage.");
        original=std::move(read);image=std::move(shot);x=left;y=top;
        setSource();begin();
    }
    void captureText(){
        struct Region:Capture{
            void click(int id)override{
                if(id==99){result=flatten();finish();return;}
                Capture::click(id);
            }
        } capture;
        capture.translateOnSelect=true;hideTip();ShowWindow(h,SW_HIDE);DwmFlush();
        safe([&]{capture.start();});
        ShowWindow(h,SW_SHOW);SetForegroundWindow(h);SetFocus(edit);
        if(capture.result)readImage(capture.result,capture.ox+capture.region.X,capture.oy+capture.region.Y);
    }
    // Screenshots can be DIB-only. Read standard RGB rows directly instead of
    // asking Windows for a synthesized bitmap and re-encoding it as a PNG.
    static Pic screenshot(HWND owner){
        if(!IsClipboardFormatAvailable(CF_DIB)||!OpenClipboard(owner))return {};
        struct Close{~Close(){CloseClipboard();}} close;
        if(History::excluded())return {};
        auto data=GetClipboardData(CF_DIB);
        size_t bytes=data?GlobalSize(data):0;
        if(bytes<sizeof(BITMAPINFOHEADER))return {};
        auto info=(BITMAPINFOHEADER*)GlobalLock(data);
        if(!info)return {};
        struct Unlock{HANDLE data;~Unlock(){GlobalUnlock(data);}} unlock{data};
        if(info->biSize!=sizeof(*info)||info->biPlanes!=1||info->biCompression!=BI_RGB||
           info->biClrUsed||(info->biBitCount!=24&&info->biBitCount!=32))return {};
        int width=info->biWidth;
        auto rows=abs(int64_t(info->biHeight));
        if(width<=0||!rows||rows*width>40000000)return {};
        int stride=(width*(info->biBitCount/8)+3)&~3;
        if(size_t(rows)*stride>bytes-sizeof(*info))return {};
        auto pixels=(BYTE*)(info+1);
        if(info->biHeight>0){pixels+=(rows-1)*stride;stride=-stride;}
        Bitmap source(width,int(rows),stride,info->biBitCount==32?PixelFormat32bppRGB:PixelFormat24bppRGB,pixels);
        Pic pic(source.Clone(0,0,width,int(rows),PixelFormat32bppARGB));
        return pic&&pic->GetLastStatus()==Ok?pic:Pic{};
    }
    static LRESULT CALLBACK input(HWND hwnd,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data){
        auto self=reinterpret_cast<Translation*>(data);
        if(m==WM_KEYDOWN&&w==VK_ESCAPE){PostMessageW(self->h,WM_CLOSE,0,0);return 0;}
        if(m==WM_KEYDOWN&&GetKeyState(VK_CONTROL)<0){
            if(w=='A'){SendMessageW(hwnd,EM_SETSEL,0,-1);return 0;}
            if(w=='C'){
                DWORD a=0,b=0;SendMessageW(hwnd,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
                if(a==b){safe([&]{self->click(1);});return 0;}
            }
        }
        if((m==WM_PASTE||(m==WM_CHAR&&w==22))&&!IsClipboardFormatAvailable(CF_UNICODETEXT)&&
            (IsClipboardFormatAvailable(ClipEntry::pngFormat())||IsClipboardFormatAvailable(CF_BITMAP)||IsClipboardFormatAvailable(CF_DIB))){
            safe([&]{
                if(auto shot=screenshot(self->h)){self->readImage(shot);return;}
                ClipEntry item;require(item.read(self->h)&&!item.png.empty(),L"Image unavailable.");
                self->readImage(item.decode());
            });
            return 0;
        }
        // The borderless EDIT doesn't reliably scroll on its own. Route both
        // focused and hovered input through the same screen-coordinate hit test.
        if(m==WM_MOUSEWHEEL)return SendMessageW(self->h,m,w,l);
        if(m==WM_SETFONT&&w){
            HDC dc=GetDC(hwnd);auto old=SelectObject(dc,(HFONT)w);
            TEXTMETRICW tm{};GetTextMetricsW(dc,&tm);self->lineHeight=max(1,int(tm.tmHeight));
            SelectObject(dc,old);ReleaseDC(hwnd,dc);
        }
        if((m==WM_PAINT||m==WM_ERASEBKGND||m==WM_PRINTCLIENT)&&!GetWindowTextLengthW(hwnd)){
            if(m==WM_ERASEBKGND)return 1;
            PAINTSTRUCT ps{};RECT r;GetClientRect(hwnd,&r);
            auto dc=m==WM_PAINT?BeginPaint(hwnd,&ps):(HDC)w;
            if(m==WM_PAINT)r=ps.rcPaint;
            int saved=SaveDC(dc);
            SetBkColor(dc,Color(0xff000000u|self->look.surfaceRGB(self->light)).ToCOLORREF());
            SelectObject(dc,self->dpiFont);
            SetTextColor(dc,self->light?RGB(86,94,110):RGB(166,172,183));
            constexpr wchar_t hint[]=L"Type or paste text or an image";
            ExtTextOutW(dc,self->px(4),0,ETO_OPAQUE|ETO_CLIPPED,&r,hint,r.top<self->px(24)?_countof(hint)-1:0,nullptr);
            RestoreDC(dc,saved);
            if(m==WM_PAINT)EndPaint(hwnd,&ps);
            return 0;
        }
        return DefSubclassProc(hwnd,m,w,l);
    }
    void editor(){
        edit=CreateWindowW(L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN,
            px(20),px(header+53),px(W-40),px(divider()-61),h,nullptr,instance,nullptr);
        require(edit&&SetWindowSubclass(edit,input,1,(DWORD_PTR)this),L"Cannot open text input.");
        dpiFont=CreateFontW(-px(16),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        SendMessageW(edit,WM_SETFONT,(WPARAM)dpiFont,TRUE);
        SendMessageW(edit,EM_SETLIMITTEXT,5000,0);setSource();
    }
    void draw(Graphics& g)override{
        bool ar=pair==L"ar-en";
        for(int left:{16,209}){
            if(online>=0&&left==16){
                text(g,L"Auto",{20,2,115,40},15,muted,true);continue;
            }
            Rect area(left,5,142,36);hits.emplace_back(area,left==16?7:8);
            bool hot=hover==(left==16?7:8);
            Str language=online<0?langName(pair.substr(left==16?0:3,2)):googleTargets[online].name;
            text(g,language,{left+4,2,115,40},15,hot||left!=16?tint:ink,true);
            Pen pen(hot?tint:muted,1.5f);pen.SetLineJoin(LineJoinRound);Point arrow[]={{left+120,20},{left+125,25},{left+130,20}};g.DrawLines(&pen,arrow,3);
        }
        if(online<0)toolChip(*this,g,6,101,{164,6,36,32},false,3,false,true);
        toolChip(*this,g,9,90,{W-51,6,36,32},false,3,false,true);

        int middle=divider();
        Pen edge(Color(42,ink.GetR(),ink.GetG(),ink.GetB()));g.DrawLine(&edge,18,middle,W-18,middle);
        Pen grip(dragging?tint:muted,2.f);grip.SetStartCap(LineCapRound);grip.SetEndCap(LineCapRound);
        g.DrawLine(&grip,W/2-13,middle,W/2+13,middle);
        auto block=[&](Pane& pane,const Str& value,Rect box,int font,Color color,bool rtl){
            if(typography){
                auto& line=pane.lines;
                if(!line||pane.bounds.Width!=box.Width||&pane==&sourcePane)
                    line=typography->layout(value,float(font),box.Width,100000,false,false,true,rtl);
                DWRITE_TEXT_METRICS metrics{};
                if(line&&SUCCEEDED(line->GetMetrics(&metrics))){
                    int offset=max(0,int(ceil(metrics.height))-box.Height);
                    pane.layout(box,offset);
                    if(typography->draw(g,line.Get(),box,color,pane.scroll))return;
                }
            }
            Font f(L"Segoe UI",float(font),FontStyleRegular,UnitPixel);RectF bounds;
            g.MeasureString(value.c_str(),int(value.size()),&f,RectF(0,0,float(box.Width),100000),&bounds);
            int offset=max(0,int(ceil(bounds.Height))-box.Height+3);pane.layout(box,offset);
            auto state=g.Save();g.SetClip(box);box.Y-=pane.scroll;box.Height+=offset+8;
            translatedText(g,value,box,font,color,rtl);g.Restore(state);
        };
        if(!edit)block(sourcePane,original.body,{20,53,W-40,middle-61},16,light?muted:Color(255,211,217,228),ar);
        else{
            RECT format{};SendMessageW(edit,EM_GETRECT,0,(LPARAM)&format);
            int rows=max(1,int(format.bottom-format.top)/lineHeight);
            int count=int(SendMessageW(edit,EM_GETLINECOUNT,0,0));
            int top=int(SendMessageW(edit,EM_GETFIRSTVISIBLELINE,0,0));
            sourcePane.scroll=logical(top*lineHeight);
            sourcePane.layout({20,53,W-40,middle-61},logical((count-rows)*lineHeight));
        }
        Rect result(20,middle+12,W-40,H-middle-77);
        if(online>=0){
            Rect send(20,middle+9,W-40,min(40,result.Height));
            bool ready=original.body.find_first_not_of(L" \r\n\t")!=Str::npos;
            if(ready)hits.emplace_back(send,10);
            text(g,L"Open in Google Translate  \u2197",send,15,ready?(hover==10?ink:tint):muted,true);
        }
        else if(busy)text(g,L"Translating…",{18,middle+12,W-36,45},16,muted);
        else if(missing)btn(g,5,L"Get offline language pack",{18,middle+23,205,36},true);
        else if(!error.empty())text(g,error,result,15,muted,false,false,true);
        else if(!output.empty())block(resultPane,output,result,20,ink,pair==L"en-ar");
        for(auto pane:{&sourcePane,&resultPane})if(pane->limit){
            int height=pane->bounds.Height,len=max(18,height*height/(height+pane->limit));
            roundBox(g,{W-9,pane->bounds.Y+MulDiv(height-len,pane->scroll,pane->limit),3,len},1,muted);
        }

        toolChip(*this,g,4,99,{12,H-44,34,34},online>=0,3,false,true);
        hits.emplace_back(Rect(46,H-44,124,34),4);
        text(g,L"Google Translate",{47,H-44,122,34},13,hover==4||online>=0?tint:muted);
        if(online>=0){
            hits.emplace_back(Rect(W-100,H-44,86,34),11);
            text(g,L"Use offline",{W-100,H-44,86,34},13,hover==11?tint:ink,false,true);
        }
        if(!busy&&!output.empty()){
            if(image)toolChip(*this,g,3,20,{176,H-44,34,34},false,3,false,true);
            toolChip(*this,g,1,22,{W-(target?98:51),H-44,36,34},!target,3);
            if(target)toolChip(*this,g,2,102,{W-51,H-44,36,34},true,3);
        }
    }
    Pic overlay(){
        auto pic=resizePic(image,image->GetWidth(),image->GetHeight());Graphics g(pic.get());
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        auto lines=split(output,L'\n');require(!original.boxes.empty()&&lines.size()==original.boxes.size(),L"Couldn't align lines.");
        for(size_t i=0;i<lines.size();i++){
            Rect box=original.boxes[i];if(box.Width<2||box.Height<2)continue;
            Color c;image->GetPixel(clamp(box.X,0,int(pic->GetWidth())-1),clamp(box.Y,0,int(pic->GetHeight())-1),&c);
            SolidBrush b(c);g.FillRectangle(&b,box);
            int size=clamp(int(box.Height*.77),8,96);
            while(size>7){
                if(typography){
                    auto line=typography->layout(lines[i],float(size),100000,1000,false,false,false,pair==L"en-ar");
                    DWRITE_TEXT_METRICS metrics{};
                    if(line&&SUCCEEDED(line->GetMetrics(&metrics))){
                        if(metrics.width<=box.Width&&metrics.height<=box.Height)break;
                        --size;continue;
                    }
                }
                Font f(L"Segoe UI",float(size),FontStyleRegular,UnitPixel);RectF bounds;
                g.MeasureString(lines[i].c_str(),-1,&f,PointF(0,0),&bounds);
                if(bounds.Width<=box.Width)break;--size;
            }
            translatedText(g,lines[i],box,size,c.GetR()*3+c.GetG()*6+c.GetB()>1330?Color::Black:Color::White,pair==L"en-ar",false);
        }
        return pic;
    }
    void click(int id)override{
        if(id==9){captureText();return;}
        if(id==4||(online>=0&&id==8)){
            hideTip();int choice=OnlineTarget().choose();
            if(choice>=0){online=choice;resetResult();}
            if(edit)SetFocus(edit);
            return;
        }
        if(id==10){if(online>=0&&!original.body.empty())translateOnline(original.body,online);return;}
        if(id==11){online=-1;begin();return;}
        if(id==5){ShellExecuteW(h,L"open",(home/L"Oryn.Packs.exe").c_str(),L"--translation",nullptr,SW_SHOWNORMAL);return;}
        if(id==6||id==7||id==8){
            Str next=pair.substr(3)+L"-"+pair.substr(0,2);
            if(id==7||id==8){
                hideTip();HMENU menu=CreatePopupMenu();POINT pt{px(id==7?16:209),px(header+44)};ClientToScreen(h,&pt);
                vector<Str> choices;
                for(auto code:offlinePairs){
                    Str k=code,lang=k.substr(id==7?0:3,2);
                    if(lang==L"en"){
                        Str english=pair.substr(id==7?0:3,2)==L"en"?pair:next;
                        if(k!=english)continue;
                    }
                    Str label=langName(lang);
                    if(!availablePair(k))label+=L"\tDownload";
                    choices.push_back(k);
                    AppendMenuW(menu,k==pair?MF_CHECKED:0,choices.size(),label.c_str());
                }
                if(id==8){
                    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
                    AppendMenuW(menu,MF_STRING,100,L"Google Translate...");
                }
                int choice=OrynMenu::show(menu,h,pt,px(44));
                if(choice==100){DestroyMenu(menu);click(4);return;}
                DestroyMenu(menu);if(!choice)return;next=choices[choice-1];
            }
            online=-1;pair=next;manual=true;
            for(DWORD i=0;i<_countof(offlinePairs);++i)if(pair==offlinePairs[i])
                RegSetKeyValueW(HKEY_CURRENT_USER,AppPaths::key,L"TranslationDirection",REG_DWORD,&i,sizeof(i));
            begin();return;
        }
        if(output.empty())return;
        if(id==1||id==2){copyText(h,output);paste=id==2;close();}
        if(id==3&&image){auto pic=overlay();ShowWindow(h,SW_HIDE);Pin().start(pic,x,y,true);ShowWindow(h,SW_SHOW);}
    }
    void close()override{KillTimer(h,debounce);stop=true;pending=false;View::close();}
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_GETMINMAXINFO){((MINMAXINFO*)l)->ptMinTrackSize={px(414),px(header+268)};return 0;}
        if(m==WM_SIZE){
            View::message(m,w,l);layoutEditor();return 0;
        }
        if(m==WM_SETCURSOR&&LOWORD(l)==HTCLIENT){
            POINT p;GetCursorPos(&p);ScreenToClient(h,&p);
            if(onDivider(logical(p.x),logical(p.y)-header)){SetCursor(LoadCursor(nullptr,IDC_SIZENS));return TRUE;}
        }
        if((m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK)&&onDivider(GET_X_LPARAM(l),GET_Y_LPARAM(l))){
            hideTip();hover=-1;
            if(m==WM_LBUTTONDBLCLK){splitAt=initialSplit;layoutEditor();}
            else{grabOffset=GET_Y_LPARAM(l)-divider();dragging=true;SetCapture(h);}
            repaint();return 0;
        }
        if(m==WM_TIMER&&w==splitFrame){
            if(dragging&&nextDivider>=0)moveDivider(nextDivider);
            nextDivider=-1;return 0;
        }
        if(dragging){
            if(m==WM_MOUSEMOVE){nextDivider=max(0,int(GET_Y_LPARAM(l))-grabOffset);return 0;}
            if(m==WM_LBUTTONUP||m==WM_CAPTURECHANGED||m==WM_CANCELMODE){
                if(m==WM_LBUTTONUP)moveDivider(GET_Y_LPARAM(l)-grabOffset);
                dragging=false;nextDivider=-1;if(GetCapture()==h)ReleaseCapture();repaint();return 0;
            }
        }
        if(m==WM_CTLCOLOREDIT){
            auto dc=(HDC)w;auto color=Color(0xff000000u|look.surfaceRGB(light)).ToCOLORREF();
            SetBkColor(dc,color);SetDCBrushColor(dc,color);
            SetTextColor(dc,light?RGB(26,32,44):RGB(237,240,245));
            return (LRESULT)GetStockObject(DC_BRUSH);
        }
        if(m==WM_SETFOCUS&&edit){SetFocus(edit);return 0;}
        if(m==WM_COMMAND&&edit&&(HWND)l==edit){
            if(!setting&&HIWORD(w)==EN_CHANGE)changed();
            if(HIWORD(w)==EN_VSCROLL)refreshInputBar();
            return 0;
        }
        if(m==WM_TIMER&&w==debounce){begin();return 0;}
        track(m,l,w);
        if(m==Protocol::TranslationDone){
            if(job.joinable())job.join();
            if(pending)begin();
            else if(!stop){output=std::move(readyText);error=std::move(readyError);busy=false;repaint();}
            return 0;
        }
        if(m==WM_ACTIVATE&&LOWORD(w)!=WA_INACTIVE&&missing&&fs::exists(home/pair/L"tokenizer.json")&&fs::exists(home/pair/L"encoder_model_quantized.onnx")&&fs::exists(home/pair/L"decoder_model_merged_quantized.onnx")){begin();return 0;}
        if(m==WM_MOUSEWHEEL){
            POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);
            int row=logical(pt.y)-header;
            if(edit&&row>=53&&row<divider()-8){
                wheelCarry+=3*GET_WHEEL_DELTA_WPARAM(w);
                int lines=wheelCarry/WHEEL_DELTA;wheelCarry%=WHEEL_DELTA;
                if(lines){
                    SendMessageW(edit,EM_LINESCROLL,0,-lines);
                    refreshInputBar();
                }
                return 0;
            }
            for(auto pane:{&sourcePane,&resultPane}){
                if(edit&&pane==&sourcePane)continue;
                if(row>=pane->bounds.Y&&row<pane->bounds.GetBottom()&&pane->wheel(GET_WHEEL_DELTA_WPARAM(w))){
                    RECT area{0,px(header+pane->bounds.Y),px(W),px(header+pane->bounds.GetBottom())};
                    dirty=true;InvalidateRect(h,&area,FALSE);
                }
            }
            return 0;
        }
        if(m==WM_KEYDOWN&&w=='C'&&GetKeyState(VK_CONTROL)<0){click(1);return 0;}
        return View::message(m,w,l);
    }
    void start(Vision::Readout source,HWND previous,Pic shot={},int left=0,int top=0){
        require(!shot||!source.body.empty(),L"No text recognized.");
        original=std::move(source);target=previous;image=shot;x=left;y=top;
        preferred=pair=defaultPair(false);
        create(L"Kitski Translate",442,356,false,0,0,true,L"Window.Translate",414,298);
        editor();
        if(image){
            RECT r;GetWindowRect(h,&r);MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromPoint({x,y},MONITOR_DEFAULTTONEAREST),&mi);
            int width=r.right-r.left,height=r.bottom-r.top;
            int px=x+int(image->GetWidth())+10;if(px+width>mi.rcWork.right)px=x-width-10;
            SetWindowPos(h,nullptr,clamp(px,int(mi.rcWork.left),max(int(mi.rcWork.left),int(mi.rcWork.right-width))),clamp(y,int(mi.rcWork.top),max(int(mi.rcWork.top),int(mi.rcWork.bottom-height))),0,0,SWP_NOSIZE|SWP_NOZORDER);
        }
        begin();show();SetFocus(edit);loop();if(paste)pasteResult(target);
    }
};
static void translateCapture(Pic image,int left,int top){Translation().start(Vision::read(image),nullptr,image,left,top);}

