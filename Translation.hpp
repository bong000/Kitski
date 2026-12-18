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
    DWORD n=0;require(WriteFile(writer.v,body.data(),DWORD(body.size()),&n,nullptr)&&n==body.size(),L"Cannot send text.");
    writer.reset();
    STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof si;PROCESS_INFORMATION pi{};
    si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;si.StartupInfo.hStdInput=childIn.v;si.StartupInfo.hStdOutput=si.StartupInfo.hStdError=childOut.v;
    SIZE_T size=0;InitializeProcThreadAttributeList(nullptr,1,0,&size);vector<BYTE> storage(size);
    si.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)storage.data();
    require(InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size),L"Cannot initialize translator.");
    HANDLE handles[]={childIn.v,childOut.v};
    auto path=home/L"Oryn.Translate.exe";
    Str cmd=L"\""+path.wstring()+L"\" "+pair;
    BOOL ok=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles,sizeof handles,nullptr,nullptr)&&
        CreateProcessW(path.c_str(),cmd.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,nullptr,nullptr,&si.StartupInfo,&pi);
    DeleteProcThreadAttributeList(si.lpAttributeList);
    require(ok,L"Translator unavailable.");process.v=pi.hProcess;CloseHandle(pi.hThread);childIn.reset();childOut.reset();
    string result;auto start=GetTickCount64();
    for(;;){
        if(stop||GetTickCount64()-start>60000){TerminateProcess(process.v,5);throw Str(L"Translation cancelled.");}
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
    if(!RegGetValueW(HKEY_CURRENT_USER,L"Software\\Orbit",L"TranslationDirection",RRF_RT_REG_DWORD,nullptr,&id,&size)&&id<_countof(offlinePairs)&&id!=1&&availablePair(offlinePairs[id]))return offlinePairs[id];
    for(auto code:offlinePairs)if(Str(code)!=L"ar-en"&&availablePair(code))return code;
    return L"en-ar";
}
struct Translation:ToolView{
    Vision::Readout original;Str output,error,pair;HWND target=nullptr;
    atomic<bool> stop{false};thread job;bool busy=false,missing=false,paste=false;
    int x=0,y=0,scroll=0,maxScroll=0;Pic image;
    ~Translation(){stop=true;if(job.joinable())job.join();}
    Str toolName(int id)override{
        if(id==1)return L"Copy translation   Ctrl+C";
        if(id==2)return L"Paste translation";
        if(id==3)return L"Overlay on capture";
        if(id==4)return L"Google Translate in browser";
        if(id==5)return L"Language packs";
        if(id==7||id==8)return L"Choose translation languages";
        return L"Switch direction";
    }
    void begin(){
        missing=!fs::exists(home/pair/L"decoder_model_merged_quantized.onnx")||!fs::exists(home/pair/L"encoder_model_quantized.onnx")||!fs::exists(home/pair/L"tokenizer.json");
        scroll=0;output.clear();error.clear();busy=!missing;repaint();
        if(missing)return;
        job=thread([this]{
            try{output=runTranslation(original.body,pair,stop);}
            catch(const Str& e){error=e;}catch(...){error=L"Translation failed.";}
            PostMessageW(h,WM_APP+69,0,0);
        });
    }
    void draw(Graphics& g)override{
        bool ar=pair==L"ar-en";
        for(int left:{10,159}){
            Rect area(left,5,109,34);hits.emplace_back(area,left==10?7:8);
            if(hover==(left==10?7:8))roundBox(g,area,5,panel);
            text(g,langName(pair.substr(left==10?0:3,2)),{left+8,2,83,40},14,left==10?ink:tint,true);
            Pen pen(muted,1.4f);g.DrawLine(&pen,left+88,20,left+92,24);g.DrawLine(&pen,left+92,24,left+96,20);
        }
        toolChip(*this,g,6,101,{121,6,36,32},false,3);

        int middle=133;
        Pen edge(Color(42,ink.GetR(),ink.GetG(),ink.GetB()));g.DrawLine(&edge,18,middle,W-18,middle);
        auto block=[&](const Str& value,Rect box,int font,Color color,bool rtl){
            if(typography){
                auto line=typography->layout(value,float(font),box.Width,100000,false,false,true,rtl);
                DWRITE_TEXT_METRICS metrics{};
                if(line&&SUCCEEDED(line->GetMetrics(&metrics))){
                    int offset=max(0,int(ceil(metrics.height))-box.Height);
                    maxScroll=max(maxScroll,offset);
                    if(typography->draw(g,line.Get(),box,color,min(scroll,offset)))return;
                }
            }
            Font f(L"Segoe UI",float(font),FontStyleRegular,UnitPixel);RectF bounds;
            g.MeasureString(value.c_str(),int(value.size()),&f,RectF(0,0,float(box.Width),100000),&bounds);
            int offset=max(0,int(ceil(bounds.Height))-box.Height+3);maxScroll=max(maxScroll,offset);
            auto state=g.Save();g.SetClip(box);box.Y-=min(scroll,offset);box.Height+=offset+8;
            translatedText(g,value,box,font,color,rtl);g.Restore(state);
        };
        maxScroll=0;block(original.body,{20,53,W-40,74},16,light?muted:Color(255,211,217,228),ar);
        if(busy)text(g,L"Translating…",{18,144,W-36,45},16,muted);
        else if(missing)btn(g,5,L"Get offline language pack",{18,158,205,36},true);
        else if(!error.empty())text(g,error,{18,150,W-36,85},15,muted,false,false,true);
        else block(output,{20,145,W-40,H-210},20,ink,pair==L"en-ar");
        scroll=clamp(scroll,0,maxScroll);
        if(maxScroll>0)roundBox(g,{W-6,52+int((H-136)*double(scroll)/maxScroll),3,25},1,muted);

        toolChip(*this,g,4,99,{12,H-44,34,34},false,3);
        if(!busy&&!output.empty()){
            if(image)toolChip(*this,g,3,20,{53,H-44,34,34},false,3);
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
        if(id==4){translateOnline(original.body);return;}
        if(id==5){ShellExecuteW(h,L"open",(home/L"Oryn.Packs.exe").c_str(),L"--translation",nullptr,SW_SHOWNORMAL);return;}
        if(busy)return;
        if(id==6||id==7||id==8){
            Str next=pair.substr(3)+L"-"+pair.substr(0,2);
            if(id==7||id==8){
                hideTip();HMENU menu=CreatePopupMenu();POINT pt{id==7?10:159,header+44};ClientToScreen(h,&pt);
                int n=0;for(auto code:offlinePairs){
                    Str k=code,label=langName(k.substr(0,2))+L"  →  "+langName(k.substr(3));
                    if(!availablePair(k))label+=L"\tDownload";
                    AppendMenuW(menu,k==pair?MF_CHECKED:0,++n,label.c_str());
                }
                int choice=OrynMenu::show(menu,h,pt,44);
                DestroyMenu(menu);if(!choice)return;next=offlinePairs[choice-1];
            }
            pair=next;
            for(DWORD i=0;i<_countof(offlinePairs);++i)if(pair==offlinePairs[i])
                RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\Orbit",L"TranslationDirection",REG_DWORD,&i,sizeof(i));
            begin();return;
        }
        if(output.empty())return;
        if(id==1||id==2){copyText(h,output);paste=id==2;close();}
        if(id==3&&image){auto pic=overlay();ShowWindow(h,SW_HIDE);Pin().start(pic,x,y,true);ShowWindow(h,SW_SHOW);}
    }
    void close()override{stop=true;View::close();}
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        track(m,l,w);
        if(m==WM_APP+69){if(job.joinable())job.join();busy=false;repaint();return 0;}
        if(m==WM_ACTIVATE&&LOWORD(w)!=WA_INACTIVE&&missing&&fs::exists(home/pair/L"tokenizer.json")&&fs::exists(home/pair/L"encoder_model_quantized.onnx")&&fs::exists(home/pair/L"decoder_model_merged_quantized.onnx")){begin();return 0;}
        if(m==WM_MOUSEWHEEL){scroll=clamp(scroll-GET_WHEEL_DELTA_WPARAM(w)/3,0,maxScroll);repaint();return 0;}
        if(m==WM_KEYDOWN&&w=='C'&&GetKeyState(VK_CONTROL)<0){click(1);return 0;}
        return View::message(m,w,l);
    }
    void start(Vision::Readout source,HWND previous,Pic shot={},int left=0,int top=0){
        require(!source.body.empty(),L"No text recognized.");
        original=std::move(source);target=previous;image=shot;x=left;y=top;
        pair=defaultPair(arabicText(original.body));
        create(L"Oryn Translate",414,328);
        if(image){
            RECT r;GetWindowRect(h,&r);MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromPoint({x,y},MONITOR_DEFAULTTONEAREST),&mi);
            int width=r.right-r.left,height=r.bottom-r.top;
            int px=x+int(image->GetWidth())+10;if(px+width>mi.rcWork.right)px=x-width-10;
            SetWindowPos(h,nullptr,clamp(px,int(mi.rcWork.left),max(int(mi.rcWork.left),int(mi.rcWork.right-width))),clamp(y,int(mi.rcWork.top),max(int(mi.rcWork.top),int(mi.rcWork.bottom-height))),0,0,SWP_NOSIZE|SWP_NOZORDER);
        }
        begin();loop();if(paste)pasteResult(target);
    }
};
static void translateCapture(Pic image,int left,int top){Translation().start(Vision::read(image),nullptr,image,left,top);}

