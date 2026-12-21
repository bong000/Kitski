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
        if(op==L"Resize")job.arg=Prompt().ask(L"New width in pixels",L"1280");
        if(op==L"Compress")job.arg=compressionTarget(files.front());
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

struct Shelf;
static void park(Items paths);
static HWND previewWindow;
struct Look:ToolView{
    bool recorded=false;
    virtual void recordAction(int){}
    Path file;Pic pic;Str body,kind,description;int page=0,count=1,scroll=0;bool playing=false;
    unique_ptr<PDF::Doc> pdf;ComPtr<IMFPMediaPlayer> player;HWND media=nullptr;
    ~Look(){if(media)RemoveWindowSubclass(media,videoProc,1);if(player)player->Shutdown();if(previewWindow==h)previewWindow=nullptr;}
    double zoom=1,zoomTarget=1,zoomFrom=1;
    Clock::time_point zoomStart;
    bool zooming=false;
    int dx=0,dy=0;
    int maxTextScroll=0,layoutWidth=0;
    ComPtr<IDWriteTextLayout> bodyLayout;
    void applyZoom(double value){
        double factor=value/zoom;
        dx=int(round(dx*factor));dy=int(round(dy*factor));
        zoom=value;repaint();
    }
    void setZoom(double value){
        value=clamp(value,1.,6.);
        if(value==zoomTarget)return;
        zoomTarget=value;zoomFrom=zoom;zoomStart=Clock::now();
        zooming=motion&&!View::moving&&zoomTarget!=zoom;
        if(!zooming)applyZoom(value);
    }
    void repaintHover(int)override{
        if(!floating()){repaint();return;}
        RECT strip{0,px(H+header-54),px(W),px(H+header)};
        dirty=true;InvalidateRect(h,&strip,FALSE);
    }
    Point grab;
    bool panning=false;
    // Keep one display-sized copy for large photos. Bound it independently
    // of source resolution and zoom; exports always use the original.
    weak_ptr<Bitmap> displaySource;
    Pic displayCopy;
    float controls=1,fadeFrom=1,fadeTo=1;
    Clock::time_point fadeStart;
    bool floating()const{return !player&&(pic||!body.empty());}
    bool posterVisible()const{return media&&player&&kind==L"Video"&&pic&&!IsWindowVisible(media);}
    static LRESULT CALLBACK videoProc(HWND child,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR data){
        auto self=reinterpret_cast<Look*>(data);
        if(msg==WM_LBUTTONUP){PostMessageW(self->h,WM_COMMAND,0x5a01,0);return 0;}
        if(msg==WM_SETCURSOR){SetCursor(LoadCursor(nullptr,IDC_HAND));return TRUE;}
        if(msg==WM_PAINT&&self->player){
            PAINTSTRUCT ps;BeginPaint(child,&ps);self->player->UpdateVideo();EndPaint(child,&ps);return 0;
        }
        return DefSubclassProc(child,msg,w,l);
    }
    void togglePlayback(){
        if(!player)return;
        if(playing){
            if(FAILED(player->Pause()))return;
        }else{
            if(FAILED(player->Play()))return;
            if(kind==L"Video")ShowWindow(media,SW_SHOWNOACTIVATE);
            SetTimer(h,33,350,nullptr);
        }
        playing=!playing;if(!playing)KillTimer(h,33);
        repaint();
    }
    void close()override{
        KillTimer(h,31);
        ToolView::close();
    }
    UINT animationMessage()const override{return floating()&&(controls!=fadeTo||zooming)?32:0;}
    void fade(float target){
        if(fadeTo==target)return;
        fadeFrom=controls;fadeTo=target;fadeStart=Clock::now();
        if(!motion){controls=target;repaint();}
    }
    Clock::time_point lastReveal{};
    void showControls(){
        auto now=Clock::now();
        if(fadeTo==1&&now-lastReveal<chrono::milliseconds(70))return;
        lastReveal=now;fade(1);SetTimer(h,31,1550,nullptr);
    }
    Str toolName(int id)override{
        switch(id){
            case 120:return L"Copy recording";case 121:return L"Trim";case 122:return L"Compress";
            case 123:return L"Export GIF";case 124:return L"Transcribe to Notes";case 125:return L"Save MP4 as";
            case 9:return L"Pin reference";case 10:return L"Copy text";case 11:return L"Scan QR";
            case 1:return L"Add to shelf";case 2:return L"Previous page (Left)";case 3:return L"Next page (Right)";
            case 4:return Str(playing?L"Pause":L"Play")+(recorded&&player?L" (Space)":L"");case 5:return L"Show in Explorer";
            case 6:return L"Zoom out";case 7:return L"Zoom in";case 8:return L"Fit";
        }
        return {};
    }
    void draw(Graphics& g)override{
        if(H<=48)return;
        Rect area(0,0,W,floating()?H:H-48);
        SolidBrush surface(light?bg:Color(255,18,19,22));g.FillRectangle(&surface,area);
        auto state=g.Save();g.SetClip(area);
        if(pic&&pic->GetWidth()&&pic->GetHeight()){
            double scale=zoom*min(double(W)/pic->GetWidth(),double(area.Height)/pic->GetHeight());
            int w=int(round(scale*pic->GetWidth())),height=int(round(scale*pic->GetHeight()));
            int mx=max(0,(w-W+1)/2),my=max(0,(height-area.Height+1)/2);
            dx=clamp(dx,-mx,mx);dy=clamp(dy,-my,my);
            if(displaySource.lock()!=pic)displayCopy.reset();
            int pw=max(1,px(w)),ph=max(1,px(height));
            bool interactive=panning||View::moving||zooming;
            bool downsample=pw<int(pic->GetWidth())&&uint64_t(pic->GetWidth())*pic->GetHeight()>1000000;
            if(!interactive&&(!downsample||int64_t(pw)*ph>2100000))displayCopy.reset();
            else if(downsample&&int64_t(pw)*ph<=2100000&&(!displayCopy||
                    (!interactive&&(int(displayCopy->GetWidth())!=pw||int(displayCopy->GetHeight())!=ph)))){
                displayCopy=resizePic(pic,pw,ph);displaySource=pic;
            }
            auto& image=displayCopy?displayCopy:pic;
            g.SetInterpolationMode(interactive||displayCopy?InterpolationModeBilinear:InterpolationModeHighQualityBicubic);
            Rect dest((W-w)/2+dx,(area.Height-height)/2+dy,w,height);
            if(!interactive||!fastPreview(g,*image,dest,area,light?bg:Color(255,18,19,22))){
                ImageAttributes edges;edges.SetWrapMode(WrapModeTileFlipXY);
                g.DrawImage(image.get(),dest,0,0,image->GetWidth(),image->GetHeight(),UnitPixel,
                            !interactive&&!displayCopy?&edges:nullptr);
            }
        }else{
            Rect box(20,16,W-40,50000);
            if(typography&&layoutWidth!=box.Width){
                layoutWidth=box.Width;
                bodyLayout=typography->layout(body,15,box.Width,box.Height,false,false,true,Typography::rightToLeft(body));
            }
            auto& line=bodyLayout;
            DWRITE_TEXT_METRICS metrics{};
            if(typography&&line&&SUCCEEDED(line->GetMetrics(&metrics))){
                maxTextScroll=max(0,int(ceil(metrics.height))+32+52-area.Height);
                scroll=clamp(scroll,0,maxTextScroll);
                box.Height=area.Height-16;
                typography->draw(g,line.Get(),box,ink,scroll);
            }else{
                maxTextScroll=50000;box.Y-=scroll;text(g,body,box,15,ink,false,false,true);
            }
        }
        g.Restore(state);
        if(posterVisible()){
            hits.emplace_back(area,4);
            int cx=W/2,cy=area.Height/2;
            SolidBrush shade(Color(175,9,12,18)),glyph(hover==4?tint:ink);
            g.FillEllipse(&shade,cx-27,cy-27,54,54);
            Point triangle[]={{cx-6,cy-10},{cx-6,cy+10},{cx+10,cy}};
            g.FillPolygon(&glyph,triangle,3);
        }
        if(controls<=0)return;
        if(controls>=1){
            if(floating()){
                SolidBrush backdrop(Color(236,19,21,26));g.FillRectangle(&backdrop,0,H-52,W,52);
            }
            PaintPalette stripPalette(!floating()&&light,look);drawControls(g);return;
        }
        Bitmap bar(px(W),px(54),PixelFormat32bppPARGB);
        {
            Graphics layer(&bar);layer.SetSmoothingMode(SmoothingModeAntiAlias);
            layer.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            layer.ScaleTransform(viewDpi/96.f,viewDpi/96.f);
            layer.TranslateTransform(0,float(54-H));
            if(floating()){
                SolidBrush backdrop(Color(236,19,21,26));layer.FillRectangle(&backdrop,0,H-52,W,52);
            }
            PaintPalette stripPalette(!floating()&&light,look);drawControls(layer);
        }
        ColorMatrix alpha{};for(int i=0;i<5;++i)alpha.m[i][i]=1;alpha.m[3][3]=controls;
        ImageAttributes attr;attr.SetColorMatrix(&alpha);
        g.DrawImage(&bar,Rect(0,H-54,W,54),0,0,px(W),px(54),UnitPixel,&attr);
    }
    void drawControls(Graphics& g){
        int y=floating()?H-43:H-41;
        auto icon=[&](int x,int action,int symbol,bool enabled=true){
            toolChip(*this,g,action,symbol,{x,y,32,34},false,3,false,true);
            if(!enabled){hits.pop_back();SolidBrush dim(Color(166,19,21,26));g.FillRectangle(&dim,x,y,32,34);}
        };
        if(recorded){
            if(player)icon(12,4,playing?37:84);
            icon(56,121,43);icon(96,122,117);icon(136,124,116);
            Rect gif(174,y,43,34);hits.emplace_back(gif,123);text(g,L"GIF",gif,13,hover==123?tint:ink,true,true);
            icon(W-132,120,22);icon(W-90,125,21);icon(W-48,5,82);return;
        }
        if(count>1){
            icon(8,2,80,page>0);
            text(g,to_wstring(page+1)+L" of "+to_wstring(count),{40,y,82,34},13,ink,false,true);
            icon(122,3,81,page+1<count);
        }else text(g,description,{14,y,W/2-94,34},13,muted);
        if(player)icon(W/2-16,4,playing?37:84);
        else if(pic){
            icon(W/2-54,6,85,zoom>1);
            icon(W/2-16,8,51);
            icon(W/2+22,7,86,zoom<6);
        }
        if(pic&&pic->GetWidth()&&pic->GetHeight()&&!player){icon(W-122,9,20);icon(W-160,10,90);if(W>=550)icon(W-198,11,91);}
        icon(W-84,1,83);icon(W-46,5,82);
    }
    void click(int id)override{
        if(recorded&&id>=120){recordAction(id);return;}
        if(id==9&&pic){auto ref=pic;close();pinHere(ref);return;}
        if(id==10&&pic){auto body=pdf?pdf->pageText(page):Str{};if(body.find_first_not_of(L" \r\n\t")==Str::npos)Vision::copyOCR(h,pic);else copyText(h,body);return;}
        if(id==11&&pic){copyText(h,Vision::scan(pic));return;}
        if(id==1)park({file});
        if((id==2||id==3)&&pdf){
            int next=clamp(page+(id==3?1:-1),0,count-1);
            if(next!=page){pic=pdf->render(next);page=next;dx=dy=0;repaint();}
        }
        if(id==4)togglePlayback();
        if(id==5)revealFile(file);
        if(id>=6&&id<=8&&pic){
            setZoom(id==8?1.:zoomTarget*(id==7?1.25:.8));
        }
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_GETMINMAXINFO){((MINMAXINFO*)l)->ptMinTrackSize={px(486),px(245)};return 0;}
        if(floating()&&!closing){
            if(m==WM_MOUSEMOVE||m==WM_MOUSEWHEEL||m==WM_KEYDOWN)showControls();
            if(m==WM_MOUSELEAVE){lastReveal={};SetTimer(h,31,900,nullptr);}
            if(m==WM_TIMER&&w==31){
                KillTimer(h,31);POINT pt;GetCursorPos(&pt);ScreenToClient(h,&pt);pt.x=logical(pt.x);pt.y=logical(pt.y);
                if(pt.x<0||pt.x>=W||pt.y<header+H-54||pt.y>=header+H)fade(0);
                else{TRACKMOUSEEVENT e{sizeof e,TME_LEAVE,h,0};TrackMouseEvent(&e);}
                return 0;
            }
            if(m==WM_TIMER&&w==32){
                if(zooming){
                    double t=min(1.,chrono::duration<double>(Clock::now()-zoomStart).count()/.125);
                    zooming=t<1;
                    applyZoom(zooming?zoomTarget+(zoomFrom-zoomTarget)*pow(1-t,3):zoomTarget);
                }
                if(controls==fadeTo)return 0;
                float t=min(1.f,chrono::duration<float>(Clock::now()-fadeStart).count()/.145f);
                controls=fadeFrom+(fadeTo-fadeFrom)*t*t*(3-2*t);
                if(t>=1)controls=fadeTo;
                RECT strip{0,px(H+header-54),px(W),px(H+header)};dirty=true;InvalidateRect(h,&strip,FALSE);return 0;
            }
        }
        if(m==WM_COMMAND&&w==0x5a01){if(!closing)click(4);return 0;}
        if(m==WM_TIMER&&w==33){
            MFP_MEDIAPLAYER_STATE state;
            if(!playing||(player&&SUCCEEDED(player->GetState(&state))&&state==MFP_MEDIAPLAYER_STATE_STOPPED)){
                KillTimer(h,33);playing=false;
                if(kind==L"Video"&&pic)ShowWindow(media,SW_HIDE);
                repaint();
            }
            return 0;
        }
        if(m==WM_SIZE&&media&&w!=SIZE_MINIMIZED){MoveWindow(media,0,px(header),px(LOWORD(l)),px(HIWORD(l)-48),TRUE);if(player)player->UpdateVideo();}
        if(m==WM_KEYDOWN&&w==VK_SPACE){if(recorded&&player){if(!(l&(1LL<<30)))click(4);}else close();return 0;}
        if(pdf&&m==WM_KEYDOWN&&(w==VK_LEFT||w==VK_RIGHT)){click(w==VK_LEFT?2:3);return 0;}
        if(m==WM_MOUSEWHEEL){
            int d=GET_WHEEL_DELTA_WPARAM(w);
            if(pdf&&count>1&&!(w&MK_CONTROL)&&zoomTarget==1&&!zooming){
                int steps=wheelSteps(w);
                if(steps)click(steps>0?2:3);
            }else if(pic&&!player)setZoom(zoomTarget*pow(1.25,d/double(WHEEL_DELTA)));
            else if(!player){
                int next=clamp(scroll-d/2,0,maxTextScroll);
                if(next!=scroll){scroll=next;repaint();}
            }
            return 0;
        }
        Point p(GET_X_LPARAM(l),GET_Y_LPARAM(l));
        if(pic&&!player&&p.Y<H-48&&m==WM_LBUTTONDBLCLK){click(zoomTarget==1?7:8);return 0;}
        if(m==WM_LBUTTONDOWN&&p.Y<H-48&&zoom>1){zooming=false;zoomTarget=zoom;panning=true;grab=p;SetCapture(h);return 0;}
        if(m==WM_CAPTURECHANGED&&panning){panning=false;repaint();}
        if(panning&&m==WM_MOUSEMOVE){
            if(p.X!=grab.X||p.Y!=grab.Y){dx+=p.X-grab.X;dy+=p.Y-grab.Y;grab=p;repaint();}
            return 0;
        }
        if(panning&&m==WM_LBUTTONUP){panning=false;ReleaseCapture();repaint();return 0;}
        track(m,l,w);
        return View::message(m,w,l);
    }
    void start(Path f){
        file=f;kind=matchesType(f);
        create(f.filename().wstring()+L" | Kitski",810,574,false,0,0,true,
               recorded?L"Window.Recording":L"Window.Preview",486,245);previewWindow=h;
        description=kind;
        if(kind!=L"Folders")description+=L"    "+sizeText(fs::file_size(file));
        if(kind==L"Images"){pic=load(file);require(pic&&pic->GetWidth()&&pic->GetHeight(),L"Image unavailable.");description+=L"    "+to_wstring(pic->GetWidth())+L" × "+to_wstring(pic->GetHeight());}
        else if(kind==L"PDF"){pdf=make_unique<PDF::Doc>(file);count=pdf->count();pic=pdf->render(0);}
        else if(kind==L"Code")body=readText(file,65536);
        else if(kind==L"Folders"){int n=0;for(auto& p:fs::directory_iterator(file)){body+=p.path().filename().wstring()+L"\n";if(++n>=300)break;}}
        else if(kind==L"Video"||kind==L"Audio"){
            media=CreateWindowW(L"STATIC",L"",WS_CHILD|SS_BLACKRECT,0,px(header),px(W),px(H-48),h,nullptr,instance,nullptr);
            if(SUCCEEDED(MFPCreateMediaPlayer(f.c_str(),FALSE,0,nullptr,media,&player))){
                if(kind==L"Video"){
                    SetWindowSubclass(media,videoProc,1,(DWORD_PTR)this);
                    if(!pic)ShowWindow(media,SW_SHOW);
                }else pic=sampleImage(file);
            }else{body=L"Playback codec unavailable.";pic=sampleImage(file);}
        }else body=file.wstring();
        if(!pic&&floating())showControls();
        if(pic&&pic->GetWidth()&&pic->GetHeight()&&!player){
            RECT r;GetWindowRect(h,&r);
            MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi);
            auto work=mi.rcWork;
            int maxH=max(220,int(logical(work.bottom-work.top)*.82)-48);
            double ratio=double(pic->GetWidth())/pic->GetHeight();
            int width=clamp(int(round(maxH*ratio)),480,min(980,max(480,int(logical(work.right-work.left)*.84))));
            int height=clamp(int(round(width/ratio)),195,maxH+48);
            showControls();
            int ww=px(width),hh=px(height+header);
            SetWindowPos(h,nullptr,(work.left+work.right-ww)/2,(work.top+work.bottom-hh)/2,ww,hh,SWP_NOZORDER|SWP_NOACTIVATE);
        }
        loop();
    }
};

static HGLOBAL dropData(Items paths){
    Str payload;
    for(auto& f:paths){payload+=f.wstring();payload.push_back(0);}
    auto mem=GlobalAlloc(GHND,sizeof(DROPFILES)+(payload.size()+1)*2);
    require(mem,L"Insufficient memory for selection.");auto drop=(DROPFILES*)GlobalLock(mem);
    drop->pFiles=sizeof(DROPFILES);drop->fWide=TRUE;
    memcpy(drop+1,payload.c_str(),(payload.size()+1)*2);GlobalUnlock(mem);return mem;
}
static void copyFiles(HWND h,Items paths){
    auto mem=dropData(paths);bool ok=false;
    if(OpenClipboard(h)){EmptyClipboard();ok=SetClipboardData(CF_HDROP,mem)!=nullptr;CloseClipboard();}
    if(!ok){GlobalFree(mem);throw Str(L"Could not copy files.");}
}
struct Source:IDropSource{
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out)override{
        if(iid==IID_IUnknown||iid==IID_IDropSource){*out=this;return S_OK;}*out=nullptr;return E_NOINTERFACE;}
    ULONG STDMETHODCALLTYPE AddRef()override{return 2;}
    ULONG STDMETHODCALLTYPE Release()override{return 1;}
    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escape,DWORD state)override{return escape?DRAGDROP_S_CANCEL:state&MK_LBUTTON?S_OK:DRAGDROP_S_DROP;}
    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD)override{return DRAGDROP_S_USEDEFAULTCURSORS;}
};
static void dragPath(Path p){
    ComPtr<IShellItem> item;ComPtr<IDataObject> data;Source src;DWORD eff=0;
    if(SUCCEEDED(SHCreateItemFromParsingName(p.c_str(),nullptr,IID_PPV_ARGS(&item)))&&SUCCEEDED(item->BindToHandler(nullptr,BHID_DataObject,IID_PPV_ARGS(&data))))
        DoDragDrop(data.Get(),&src,DROPEFFECT_COPY,&eff);
}
static void followDesktop(HWND h,HWND foreground){
    ComPtr<IVirtualDesktopManager> manager;
    IID cls{},id{};IIDFromString(L"{AA509086-5CA9-4C25-8F95-589D3C07B48A}",&cls);
    IIDFromString(L"{A5CD92FF-29BE-454C-8D04-D82879FB3F1B}",&id);
    GUID desktop;
    if(foreground&&SUCCEEDED(CoCreateInstance(cls,nullptr,CLSCTX_ALL,id,(void**)manager.GetAddressOf()))&&
       SUCCEEDED(manager->GetWindowDesktopId(foreground,&desktop)))manager->MoveWindowToDesktop(h,desktop);
}
static Shelf *shelf=nullptr;
static Items clipboardFiles(HWND);
static Path importShelfClip(const ClipEntry&,Path);
// Explorer's Copy as path uses quoted absolute names, one per line.
static Items shelfTextFiles(const Str& value){
    Items files;
    for(auto line:split(value,'\n')){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.empty())continue;
        if(line.size()>=2&&line.front()=='"'&&line.back()=='"')line=line.substr(1,line.size()-2);
        if(line.size()<4||line[1]!=':'||line[2]!='\\'||line.find(':',2)!=Str::npos||
           files.size()>=256||GetDriveTypeW(line.substr(0,3).c_str())!=DRIVE_FIXED)return {};
        std::error_code ec;
        if(!fs::is_regular_file(line,ec))return {};
        files.emplace_back(line);
    }
    return files;
}

#include "ShelfLinks.hpp"
struct Shelf:ToolView{
    void repaintHover(int previous)override{repaintRows(previous);}
    int capacity()const{return max(1,(H-68)/70);}
    // Keep just the visible thumbnails. Resolve them on one short-lived COM worker.
    map<Path,Pic> tiles;
    thread tileWorker;
    atomic<bool> stopTiles{false};
    vector<pair<Path,HBITMAP>> results;
    ~Shelf(){stopTiles=true;if(tileWorker.joinable())tileWorker.join();for(auto& t:results)DeleteObject(t.second);}
    void requestTiles(){
        if(!h||tileWorker.joinable())return;
        const auto& paths=rows();
        Items batch;
        for(auto i=tiles.begin();i!=tiles.end();){
            // Retain a few recently visible thumbnails for short scroll reversals.
            auto first=paths.begin()+clamp(top-3,0,int(paths.size())),end=paths.begin()+min(int(paths.size()),top+capacity()+3);
            if(find(first,end,i->first)==end)i=tiles.erase(i);else ++i;
        }
        for(int i=top;i<min(int(paths.size()),top+capacity());++i){
            auto& f=paths[i];
            if(!tiles.count(f)&&PathMatchSpecW(f.c_str(),L"*.png;*.jpg;*.jpeg;*.webp;*.bmp;*.heic;*.tif;*.pdf;*.mp4;*.mov")){
                tiles[f]={};batch.push_back(f);
            }
        }
        if(batch.empty())return;
        tileWorker=thread([this,batch]{
            HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
            if(SUCCEEDED(hr)){
                for(auto& f:batch){
                    if(stopTiles)break;
                    ComPtr<IShellItemImageFactory> factory;HBITMAP bmp=nullptr;
                    if(SUCCEEDED(SHCreateItemFromParsingName(f.c_str(),nullptr,IID_PPV_ARGS(&factory)))&&
                        SUCCEEDED(factory->GetImage({96,96},SIIGBF_THUMBNAILONLY,&bmp)))results.emplace_back(f,bmp);
                }
                CoUninitialize();
            }
            PostMessageW(h,Protocol::TileReady,0,0);
        });
    }
    Str toolName(int id)override{
        if(id==1)return L"Add files";
        if(id>=300000)return L"Quick Look (Space)";
        if(id>=200000)return L"Copy clean link";
        if(id>=100000)return L"Remove from shelf";
        if(id>=100&&id-100<int(rows().size())){
            auto it=links.entries.find(rows()[id-100]);
            if(it!=links.entries.end())return it->second.preview();
            return L"Open (Enter)   Preview (Space)";
        }
        if(id==8)return L"Clear search (Esc)";
        if(id==4)return L"Rename files";
        if(id==5)return temporary?L"Return to saved shelf":L"Temporary shelf";
        if(id==6)return L"Add from clipboard (Ctrl+V)";
        if(id==7)return L"Compare images";
        if(id==2)return selection.empty()?L"Copy all (Ctrl+C)":L"Copy selection (Ctrl+C)";
        if(id==3)return L"Clear shelf";
        return {};
    }
    static constexpr int shelfWidth=444;
    Items other;
    bool temporary=false;set<Path> selection;unique_ptr<Temp> scratch;
    ShelfLinks links;
    Items matches;
    Str query;
    const Items& rows()const{return query.empty()?paths:matches;}
    Path linkFile()const{return save.parent_path()/L"shelf-links.dat";}
    void filter(Str value){
        query=std::move(value);matches.clear();selection.clear();drag=-1;top=0;
        if(!query.empty())for(auto& p:paths){
            auto it=links.entries.find(p);
            auto label=it==links.entries.end()?p.filename().wstring():it->second.title+L" "+it->second.url;
            if(StrStrIW(label.c_str(),query.c_str()))matches.push_back(p);
        }
        if(h)hideTip();
        repaint();
    }
    void addLink(ShelfLink link){
        auto& entries=links.entries;
        auto found=paths.end();size_t count=0;
        for(auto i=paths.begin();i!=paths.end();++i){
            auto it=entries.find(*i);
            if(it==entries.end())continue;
            ++count;
            if(it->second.url==link.url){
                found=i;
                if(link.title.empty())link.title=it->second.title;
            }
        }
        require(found!=paths.end()||count<ShelfLinks::limit,L"The shelf holds up to 256 links.");
        auto key=links.insert(std::move(link));
        Items next=paths;
        if(found!=paths.end())next.erase(next.begin()+(found-paths.begin()));
        next.insert(next.begin(),key);
        try{if(!temporary)links.store(linkFile(),next);}
        catch(...){entries.erase(key);throw;}
        if(found!=paths.end())entries.erase(*found);
        paths.swap(next);filter({});resizeShelf();
    }
    void removeRows(Items remove){
        Items next;bool web=false,files=false;
        set<Path> keys(remove.begin(),remove.end());
        for(auto& p:paths){
            if(!keys.count(p))next.push_back(p);
            else if(links.entries.count(p))web=true;
            else files=true;
        }
        if(web&&!temporary)links.store(linkFile(),next);
        for(auto& p:remove)links.entries.erase(p);
        paths.swap(next);filter(query);
        if(files)persist();else resizeShelf();
    }
    void copyRows(const Items& picked){
        if(picked.empty())return;
        if(none_of(picked.begin(),picked.end(),[&](auto& p){return links.entries.count(p);})){
            copyFiles(h,picked);return;
        }
        Str lines;
        for(auto& p:picked){
            if(!lines.empty())lines+=L"\r\n";
            auto it=links.entries.find(p);
            lines+=it==links.entries.end()?p.wstring():it->second.url;
        }
        copyText(h,lines);
    }
    void openRow(Path p){
        auto it=links.entries.find(p);
        if(it==links.entries.end()){
            auto ext=lower(p.extension().wstring());
            if(ext.empty()||AssocIsDangerous(ext.c_str())||ext==L".lnk"||ext==L".url"||ext==L".appref-ms"){
                revealFile(p);return;
            }
            require((INT_PTR)ShellExecuteW(h,L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32,L"Could not open file.");
            return;
        }
        Str url=it->second.url;
        require(OrbitLinks::valid(url)&&(INT_PTR)ShellExecuteW(h,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32,L"Could not open link.");
    }
    Items chosen(){
        const auto& paths=rows();
        if(selection.empty())return paths;
        Items data;for(auto& f:paths)if(selection.count(f))data.push_back(f);return data;
    }
    int preferredHeight()const{return paths.empty()?174:68+min(6,int(paths.size()))*70;}
    void resizeShelf(){
        if(!h||placement.fixedHeight||IsZoomed(h)||H==preferredHeight())return;
        RECT r;GetWindowRect(h,&r);
        MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi);
        int height=px(preferredHeight()+header);
        SetWindowPos(h,nullptr,r.left,max(int(mi.rcWork.top),min(int(r.top),int(mi.rcWork.bottom)-height)),r.right-r.left,height,SWP_NOZORDER|SWP_NOACTIVATE);
    }
    Items paths;Path save;int top=0,drag=-1;Point down;
    void persist(){Str s;for(auto& p:paths)if(!links.entries.count(p))s+=p.wstring()+L"\n";if(!temporary)writeText(save,s);resizeShelf();repaint();}
    void add(Items items){
        for(auto& f:items)if(find(paths.begin(),paths.end(),f)==paths.end())paths.push_back(f);
        if(!items.empty()){filter({});persist();}
        SetForegroundWindow(h);repaint();
    }
    void draw(Graphics& g)override{
        if(paths.empty()){
            tiles.clear();
            int x=W/2,offset=(H-174)/2;
            Rect area(x-70,23+offset,140,112);hits.emplace_back(area,1);
            auto state=g.Save();g.TranslateTransform(float(x),65.f+offset);
            Pen stroke(hover==1?tint:muted,2.1f);stroke.SetLineJoin(LineJoinRound);
            stroke.SetStartCap(LineCapRound);stroke.SetEndCap(LineCapRound);
            Point rim[]={{-26,1},{-20,-15},{-11,-15}};
            Point rest[]={{11,-15},{20,-15},{26,1},{26,18},{-26,18},{-26,1},{-10,1},{-6,8},{6,8},{10,1},{26,1}};
            softGlyph(g,stroke,rim,false,6);softGlyph(g,stroke,rest,false,6);
            stroke.SetColor(tint);g.DrawLine(&stroke,-7,-13,7,-13);g.DrawLine(&stroke,0,-20,0,-6);
            g.Restore(state);
            text(g,L"Add files",{x-66,92+offset,132,32},15,hover==1?tint:ink,true,true);
            toolChip(*this,g,5,121,{12,H-46,32,34},temporary,3);
            toolChip(*this,g,6,83,{W-50,H-46,32,34},false,3);
            return;
        }
        const auto& paths=rows();
        if(paths.empty())text(g,L"No matches",{16,10,W-32,50},14,muted,false,true);
        top=clamp(top,0,max(0,int(paths.size())-capacity()));
        requestTiles();
        bool priorHighlight=false;
        for(int i=top;i<min(int(paths.size()),top+capacity());i++){
            int y=8+(i-top)*70;
            auto& f=paths[i];Rect r(0,y,W,70);
            bool over=hover==100+i||hover==100000+i||hover==200000+i||hover==300000+i;
            bool selected=selection.count(f)!=0;
            if((over&&look.highlight)||selected){
                SolidBrush fill(selected?Color(38,tint.GetR(),tint.GetG(),tint.GetB()):Color(17,ink.GetR(),ink.GetG(),ink.GetB()));
                g.FillRectangle(&fill,r);
                if(selected){Pen mark(tint,2);g.DrawLine(&mark,1,y+13,1,y+57);}
            }else if(i>top&&!priorHighlight){
                Pen line(Color(28,ink.GetR(),ink.GetG(),ink.GetB()));g.DrawLine(&line,83,y,W-18,y);
            }
            priorHighlight=(over&&look.highlight)||selected;
            hits.emplace_back(r,100+i);
            auto link=links.entries.find(f);
            if(link!=links.entries.end()){
                const auto& page=link->second;
                auto domain=page.domain();
                auto initial=domain.substr(domain.rfind(L"www.",0)==0&&domain.size()>4?4:0,1);
                CharUpperBuffW(initial.data(),1);
                SolidBrush badge(Color(28,tint.GetR(),tint.GetG(),tint.GetB()));
                g.FillEllipse(&badge,22,y+13,42,42);
                text(g,initial,{22,y+12,42,42},19,tint,true,true);
                int width=W-(over?179:109);
                text(g,page.label(),{83,y+10,width,24},15,over?tint:ink,true);
                text(g,domain,{83,y+35,width,21},12,muted);
                if(over){
                    toolChip(*this,g,200000+i,22,{W-86,y+17,32,34},false,3);
                    toolChip(*this,g,100000+i,44,{W-50,y+17,32,34},false,3);
                }
                continue;
            }
            auto tile=tiles.find(f);
            if(tile!=tiles.end()&&tile->second){
                if(g.IsVisible(r))fit(g,tile->second,{14,y+7,58,54});
            }else if(g.IsVisible(r)){
                auto state=g.Save();g.TranslateTransform(43.f,y+34.f);
                Pen outline(tint,1.7f);outline.SetLineJoin(LineJoinRound);outline.SetStartCap(LineCapRound);outline.SetEndCap(LineCapRound);
                if(PathMatchSpecW(f.c_str(),L"*.png;*.jpg;*.jpeg;*.webp;*.heic;*.avif;*.bmp;*.tif;*.tiff")){
                    glyphBox(g,outline,-13,-11,26,22);
                    g.DrawEllipse(&outline,-8,-6,4,4);
                    Point peaks[]={{-12,8},{-5,2},{-1,5},{6,-2},{13,5}};
                    softGlyph(g,outline,peaks);
                }else{
                    Point sheet[]={{-10,-13},{3,-13},{10,-6},{10,13},{-10,13}};
                    softGlyph(g,outline,sheet,true,3.6f);
                    softGlyph(g,outline,{{3,-12},{3,-6},{9,-6}});
                    g.DrawLine(&outline,-5,1,5,1);g.DrawLine(&outline,-5,6,2,6);
                }
                g.Restore(state);
            }
            int nameWidth=W-(over?179:142);
            if(over)toolChip(*this,g,300000+i,113,{W-86,y+17,32,34},false,3,false,true);
            text(g,f.filename().wstring(),{83,y+10,nameWidth,24},15,over?tint:ink,true);
            text(g,f.parent_path().filename().empty()?f.parent_path().wstring():f.parent_path().filename().wstring(),{83,y+35,nameWidth,21},12,muted);
            if(over)toolChip(*this,g,100000+i,44,{W-50,y+17,32,34},false,3);
        }
        if(int(paths.size())>capacity()){
            int track=H-72,length=max(12,int(track*capacity()/paths.size()));
            roundBox(g,{W-6,8+int((track-length)*top/(paths.size()-capacity())),3,length},1,muted);
        }
        Pen line(Color(37,ink.GetR(),ink.GetG(),ink.GetB()));g.DrawLine(&line,0,H-58,W,H-58);
        toolChip(*this,g,1,86,{12,H-46,32,34},false,3);
        if(!query.empty()){
            text(g,query,{56,H-46,W-198,34},14,tint);
            toolChip(*this,g,8,44,{W-142,H-46,32,34},false,3);
            if(!paths.empty())toolChip(*this,g,2,22,{W-102,H-46,32,34},false,3);
            return;
        }
        int x=W-142;
        auto feature=[&](int action,int symbol){toolChip(*this,g,action,symbol,{x,H-46,32,34},false,3);x-=40;};
        toolChip(*this,g,5,121,{52,H-46,32,34},temporary,3);
        feature(6,83);
        auto hasLink=[&](const auto& keys){
            return any_of(keys.begin(),keys.end(),[&](auto& key){return links.entries.count(key);});
        };
        bool web=!links.entries.empty()&&(selection.empty()?hasLink(paths):hasLink(selection));
        if(!web)feature(4,Type);
        if(!web&&(selection.empty()?paths.size():selection.size())==2){
            auto picked=chosen();
            if(all_of(picked.begin(),picked.end(),[](auto& p){
                return PathMatchSpecW(p.filename().c_str(),L"*.png;*.jpg;*.jpeg;*.webp;*.heic;*.avif;*.bmp;*.tiff");
            }))feature(7,96);
        }
        toolChip(*this,g,2,22,{W-102,H-46,32,34},false,3);
        g.DrawLine(&line,W-59,H-39,W-59,H-19);
        toolChip(*this,g,3,33,{W-48,H-46,32,34},false,3);
    }
    void click(int id)override{
        if(id==1)add(pick());
        if(id==2)copyRows(chosen());
        if(id==8)filter({});
        if(id>=300000&&id-300000<int(rows().size())){
            auto file=rows()[id-300000];
            if(!links.entries.count(file))Look().start(file);
            return;
        }
        if(id>=200000&&id-200000<int(rows().size())){
            auto it=links.entries.find(rows()[id-200000]);
            if(it!=links.entries.end())copyText(h,OrbitLinks::cleanURL(it->second.url));
            return;
        }
        if(id==4){
            auto old=chosen();for(auto& key:old)if(links.entries.count(key))return;
            auto renamed=Batch().start(old);if(renamed.size()!=old.size())return;
            for(auto& p:paths)for(size_t i=0;i<old.size();i++)if(p==old[i]){p=renamed[i];break;}
            selection.clear();persist();
        }
        if(id==5)switchShelf();
        if(id==6){
            if(IsClipboardFormatAvailable(CF_HDROP)){
                auto files=clipboardFiles(h);
                require(!files.empty(),L"Could not read the copied files.");
                add(std::move(files));return;
            }
            ClipEntry clip;
            require(clip.read(h),L"Copy files, a screenshot or text first.");
            if(!clip.thumb){
                if(OrbitLinks::valid(clip.value)){addLink({clip.value,{}});return;}
                auto files=shelfTextFiles(clip.value);
                if(!files.empty()){add(std::move(files));return;}
            }
            if(!scratch)scratch=make_unique<Temp>();
            auto imported=importShelfClip(clip,scratch->root);
            if(!temporary)switchShelf();
            add({imported});
        }
        if(id==7)Compare().start(chosen());
        if(id>=100&&id<100000&&id-100<int(rows().size())){
            auto p=rows()[id-100];
            if(GetKeyState(VK_CONTROL)<0){if(!selection.erase(p))selection.insert(p);}
            else{selection.clear();selection.insert(p);}
            repaint();
        }
        if(id==3)removeRows(paths);
        if(id>=100000&&id<200000&&id-100000<int(rows().size()))removeRows({rows()[id-100000]});
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        track(m,l,w);
        if(m==Protocol::TileReady&&tileWorker.joinable()){
            tileWorker.join();
            for(auto& t:results){
                auto b=Bitmap::FromHBITMAP(t.second,nullptr);DeleteObject(t.second);
                tiles[t.first]=Pic(b);
            }
            results.clear();repaint();return 0;
        }
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);int id=hit(x,y);
        if(m==WM_KEYDOWN){
            if(GetKeyState(VK_CONTROL)<0){
                if(w=='V'){click(6);return 0;}
                if(w=='C'){click(2);return 0;}
                if(w=='A'){selection.insert(rows().begin(),rows().end());repaint();return 0;}
            }
            if(w==VK_ESCAPE&&!query.empty()){filter({});return 0;}
            if(w==VK_DELETE&&!selection.empty()){removeRows(chosen());return 0;}
            if(w==VK_RETURN&&chosen().size()==1){openRow(chosen().front());return 0;}
        }
        if(m==WM_CHAR&&!paths.empty()){
            if(w==L' '&&(query.empty()||selection.size()==1)){
                auto files=chosen();
                if(files.size()==1&&!links.entries.count(files.front()))Look().start(files.front());
                return 0;
            }
            if(w==8&&!query.empty())filter(query.substr(0,query.size()-1));
            else if(w>=32&&w!=127&&query.size()<100)filter(query+wchar_t(w));
            return 0;
        }
        const auto& paths=rows();
        if(m==WM_MOUSEWHEEL){
            int next=clamp(top-wheelSteps(w),0,max(0,int(paths.size())-capacity()));
            if(next!=top){top=next;hover=-1;hideTip();repaint();}
            return 0;
        }
        if(m==WM_RBUTTONUP&&id>=100&&id<100000&&id-100<int(paths.size())){
            Path file=paths[id-100];bool link=links.entries.count(file);
            hideTip();POINT pt;GetCursorPos(&pt);
            auto menu=CreatePopupMenu();
            AppendMenuW(menu,MF_STRING,1,link?L"Open link":L"Open");
            if(!link){
                AppendMenuW(menu,MF_STRING,2,L"Quick Look\tSpace");
                AppendMenuW(menu,MF_STRING,3,L"Show in Explorer");
            }
            AppendMenuW(menu,MF_STRING,4,L"Copy");
            AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
            AppendMenuW(menu,MF_STRING,5,L"Remove from shelf");
            int choice=OrynMenu::show(menu,h,pt);DestroyMenu(menu);
            if(choice==1)openRow(file);
            if(choice==2)Look().start(file);
            if(choice==3)revealFile(file);
            if(choice==4)copyRows({file});
            if(choice==5)removeRows({file});
            return 0;
        }
        if(m==WM_LBUTTONDOWN&&id>=100&&id<100000){drag=id-100;down={x,y};}
        if(m==WM_LBUTTONUP)drag=-1;
        if(m==WM_MOUSEMOVE&&drag>=0&&drag<int(paths.size())&&(w&MK_LBUTTON)&&hypot(x-down.X,y-down.Y)>5){auto f=paths[drag];drag=-1;if(links.entries.count(f))dragLink(links.entries.at(f).url);else dragPath(f);return 0;}
        if(m==WM_LBUTTONDBLCLK&&id>=100&&id-100<int(paths.size())){openRow(paths[id-100]);return 0;}
        if(m==WM_DROPFILES){
            Items files;auto d=(HDROP)w;int n=DragQueryFileW(d,-1,nullptr,0);
            for(int i=0;i<n;i++){Str f(DragQueryFileW(d,i,nullptr,0)+1,0);DragQueryFileW(d,i,f.data(),UINT(f.size()));f.pop_back();files.emplace_back(f);}
            DragFinish(d);add(files);return 0;
        }
        return View::message(m,w,l);
    }
    void switchShelf(){
        temporary=!temporary;paths.swap(other);filter({});
        resizeShelf();repaint();
    }
    void start(Items items,ShelfLink link={}){
        wchar_t local[MAX_PATH];SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,local);save=Path(local)/L"Oryn"/L"shelf.txt";
        fs::create_directories(save.parent_path());
        paths=links.load(linkFile());
        if(fs::exists(save))for(auto s:split(readText(save),'\n')){if(!s.empty()&&s.back()=='\r')s.pop_back();if(!s.empty()&&s[0]!=L':')paths.emplace_back(s);}
        if(!link.url.empty())addLink(link);
        placement.autoHeight=true;
        create(L"Kitski Shelf",shelfWidth,preferredHeight(),false,0,0,true,L"Window.Shelf",380,168);
        ShelfDrop drop(h,[this](Str url){addLink({std::move(url),{}});});
        if(!drop.window)DragAcceptFiles(h,TRUE);
        add(items);shelf=this;loop();shelf=nullptr;
    }
};
static void parkLink(ShelfLink link){
    if(!shelf){Shelf().start({},link);return;}
    followDesktop(shelf->h,GetForegroundWindow());
    if(shelf->temporary)shelf->switchShelf();
    shelf->addLink(link);
    if(IsIconic(shelf->h))ShowWindow(shelf->h,SW_RESTORE);
    SetForegroundWindow(shelf->h);
}
static void park(Items paths){if(shelf){followDesktop(shelf->h,GetForegroundWindow());shelf->add(paths);}else Shelf().start(paths);}

