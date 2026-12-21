#pragma once

struct ImageEditor:ToolView{
    struct Region{Rect box;bool mosaic;};
    struct State{
        int width=0,height=0,turns=0;
        bool mirror=false,mono=false;
        Rect frame;
        vector<Region> effects;
        int levels[3]={};
        bool cutout=false;
    } state;
    vector<State> undo,redo;
    Pic source,thumbnail,preview,compare;
    struct DisplayCopy{
        weak_ptr<Bitmap> from;
        Pic pixels;
        Pic fitTo(const Pic& image,int w,int h){
            if(int(image->GetWidth())==w&&int(image->GetHeight())==h)return image;
            if(from.lock()!=image||!pixels||int(pixels->GetWidth())!=w||int(pixels->GetHeight())!=h){
                pixels=resizePic(image,w,h);from=image;
            }
            return pixels;
        }
    } editedScreen,beforeScreen;
    Pic adjusted;
    vector<BYTE> mask;
    future<vector<BYTE>> task;
    enum {CropArea=12,Adjust,BlurArea,Mosaic,Cutout,Compare,Apply,Cancel,Brightness,Contrast,Saturation};
    int mode=0,drag=0,levels[3]={};
    Rect area,selection;
    Point anchor;
    float split=.5f;
    Str filename,digits;
    bool sizing=false;

    Str toolName(int id)override{
        switch(id){
            case 1:return L"Resize proportionally";
            case 2:return L"Rotate clockwise (R)";
            case 3:return L"Mirror horizontally (M)";
            case 4:return L"Grayscale (G)";
            case 5:return L"Undo (Ctrl+Z)";
            case 6:return L"Redo (Ctrl+Y)";
            case 7:return L"Pin image";
            case 8:return L"Copy image (Ctrl+C)";
            case 9:return L"Save PNG (Ctrl+S)";
            case 10:return L"Apply width (Enter)";
            case 11:return L"Cancel (Esc)";
            case CropArea:return L"Crop (C)";
            case Adjust:return L"Adjust light and colour";
            case BlurArea:return L"Blur or pixelate a region";
            case Mosaic:return L"Pixelate";
            case Cutout:return state.cutout?L"Restore background":L"Remove background (preview)";
            case Compare:return compare?L"End comparison (Esc)":L"Compare before and after";
            case Apply:return L"Apply (Enter)";
            case Cancel:return L"Cancel (Esc)";
            case Brightness:return L"Brightness";
            case Contrast:return L"Contrast";
            case Saturation:return L"Saturation";
        }
        return {};
    }
    void prepare(Pic image){
        source=image;
        state={int(image->GetWidth()),int(image->GetHeight())};
        state.frame={0,0,state.width,state.height};
        double s=min(1.,1280./max(state.width,state.height));
        thumbnail=s==1?source:resizePic(source,max(1,int(state.width*s)),max(1,int(state.height*s)));
        preview=thumbnail;
    }
    // Store regions in original pixels, independent of preview size and orientation.
    Rect sourceBox(Rect r)const{
        auto point=[&](int x,int y){
            double u=double(x-area.X)/area.Width,v=double(y-area.Y)/area.Height;
            if(state.mirror)u=1-u;
            for(int i=0;i<state.turns;i++){double t=u;u=v;v=1-t;}
            auto& f=state.frame;
            return Point(f.X+int(round(u*f.Width)),f.Y+int(round(v*f.Height)));
        };
        auto a=point(r.X,r.Y),b=point(r.GetRight(),r.GetBottom());
        return {min(a.X,b.X),min(a.Y,b.Y),abs(a.X-b.X),abs(a.Y-b.Y)};
    }
    // Reuse the same fixed-point transform for the live sliders and the PNG.
    static void colour(Pic image,Pic out,const int* values,bool mono){
        int gain=100+values[1],sat=mono?0:100+values[2];
        int offset=255*(100-gain)*50+255*values[0]*100+5000;
        Matte::Pixels input(image,ImageLockModeRead|(image==out?ImageLockModeWrite:0));
        unique_ptr<Matte::Pixels> output;
        if(image!=out)output=make_unique<Matte::Pixels>(out,ImageLockModeWrite);
        int h=input.bits.Height,w=input.bits.Width;
        for(int y=0;y<h;y++){
            auto p=input.row(y),dst=output?output->row(y):p;
            for(int x=0;x<w;x++,p+=4,dst+=4){
                int gray=(29*p[0]+150*p[1]+77*p[2]+128)>>8;
                int base=offset+gray*gain*(100-sat);
                for(int c=0;c<3;c++)dst[c]=BYTE(clamp((base+p[c]*gain*sat)/10000,0,255));
                dst[3]=p[3];
            }
        }
    }
    static void obscure(Pic image,Rect r,bool mosaic,int block){
        if(r.Width<1||r.Height<1)return;
        int w=max(1,r.Width/block),h=max(1,r.Height/block);
        auto small=canvas(w,h);
        {Graphics g(small.get());g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
            g.SetPixelOffsetMode(PixelOffsetModeHalf);
            g.DrawImage(image.get(),Rect(0,0,w,h),r.X,r.Y,r.Width,r.Height,UnitPixel);}
        Graphics g(image.get());g.SetCompositingMode(CompositingModeSourceCopy);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.SetInterpolationMode(mosaic?InterpolationModeNearestNeighbor:InterpolationModeHighQualityBicubic);
        ImageAttributes attr;attr.SetWrapMode(WrapModeTileFlipXY);
        g.DrawImage(small.get(),r,0,0,w,h,UnitPixel,&attr);
    }
    Pic render(bool full,bool before=false){
        int w=state.width,hgt=state.height;
        if(!full){
            double scale=min(1.,1280./max(w,hgt));
            w=max(1,int(w*scale));hgt=max(1,int(hgt*scale));
        }
        if(state.turns%2)swap(w,hgt);
        auto f=state.frame;
        bool entire=f.Width==int(source->GetWidth())&&f.Height==int(source->GetHeight());
        auto image=full||!entire?source:thumbnail;
        Rect src=entire?Rect(0,0,image->GetWidth(),image->GetHeight()):f;
        Pic out;
        if(w==src.Width&&hgt==src.Height)out=crop(image,src);
        else{
            out=canvas(w,hgt);
            Graphics g(out.get());g.SetCompositingMode(CompositingModeSourceCopy);
            g.SetInterpolationMode(full?InterpolationModeHighQualityBicubic:InterpolationModeBilinear);
            g.SetPixelOffsetMode(PixelOffsetModeHalf);
            ImageAttributes attr;attr.SetWrapMode(WrapModeTileFlipXY);
            require(g.DrawImage(image.get(),Rect(0,0,w,hgt),src.X,src.Y,src.Width,src.Height,UnitPixel,&attr)==Ok,L"Could not render image.");
        }
        if(!before&&state.cutout){
            Matte::Pixels px(out,ImageLockModeRead|ImageLockModeWrite);
            for(int y=0;y<hgt;y++){
                float v=(f.Y+(y+.5f)*f.Height/hgt)*1024/source->GetHeight()-.5f;
                auto p=px.row(y);
                for(int x=0;x<w;x++,p+=4){
                    float u=(f.X+(x+.5f)*f.Width/w)*1024/source->GetWidth()-.5f;
                    p[3]=BYTE((p[3]*Matte::sample(mask,1024,1024,u,v)+127)/255);
                    if(!p[3])p[0]=p[1]=p[2]=0;
                }
            }
        }
        if(!before)for(auto effect:state.effects){
            auto r=effect.box;if(!r.Intersect(f))continue;
            int x=MulDiv(r.X-f.X,w,f.Width),y=MulDiv(r.Y-f.Y,hgt,f.Height);
            obscure(out,{x,y,MulDiv(r.GetRight()-f.X,w,f.Width)-x,MulDiv(r.GetBottom()-f.Y,hgt,f.Height)-y},
                    effect.mosaic,max(2,max(w,hgt)/45));
        }
        auto transform=RotateFlipType(state.turns+(state.mirror?4:0));
        if(!before&&(full||mode!=Adjust)&&(state.mono||state.levels[0]||state.levels[1]||state.levels[2]))
            colour(out,out,state.levels,state.mono);
        if(transform!=RotateNoneFlipNone)require(out->RotateFlip(transform)==Ok,L"Could not rotate image.");
        return out;
    }
    void draw(Graphics& g)override{
        auto icon=[&](int id,int glyph,int x,int y,bool active=false){
            toolChip(*this,g,id,glyph,{x,y,36,36},active,3,false,true);
        };
        text(g,filename,{20,0,W-170,48},15,ink,true);
        if(!mode&&!sizing&&!task.valid()){
            icon(Compare,177,W-138,6,bool(compare));
            if(!undo.empty())icon(5,41,W-96,6);
            if(!redo.empty())icon(6,42,W-54,6);
        }
        SolidBrush surface(Color(light?0xffe2e5e9u:0xff101114u));
        g.FillRectangle(&surface,0,48,W,H-106);
        double scale=min(double(W-28)/state.width,double(H-134)/state.height);
        int a=max(1,int(state.width*scale)),b=max(1,int(state.height*scale));
        area={(W-a)/2,62+(H-134-b)/2,a,b};
        if(state.cutout){
            SolidBrush alternate(Color(light?0xffd4d7dcu:0xff25272bu));
            for(int j=0;j<b;j+=12)for(int i=(j/12%2)*12;i<a;i+=24)
                g.FillRectangle(&alternate,area.X+i,area.Y+j,min(a-i,12),min(b-j,12));
        }
        auto photo=[&](const Pic& p){
            auto& cache=p==compare?beforeScreen:editedScreen;
            auto view=View::moving&&cache.pixels&&cache.from.lock()==p?cache.pixels:cache.fitTo(p,px(a),px(b));
            if(View::moving)g.SetInterpolationMode(InterpolationModeBilinear);
            if(mode==Adjust){
                if(!adjusted||adjusted->GetWidth()!=view->GetWidth()||adjusted->GetHeight()!=view->GetHeight())
                    adjusted=canvas(view->GetWidth(),view->GetHeight());
                colour(view,adjusted,levels,state.mono);view=adjusted;
            }
            g.DrawImage(view.get(),area,0,0,view->GetWidth(),view->GetHeight(),UnitPixel);
        };
        if(compare){
            int x=area.X+int(a*split);
            auto saved=g.Save();g.SetClip(Rect(area.X,area.Y,x-area.X,b));photo(compare);g.Restore(saved);
            saved=g.Save();g.SetClip(Rect(x,area.Y,area.GetRight()-x,b));photo(preview);g.Restore(saved);
            Pen divider(Color::White,2);g.DrawLine(&divider,x,area.Y,x,area.GetBottom());
            SolidBrush knob(Color::White);g.FillEllipse(&knob,x-6,area.Y+b/2-6,12,12);
        }else photo(preview);
        if(selection.Width&&selection.Height){
            if(mode==CropArea){
                auto saved=g.Save();g.ExcludeClip(selection);SolidBrush dim(Color(155,0,0,0));
                g.FillRectangle(&dim,area);g.Restore(saved);
            }
            Pen border(Color::White,1.5f);g.DrawRectangle(&border,selection);
        }
        int y=H-47;
        if(task.valid()){text(g,L"Removing background…",{18,y,W-36,36},14,tint,true,true);return;}
        if(mode){
            if(mode==Adjust){
                for(int i=0;i<3;i++){
                    int x=20+i*198,id=Brightness+i;
                    text(g,toolName(id),{x,y-5,115,22},12,ink);
                    text(g,to_wstring(levels[i]),{x+127,y-5,44,22},12,tint,false,true);
                    hits.emplace_back(Rect(x-6,y+13,176,26),id);
                    Pen track(muted,2),active(tint,3);int k=x+82+MulDiv(levels[i],82,100);
                    g.DrawLine(&track,x,y+26,x+164,y+26);g.DrawLine(&active,x+82,y+26,k,y+26);
                    SolidBrush handle(tint);g.FillEllipse(&handle,k-5,y+21,10,10);
                }
            }else if(mode==CropArea){
                if(ready()){
                    auto size=croppedSize(sourceBox(selection));
                    text(g,to_wstring(size.Width)+L" × "+to_wstring(size.Height),{20,y,200,36},14,ink);
                }else text(g,L"Drag to crop",{20,y,180,36},14,muted);
            }else{
                icon(BlurArea,176,12,y,mode==BlurArea);icon(Mosaic,154,54,y,mode==Mosaic);
                if(!ready())text(g,L"Drag to select",{110,y,180,36},14,muted);
            }
            icon(Cancel,44,W-96,y);if(mode==Adjust||ready())icon(Apply,87,W-54,y,true);
            return;
        }
        if(sizing){
            text(g,L"Width",{20,y,54,36},14,muted);
            text(g,digits+L" px",{78,y,96,36},14,tint,true);
            Pen underline(tint,1.5f);g.DrawLine(&underline,78,y+32,170,y+32);
            if(!digits.empty())text(g,L"×  "+to_wstring(heightFor(stoi(digits))),{184,y,140,36},14,muted);
            icon(11,44,W-96,y);if(validWidth())icon(10,87,W-54,y,true);
            return;
        }
        icon(1,171,12,y);
        hits.emplace_back(Rect(48,y,112,36),1);
        text(g,to_wstring(state.width)+L" × "+to_wstring(state.height),{50,y,110,36},13,hover==1?tint:ink,true);
        Pen divider(Color(48,ink.GetR(),ink.GetG(),ink.GetB()),1);
        g.DrawLine(&divider,164,y+8,164,y+28);
        icon(2,150,175,y);icon(3,172,217,y,state.mirror);icon(4,103,259,y,state.mono);
        g.DrawLine(&divider,307,y+8,307,y+28);
        icon(CropArea,43,318,y);icon(Adjust,175,360,y,state.levels[0]||state.levels[1]||state.levels[2]);
        icon(BlurArea,176,402,y);icon(Cutout,178,444,y,state.cutout);
        icon(7,20,W-138,y);icon(8,22,W-96,y);icon(9,21,W-54,y,true);
    }
    int64_t heightFor(int w)const{
        int64_t a=state.frame.Width,b=state.frame.Height;
        if(state.turns%2)swap(a,b);
        return max<int64_t>(1,(w*b+a/2)/a);
    }
    bool validWidth()const{
        if(digits.empty())return false;
        int w=stoi(digits);auto hgt=heightFor(w);
        return w>0&&w<=16384&&hgt<=16384&&w*hgt<=125000000;
    }
    Size croppedSize(Rect box)const{
        auto frame=state.frame;
        if(state.turns%2){
            swap(box.Width,box.Height);
            swap(frame.Width,frame.Height);
        }
        return {max(1,MulDiv(box.Width,state.width,frame.Width)),
                max(1,MulDiv(box.Height,state.height,frame.Height))};
    }
    bool ready()const{
        if(selection.Width<2||selection.Height<2)return false;
        auto box=sourceBox(selection);return box.Width>0&&box.Height>0;
    }
    void previewRegion(){
        if(!ready()||mode==CropArea)return;
        state.effects.push_back({sourceBox(selection),mode==Mosaic});
        try{preview=render(false);}catch(...){state.effects.pop_back();throw;}
        state.effects.pop_back();
    }
    void click(int id)override{
        if(task.valid()||drag)return;
        if(sizing&&id!=10&&id!=11)return;
        if(mode){
            if(id==Cancel){mode=0;selection={};adjusted.reset();preview=render(false);repaint();return;}
            if((mode==BlurArea||mode==Mosaic)&&(id==BlurArea||id==Mosaic)){
                mode=id;previewRegion();repaint();return;
            }
            if(id!=Apply||(mode!=Adjust&&!ready()))return;
        }else if(id==Apply||id==Cancel)return;
        beforeScreen={};
        if(id==Compare){compare=compare?Pic{}:render(false,true);split=.5f;repaint();return;}
        compare.reset();
        if(id==CropArea||id==Adjust||id==BlurArea){
            mode=id;
            if(mode==Adjust){
                copy_n(state.levels,3,levels);preview=render(false);
            }
            repaint();return;
        }
        if(id==Cutout&&mask.empty()){
            auto input=resizePic(source,1024,1024);
            task=async(launch::async,[input]{
                vector<BYTE> data;DWORD status=1;
                Vision::paddle(input,&status,nullptr,&data);
                require(!status&&data.size()==1024*1024,L"Could not remove background. Check the installed models.");
                return data;
            });
            if(!SetTimer(h,73,30,nullptr)){mask=task.get();click(Cutout);}
            repaint();return;
        }
        if(id==1||id==11){sizing=id==1;digits.clear();repaint();return;}
        if(id==7||id==8||id==9){
            auto result=render(true);
            if(id==7){close();pinHere(result);}
            if(id==8){
                if(state.cutout){ClipEntry clip;clip.encode(result);copyPic(h,result,&clip.png);}
                else copyPic(h,result);
            }
            if(id==9)exportPNG(h,result);
            return;
        }
        if(id==5||id==6){
            auto& from=id==5?undo:redo;
            if(from.empty())return;
            (id==5?redo:undo).push_back(state);state=from.back();from.pop_back();
        }else{
            State next=state;
            if(id==2){
                swap(next.width,next.height);
                next.turns=(state.turns+(state.mirror?3:1))%4;
            }else if(id==3)next.mirror=!state.mirror;
            else if(id==4)next.mono=!state.mono;
            else if(id==Cutout)next.cutout=!state.cutout;
            else if(id==Apply){
                if(mode==Adjust)copy_n(levels,3,next.levels);
                else if(mode==CropArea){
                    next.frame=sourceBox(selection);
                    auto size=croppedSize(next.frame);
                    next.width=size.Width;next.height=size.Height;
                }else next.effects.push_back({sourceBox(selection),mode==Mosaic});
                mode=0;selection={};adjusted.reset();
            }
            else if(id==10&&validWidth()){
                next.width=stoi(digits);next.height=int(heightFor(next.width));sizing=false;
            }else return;
            if(undo.size()>=64)undo.erase(undo.begin());
            undo.push_back(state);state=next;redo.clear();
        }
        preview=render(false);repaint();
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        track(m,l,w);
        if(m==WM_TIMER&&w==73&&task.valid()&&task.wait_for(chrono::milliseconds(0))==future_status::ready){
            KillTimer(h,73);repaint();mask=task.get();click(Cutout);return 0;
        }
        if(m==WM_CAPTURECHANGED){drag=0;repaint();}
        if((mode||compare)&&(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN||m==WM_LBUTTONUP)){
            int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
            if(m==WM_LBUTTONDOWN){
                if(mode==Adjust){
                    int id=hit(x,y);if(id>=Brightness&&id<=Saturation)drag=id;
                }else if(area.Contains(x,y)){
                    drag=compare?Compare:mode;anchor={x,y};
                    if(ready())preview=render(false);
                }
                if(drag)SetCapture(h);
            }
            if(drag){
                if(drag==Compare)split=clamp(float(x-area.X)/area.Width,0.f,1.f);
                else if(mode==Adjust){
                    int i=drag-Brightness;
                    levels[i]=clamp(MulDiv(x-102-i*198,100,82),-100,100);
                }else{
                    x=clamp(x,area.X,area.GetRight());y=clamp(y,area.Y,area.GetBottom());
                    selection={min(x,anchor.X),min(y,anchor.Y),abs(x-anchor.X),abs(y-anchor.Y)};
                }
                if(m==WM_LBUTTONUP){
                    drag=0;ReleaseCapture();if(mode==BlurArea||mode==Mosaic)previewRegion();
                }
                repaint();return 0;
            }
            if(m==WM_MOUSEMOVE&&area.Contains(x,y)&&mode!=Adjust)
                SetCursor(LoadCursor(nullptr,compare?IDC_SIZEWE:IDC_CROSS));
        }
        if(m==WM_KEYDOWN){
            if(mode){
                if(w==VK_ESCAPE)click(Cancel);
                if(w==VK_RETURN)click(Apply);
                return 0;
            }
            if(compare&&w==VK_ESCAPE){click(Compare);return 0;}
            if(sizing){
                if(w==VK_ESCAPE)click(11);
                if(w==VK_RETURN)click(10);
                if(w==VK_BACK&&!digits.empty())digits.pop_back();
                if(w>=VK_NUMPAD0&&w<=VK_NUMPAD9)w=w-VK_NUMPAD0+'0';
                if(w>='0'&&w<='9'&&digits.size()<5)digits+=wchar_t(w);
                repaint();return 0;
            }
            if(GetKeyState(VK_CONTROL)<0){
                if(w=='Z')click(5);
                if(w=='Y')click(6);
                if(w=='C')click(8);
                if(w=='S')click(9);
            }else if(!(l&(1LL<<30))){
                if(w=='R')click(2);
                if(w=='M')click(3);
                if(w=='G')click(4);
                if(w=='C')click(CropArea);
            }
        }
        return View::message(m,w,l);
    }
    void start(const Path& path){
        filename=path.filename().wstring();prepare(load(path,true));
        create(L"Kitski Edit image",720,494,false,0,0,true,L"Window.Image",700,340);loop();
    }
};
