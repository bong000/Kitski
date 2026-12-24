#pragma once
#include "Links.hpp"
using OrbitLinks::baseURL;
using OrbitLinks::cleanURL;
static Str uniqueLines(const Str& input){
    Str out;set<Str> seen;
    for(auto line:split(input,'\n')){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(seen.insert(line).second){if(!out.empty())out+=L"\r\n";out+=line;}
    }
    return out;
}
static optional<Color> parseColour(Str input){
    if(input.size()==7&&input[0]=='#'&&input.find_first_not_of(L"0123456789abcdefABCDEF",1)==Str::npos)
        return Color(0xff000000u|DWORD(wcstoul(input.c_str()+1,nullptr,16)));
    int r,g,b,used=0;auto s=lower(input);
    if(swscanf(s.c_str(),L"rgb( %d , %d , %d )%n",&r,&g,&b,&used)==3&&used==int(s.size())&&min({r,g,b})>=0&&max({r,g,b})<=255)
        return Color(255,r,g,b);
    int hue,sat,light;used=0;
    if(swscanf(s.c_str(),L"hsl( %d , %d%% , %d%% )%n",&hue,&sat,&light,&used)==3&&used==int(s.size())&&min(sat,light)>=0&&max(sat,light)<=100){
        double l=light/100.,a=sat/100.*min(l,1-l);
        auto channel=[&](int n){
            double k=fmod(n+((hue%360+360)%360)/30.,12.);
            return int(round(255*(l-a*clamp(min(k-3.,9.-k),-1.,1.))));
        };
        return Color(255,channel(0),channel(8),channel(4));
    }
    return {};
}
static Str colourString(Color c,int kind){
    if(kind==0)return hexColor(c);
    int r=c.GetR(),g=c.GetG(),b=c.GetB();
    if(kind==1)return L"rgb("+to_wstring(r)+L", "+to_wstring(g)+L", "+to_wstring(b)+L")";
    double u=r/255.,v=g/255.,w=b/255.,mx=max({u,v,w}),mn=min({u,v,w}),delta=mx-mn,light=(mx+mn)*.5;
    double saturation=delta?delta/(1-abs(2*light-1)):0;
    double hue=!delta?0:mx==u?(v-w)/delta:mx==v?2+(w-u)/delta:4+(u-v)/delta;
    return L"hsl("+to_wstring((int(round(60*hue))+360)%360)+L", "+to_wstring(int(round(saturation*100)))+L"%, "+to_wstring(int(round(light*100)))+L"%)";
}
struct QRCard:ToolView{
    Pic image;
    Str toolName(int id)override{return id==1?L"Copy QR":id==2?L"Save PNG":L"Pin";}
    void draw(Graphics& g)override{
        g.DrawImage(image.get(),0,0,W,W);
        toolChip(*this,g,3,20,{12,H-41,34,34},false,3);toolChip(*this,g,2,21,{W-91,H-41,34,34},false,3);
        toolChip(*this,g,1,22,{W-48,H-41,34,34},true,3);
    }
    void click(int id)override{if(id==1)copyPic(h,image);if(id==2)exportPNG(h,image);if(id==3){close();pinHere(image);}}
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{track(m,l,w);return View::message(m,w,l);}
    void start(const Str& data){image=Vision::qr(data);int n=image->GetWidth();create(L"Kitski QR",n,n+48);loop();}
};
static Items droppedFiles(HDROP drop){
    Items paths;
    if(drop){
        auto n=DragQueryFileW(drop,UINT(-1),nullptr,0);
        require(n<=2000,L"Select fewer files.");
        for(UINT i=0;i<n;i++){
            Str f(DragQueryFileW(drop,i,nullptr,0)+1,0);
            DragQueryFileW(drop,i,f.data(),UINT(f.size()));f.pop_back();paths.emplace_back(f);
        }
    }
    return paths;
}
static Items clipboardFiles(HWND h){
    if(!IsClipboardFormatAvailable(CF_HDROP)||!OpenClipboard(h))return {};
    struct Unlock{~Unlock(){CloseClipboard();}} guard;
    if(History::excluded())return {};
    return droppedFiles((HDROP)GetClipboardData(CF_HDROP));
}
static Path saveClip(const ClipEntry& item,Path dir,Str ext){
    if(dir.empty()){auto p=pick(true);if(p.empty())return {};dir=p.front();}
    auto dest=available(dir/(L"Clipboard "+today()+ext));
    if(item.thumb){
        ofstream f(dest,ios::binary);f.write((const char*)item.png.data(),item.png.size());f.close();require(bool(f),L"Could not save image.");
    }else writeText(dest,item.value);
    return dest;
}
static void pasteResult(HWND target){
    if(!target||!IsWindow(target))return;
    wchar_t cls[128]{};GetClassNameW(target,cls,128);
    if(!wcscmp(cls,L"ConsoleWindowClass")||!wcscmp(cls,L"CASCADIA_HOSTING_WINDOW_CLASS"))return;
    SetForegroundWindow(target);
    for(int i=0;i<30&&(GetAsyncKeyState(VK_MENU)<0||GetAsyncKeyState(VK_CONTROL)<0);i++)Sleep(8);
    if(GetForegroundWindow()!=target||GetAsyncKeyState(VK_MENU)<0||GetAsyncKeyState(VK_CONTROL)<0)return;
    INPUT keys[4]={};
    for(int i=0;i<4;i++){keys[i].type=INPUT_KEYBOARD;keys[i].ki.wVk=i==0||i==3?VK_CONTROL:'V';keys[i].ki.dwFlags=i>=2?KEYEVENTF_KEYUP:0;}
    SendInput(4,keys,sizeof(INPUT));
}
// Keep screenshots entirely in memory. PNG size is measurable; the destination
// may choose the bitmap fallback and re-encode it in a different format.
static ClipEntry fitClipboardPNG(const ClipEntry& input,size_t limit){
    if(input.png.size()<=limit)return input;
    auto original=input.decode();
    int w=original->GetWidth(),h=original->GetHeight();
    size_t bytes=input.png.size();
    for(;;){
        double scale=clamp(.96*sqrt(double(limit)/bytes),.1,.94);
        require(max(w,h)>1,L"Target too small.");
        w=max(1,int(w*scale));h=max(1,int(h*scale));
        ClipEntry output;
        output.encode(resizePic(original,w,h));
        bytes=output.png.size();
        if(bytes<=limit)return output;
    }
}
static void compressScreenshot(HWND h,HWND target,const ClipEntry& input,bool paste){
    auto preset=compressionPreset(input.value+L"    PNG    "+sizeText(input.png.size()));
    size_t limit=size_t(number(preset,.001,100000)*1e6);
    auto result=fitClipboardPNG(input,limit);
    if(!paste){
        auto summary=(result.png.size()==input.png.size()?Str(L"Within limit    "):sizeText(input.png.size())+L"  >  ")+sizeText(result.png.size())+L"    "+result.value;
        int choice=Choices().choose(L"Compress",summary,{{L"Copy image",22},{L"Paste image",87},{L"Save PNG",21}});
        if(choice<0)return;
        if(choice==2){saveClip(result,{},L".png");return;}
        paste=choice==1;
    }
    result.copy(h);
    if(paste)pasteResult(target);
}
struct CompressSource:Choices{
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_KEYDOWN&&w=='V'&&GetKeyState(VK_CONTROL)<0){click(0);return 0;}
        return Choices::message(m,w,l);
    }
};
static void standaloneCompress(HWND h,HWND target){
    int src=CompressSource().choose(L"Compress",L"Image, video or audio",{{L"From clipboard    Ctrl+V",22},{L"Choose files",82}});
    if(src<0)return;
    Items paths;
    if(src==0){
        paths=clipboardFiles(h);
        if(paths.empty()){
            ClipEntry item;
            require(item.read(h)&&item.thumb,L"Copy an image or media files first.");
            compressScreenshot(h,target,item,false);return;
        }
    }else paths=pick();
    if(paths.empty())return;
    for(auto& p:paths){
        auto type=matchesType(p);
        require(type==L"Images"||type==L"Audio"||type==L"Video",L"Choose images, video or audio.");
    }
    ConvertPanel().start(paths,L"Compress");
}
static Str translationURL(const Str& input,const Str& target){
    Str url=L"https://translate.google.com/?sl=auto&tl="+target+L"&op=translate&text=";
    static constexpr wchar_t hex[]=L"0123456789ABCDEF";
    for(unsigned char c:utf8(input)){
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~')url+=c;
        else{url+=L'%';url+=hex[c>>4];url+=hex[c&15];}
    }
    return url;
}
#include "GoogleLanguages.hpp"
struct OnlineTarget:ToolView{
    Str toolName(int id)override{return id==cursor?L"Choose language (Enter)":L"";}
    Str query;
    vector<int> matches;
    static constexpr int visible=8;
    int cursor=0,top=0,selected=-1;
    void filter(){
        matches.clear();cursor=top=0;
        auto key=lower(query);
        for(int i=0;i<int(size(googleTargets));++i){
            auto& t=googleTargets[i];
            auto name=lower(t.name),code=lower(t.code);
            if(key.empty()||name.find(key)==0)matches.push_back(i);
            else if(code==key)matches.insert(matches.begin(),i);
        }
        if(!key.empty())for(int i=0;i<int(size(googleTargets));++i){
            auto& t=googleTargets[i];
            auto name=lower(t.name);
            if(name.find(key)!=Str::npos&&name.find(key)!=0&&lower(t.code)!=key)matches.push_back(i);
        }
        repaint();
    }
    void draw(Graphics& g)override{
        text(g,L"Choose a Google Translate language",{18,4,W-36,30},14,muted);
        text(g,query.empty()?L"Search languages":query,{18,36,W-36,36},16,query.empty()?muted:ink);
        Pen rule(tint,1);g.DrawLine(&rule,18,73,W-18,73);
        int n=int(matches.size());
        if(!n)text(g,L"No languages found",{18,83,W-36,38},14,muted);
        for(int j=top;j<min(n,top+visible);++j){
            Rect row(10,81+(j-top)*36,W-20,36);
            auto& t=googleTargets[matches[j]];
            text(g,t.name,{18,row.Y,W-100,36},15,j==cursor?tint:ink,j==cursor);
            text(g,t.code,{W-79,row.Y,60,36},13,muted,false,true);
            hits.emplace_back(row,j);
        }
        if(n>visible){
            int len=max(18,288*visible/n);
            roundBox(g,{W-7,81+(288-len)*top/(n-visible),3,len},1,muted);
        }
    }
    void click(int id)override{
        if(id>=0&&id<int(matches.size())){selected=matches[id];close();}
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        track(m,l,w);
        int n=int(matches.size());
        if(m==WM_MOUSEWHEEL){
            int next=clamp(top-3*wheelSteps(w),0,max(0,n-visible));
            if(next!=top){top=next;cursor=clamp(cursor,top,top+visible-1);repaint();}
            return 0;
        }
        if(m==WM_MOUSEMOVE){
            int i=hit(GET_X_LPARAM(l),GET_Y_LPARAM(l));
            if(i>=0&&i<n&&i!=cursor){cursor=i;repaint();}
        }
        if(m==WM_KEYDOWN){
            if(w==VK_ESCAPE&&!query.empty()){query.clear();filter();return 0;}
            if(w==VK_RETURN){click(cursor);return 0;}
            if(n&&(w==VK_DOWN||w==VK_UP)){
                cursor=clamp(cursor+(w==VK_UP?-1:1),0,n-1);
                top=clamp(top,max(0,cursor-visible+1),cursor);repaint();return 0;
            }
        }
        if(m==WM_CHAR){
            if(w==8&&!query.empty())query.pop_back();
            else if(w>=32&&w!=127&&query.size()<36)query+=wchar_t(w);
            else return 0;
            filter();return 0;
        }
        return View::message(m,w,l);
    }
    int choose(){filter();create(L"Kitski Google Translate",360,380);loop();return selected;}
};
static bool translateOnline(const Str& input,int target){
    require(!input.empty(),L"No text recognized.");
    require(input.size()<=5000,L"Choose a shorter passage.");
    if(target<0||target>=int(size(googleTargets)))return false;
    auto url=translationURL(input,googleTargets[target].code);
    require(url.size()<30000,L"Choose a shorter passage.");
    require((INT_PTR)ShellExecuteW(nullptr,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32,L"Could not open the browser.");
    return true;
}
#include "Translation.hpp"
static Path importShelfClip(const ClipEntry& item,Path dir){
    return saveClip(item,dir,item.thumb?L".png":L".txt");
}
static void cropClip(const ClipEntry& item){
    Temp temp;auto path=temp.root/L"Clipboard.png";savePic(item.decode(),path);
    ConvertPanel panel;panel.clipSource=true;panel.start({path},L"Crop");
}
static void smartPaste(HWND h,HWND target,Path directory={}){
    auto files=clipboardFiles(h);
    Choices menu;
    if(!files.empty()){
        auto type=matchesType(files.front());
        bool same=all_of(files.begin(),files.end(),[&](auto& f){return matchesType(f)==type;});
        vector<pair<Str,int>> rows={{L"Add to shelf",83},{L"ZIP",21},{L"Rename",Type}};
        if(same&&type==L"Images")rows.push_back({L"Combine into PDF",22});
        if(same&&type==L"PDF"&&files.size()>1)rows.push_back({L"Merge PDFs",22});
        int quick=int(rows.size());rows.emplace_back(L"Quick actions",160);
        int op=menu.choose(L"Smart Paste",to_wstring(files.size())+L" files",rows);
        if(op==quick){Actions::start(L"QuickActions",files,h);return;}
        if(op==0)park(files);if(op==1)ConvertPanel().start(files,L"ZIP");if(op==2)Batch().start(files);
        if(op==3)ConvertPanel().start(files,type==L"PDF"?L"Merge":L"PDF");return;
    }
    ClipEntry item;require(item.read(h),L"Clipboard empty or excluded.");
    auto save=[&](Str ext){
        auto folder=directory;
        if(folder.empty()){auto current=explorerFiles(target,true);if(!current.empty())folder=current.front();}
        auto path=saveClip(item,folder,ext);if(!path.empty())revealFile(path);
    };
    if(!directory.empty()){save(item.thumb?L".png":L".txt");return;}
    if(item.thumb){
        int id=menu.choose(L"Smart Paste",item.value,{{L"Compress and paste",96},{L"Save PNG",21},{L"Paste recognized text",90},{L"Resize and paste",96},{L"Compress to JPEG",21},{L"Pin reference",20},{L"Copy QR contents",91},{L"Translate",99},{L"Crop",96}});
        if(id<0)return;
        if(id==8){cropClip(item);return;}
        if(id==0){compressScreenshot(h,target,item,true);return;}
        --id;
        if(id==0){save(L".png");return;}
        auto pic=item.decode();
        if(id==1){Vision::copyOCR(h,pic);pasteResult(target);}
        if(id==2){
            auto w=int(number(Prompt().ask(L"Width in pixels",L"1280"),1,16384));
            auto height=max(1,int(round(double(w)*pic->GetHeight()/pic->GetWidth())));
            require(height<=16384&&uint64_t(w)*height<=40000000,L"Choose a smaller width.");
            copyPic(h,resizePic(pic,w,height));pasteResult(target);
        }
        if(id==3){
            Temp temp;auto path=temp.root/L"Clipboard.jpg";
            jpegTarget(pic,path,uint64_t(number(Prompt().ask(L"Maximum MB",L"1"),.001,1000)*1e6));
            auto folder=pick(true);if(!folder.empty()){auto dst=available(folder.front()/L"Clipboard.jpg");fs::copy_file(path,dst);revealFile(dst);}
        }
        if(id==4)pinHere(pic);
        if(id==5)copyText(h,Vision::scan(pic));
        if(id==6)Translation().start(Vision::read(pic),target);
        return;
    }
    auto s=item.value;auto colour=parseColour(s);menu.swatch=colour;
    bool link=(lower(s).rfind(L"https://",0)==0||lower(s).rfind(L"http://",0)==0)&&s.find_first_of(L"\r\n ")==Str::npos;
    auto start=s.find_first_not_of(L" \t\r\n");bool json=start!=Str::npos&&(s[start]=='{'||s[start]=='[');
    vector<pair<Str,int>> rows;vector<function<Str()>> results;
    auto option=[&](Str label,int symbol,function<Str()> fn){rows.emplace_back(label,symbol);results.push_back(fn);};
    if(colour)for(int i=0;i<3;i++)option(colourString(*colour,i),22,[&,i]{return colourString(*colour,i);});
    else if(link){
        option(L"Paste clean link",92,[&]{return cleanURL(s);});
        if(baseURL(s)!=s)option(L"Paste base URL",Type,[&]{return baseURL(s);});
        option(L"Paste domain",Type,[&]{auto i=s.find(L"://")+3;auto host=s.substr(i,s.find_first_of(L"/?#",i)-i);return host.substr(host.rfind('@')+1);});
    }else if(json){
        for(int i:{2,-1})option(i==2?L"Paste formatted JSON":L"Paste compact JSON",Type,[&,i]{return wide(nlohmann::ordered_json::parse(utf8(s)).dump(i));});
    }else{
        option(L"Paste uppercase",Type,[&]{Str v=s;CharUpperBuffW(v.data(),DWORD(v.size()));return v;});
        option(L"Paste lowercase",Type,[&]{return lower(s);});
        option(L"Paste unique lines",22,[&]{return uniqueLines(s);});
    }
    option(L"Paste plain text",22,[&]{return s;});
    int base=rows.size();rows.push_back({L"Make QR",91});rows.push_back({L"Save TXT",21});rows.push_back({json?L"Save JSON":L"Save Markdown",21});
    if(link)rows.push_back({L"Download media",21});
    else if(json)rows.push_back({L"Validate JSON",87});
    else if(!link&&!colour){rows.push_back({L"Translate",99});rows.push_back({L"Word count",Type});}
    int tools=int(rows.size());rows.emplace_back(L"Text tools",Type);
    int n=menu.choose(L"Smart Paste",colour?L"Colour":link?L"Link":json?L"JSON":L"Text",rows);
    if(n==tools){Actions::textTools(h);return;}
    if(n<0)return;
    if(n<base){auto result=results[n]();copyText(h,result);pasteResult(target);}
    else if(n==base)QRCard().start(s);
    else if(n==base+1)save(L".txt");
    else if(n==base+2){if(json)require(nlohmann::json::accept(utf8(s)),L"Invalid JSON.");save(json?L".json":L".md");}
    else if(link&&n==base+3)VideoDownload::start(s);
    else if(!json&&n==base+3)Translation().start({s},target);
    else if(!json){wistringstream in(s);Str word;int n=0;while(in>>word)n++;report(to_wstring(n)+L" words, "+to_wstring(s.size())+L" characters");}
    else report(nlohmann::json::accept(utf8(s))?L"Valid JSON":L"Invalid JSON");
}
