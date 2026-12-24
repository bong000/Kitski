#pragma once
#include "Engine.hpp"
#include "Transfer.hpp"
#include <mfplay.h>
#include <mfapi.h>
#include "Clipboard.hpp"
#include "Signature.hpp"
static Pic sampleImage(Path file,int page=0){
    auto kind=matchesType(file);
    if(kind==L"Images")return load(file);
    if(kind==L"PDF")return PDF::Doc(file).render(page,800);
    if(kind==L"Video"||kind==L"Audio"){
        Temp work;auto img=work.root/L"frame.png";
        Args flags=kind==L"Video"?Args{L"-frames:v",L"1",L"-vf",L"scale=620:-2"}:Args{L"-filter_complex",L"showwavespic=s=640x300:colors=0x7ccfff",L"-frames:v",L"1"};
        if(!ff(file,flags,img))return load(img);
    }
    return {};
}
#include "Convenience.hpp"
#include "CropEditor.hpp"
#include "PageEditor.hpp"
#include "ColourKey.hpp"
#include "CutoutEditor.hpp"
struct ConvertPanel:ToolView{
    map<int,Path> automatic;
    bool guessing=false,sampling=false,keying=false;
    Color key;
    Pic refined;
    unique_ptr<CutoutEditor> brush;
    void cutoutBar(Graphics& g){
        auto icon=[&](int id,int glyph,int x,bool active=false){
            toolChip(*this,g,id,glyph,{x,H-47,36,36},active,3,false,true);
        };
        Pen line(Color(48,ink.GetR(),ink.GetG(),ink.GetB()),1);
        auto separator=[&](int x){g.DrawLine(&line,x,H-39,x,H-19);};
        if(brush){
            icon(56,9,12,brush->mode==2);icon(57,170,54,brush->mode==3);
            separator(101);
            icon(58,85,112);
            text(g,to_wstring(brush->radius*2)+L" px",{148,H-47,54,36},13,muted,false,true);
            icon(59,86,202);
            if(!brush->history.empty()){separator(249);icon(60,41,260);}
            icon(61,44,W-96);icon(62,87,W-54,true);
            return;
        }
        icon(8,103,12,original);separator(59);
        icon(54,51,70);icon(55,170,112);icon(52,151,154,sampling);
        if(guessing){
            hits.emplace_back(Rect(196,H-47,36,36),51);
            SolidBrush swatch(key);g.FillEllipse(&swatch,205,H-38,18,18);
            Pen rim(hover==51?tint:muted,1);g.DrawEllipse(&rim,202,H-41,24,24);
        }else if(automatic.count(index))icon(53,41,196);
        icon(1,33,W-152);separator(W-106);
        icon(7,22,W-96);icon(2,21,W-54,true);
    }
    Rect photoRect(){
        double s=min(double(W)/before->GetWidth(),double(H-108)/before->GetHeight());
        int w=int(s*before->GetWidth()),a=int(s*before->GetHeight());
        return {(W-w)/2,50+(H-108-a)/2,w,a};
    }
    void colourPass(){
        sampling=false;keying=true;after.reset();run(false);
    }
    bool gifEditor=false;
    GifOptions options;
    bool gifReady()const{
        return done&&!job.outputs.empty()&&job.error.empty()&&
            options.width==job.gif.width&&options.fps==job.gif.fps;
    }
    bool loadingPoster=false;
    int dragSetting=0;
    Pic pendingPoster;
    static Pic poster(const Path& file){
        Temp temp;auto path=temp.root/L"poster.png";
        if(ff(file,{L"-frames:v",L"1",L"-vf",L"scale=960:540:force_original_aspect_ratio=decrease"},path))return {};
        return wicLoad(path);
    }
    void gifPanel(Graphics& g){
        bool ready=gifReady();
        SolidBrush dark(Color(255,12,13,16));g.FillRectangle(&dark,0,0,W,270);
        auto pic=after?after:before;
        if(pic)fit(g,pic,{0,0,W,270});
        else text(g,job.files[index].filename().wstring(),{20,115,W-40,40},15,Color::White,false,true);
        auto slider=[&](int id,int y,int value,int lo,int hi,Str unit){
            hits.emplace_back(Rect(12,y-17,W-24,34),id);
            bool active=dragSetting==id||hover==id;
            Pen pen(active?tint:ink,1.55f);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
            auto line=[&](int x1,int y1,int x2,int y2){g.DrawLine(&pen,29+x1,y+y1,29+x2,y+y2);};
            if(id==20){
                for(int d:{-1,1}){line(10*d,-7,10*d,7);line(6*d,0,3*d,-3);line(6*d,0,3*d,3);}
                line(-6,0,6,0);
            }else{
                g.DrawArc(&pen,20,y-7,18,18,150,240);line(0,2,5,-3);line(-7,7,7,7);
            }
            int x=58+int(round((W-166)*double(value-lo)/(hi-lo)));
            roundBox(g,{58,y-1,W-166,3},1,Color(58,ink.GetR(),ink.GetG(),ink.GetB()));
            if(x>58)roundBox(g,{58,y-1,x-58,3},1,tint);
            SolidBrush dot(active?tint:ink);int radius=active?6:5;
            g.FillEllipse(&dot,x-radius,y-radius,2*radius,2*radius);
            text(g,to_wstring(value)+unit,{W-97,y-15,89,30},14,active?tint:ink,false,true);
        };
        slider(20,295,options.width,160,1280,L" px");
        slider(30,331,options.fps,5,30,L" fps");
        Pen divider(Color(28,ink.GetR(),ink.GetG(),ink.GetB()));g.DrawLine(&divider,16,354,W-16,354);
        if(ready){
            text(g,sizeText(destSize),{19,360,110,38},15,tint,true);
            if(after)text(g,to_wstring(after->GetWidth())+L" × "+to_wstring(after->GetHeight()),{128,360,126,38},13,muted);
            if(job.outputs.size()>1){
                toolChip(*this,g,3,80,{238,362,30,34},false,3);
                text(g,to_wstring(index+1)+L" of "+to_wstring(job.outputs.size()),{268,362,78,34},13,muted,false,true);
                toolChip(*this,g,4,81,{346,362,30,34},false,3);
            }
        }else if(!job.error.empty())text(g,job.error,{18,355,W-132,48},13,ink,false,false,true);
        else text(g,job.files.size()==1?job.files.front().filename().wstring():to_wstring(job.files.size())+L" videos",{18,360,W-134,38},14,muted);
        toolChip(*this,g,1,44,{W-92,362,34,34},false,3);
        toolChip(*this,g,ready?2:40,ready?21:113,{W-50,362,36,34},true,3);
    }
    void adjustGif(int x){
        float f=clamp(float(x-58)/(W-166),0.f,1.f);
        if(dragSetting==20)options.width=160+16*int(round(70*f));
        if(dragSetting==30)options.fps=5+int(round(25*f));
        repaint();
    }
    void gifClick(int id){
        if(id==40&&!gifReady()){
            job.gif=options;index=0;after.reset();job.outputs.clear();lastProgress=-1;
            run(false);
        }
    }
    int lastProgress=-1;
    float divider=.5f;
    bool sliding=false,original=false;
    bool compare()const{return done&&!saving&&before&&after&&(job.op==L"Compress"||job.pdfMode==L"Compress")&&job.error.empty();}
    Pic leftSample,rightSample;
    void splitAt(int x){divider=clamp(float(x)/W,.01f,.99f);repaint();}
    void comparison(Graphics& g,Rect area){
        int x=int(W*divider);
        for(int i=0;i<2;i++){
            auto state=g.Save();g.SetClip(Rect(i?x:0,area.Y,i?W-x:x,area.Height));
            fit(g,i?rightSample:leftSample,area);g.Restore(state);
        }
        Pen edge(Color::White,1.5f);g.DrawLine(&edge,x,area.Y,x,area.GetBottom());
        int y=area.Y+area.Height/2;
        SolidBrush handle(Color(245,245,248,252));g.FillEllipse(&handle,x-13,y-13,26,26);
        Pen arrow(Color(255,18,19,22),1.6f);
        for(int d:{-1,1}){g.DrawLine(&arrow,x+3*d,y-4,x+7*d,y);g.DrawLine(&arrow,x+3*d,y+4,x+7*d,y);}
    }
    Str toolName(int id)override{
        if(id==51)return L"Remove suggested background colour";
        if(id==52)return L"Pick a background colour";
        if(id==53)return L"Restore automatic cutout";
        if(id==54)return L"Select subjects and refine edges";
        if(id==55)return L"Brush (B)";
        if(id==56)return L"Erase";
        if(id==57)return L"Restore";
        if(id==58)return L"Smaller brush";
        if(id==59)return L"Larger brush";
        if(id==60)return L"Undo stroke (Ctrl+Z)";
        if(id==61)return L"Cancel brush edits (Esc)";
        if(id==62)return L"Apply brush edits (Enter)";
        if(id==40)return L"Preview GIF size (Enter)";
        if(id==20)return L"Maximum width";
        if(id==30)return L"Frames per second";
        if(id==1)return !done?L"Cancel":success||job.outputs.empty()||!job.error.empty()?L"Close":L"Discard (Esc)";
        if(id==2)return job.outputs.size()==1?L"Save copy (Ctrl+S)":L"Save all copies (Ctrl+S)";
        if(id==6)return L"Show in Explorer";
        if(id==10)return L"Previous page";
        if(id==11)return L"Next page";
        if(id==8)return original?L"Show cutout":L"Show original";
        if(id==7)return L"Copy output (Ctrl+C)";
        return id==3?L"Previous output (Left)":L"Next output (Right)";
    }
    bool clipSource=false;Conversion job;thread worker;atomic<bool> done{false};bool saving=false,success=false;int index=0;
    Str textSample;
    Pic before,after;uint64_t sourceSize=0,destSize=0;
    void preview(){
        sampling=guessing=false;
        original=false;leftSample.reset();rightSample.reset();before.reset();after.reset();auto& pair=job.outputs[index];
        sourceSize=fs::file_size(pair.src);destSize=fs::file_size(pair.temp);
        try{
            if(gifEditor){after=wicLoad(pair.temp);repaint();return;}
            if(!job.pdfOriginal.empty()){
                before=sampleImage(job.pdfOriginal,pair.page);
                sourceSize=fs::file_size(job.pdfOriginal);
            }else if(job.op!=L"Crop")before=sampleImage(job.prepared.count(pair.src)?job.prepared[pair.src]:pair.src,pair.page);
            if(job.op==L"BatchOCR"||job.op==L"Text")textSample=readText(pair.temp,2048);
            else after=sampleImage(pair.temp,pair.page);
        }catch(...){}
        if(job.op==L"Cutout"&&before&&after&&!automatic.count(index))
            guessing=ColourKey::suggest(before,after,key);
        if(compare()&&before&&after&&before->GetWidth()&&after->GetWidth()&&before->GetHeight()&&after->GetHeight()){
            auto sample=[&](Pic image){
                float scale=min(float(W)/image->GetWidth(),float(H-108)/image->GetHeight());
                return resizePic(image,max(1,int(image->GetWidth()*scale)),max(1,int(image->GetHeight()*scale)));
            };
            leftSample=sample(before);rightSample=sample(after);
        }
        repaint();
    }
    void run(bool save){
        saving=save;done=false;job.error.clear();job.current=0;codecUsed.clear();cancelled=false;
        if(!save&&job.op==L"Compress"&&History::tray)
            PostMessageW(History::tray,Protocol::CompressionState,(WPARAM)History::receiver,1);
        worker=thread([this]{
            CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
            try{
                if(loadingPoster){try{pendingPoster=poster(job.files.front());}catch(...){}}
                else if(keying){
                    auto path=available(job.work.root/(L"key-"+to_wstring(index)+L".png"));
                    savePic(brush?brush->touchUp(after):refined?refined:ColourKey::apply(before,key),path);
                    auto& out=job.outputs[index];
                    automatic.emplace(index,out.temp);out.temp=path;
                }else if(saving){
                    if(job.op==L"Pages"&&job.outputs.empty())job.process();
                    job.save();
                }else job.process();
            }
            catch(Str& e){job.error=e;}
            catch(exception& e){job.error=wide(e.what());}
            catch(...){job.error=L"Could not complete this conversion.";}
            CoUninitialize();PostMessageW(h,Protocol::ConversionDone,0,0);
        });
        SetTimer(h,1,120,nullptr);repaint();
    }
    void close()override{
        if(worker.joinable()){cancelled=true;repaint();return;}ToolView::close();
    }
    ~ConvertPanel(){if(worker.joinable()){cancelled=true;worker.join();}cancelled=false;}
    void draw(Graphics& g)override{

        if(!done){
            if(loadingPoster){
                SolidBrush dark(Color(255,12,13,16));g.FillRectangle(&dark,0,0,W,270);
                text(g,job.files.front().filename().wstring(),{18,360,W-134,38},14,muted);
                toolChip(*this,g,1,44,{W-92,362,34,34},false,3);return;
            }
            if(job.files.empty())return;
            int i=min(int(job.files.size())-1,lastProgress=job.current.load());
            text(g,cancelled?L"Cancelling…":saving?L"Saving copies…":job.files[i].filename().wstring(),{28,112,W-56,48},16);
            roundBox(g,{28,168,W-56,6},3,panel);
            roundBox(g,{28,168,int((W-56)*(i+.5)/job.files.size()),6},3,tint);
            Str progress=to_wstring(i+1)+L" of "+to_wstring(job.files.size());
            text(g,progress,{28,184,W-60,26},13,muted);
            toolChip(*this,g,1,44,{W-56,H-48,36,34},false,3);return;
        }
        if(gifEditor&&!success&&!saving){gifPanel(g);return;}
        if(success||job.outputs.empty()||!job.error.empty()){
            text(g,job.error.empty()?success?to_wstring(job.outputs.size())+L" saved":job.pdfMode==L"Compress"?L"Already compact. No smaller copy was created.":L"Already within the target size":job.error,{28,90,W-56,154},17,ink,true,false,true);
            if(success){text(g,job.outputs.back().dest.wstring(),{28,200,W-56,55},13,muted);toolChip(*this,g,6,82,{W-104,H-48,36,34},false,3);}
            toolChip(*this,g,1,44,{W-56,H-48,36,34},false,3);return;
        }
        auto& pair=job.outputs[index];
        bool sheetExport=matchesType(pair.src)==L"Office"&&(job.op==L"CSV"||job.op==L"TSV"||job.op==L"JSON");
        bool cutoutNotice=job.op==L"Cutout"&&!brush&&!sampling&&!original;
        int noticeRight=W-(job.outputs.size()>1?180:18);
        text(g,(sheetExport?pair.dest:pair.src).filename().wstring(),{16,5,cutoutNotice?noticeRight-400:W-201,40},16,ink,true);
        if(cutoutNotice)
            text(g,L"Cutout preview: Use the brush to restore missing details.",{noticeRight-376,5,376,40},13,muted,false,true);
        if(brush||sampling||original){
            Str state=brush?(brush->mode==2?L"Erase":L"Restore"):sampling?L"Pick background":L"Original";
            text(g,state,{W-170,5,150,40},14,tint,true,true);
        }else if(job.outputs.size()>1){
            toolChip(*this,g,3,80,{W-165,8,32,34},false,3);
            toolChip(*this,g,4,81,{W-48,8,32,34},false,3);
            text(g,to_wstring(index+1)+L" of "+to_wstring(job.outputs.size()),{W-133,8,85,34},13,muted,false,true);
        }
        int bottom=H-58;
        SolidBrush surface(Color(255,18,19,22));g.FillRectangle(&surface,0,50,W,bottom-50);
        if(job.op==L"Crop"){
            if(after)fit(g,after,{0,50,W,bottom-50});
            else text(g,L"Preview unavailable",{0,50,W,bottom-50},15,Color::White,false,true);
            text(g,sizeText(destSize),{18,bottom+10,180,38},14,muted);
        }else if(compare()||(job.op==L"Cutout"&&before&&after)){
            Rect area(0,50,W,bottom-50);
            if(compare()){
                comparison(g,area);
                int savingPct=int(round(100.*(1.-double(destSize)/max<uint64_t>(1,sourceSize))));
                text(g,sizeText(sourceSize),{18,bottom+10,102,38},14,muted);
                text(g,L"→   "+sizeText(destSize),{122,bottom+10,134,38},14,ink,true);
                if(savingPct>0)text(g,to_wstring(savingPct)+L"% smaller",{267,bottom+10,134,38},14,tint,true);
            }else{
                if(!original&&!sampling){
                    SolidBrush alt(Color(255,37,39,45));
                    for(int y=50;y<bottom;y+=14)
                        for(int x=((y-50)/14%2)*14;x<W;x+=28)g.FillRectangle(&alt,x,y,min(14,W-x),min(14,bottom-y));
                }
                if(brush)brush->drawMask(g);
                else fit(g,original||sampling?before:after,area);
                cutoutBar(g);return;
            }
        }else{
        Pen edge(Color(255,53,55,59));g.DrawLine(&edge,W/2,51,W/2,bottom);
        for(int i=0;i<2;i++){
            int x=i*W/2;
            Rect area(x+9,58,W/2-18,bottom-66);auto pic=i?after:before;
            Str ext=(i?pair.temp:pair.src).extension().wstring();
            if(!ext.empty())ext.erase(0,1);CharUpperBuffW(ext.data(),DWORD(ext.size()));
            if(pic)fit(g,pic,area);else if(i&&!textSample.empty())text(g,textSample,area,14,ink,false,false,true);else text(g,ext,area,24,Color(255,185,190,204),true,true);
            text(g,ext+L"    "+sizeText(i?destSize:sourceSize),{x+15,bottom+10,W/2-166,38},14,i?tint:ink,true);
        }
        }
        if((after&&matchesType(pair.temp)==L"Images")||job.op==L"Text"||job.op==L"BatchOCR")
            toolChip(*this,g,7,22,{W-150,H-47,36,36},false,3);
        toolChip(*this,g,1,33,{W-105,H-47,36,36},false,3);
        toolChip(*this,g,2,21,{W-57,H-47,38,36},true,3);
    }
    void click(int id)override{
        if(id==1){close();return;}
        if(done&&!success&&!saving&&gifEditor){
            if(id>=20){gifClick(id);return;}
            if(!gifReady()||id==7)return;
        }
        if(!done||job.outputs.empty()||!job.error.empty())return;
        if(brush){
            if(brush->painting)return;
            if(id==56||id==57)brush->mode=id-54;
            if(id>=58&&id<=60)brush->click(id==60?7:id-48);
            if(id==61||id==62){
                hideTip();
                if(id==62&&brush->alpha!=brush->base){keying=true;run(false);return;}
                brush.reset();
            }
            repaint();return;
        }
        if(id==8){sampling=false;original=!original;repaint();return;}
        if(job.op==L"Cutout"&&before&&after&&!success){
            if(id==55){
                hideTip();sampling=original=false;
                auto edit=make_unique<CutoutEditor>();
                bool same=before->GetWidth()==after->GetWidth()&&before->GetHeight()==after->GetHeight();
                edit->prepare(same?before:after,after);edit->mode=2;edit->refresh();
                double scale=min(double(W)/after->GetWidth(),double(H-108)/after->GetHeight());
                int a=max(1,int(scale*after->GetWidth())),b=max(1,int(scale*after->GetHeight()));
                edit->box={(W-a)/2,50+(H-108-b)/2,a,b};
                brush=move(edit);repaint();return;
            }
            if(id==54){
                hideTip();
                auto matte=after;
                if(after->GetWidth()!=before->GetWidth()||after->GetHeight()!=before->GetHeight())
                    matte=load(automatic.at(index));
                refined=CutoutEditor().edit(before,matte);
                if(refined)colourPass();
                return;
            }
            if(id==51&&guessing){colourPass();return;}
            if(id==52){sampling=!sampling;original=false;repaint();return;}
            if(id==53&&automatic.count(index)){
                job.outputs[index].temp=automatic.at(index);automatic.erase(index);preview();return;
            }
        }
        if(id==7&&!success){
            auto& pair=job.outputs[index];
            if((job.op==L"Text"||job.op==L"BatchOCR"))copyText(h,readText(pair.temp,fs::file_size(pair.temp)));
            else if(after&&matchesType(pair.temp)==L"Images"){
                if(job.op==L"Cutout"||job.op==L"Sign"){ClipEntry clip;clip.encode(after);copyPic(h,after,&clip.png,job.op==L"Sign");}
                else copyPic(h,after);
            }
        }
        if(id==2&&clipSource&&after){exportPNG(h,after);return;}
        if(id==2&&done&&!success){before.reset();after.reset();leftSample.reset();rightSample.reset();run(true);}
        if(id==3||id==4){int n=int(job.outputs.size());index=(index+n+(id==3?-1:1))%n;preview();}
        if(id==6){revealFile(job.outputs.back().dest);close();}
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        track(m,l,w);
        if(done&&brush){
            auto& e=*brush;
            if(m==WM_CAPTURECHANGED)e.painting=false;
            if(m==WM_LBUTTONUP&&e.painting){e.painting=false;ReleaseCapture();return 0;}
            if(m==WM_MOUSELEAVE){e.cursor={-100,-100};repaint();}
            if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN){
                e.cursor={GET_X_LPARAM(l),GET_Y_LPARAM(l)};
                repaint();
                if(e.box.Contains(e.cursor)){
                    SetCursor(LoadCursor(nullptr,IDC_CROSS));
                    Point at((e.cursor.X-e.box.X)*e.w/e.box.Width,(e.cursor.Y-e.box.Y)*e.hgt/e.box.Height);
                    if(m==WM_LBUTTONDOWN){e.saveState();SetCapture(h);e.painting=true;e.last=at;}
                    if(e.painting){if(e.last.X<0)e.last=at;e.brush(at);}
                }else if(e.painting)e.last={-1,-1};
            }
            if(m==WM_MOUSEWHEEL){click(GET_WHEEL_DELTA_WPARAM(w)>0?59:58);return 0;}
            if(m==WM_KEYDOWN){
                if(w==VK_ESCAPE)click(61);
                if(w==VK_RETURN)click(62);
                if(w=='Z'&&GetKeyState(VK_CONTROL)<0)click(60);
                return 0;
            }
            return View::message(m,w,l);
        }
        if(done&&m==WM_KEYDOWN&&w=='B'&&job.op==L"Cutout"&&GetKeyState(VK_CONTROL)>=0){click(55);return 0;}
        if(sampling&&before&&done&&!saving){
            if(m==WM_KEYDOWN&&w==VK_ESCAPE){sampling=false;repaint();return 0;}
            auto r=photoRect();int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
            if(r.Contains(x,y)){
                if(m==WM_MOUSEMOVE)SetCursor(LoadCursor(nullptr,IDC_CROSS));
                if(m==WM_LBUTTONUP){
                    if(before->GetPixel(int64_t(x-r.X)*before->GetWidth()/r.Width,int64_t(y-r.Y)*before->GetHeight()/r.Height,&key)==Ok)colourPass();
                    return 0;
                }
            }
        }
        if(m==WM_CAPTURECHANGED){sliding=false;dragSetting=0;}
        if(done&&!success&&!saving&&gifEditor){
            int x=GET_X_LPARAM(l),id=hit(x,GET_Y_LPARAM(l));
            if(m==WM_LBUTTONDOWN&&(id==20||id==30)){
                dragSetting=id;SetCapture(h);adjustGif(x);return 0;
            }
            if(m==WM_MOUSEMOVE&&dragSetting){adjustGif(x);return 0;}
            if(m==WM_LBUTTONUP&&dragSetting){adjustGif(x);dragSetting=0;ReleaseCapture();repaint();return 0;}
            if(m==WM_MOUSEWHEEL&&(hover==20||hover==30)){
                int delta=GET_WHEEL_DELTA_WPARAM(w)>0?1:-1;
                if(hover==20)options.width=clamp(options.width+16*delta,160,1280);
                else options.fps=clamp(options.fps+delta,5,30);
                repaint();return 0;
            }
        }
        if(compare()){
            int y=GET_Y_LPARAM(l);
            if(m==WM_LBUTTONDOWN&&y>=50&&y<H-58){sliding=true;SetCapture(h);splitAt(GET_X_LPARAM(l));return 0;}
            if(m==WM_MOUSEMOVE&&(sliding||(y>=50&&y<H-58))){
                SetCursor(LoadCursor(nullptr,IDC_SIZEWE));if(sliding)splitAt(GET_X_LPARAM(l));return 0;
            }
            if(m==WM_LBUTTONUP&&sliding){sliding=false;ReleaseCapture();return 0;}
        }
        if(m==WM_KEYDOWN&&w==VK_RETURN&&done&&!success&&!saving&&gifEditor&&!gifReady()){
            click(40);return 0;
        }
        if(m==WM_KEYDOWN&&done&&!success&&job.error.empty()&&!job.outputs.empty()){
            if(w=='C'&&GetKeyState(VK_CONTROL)<0){click(7);return 0;}
            if(w=='S'&&GetKeyState(VK_CONTROL)<0){click(2);return 0;}
            if(w==VK_LEFT||w==VK_RIGHT){
                click(3+(w==VK_RIGHT));return 0;
            }
        }
        if(m==WM_TIMER){if(w==1&&lastProgress!=job.current.load())repaint();return 0;}
        if(m==Protocol::ConversionDone){
            worker.join();done=true;keying=false;refined.reset();brush.reset();KillTimer(h,1);
            if(!saving&&job.op==L"Compress"&&History::tray)
                PostMessageW(History::tray,Protocol::CompressionState,(WPARAM)History::receiver,0);
            if(cancelled){close();return 0;}
            if(!job.error.empty()&&Components::offer(job.error)){close();return 0;}
            if(loadingPoster){loadingPoster=false;before=move(pendingPoster);repaint();return 0;}
            if(job.error.empty()&&!job.outputs.empty()){
                if(saving)success=true;
                else preview();
            }
            repaint();return 0;
        }
        return View::message(m,w,l);
    }
    void start(Items files,Str op){
        if(op==L"VideoEditor"){
            require(files.size()==1&&matchesType(files.front())==L"Video",L"Choose one video to edit.");
            op=L"Crop";
        }
        if((op==L"Trim"&&!files.empty()&&matchesType(files.front())==L"Video"))op=L"Crop";
        if(op==L"Crop"&&!CropEditor().edit(files,job.framing))return;
        job.files=files;job.op=op;
        if(files.empty()&&op!=L"Sign")return;
        bool sheets=false,slides=false;
        for(auto& file:files)if(matchesType(file)==L"Office"){
            sheets|=Office::family(file)==Office::Calc&&(op==L"CSV"||op==L"TSV"||op==L"JSON");
            slides|=Office::family(file)==Office::Slides&&(op==L"PNG"||op==L"JPG");
        }
        if(sheets||slides){
            auto answer=lower(Prompt().ask(sheets?L"Worksheet number or all":L"Slide number or all",L"all"));
            if(answer!=L"all"){
                require(!answer.empty()&&answer.find_first_not_of(L"0123456789")==Str::npos,L"Enter a number or all.");
                number(answer,1,65535);job.arg=answer;
            }
        }
        gifEditor=op==L"GIF"&&matchesType(files.front())==L"Video";
        if(gifEditor){
            loadingPoster=true;
            create(L"Kitski GIF",480,404);run(false);loop();return;
        }
        if(op==L"Sign"){
            cancelled=false;
            SignPad pad;pad.start(files);if(!pad.ok)return;job.signature=pad.sig;
            job.files=files=pad.targets;
            for(auto& file:files){
                Path source=file;
                if(matchesType(file)==L"Office"){
                    source=job.work.root/(L"document-"+to_wstring(job.prepared.size())+L".pdf");
                    Transfer().run(L"Preparing document",[&]{Office::convert(file,source);});job.prepared[file]=source;
                }
                Placement view;if(!view.place(source,job.signature))return;
                job.stamps[file]=view.spot;
            }
        }
        if((op==L"Pages"||op==L"Merge"||op==L"Split"||op==L"Rotate"||op==L"Text"||op==L"Searchable"||
            op==L"CompressPDF"||op==L"Compress"||op==L"PNG"||op==L"JPG")&&matchesType(files.front())==L"PDF"){
            if(!PageEditor(job).edit(op))return;
            job.op=op=L"Pages";
        }
        if(op==L"Resize"&&job.arg.empty())job.arg=Prompt().ask(L"New width in pixels",L"1280");
        if(op==L"Compress"&&job.arg.empty())job.arg=compressionTarget(files.front());
        if(op==L"Speed")job.arg=Prompt().ask(L"Speed (0.5 to 2)",L"1.5");
        if(op==L"Trim")job.arg=Prompt().ask(L"Start and duration in seconds",L"0,10");
        create(L"Kitski Conversion",688,(op==L"Compress"||op==L"Cutout"||op==L"Crop"||job.pdfMode==L"Compress")?446:342);
        run(op==L"Pages"&&job.pdfMode!=L"Compress");loop();
    }
};
struct FormatChoice:ToolView{
    Str toolName(int id)override{return id>=0&&id<int(list.size())?L"Choose format (Enter)":L"";}
    struct Row{Str name;vector<int> ids;int first=0;};
    vector<Row> rows;
    Args list;Str chosen,caption;Pic sample;
    int base()const{return sample?218:0;}
    void group(Str name,Args formats){
        Row row{name};
        for(auto& key:formats){
            auto it=find(list.begin(),list.end(),key);
            if(it!=list.end())row.ids.push_back(int(it-list.begin()));
        }
        if(!row.ids.empty())rows.push_back(row);
    }
    void draw(Graphics& g)override{
        if(sample)fit(g,sample,{14,4,W-28,210});
        text(g,caption,{22,base(),W-44,40},16,ink,true,true);
        for(int r=0;r<int(rows.size());++r){
            auto& row=rows[r];int y=base()+46+r*48,n=int(row.ids.size());
            Pen line(Color(32,ink.GetR(),ink.GetG(),ink.GetB()));
            g.DrawLine(&line,20,y,W-20,y);
            text(g,row.name,{22,y,83,47},13,muted);
            if(row.first)toolChip(*this,g,100+2*r,80,{99,y+8,28,30},false,3,false,true);
            if(row.first+4<n)toolChip(*this,g,101+2*r,81,{W-40,y+8,28,30},false,3,false,true);
            for(int i=0;i<min(n,4);++i){
                int id=row.ids[i+row.first],width=(W-168)/min(4,max(3,n));
                Rect box(127+i*width,y+2,width,43);hits.emplace_back(box,id);
                text(g,list[id]==L"Text"?L"TXT":list[id],box,14,hover==id?tint:ink,true,true);
                if(hover==id){Pen active(tint,2);g.DrawLine(&active,box.X+width/2-17,y+39,box.X+width/2+17,y+39);}
            }
        }
    }
    void scrollRow(int row,int delta){
        if(row<0||row>=int(rows.size()))return;
        auto& r=rows[row];int next=clamp(r.first+delta,0,max(0,int(r.ids.size())-4));
        if(next!=r.first){r.first=next;hover=-1;repaint();}
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        track(m,l,w);
        if(m==WM_MOUSEWHEEL){
            POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);
            int y=logical(pt.y)-header-base()-46;
            if(y>=0)scrollRow(y/48,GET_WHEEL_DELTA_WPARAM(w)>0?-1:1);
            return 0;
        }
        if(m==WM_KEYDOWN){
            if(w==VK_RETURN&&hover>=0){click(hover);return 0;}
            if(w==VK_RIGHT||w==VK_LEFT||w==VK_TAB){
                int n=int(list.size());hover=hover<0||hover>=n?0:(hover+n+(w==VK_LEFT?-1:1))%n;
                for(auto& row:rows)for(int i=0;i<int(row.ids.size());++i)
                    if(row.ids[i]==hover)row.first=clamp(row.first,max(0,i-3),i);
                repaint();return 0;
            }
        }
        return View::message(m,w,l);
    }
    void click(int id)override{
        if(id>=100){scrollRow((id-100)/2,id%2?1:-1);return;}
        chosen=list.at(id);close();
    }
    void start(Items files){
        if(files.empty())files=pick();
        if(files.empty())return;
        auto type=matchesType(files[0]);list=commonFormats(files);
        require(!list.empty(),L"Choose files with a common output format.");
        if(list.size()==1){ConvertPanel().start(files,list.front());return;}
        group(L"Video",{L"MP4",L"MOV",L"GIF"});
        group(L"Audio",{L"MP3",L"WAV",L"M4A",L"FLAC"});
        group(L"Image",{L"PNG",L"JPG",L"WebP",L"AVIF",L"TIFF",L"BMP"});
        group(L"Document",{L"Searchable",L"PDF",L"DOCX",L"ODT",L"RTF",L"PPTX",L"ODP",L"XLSX",L"ODS"});
        group(L"Text",{L"Text",L"HTML"});
        group(L"Data",{L"CSV",L"TSV",L"JSON"});
        caption=files.size()==1?files[0].filename().wstring():to_wstring(files.size())+L" files";
        if(type==L"Images"||type==L"PDF"||type==L"Video"){
            try{
                Pic image;
                if(type==L"PDF")image=PDF::Doc(files[0]).render(0,414);
                else {
                    // Use the shell thumbnail for the format picker.
                    ComPtr<IShellItemImageFactory> factory;HBITMAP bitmap=nullptr;
                    if(SUCCEEDED(SHCreateItemFromParsingName(files[0].c_str(),nullptr,IID_PPV_ARGS(&factory)))&&
                       SUCCEEDED(factory->GetImage({414,414},SIIGBF_THUMBNAILONLY,&bitmap))){
                        image.reset(Bitmap::FromHBITMAP(bitmap,nullptr));DeleteObject(bitmap);
                    }
                }
                if(image&&image->GetWidth()&&image->GetHeight()){
                    float k=min(414.f/image->GetWidth(),210.f/image->GetHeight());
                    sample=resizePic(image,max(1,int(image->GetWidth()*k)),max(1,int(image->GetHeight()*k)));
                }
            }catch(...){}
        }
        create(L"Kitski Convert",488,base()+58+48*int(rows.size()));loop();sample.reset();
        if(!chosen.empty())ConvertPanel().start(files,chosen);
    }
};

#include "QuickLook.hpp"
#include "Workflows.hpp"
#include "Shelf.hpp"
