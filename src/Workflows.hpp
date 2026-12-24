#pragma once
#include "ActionCatalog.hpp"
#include "Links.hpp"
#include <wincrypt.h>
namespace Actions {
using Json=nlohmann::json;
using Menu=vector<pair<Str,int>>;
static int choose(Str title,Menu items){
    int id=Choices().choose(title,title,std::move(items));
    require(id>=0,L"");return id;
}
static Json recipeData(const ImageRecipe& r){
    return {{"kind","image"},{"width",r.width},{"height",r.height},{"keepAspect",r.keepAspect},{"format",utf8(r.format)},{"quality",r.quality},{"mono",r.mono},{"mirror",r.mirror},{"limit",r.limitMB}};
}
static ImageRecipe recipe(const Json& data){
    ImageRecipe r;
    r.format=wide(data.at("format").get<string>());
    if(data.contains("width")){
        r.width=data.at("width");r.height=data.at("height");r.keepAspect=data.at("keepAspect");
    }else r.width=r.height=data.at("edge");
    r.quality=data.at("quality");r.limitMB=data.at("limit");
    r.mono=data.at("mono");r.mirror=data.at("mirror");
    require((r.format==L"JPG"||r.format==L"WebP"||r.format==L"PNG")&&
            r.width>=!r.keepAspect&&r.height>=!r.keepAspect&&r.width<=16384&&r.height<=16384&&
        r.quality>0&&r.quality<=100&&r.limitMB>=0&&r.limitMB<=10000&&(!r.limitMB||r.format==L"JPG"),L"Invalid workflow.");
    return r;
}
struct Editor:ToolView{
    static constexpr int width=424,height=262,left=142,right=307;
    ImageRecipe r;
    Editor(){r.height=1080;}
    int result=0,dragging=0,editing=0,focus=0,lastLimit=2;
    HWND field=nullptr;
    bool limited()const{return r.format==L"JPG"&&r.limitMB;}
    bool lossless()const{return r.format==L"PNG";}
    int& value(int id){return id==1?r.width:id==4?r.height:limited()?r.limitMB:r.quality;}
    int maximum(int id)const{return id!=5?16384:limited()?10000:100;}
    int rowY(int id)const{return id==5?130:84;}
    Rect fieldBox(int id)const{return {id==1?134:id==4?238:326,rowY(id)-18,82,36};}
    Str toolName(int i)override{
        if(i==7)return L"Run workflow (Enter)";
        if(i==8)return L"Save workflow (Ctrl+S)";
        if(i==1||i==4)return Str(i==1?L"Width":L"Height")+(r.keepAspect?L" in pixels (0 for Auto)":L" in pixels");
        if(i==9)return r.keepAspect?L"Keep proportions. Unlock to set an exact size.":L"Exact size. Lock to keep proportions.";
        if(i==5||i==15)return limited()?L"Maximum MB per image":L"Export quality";
        if(i==6)return L"Choose quality or a file size limit";
        return {};
    }
    void setValue(int id,int n){
        n=clamp(n,id!=5&&r.keepAspect?0:1,maximum(id));
        if(n!=value(id)){value(id)=n;repaint();}
    }
    void slide(int id,int x){
        double f=clamp(double(x-left)/(right-left),0.,1.);
        setValue(id,1+int(round(f*99)));
    }
    void finishField(bool commit){
        if(!editing)return;
        int id=editing;editing=0;
        wchar_t s[16]{};GetWindowTextW(field,s,16);
        if(commit&&*s&&wcsspn(s,L"0123456789")==wcslen(s))setValue(id,_wtoi(s));
        ShowWindow(field,SW_HIDE);repaint();
    }
    void beginField(int id){
        if(!field){
            field=CreateWindowW(L"EDIT",L"",WS_CHILD|ES_NUMBER|ES_CENTER,0,0,0,0,h,nullptr,instance,nullptr);
            require(field!=nullptr,L"Cannot open the number field.");
            dpiFont=CreateFontW(-px(15),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
            if(dpiFont)SendMessageW(field,WM_SETFONT,(WPARAM)dpiFont,TRUE);
        }
        editing=id;focus=id;
        SendMessageW(field,EM_SETLIMITTEXT,id!=5||limited()?5:3,0);
        SetWindowTextW(field,to_wstring(value(id)).c_str());
        auto b=fieldBox(id);
        MoveWindow(field,px(b.X+4),px(header+rowY(id)-10),px(b.Width-8),px(21),TRUE);
        ShowWindow(field,SW_SHOW);SetFocus(field);SendMessageW(field,EM_SETSEL,0,-1);repaint();
    }
    bool pre(MSG& msg)override{
        if(msg.message!=WM_KEYDOWN||closing)return false;
        auto k=msg.wParam;
        if(editing){
            if(k=='A'&&GetKeyState(VK_CONTROL)<0){SendMessageW(field,EM_SETSEL,0,-1);return true;}
            if(k!=VK_RETURN&&k!=VK_ESCAPE&&k!=VK_TAB&&!(k=='S'&&GetKeyState(VK_CONTROL)<0))return false;
            finishField(k!=VK_ESCAPE);SetFocus(h);
            if(k==VK_RETURN||k==VK_ESCAPE)return true;
        }
        if(k=='S'&&GetKeyState(VK_CONTROL)<0){click(8);return true;}
        if(k==VK_TAB){
            vector<int> ids{20,21,22,1,4,9};
            if(r.format==L"JPG")ids.push_back(6);
            if(!lossless())ids.push_back(5);
            ids.insert(ids.end(),{2,3,8,7});
            int n=int(ids.size()),i=int(find(ids.begin(),ids.end(),focus)-ids.begin());
            focus=ids[(i+(GetKeyState(VK_SHIFT)<0?n-1:1))%n];
            if(i==n&&GetKeyState(VK_SHIFT)>=0)focus=ids.front();
            repaint();return true;
        }
        if((focus==1||focus==4||focus==5)&&(k==VK_LEFT||k==VK_RIGHT)){
            setValue(focus,value(focus)+(k==VK_LEFT?-1:1)*(GetKeyState(VK_SHIFT)<0?10:1));return true;
        }
        if(k==VK_RETURN||(k==VK_SPACE&&focus)){
            if(!(msg.lParam&(1L<<30)))click(k==VK_RETURN?7:focus);
            return true;
        }
        return false;
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_CTLCOLOREDIT){
            auto dc=(HDC)w;Color surface(0xff000000u|look.surfaceRGB(light));
            SetTextColor(dc,Color(0xff000000u|look.accent(light)).ToCOLORREF());SetBkColor(dc,surface.ToCOLORREF());
            SetDCBrushColor(dc,surface.ToCOLORREF());return (LRESULT)GetStockObject(DC_BRUSH);
        }
        if(m==WM_COMMAND&&field&&(HWND)l==field&&HIWORD(w)==EN_KILLFOCUS)finishField(true);
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
        if(m==WM_LBUTTONDOWN){
            hideTip();SetFocus(h);focus=0;int id=hit(x,y);
            if(id==15){dragging=id-10;SetCapture(h);slide(dragging,x);return 0;}
            repaint();
        }
        if(dragging&&(m==WM_MOUSEMOVE||m==WM_LBUTTONUP)){
            slide(dragging,x);
            if(m==WM_LBUTTONUP){dragging=0;ReleaseCapture();repaint();}
            return 0;
        }
        if(m==WM_CAPTURECHANGED&&dragging){dragging=0;repaint();}
        track(m,l,w);return View::message(m,w,l);
    }
    void draw(Graphics& g)override{
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        auto hot=[&](int id){return hover==id||focus==id;};
        auto fade=[&](int a){return Color(a,ink.GetR(),ink.GetG(),ink.GetB());};
        Pen line(fade(32),1);
        g.DrawLine(&line,20,50,W-20,50);g.DrawLine(&line,20,198,W-20,198);
        text(g,L"Image workflow",{20,0,184,42},19,ink,true);
        LPCWSTR formats[]={L"WebP",L"JPG",L"PNG"};
        for(int i=0;i<3;i++){
            Rect box(215+64*i,0,62,44);hits.emplace_back(box,20+i);
            bool active=r.format==formats[i];
            text(g,formats[i],box,14,active||hot(20+i)?tint:muted,active,true);
            if(active)roundBox(g,{box.X+12,48,38,3},1,tint);
        }
        auto slider=[&](int id,Str name,Str units){
            int y=rowY(id);
            text(g,name,{20,y-18,120,36},15,id==5&&hot(6)?tint:ink);
            if(id==5&&r.format==L"JPG"){
                hits.emplace_back(Rect(14,y-18,114,36),6);
                int x=limited()?109:85;
                Pen p(hot(6)?tint:muted,1.6f);softGlyph(g,p,{{x-4,y-2},{x,y+2},{x+4,y-2}});
            }
            int n=value(id);
            float f=(n-1)/99.f;
            int pos=left+int(round((right-left)*min(1.f,f)));
            roundBox(g,{left,y-2,right-left,4},2,fade(48));
            roundBox(g,{left,y-2,pos-left,4},2,tint);
            int radius=dragging==id||hot(id+10)||focus==id?7:6;
            SolidBrush dot(tint);g.FillEllipse(&dot,pos-radius,y-radius,radius*2,radius*2);
            hits.emplace_back(Rect(left-9,y-18,right-left+18,36),id+10);
            hits.emplace_back(Rect(326,y-18,82,36),id);
            if(editing!=id)text(g,n?to_wstring(n)+units:L"Original",{326,y-18,82,36},14,hot(id)?tint:ink,true,true);
            if(hot(id)||editing==id)roundBox(g,{338,y+13,58,2},1,tint);
        };
        text(g,r.keepAspect?L"Fit within":L"Resolution",{20,66,114,36},15,ink);
        for(int id:{1,4}){
            auto box=fieldBox(id);hits.emplace_back(box,id);
            if(editing!=id)text(g,value(id)?to_wstring(value(id)):L"Auto",box,15,hot(id)?tint:ink,false,true);
            Pen base(hot(id)?tint:fade(65),1);
            g.DrawLine(&base,box.X+8,99,box.X+74,99);
        }
        text(g,L"\u00d7",{216,66,22,36},16,muted,false,true);
        text(g,L"px",{324,66,34,36},14,muted);
        hits.emplace_back(Rect(366,65,40,38),9);
        Pen lockPen(hot(9)?ink:r.keepAspect?tint:muted,1.7f);
        softGlyph(g,lockPen,{{379,82},{393,82},{393,92},{379,92}},true,2);
        g.DrawArc(&lockPen,382,75,8,8,180,180);
        g.DrawLine(&lockPen,382,79,382,82);
        if(r.keepAspect)g.DrawLine(&lockPen,390,79,390,82);
        g.DrawLine(&lockPen,386,86,386,88);
        if(!lossless())slider(5,limited()?L"Size limit":L"Quality",limited()?L" MB":L"%");
        else{
            text(g,L"Quality",{20,112,120,36},15,ink);
            text(g,L"Lossless",{left,112,210,36},14,muted);
        }
        auto toggle=[&](int id,int x,Str label,bool on){
            hits.emplace_back(Rect(x-5,153,180,40),id);
            text(g,label,{x,153,130,40},15,hot(id)?tint:ink);
            roundBox(g,{x+140,164,36,18},9,on?tint:Color(0xff686c76));
            SolidBrush dot(on?bg:Color(Color::White));g.FillEllipse(&dot,x+(on?160:142),166,14,14);
        };
        toggle(2,20,L"Mirror",r.mirror);toggle(3,W-196,L"Grayscale",r.mono);
        text(g,L"Removes metadata",{20,210,165,36},13,muted);
        hits.emplace_back(Rect(316,208,40,40),8);
        hits.emplace_back(Rect(366,208,40,40),7);
        Pen disk(hot(8)?tint:ink,1.7f),play(hot(7)?ink:tint,2.f);
        softGlyph(g,disk,{{328,220},{340,220},{344,224},{344,236},{328,236}},true,2);
        softGlyph(g,disk,{{332,220},{332,225},{339,225},{339,220}},false,1);
        softGlyph(g,disk,{{332,236},{332,230},{340,230},{340,236}},false,1);
        softGlyph(g,play,{{381,219},{395,228},{381,237}},true,2);
        if(focus&&!editing){
            for(auto& [box,id]:hits)if(id==focus){
                Pen outline(tint,1);g.DrawRectangle(&outline,box.X+1,box.Y+2,box.Width-2,box.Height-4);break;
            }
        }
    }
    void click(int i)override{
        if(i==1||i==4||i==5){beginField(i);return;}
        if(i==9){
            r.keepAspect=!r.keepAspect;
            if(!r.width)r.width=1920;
            if(!r.height)r.height=1080;
        }
        if(i==2)r.mirror=!r.mirror;
        if(i==3)r.mono=!r.mono;
        if(i>=20&&i<=22){
            if(limited())lastLimit=r.limitMB;
            r.format=i==20?L"WebP":i==21?L"JPG":L"PNG";
            if(i!=21)r.limitMB=0;
        }
        if(i==6){
            hideTip();
            auto menu=CreatePopupMenu();
            AppendMenuW(menu,MF_STRING|(!limited()?MF_CHECKED:0),1,L"Quality");
            AppendMenuW(menu,MF_STRING|(limited()?MF_CHECKED:0),2,L"Size limit");
            POINT at{px(16),px(header+rowY(5)+18)};ClientToScreen(h,&at);
            int mode=OrynMenu::show(menu,h,at);DestroyMenu(menu);
            if(limited())lastLimit=r.limitMB;
            if(mode)r.limitMB=mode==2?lastLimit:0;
        }
        if(i==7||i==8){result=i;close();return;}
        repaint();
    }
    int edit(){opaqueEditor=true;create(L"Kitski Workflows",width,height);loop();return result;}
};
// Only the display name is read by the launcher. The body stays protected at rest.
static void save(Json data,int id=-1,Str old={}){
    auto entries=ActionCatalog::list();
    if(id<0)for(int i=0;i<ActionCatalog::limit;i++){
        if(none_of(entries.begin(),entries.end(),[&](auto& e){return e.id==i;})){id=i;break;}
    }
    require(id>=0,L"Remove a saved action to add another.");
    Str name=Prompt().ask(L"Search name",old);
    require(!name.empty()&&name.size()<=40&&name.find_first_not_of(L" \t\r\n")!=Str::npos,L"Use a name up to 40 characters.");
    for(auto& e:entries)require(e.id==id||lower(e.name)!=lower(name),L"Choose a different name.");
    auto body=data.dump();require(body.size()<=65536,L"Use a shorter action.");
    DATA_BLOB in{DWORD(body.size()),(BYTE*)body.data()},out{};
    require(CryptProtectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out),L"Cannot protect this action.");
    auto k=ActionCatalog::slot(id);
    auto err=RegSetKeyValueW(HKEY_CURRENT_USER,ActionCatalog::key,(k+L"Data").c_str(),REG_BINARY,out.pbData,out.cbData);
    LocalFree(out.pbData);
    require(!err&&!RegSetKeyValueW(HKEY_CURRENT_USER,ActionCatalog::key,k.c_str(),REG_SZ,name.c_str(),DWORD((name.size()+1)*2)),L"Cannot save this action.");
}
static Json read(int id){
    auto k=ActionCatalog::slot(id)+L"Data";
    vector<BYTE> bytes(70000);DWORD n=DWORD(bytes.size());
    require(!RegGetValueW(HKEY_CURRENT_USER,ActionCatalog::key,k.c_str(),RRF_RT_REG_BINARY,nullptr,bytes.data(),&n),L"Action unavailable.");
    DATA_BLOB in{n,bytes.data()},out{};
    require(CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out),L"Cannot read this action.");
    string s((char*)out.pbData,out.cbData);SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);
    return Json::parse(s);
}
static Str expand(Str url,Str value){
    auto pos=url.find(L"{query}");
    if(pos!=Str::npos){
        Str encoded;
        constexpr wchar_t hex[]=L"0123456789ABCDEF";
        for(unsigned char c:utf8(value)){
            if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||strchr("-_.~",c))encoded+=c;
            else{encoded+=L'%';encoded+=hex[c>>4];encoded+=hex[c&15];}
        }
        require(pos>url.find_first_of(L"/?#",8),L"Put {query} after the website address.");
        url.replace(pos,7,encoded);
    }
    require(url.rfind(L"https://",0)==0&&OrbitLinks::valid(url),L"Enter an HTTPS address.");
    return url;
}
static Str transform(Str value,int id){
    if(id==0){CharUpperBuffW(value.data(),DWORD(value.size()));return value;}
    if(id==1)return lower(value);
    if(id==5)return value;
    vector<Str> lines;set<Str> seen;
    wistringstream input(value);Str line;
    while(id==4?bool(input>>line):bool(getline(input,line))){
        if(!line.empty()&&line.back()==L'\r')line.pop_back();
        if(id==2){
            auto first=line.find_first_not_of(L" \t");
            if(first==Str::npos)continue;
            line=line.substr(first,line.find_last_not_of(L" \t")-first+1);
        }
        if(id==4&&!OrbitLinks::valid(line))continue;
        if((id==3||id==4)&&!seen.insert(line).second)continue;
        lines.push_back(line);
    }
    if(id==6)sort(lines.begin(),lines.end());
    Str result;for(size_t i=0;i<lines.size();i++){if(i)result+=L"\r\n";result+=lines[i];}
    return result;
}
static void textTools(HWND owner){
    ClipEntry entry;
    require(entry.read(owner,true)&&!entry.value.empty(),L"Copy text first (up to 64,000 characters).");
    int id=choose(L"Clipboard text",{{L"Uppercase",Type},{L"Lowercase",Type},{L"Trim lines and remove blanks",Type},
        {L"Remove duplicate lines",Type},{L"Extract links",22},{L"Plain text",22},{L"Sort lines",Type}});
    auto result=transform(entry.value,id);require(!result.empty(),L"No matching text. Clipboard unchanged.");
    copyText(owner,result);
}
static void runImage(Items paths,ImageRecipe r,Path folder={}){
    if(paths.empty())paths=pick();
    if(paths.empty())return;
    ConvertPanel view;view.job.recipe=r;view.job.outputFolder=folder;view.start(paths,L"Workflow");
}
static void runSaved(int id,Items paths,HWND owner,Path folder={}){
    auto data=read(id);
    if(data.at("kind")=="image")runImage(paths,recipe(data),folder);
    else if(data.at("kind")=="snippet")copyText(owner,wide(data.at("value").get<string>()));
    else if(data.at("kind")=="link"){
        auto url=wide(data.at("value").get<string>());
        url=expand(url,url.find(L"{query}")==Str::npos?L"":Prompt().ask(L"Search terms",L""));
        require((INT_PTR)ShellExecuteW(owner,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32,L"Could not open this link.");
    }
}
static void manage(Items paths,HWND owner,Path folder={}){
    auto entries=ActionCatalog::list();
    Menu items={{L"New image workflow",86},{L"New text snippet",Type},{L"New quicklink",83},{L"Prepare for web",21}};
    if(!entries.empty())items.emplace_back(L"Saved actions",82);
    int i=choose(L"Workflows",items),id=-1;Str name;Json data;
    if(i==3){runImage(paths,{},folder);return;}
    if(i==4){
        Menu saved;for(auto& e:entries)saved.emplace_back(e.name,82);
        auto e=entries.at(choose(L"Saved actions",saved));id=e.id;name=e.name;
        int action=choose(name,{{L"Run",87},{L"Edit",Type},{L"Remove from search",33}});
        if(!action){runSaved(id,paths,owner,folder);return;}
        if(action==2){
            auto k=ActionCatalog::slot(id);
            require(!RegDeleteKeyValueW(HKEY_CURRENT_USER,ActionCatalog::key,k.c_str()),L"Cannot remove this action.");
            RegDeleteKeyValueW(HKEY_CURRENT_USER,ActionCatalog::key,(k+L"Data").c_str());return;
        }
        data=read(id);i=data.at("kind")=="image"?0:data.at("kind")=="snippet"?1:2;
    }
    if(!i){
        Editor panel;if(id>=0)panel.r=recipe(data);
        int mode=panel.edit();
        if(mode==7)runImage(paths,panel.r,folder);
        if(mode==8)save(recipeData(panel.r),id,name);
    }else{
        Prompt prompt;prompt.snippet=i==1;
        auto value=prompt.ask(i==1?L"Snippet text":L"HTTPS URL with optional {query}",id>=0?wide(data.at("value").get<string>()):L"",i==1);
        require(!value.empty(),L"Enter a value.");
        if(i==2)expand(value,L"example");
        save({{"kind",i==1?"snippet":"link"},{"value",utf8(value)}},id,name);
    }
}
struct Results:ToolView{
    vector<pair<Str,Str>> rows;Items targets;
    vector<DWORD> colours;
    Str title;int top=0;
    int count()const{return max(1,(H-56)/44);}
    void draw(Graphics& g)override{
        text(g,title,{18,0,W-140,42},16,ink,true);
        text(g,to_wstring(top+1)+L" / "+to_wstring(rows.size()),{W-142,0,126,42},13,muted,false,true);
        for(int i=top;i<min(int(rows.size()),top+count());i++){
            int y=44+44*(i-top);
            auto& row=rows[i];hits.emplace_back(Rect(8,y,W-16,43),100+i);
            auto colour=hover==100+i?tint:ink;
            if(!colours.empty()){
                roundBox(g,{18,y+6,66,32},4,Color(colours[i]));
                text(g,row.first,{104,y,W-118,44},16,colour,true);
            }else if(!targets.empty()){
                text(g,row.first,{18,y,W-36,22},14,colour,true);
                text(g,row.second,{18,y+21,W-36,21},12,muted);
            }else{
                text(g,row.first,{16,y,W/2-26,44},14,colour);
                text(g,row.second,{W/2+10,y,W/2-26,44},14,tint);
            }
        }
        if(count()<int(rows.size())){
            int len=max(8,(H-56)*count()/int(rows.size()));
            roundBox(g,{W-6,44+(H-56-len)*top/(int(rows.size())-count()),3,len},1,muted);
        }
    }
    Str toolName(int id)override{return id<100?Str():!targets.empty()?L"Show in Explorer":!colours.empty()?L"Copy hex":L"Copy both lines";}
    void click(int id)override{
        if(id<100||id-100>=int(rows.size()))return;
        int i=id-100;
        if(!targets.empty())revealFile(targets[i]);
        else copyText(h,rows[i].first+(colours.empty()?L"\r\n"+rows[i].second:L""));
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_MOUSEWHEEL||m==WM_SIZE){
            top=clamp(top-(m==WM_MOUSEWHEEL?wheelSteps(w):0),0,max(0,int(rows.size())-count()));
            if(m==WM_MOUSEWHEEL){repaint();return 0;}
        }
        track(m,l,w);return View::message(m,w,l);
    }
    void showRows(Str caption){
        title=caption;create(L"Kitski "+title,colours.empty()?730:312,56+44*min(10,int(rows.size())),false,0,0,true,nullptr,300,140);loop();
    }
};
static void swatches(Path file,Results& out){
    auto hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    struct ReleaseCOM{HRESULT hr;~ReleaseCOM(){if(SUCCEEDED(hr))CoUninitialize();}} release{hr};
    auto source=load(file,true);auto sample=resizePic(source,96,96);
    struct Bin{int n=0,r=0,g=0,b=0;};
    vector<Bin> bins(4096);
    for(int y=0;y<96;y++)for(int x=0;x<96;x++){
        Color c;sample->GetPixel(x,y,&c);if(c.GetA()<128)continue;
        auto& b=bins[(c.GetR()/16)*256+(c.GetG()/16)*16+c.GetB()/16];
        b.n++;b.r+=c.GetR();b.g+=c.GetG();b.b+=c.GetB();
    }
    sort(bins.begin(),bins.end(),[](auto& a,auto& b){return a.n>b.n;});
    for(auto& b:bins){
        if(!b.n||out.rows.size()==6)break;
        int r=b.r/b.n,g=b.g/b.n,v=b.b/b.n;
        if(any_of(out.colours.begin(),out.colours.end(),[&](DWORD rgb){
            Color c(rgb);return abs(r-c.GetR())+abs(g-c.GetG())+abs(v-c.GetB())<65;
        }))continue;
        wchar_t hex[8];swprintf(hex,8,L"#%02X%02X%02X",r,g,v);
        out.rows.emplace_back(hex,L"");out.colours.push_back(Color(255,r,g,v).GetValue());
    }
    require(!out.rows.empty(),L"No opaque colours found.");
}
static void duplicates(const Items& paths,Results& out,Transfer& work){
    map<uintmax_t,Items> sizes;set<Path> visited;
    auto collect=[&](Path f){
        work.check();
        DWORD flags=GetFileAttributesW(f.c_str());
        if(flags==INVALID_FILE_ATTRIBUTES||(flags&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DIRECTORY)))return;
        if(!visited.insert(f.lexically_normal()).second)return;
        require(visited.size()<=100000,L"Choose a smaller folder (up to 100,000 files).");
        error_code ec;auto bytes=fs::file_size(f,ec);
        if(!ec&&bytes)sizes[bytes].push_back(f);
    };
    for(auto& p:paths){
        if(!fs::is_directory(p)){collect(p);continue;}
        fs::recursive_directory_iterator it(p,fs::directory_options::skip_permission_denied),end;
        while(it!=end){
            auto path=it->path();
            if(GetFileAttributesW(path.c_str())&FILE_ATTRIBUTE_REPARSE_POINT)it.disable_recursion_pending();
            collect(path);it++;
        }
    }
    for(auto& [size,group]:sizes)if(group.size()>1)work.total+=size*group.size();
    int groupId=0;
    for(auto it=sizes.rbegin();it!=sizes.rend();++it){
        if(it->second.size()<2)continue;
        map<Str,Items> byHash;
        for(auto& p:it->second){
            work.check();byHash[hashFile(p)].push_back(p);work.bytes+=it->first;
        }
        for(auto& [hash,files]:byHash)if(files.size()>1){
            auto prefix=to_wstring(++groupId)+L"     "+sizeText(it->first)+L"     ";
            for(auto& f:files){out.rows.emplace_back(prefix+f.filename().wstring(),f.parent_path().wstring());out.targets.push_back(f);}
        }
    }
}
static void diff(const Items& paths,Results& out){
    require(paths.size()==2,L"Choose two text files.");
    vector<Str> lines[2];
    for(int i=0;i<2;i++){
        require(fs::file_size(paths[i])<=2000000,L"Choose text files up to 2 MB.");
        auto s=readText(paths[i]);require(s.find(L'\0')==Str::npos,L"Choose plain text files.");
        require(count(s.begin(),s.end(),L'\n')<=50000,L"Choose text files with up to 50,000 lines.");
        lines[i]=split(s,L'\n');
        if(!s.empty()&&s.back()==L'\n')lines[i].emplace_back();
        for(auto& line:lines[i])if(!line.empty()&&line.back()==L'\r')line.pop_back();
    }
    auto& a=lines[0];auto& b=lines[1];
    size_t i=0,j=0;
    while(i<a.size()||j<b.size()){
        checkpoint();
        if(i<a.size()&&j<b.size()&&a[i]==b[j]){i++;j++;continue;}
        bool left=i<a.size(),right=j<b.size();
        if(left&&right){
            if(i+1<a.size()&&a[i+1]==b[j])right=false;
            else if(j+1<b.size()&&a[i]==b[j+1])left=false;
        }
        out.rows.emplace_back(left?to_wstring(i+1)+L"    "+a[i]:L"",right?to_wstring(j+1)+L"    "+b[j]:L"");
        if(left)i++;if(right)j++;
    }
}
static bool handles(const Str& op){
    return op==L"Workflows"||op==L"QuickActions"||op==L"WebRecipe"||op==L"TextTools"||op==L"PackFiles"||
        op==L"Swatches"||op==L"FindDuplicates"||op==L"DiffText"||op.rfind(L"Saved:",0)==0||
        op.rfind(L"ScaleBy:",0)==0||op.rfind(L"Limit:",0)==0||op.rfind(L"RecentLimit:",0)==0||op.rfind(L"Width:",0)==0;
}
static void start(Str op,Items paths,HWND owner,bool temporary=false){
    if(op.rfind(L"RecentLimit:",0)==0){
        paths.clear();
        for(auto& item:FileActivity::load())if(item.event==FileActivity::Recorded&&fs::is_regular_file(item.path)){
            paths.emplace_back(item.path);break;
        }
        if(paths.empty())paths=pick(false,false,L"Select your last recording",owner);
        if(paths.empty())return;
        op.erase(0,6);
    }
    if(op==L"Workflows"){manage(paths,owner);return;}
    if(op==L"TextTools"){textTools(owner);return;}
    if(op.rfind(L"Saved:",0)==0){runSaved(int(number(op.substr(6),0,ActionCatalog::limit-1)),paths,owner);return;}
    if(paths.empty())paths=pick(op==L"FindDuplicates"&&choose(L"Find duplicates",{{L"Choose a folder",82},{L"Choose files",86}})==0);
    if(paths.empty())return;
    auto all=[&](Str type){return all_of(paths.begin(),paths.end(),[&](auto& p){return matchesType(p)==type;});};
    Path folder;
    if(op==L"QuickActions"){
        Menu items;Args cmds;
        auto add=[&](Str cmd,Str label,int icon){items.emplace_back(label,icon);cmds.push_back(cmd);};
        add(L"Workflows",L"Workflows",86);
        Str type;
        Transfer inspect;
        inspect.run(L"Checking selection",[&]{
            type=matchesType(paths.front());
            for(size_t i=1;i<paths.size();++i){
                inspect.check();
                if(matchesType(paths[i])!=type){type.clear();break;}
            }
        });
        if(type==L"Images"){
            add(L"WebRecipe",L"Prepare for web",21);add(L"PDF",L"Combine into PDF",82);
            if(paths.size()==1)add(L"Swatches",L"Colour palette",21);
            if(paths.size()==2)add(L"Compare",L"Compare images",96);
        }
        if(type==L"PDF")add(L"Pages",L"Edit PDF",82);
        if(type==L"Images"||type==L"Video"||type==L"Audio")add(L"Compress",L"Compress",21);
        add(L"ZIP",L"Create ZIP",82);
        if(paths.size()>1||type==L"Folders")add(L"FindDuplicates",L"Find duplicates",96);
        if(paths.size()==2&&type==L"Code")add(L"DiffText",L"Compare as text",Type);
        op=cmds.at(choose(to_wstring(paths.size())+L" selected",items));
        if(temporary&&op!=L"Compare"&&op!=L"DiffText"&&op!=L"FindDuplicates"&&op!=L"Swatches"){
            auto dirs=pick(true,false,L"Save copies from the temporary shelf",owner);if(dirs.empty())return;
            folder=dirs.front();
        }
        if(op==L"Workflows"){manage(paths,owner,folder);return;}
        if(op==L"Compare"){Compare().start(paths);return;}
    }
    if(op==L"Swatches"||op==L"FindDuplicates"||op==L"DiffText"){
        Results results;Transfer task;
        if(op==L"Swatches"){
            require(paths.size()==1&&all(L"Images"),L"Choose one image.");
            task.run(L"Reading colours",[&]{swatches(paths[0],results);});results.showRows(L"Colour palette");
        }else if(op==L"DiffText"){
            task.run(L"Comparing text",[&]{diff(paths,results);});
            if(results.rows.empty())report(L"No line differences.");
            else results.showRows(paths[0].filename().wstring()+L"   /   "+paths[1].filename().wstring());
        }else{
            task.run(L"Finding duplicates",[&]{duplicates(paths,results,task);});
            if(results.rows.empty())report(L"No duplicate files found.");
            else results.showRows(L"Duplicate files");
        }
        return;
    }
    if(op==L"WebRecipe"){runImage(paths,{},folder);return;}
    ConvertPanel view;view.job.outputFolder=folder;
    if(op.rfind(L"Limit:",0)==0){
        require(all(L"Images")||all(L"Audio")||all(L"Video"),L"Choose images, audio or video of the same type.");
        view.job.arg=op.substr(6);op=L"Compress";
    }else if(op.rfind(L"Width:",0)==0){
        require(all(L"Images"),L"Choose images.");view.job.arg=op.substr(6);op=L"Resize";
    }else if(op.rfind(L"ScaleBy:",0)==0){
        ImageRecipe r;r.percent=int(number(op.substr(8),1,400));r.format=L"PNG";runImage(paths,r);return;
    }
    view.start(paths,op==L"PackFiles"?L"ZIP":op);
}
}
