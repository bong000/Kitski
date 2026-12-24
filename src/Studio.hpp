#pragma once
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include <windows.h>
#include "IconCorners.hpp"
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <dwmapi.h>
#include <commctrl.h>
#include <bcrypt.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <functional>
#include <memory>
#include <atomic>
#include <chrono>
#include <thread>
#include <map>
#include <vector>
#include <string>
#include <cmath>
#include <iomanip>
#include <set>
using namespace Gdiplus;
using namespace std;
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
using Path=fs::path;
using Items=vector<Path>;
using Pic=shared_ptr<Bitmap>;
using Str=wstring;
static Path home;
static HINSTANCE instance;
static bool quitting;
static void require(bool ok,Str msg){if(!ok)throw msg;}
static Str wide(const string& s){
    int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);Str out(n,0);
    MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),out.data(),n);return out;
}
static string utf8(const Str& s){
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);string out(n,0);
    WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),out.data(),n,nullptr,nullptr);return out;
}
static Str lower(Str s){CharLowerBuffW(s.data(),DWORD(s.size()));return s;}
static Str sizeText(uint64_t n){
    wostringstream o;o<<fixed<<setprecision(2);
    if(n>=1000000)o<<n/1.e6<<L" MB";else if(n>=1000)o<<n/1000.<<L" KB";else o<<n<<L" B";return o.str();
}
static Str readText(const Path& p,size_t cap=4000000){
    ifstream file(p,ios::binary);require(bool(file),L"Cannot read "+p.wstring());
    string data(min<size_t>(cap,fs::file_size(p)),0);file.read(data.data(),data.size());data.resize(file.gcount());
    if(data.substr(0,3)=="\xef\xbb\xbf")data.erase(0,3);
    if(data.substr(0,2)=="\xff\xfe")return Str((const wchar_t*)(data.data()+2),(data.size()-2)/2);
    return wide(data);
}
static void writeText(Path p,const Str& s){
    ofstream file(p,ios::binary);file<<utf8(s);file.close();require(bool(file),L"Could not write "+p.wstring());
}
struct Temp {
    Path root;
    explicit Temp(Path base=fs::temp_directory_path()){
        GUID id;CoCreateGuid(&id);wchar_t s[48];StringFromGUID2(id,s,48);
        root=base/(Str(L"Oryn-")+s);require(fs::create_directory(root),L"Cannot create work folder.");
    }
    Temp(const Temp&)=delete;
    // Walk each scratch entry once. Extended Win32 paths also cover deeply
    // nested LibreOffice profiles on systems with the legacy path limit.
    static void clean(const Str& dir,int depth=0){
        DWORD attr=GetFileAttributesW(dir.c_str());
        if(attr==INVALID_FILE_ATTRIBUTES||depth>128)return;
        if(!(attr&FILE_ATTRIBUTE_REPARSE_POINT)){
            WIN32_FIND_DATAW item{};
            HANDLE search=FindFirstFileW((dir+L"\\*").c_str(),&item);
            if(search!=INVALID_HANDLE_VALUE){
                struct Guard{HANDLE handle;~Guard(){FindClose(handle);}} guard{search};
                do{
                    if(!wcscmp(item.cFileName,L".")||!wcscmp(item.cFileName,L".."))continue;
                    auto path=dir+L"\\"+item.cFileName;
                    if(item.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)clean(path,depth+1);
                    else DeleteFileW(path.c_str());
                }while(FindNextFileW(search,&item));
            }
        }
        RemoveDirectoryW(dir.c_str());
    }
    ~Temp(){
        try{
            auto path=fs::absolute(root).lexically_normal().wstring();
            if(root.filename().wstring().rfind(L"Oryn-{",0)!=0)return;
            if(path.size()>2&&path[1]==L':'&&path[2]==L'\\')path=L"\\\\?\\"+path;
            clean(path);
        }catch(...){}
    }
};
static Path available(Path path){
    auto p=path;
    for(int i=2;fs::exists(p);i++)p=path.parent_path()/(path.stem().wstring()+L" ("+to_wstring(i)+L")"+path.extension().wstring());
    return p;
}
static Pic canvas(int w,int h){
    require(w>0&&h>0&&int64_t(w)*h<=125000000,L"Image dimensions outside supported range.");
    Pic b(new Bitmap(w,h,PixelFormat32bppARGB));require(b->GetLastStatus()==Ok,L"Out of image memory.");return b;
}
static Pic crop(const Pic& p,Rect r){
    Pic out(p->Clone(r,PixelFormat32bppARGB));require(out&&out->GetLastStatus()==Ok,L"Invalid selection.");return out;
}
static void savePic(const Pic& b,Path dst,int q=94){
    Str ext=lower(dst.extension().wstring());
    Str mime=ext==L".jpg"||ext==L".jpeg"?L"image/jpeg":ext==L".bmp"?L"image/bmp":ext==L".tiff"?L"image/tiff":L"image/png";
    UINT n,len;GetImageEncodersSize(&n,&len);vector<BYTE> bytes(len);
    auto codecs=(ImageCodecInfo*)bytes.data();GetImageEncoders(n,len,codecs);
    EncoderParameters params={};params.Count=1;auto& a=params.Parameter[0];a.Guid=EncoderQuality;a.Type=EncoderParameterValueTypeLong;a.NumberOfValues=1;a.Value=&q;
    for(UINT i=0;i<n;i++)if(codecs[i].MimeType==mime){
        require(b->Save(dst.c_str(),&codecs[i].Clsid,mime==L"image/jpeg"?&params:nullptr)==Ok,L"Couldn't save "+dst.wstring());return;
    }
    throw Str(L"Image codec unavailable");
}
static Pic resizePic(Pic p,int w,int h,bool flat=false){
    auto b=canvas(w,h);Graphics g(b.get());if(flat)g.Clear(Color::White);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);g.SetPixelOffsetMode(PixelOffsetModeHalf);
    ImageAttributes attrs;attrs.SetWrapMode(WrapModeTileFlipXY);
    g.DrawImage(p.get(),Rect(0,0,w,h),0,0,p->GetWidth(),p->GetHeight(),UnitPixel,&attrs);return b;
}
static void fit(Graphics& g,Pic p,Rect r,bool enlarge=true){
    if(!p||r.Width<=0||r.Height<=0)return;
    double scale=min(double(r.Width)/p->GetWidth(),double(r.Height)/p->GetHeight());if(!enlarge)scale=min(scale,1.);
    int w=int(scale*p->GetWidth()),h=int(scale*p->GetHeight());
    g.DrawImage(p.get(),r.X+(r.Width-w)/2,r.Y+(r.Height-h)/2,w,h);
}
static Items pick(bool folder=false,bool signature=false,LPCWSTR title=nullptr,HWND owner=nullptr){
    ComPtr<IFileOpenDialog> dialog;
    require(SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog))),L"Cannot open file picker.");
    if(title)dialog->SetTitle(title);
    if(signature){
        COMDLG_FILTERSPEC filter{L"Signature images",L"*.png;*.jpg;*.jpeg;*.bmp;*.tif;*.tiff;*.webp;*.svg"};
        dialog->SetFileTypes(1,&filter);
    }
    dialog->SetOptions(FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|(folder?FOS_PICKFOLDERS:(signature?FOS_DONTADDTORECENT:FOS_ALLOWMULTISELECT)|FOS_FILEMUSTEXIST));
    Items result;ComPtr<IShellItemArray> arr;
    HRESULT status=dialog->Show(owner?owner:GetActiveWindow());
    if(status==HRESULT_FROM_WIN32(ERROR_CANCELLED))return result;
    require(status==S_OK&&SUCCEEDED(dialog->GetResults(&arr)),L"Could not open the selection. Try another folder.");
    DWORD n=0;arr->GetCount(&n);
    for(DWORD i=0;i<n;i++){
        ComPtr<IShellItem> item;PWSTR path=nullptr;
        if(SUCCEEDED(arr->GetItemAt(i,&item))&&SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&path))){result.emplace_back(path);CoTaskMemFree(path);}
    }
    return result;
}
static void revealFile(Path p){
    auto id=ILCreateFromPathW(p.c_str());
    if(id){auto hr=SHOpenFolderAndSelectItems(id,0,nullptr,0);ILFree(id);if(SUCCEEDED(hr))return;}
    ShellExecuteW(nullptr,L"open",p.parent_path().c_str(),nullptr,nullptr,SW_SHOWNORMAL);
}
static HGLOBAL clipBlock(const void* bytes,size_t size){
    auto mem=GlobalAlloc(GMEM_MOVEABLE,size);auto out=mem?GlobalLock(mem):nullptr;
    if(!out){if(mem)GlobalFree(mem);throw Str(L"Not enough memory.");}
    memcpy(out,bytes,size);GlobalUnlock(mem);return mem;
}
static void clipboard(HWND owner,UINT type,const void* bytes,size_t size,const vector<BYTE>* png=nullptr,bool sensitive=false){
    auto mem=clipBlock(bytes,size);HGLOBAL encoded=nullptr;
    if(png){try{encoded=clipBlock(png->data(),png->size());}catch(...){GlobalFree(mem);throw;}}
    bool success=false;
    if(OpenClipboard(owner)){
        success=EmptyClipboard();
        if(success&&sensitive){
            for(auto key:{L"CanIncludeInClipboardHistory",L"CanUploadToCloudClipboard",L"ExcludeClipboardContentFromMonitorProcessing"}){
                auto flag=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(DWORD));
                if(!flag||!SetClipboardData(RegisterClipboardFormatW(key),flag)){
                    if(flag)GlobalFree(flag);success=false;break;
                }
            }
        }
        success=success&&SetClipboardData(type,mem);
        if(success&&encoded&&SetClipboardData(RegisterClipboardFormatW(L"PNG"),encoded))encoded=nullptr;
        CloseClipboard();
    }
    if(encoded)GlobalFree(encoded);
    if(!success){GlobalFree(mem);throw Str(L"Clipboard busy. Try again.");}
}
static void copyText(HWND h,const Str& s){clipboard(h,CF_UNICODETEXT,s.c_str(),(s.size()+1)*2);}
static void copyPic(HWND owner,Pic pic,const vector<BYTE>* png=nullptr,bool sensitive=false){
    int w=pic->GetWidth(),h=pic->GetHeight();vector<BYTE> bytes(sizeof(BITMAPINFOHEADER)+size_t(w)*h*4);
    auto& head=*(BITMAPINFOHEADER*)bytes.data();head={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
    BitmapData data;Rect r(0,0,w,h);require(pic->LockBits(&r,ImageLockModeRead,PixelFormat32bppARGB,&data)==Ok,L"Could not copy pixels.");
    for(int y=0;y<h;y++)memcpy(bytes.data()+sizeof(head)+size_t(w)*4*y,(BYTE*)data.Scan0+data.Stride*y,w*4);
    pic->UnlockBits(&data);clipboard(owner,CF_DIB,bytes.data(),bytes.size(),png,sensitive);
}
#include "Notice.hpp"
#include "ComponentOffer.hpp"
static void report(Str s){if(!Components::offer(s))Notice::show(s);}
template<class Fn> void safe(Fn f){
    try{f();}catch(const Str& s){if(!s.empty())report(s);}catch(const exception& e){report(wide(e.what()));}catch(...){report(L"Could not complete that operation.");}
}
static thread_local Color bg(255,27,28,32),panel(255,40,42,48),muted(255,178,182,192),ink(255,248,248,250),tint(255,124,207,255);
// Use the same quadratic corners as the ring. GDI+ takes cubic controls.
template<size_t N>
static void softGlyph(Graphics& g,Pen& pen,const Point (&points)[N],bool closed=false,float radius=2.8f){
    struct XY {float x,y;};
    auto at=[&](size_t i){return XY{float(points[i].X),float(points[i].Y)};};
    GraphicsPath path;
    XY previous{};
    for(size_t i=0;i<N;i++){
        auto p=at(i);
        auto turn=closed||(i&&i+1<N)?IconCorners::bend(at((i+N-1)%N),p,at((i+1)%N),radius):IconCorners::Turn<XY>{p,p};
        XY a=turn.in,b=turn.out;
        if(i)path.AddLine(previous.x,previous.y,a.x,a.y);
        if(a.x!=b.x||a.y!=b.y)
            path.AddBezier(a.x,a.y,(a.x+2*p.x)/3,(a.y+2*p.y)/3,(b.x+2*p.x)/3,(b.y+2*p.y)/3,b.x,b.y);
        previous=b;
    }
    if(closed)path.CloseFigure();
    g.DrawPath(&pen,&path);
}
static void glyphBox(Graphics& g,Pen& pen,int x,int y,int w,int h){
    softGlyph(g,pen,{{x,y},{x+w,y},{x+w,y+h},{x,y+h}},true);
}
static void roundBox(Graphics& g,Rect r,int radius,Color c){
    int d=min(2*radius,min(r.Width,r.Height));if(d<=0)return;
    GraphicsPath p;p.AddArc(r.X,r.Y,d,d,180,90);p.AddArc(r.GetRight()-d,r.Y,d,d,270,90);
    p.AddArc(r.GetRight()-d,r.GetBottom()-d,d,d,0,90);p.AddArc(r.X,r.GetBottom()-d,d,d,90,90);p.CloseFigure();
    SolidBrush b(c);g.FillPath(&b,&p);
}
#include "Typography.hpp"
static void text(Graphics& g,const Str& s,Rect r,float size=14,Color c=ink,bool bold=false,bool center=false,bool wrap=false){
    if(s.empty()||r.Width<=0||r.Height<=0)return;
    if(typography&&g.IsVisible(r)){
        auto line=typography->layout(s,size,r.Width,r.Height,bold,center,wrap,Typography::rightToLeft(s));
        // Avoid rasterizing the unused width of short labels in wide lists.
        if(line&&!center&&!wrap&&r.Width>320&&line->GetReadingDirection()==DWRITE_READING_DIRECTION_LEFT_TO_RIGHT){
            DWRITE_TEXT_METRICS m{};
            if(SUCCEEDED(line->GetMetrics(&m))&&m.width+size<r.Width)
                r.Width=int(ceil(m.width+size));
        }
        if(typography->draw(g,line.Get(),r,c))return;
    }else if(typography)return;
    Font font(bold?L"Segoe UI Semibold":L"Segoe UI",size,FontStyleRegular,UnitPixel);SolidBrush b(c);StringFormat fmt;
    fmt.SetAlignment(center?StringAlignmentCenter:StringAlignmentNear);fmt.SetLineAlignment(wrap?StringAlignmentNear:StringAlignmentCenter);
    if(!wrap)fmt.SetFormatFlags(StringFormatFlagsNoWrap);fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    g.DrawString(s.c_str(),int(s.size()),&font,RectF(float(r.X),float(r.Y),float(r.Width),float(r.Height)),&fmt,&b);
}
#include "Flow.hpp"
#include "ShortcutTip.hpp"
#include "OrynMenu.hpp"
// Colors are scoped to a paint, so media and nested dark overlays keep their contrast.
static bool nestedMessage(MSG& msg){
    int r=GetMessageW(&msg,nullptr,0,0);
    if(!r)PostQuitMessage(int(msg.wParam));
    return r>0;
}
static void ownedRegion(HWND h,HRGN r,BOOL paint){
    if(r&&!SetWindowRgn(h,r,paint))DeleteObject(r);
}
static int displayDpi(HMONITOR monitor){
    using Query=HRESULT(WINAPI*)(HMONITOR,int,UINT*,UINT*);
    static auto query=(Query)GetProcAddress(LoadLibraryExW(L"shcore.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32),"GetDpiForMonitor");
    UINT x=96,y=96;return query&&SUCCEEDED(query(monitor,0,&x,&y))?int(x):96;
}
struct PaintPalette {
    Color old[5]{bg,panel,muted,ink,tint};
    explicit PaintPalette(bool light,Appearance setting){
        if(light){
            bg=Color(255,245,248,252);panel=Color(255,217,225,235);
            muted=Color(255,62,72,87);ink=Color(255,19,28,42);tint=Color(255,0,79,153);
        }else{
            bg=Color(255,27,28,32);panel=Color(255,40,42,48);
            muted=Color(255,190,196,206);ink=Color(255,248,248,250);tint=Color(255,148,215,255);
        }
        tint=Color(0xff000000u|setting.accent(light));
        // Preserve custom hues while keeping small accent marks legible.
        if(setting.hue==8){
            int y=(54*tint.GetR()+183*tint.GetG()+19*tint.GetB())>>8;
            if(light?y>112:y<160){
                auto adjust=[&](int c){return light?c*112/y:255-(255-c)*95/(255-y);};
                tint=Color(255,adjust(tint.GetR()),adjust(tint.GetG()),adjust(tint.GetB()));
            }
        }
    }
    ~PaintPalette(){bg=old[0];panel=old[1];muted=old[2];ink=old[3];tint=old[4];}
};
struct View {
    Flow flow;
    int header=0,capHot=0;
    bool light=false,glass=false,sheet=false,sizable=false,dirty=true;
    bool moving=false;
    Flow::Placement placement;
    int minimumWidth=400,minimumHeight=200;
    Appearance look;
    HBITMAP frameBmp=nullptr;
    int frameW=0,frameH=0;
    int bufferW=0,bufferH=0;
    void* framePixels=nullptr;
    int paintTop=0,paintBottom=0;
    int viewDpi=96,corner=0;
    PointF remainder{};
    PointF precise(Point p)const{
        return {p.X+remainder.X,p.Y+remainder.Y};
    }
    LPARAM logicalMouse(LPARAM l){
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
        int a=logical(x),b=logical(y);
        remainder={x*96.f/viewDpi-a,y*96.f/viewDpi-b};
        return MAKELPARAM(a,b);
    }
    bool scaled=false;
    int px(int dip)const{return MulDiv(dip,viewDpi,96);}
    int logical(int device)const{return MulDiv(device,96,viewDpi);}
    void rounded(int diameter){
        corner=diameter;
        ownedRegion(h,CreateRoundRectRgn(0,0,px(W)+1,px(H+header)+1,px(corner),px(corner)),FALSE);
    }
    HFONT dpiFont=nullptr;
    void changeDpi(int dpi,RECT suggested){
        int prior=viewDpi;
        if(prior==dpi)return;
        viewDpi=dpi;remainder={};discardFrame();dirty=true;
        HFONT next=nullptr;
        for(HWND child=GetWindow(h,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
            wchar_t name[32]{};GetClassNameW(child,name,32);if(_wcsicmp(name,L"EDIT"))continue;
            RECT b;GetWindowRect(child,&b);MapWindowPoints(nullptr,h,(POINT*)&b,2);
            MoveWindow(child,MulDiv(b.left,dpi,prior),MulDiv(b.top,dpi,prior),MulDiv(b.right-b.left,dpi,prior),MulDiv(b.bottom-b.top,dpi,prior),TRUE);
            if(!next)next=CreateFontW(-px(16),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
            if(next)SendMessageW(child,WM_SETFONT,(WPARAM)next,TRUE);
        }
        if(next){if(dpiFont)DeleteObject(dpiFont);dpiFont=next;}
        SetWindowPos(h,nullptr,suggested.left,suggested.top,px(W),px(H+header),SWP_NOACTIVATE|SWP_NOZORDER);
        if(corner)rounded(corner);
        repaint();
    }
    void discardFrame(){if(frameBmp)DeleteObject(frameBmp);frameBmp=nullptr;}
    bool opaqueEditor=false;
    void theme(){
        look=Appearance::read();light=Flow::light(look);
        // Native GDI edit controls cannot inherit the alpha of the surrounding sheet.
        if(opaqueEditor)look.reduced=true;
        glass=Flow::material(h,look,header!=0);repaint();
    }
    Color surface(){
        auto alpha=BYTE(look.surfaceAlpha(light,glass)*255+.5f);
        return Color((DWORD(alpha)<<24)|look.surfaceRGB(light));
    }
    void caption(Graphics& g){
        if(!header)return;
        Pen line(Color(105,muted.GetR(),muted.GetG(),muted.GetB()),2);line.SetStartCap(LineCapRound);line.SetEndCap(LineCapRound);
        g.DrawLine(&line,W/2-14,15,W/2+14,15);
        for(int i=1;i<=(sizable?3:2);++i){
            int x=W-19-(i-1)*32;
            if(capHot==i)roundBox(g,{x-14,3,28,24},5,i==1?Color(210,186,48,60):Color(30,255,255,255));
            Pen pen(i==capHot?ink:muted,1.35f);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
            if(i==1){g.DrawLine(&pen,x-4,11,x+4,19);g.DrawLine(&pen,x+4,11,x-4,19);}
            else if(i==2&&sizable)glyphBox(g,pen,x-4,11,8,8);
            else g.DrawLine(&pen,x-5,15,x+5,15);
        }
    }
    // GDI+ bilinear upscaling can switch to a much slower path at 1:1.
    // Sample just the visible area into the existing premultiplied sheet DIB.
#if defined(__GNUC__) && !defined(__clang__)
    __attribute__((optimize("O3")))
#endif
    bool fastPreview(Graphics& g,Bitmap& src,Rect dest,Rect area,Color background){
        if(!framePixels||paintBottom<=paintTop||!sheet)return false;
        int x0=px(dest.X),y0=px(header+dest.Y);
        int dw=px(dest.Width),dh=px(dest.Height),sw=src.GetWidth(),sh=src.GetHeight();
        if(dw<=0||dh<=0||sw<=0||sh<=0||int64_t(sw)*sh>2400000)return false;
        int left=max(0,x0),right=min({bufferW,px(area.Width),x0+dw});
        int top=max({paintTop,px(header),y0}),bottom=min({paintBottom,px(header+area.Height),y0+dh});
        if(left>=right||top>=bottom)return true;
        struct Sample{int a,b;unsigned f;};
        auto axis=[](int k,int len,int source){
            double pos=clamp((k+.5)*source/len-.5,0.,double(source-1));
            int a=int(pos);
            return Sample{a,min(a+1,source-1),unsigned((pos-a)*256)};
        };
        vector<Sample> columns(right-left);
        for(int x=left;x<right;x++)columns[x-left]=axis(x-x0,dw,sw);
        BitmapData read{};
        Rect bounds(0,0,sw,sh);
        if(src.LockBits(&bounds,ImageLockModeRead,PixelFormat32bppPARGB,&read)!=Ok)return false;
        g.Flush(FlushIntentionSync);
        auto mix=[](DWORD a,DWORD b,unsigned t){
            constexpr DWORD mask=0x00ff00ff;
            unsigned s=256-t;
            DWORD rb=((a&mask)*s+(b&mask)*t+0x00800080)>>8;
            DWORD ga=((a>>8&mask)*s+(b>>8&mask)*t+0x00800080);
            return (rb&mask)|(ga&0xff00ff00);
        };
        DWORD bg=background.GetValue();
        for(int y=top;y<bottom;++y){
            auto row=axis(y-y0,dh,sh);
            auto a=(DWORD*)((BYTE*)read.Scan0+ptrdiff_t(row.a)*read.Stride);
            auto b=(DWORD*)((BYTE*)read.Scan0+ptrdiff_t(row.b)*read.Stride);
            auto out=(DWORD*)framePixels+size_t(y-paintTop)*bufferW+left;
            for(auto col:columns){
                // Most of a signature is transparent. Flat pixels also dominate
                // document previews. Bilinear filtering cannot change either.
                DWORD c=a[col.a],r=a[col.b],d=b[col.a],q=b[col.b];
                if((c|r|d|q)==0){*out++=bg|0xff000000;continue;}
                if(c!=r||c!=d||c!=q)c=mix(mix(c,r,col.f),mix(d,q,col.f),row.f);
                unsigned alpha=c>>24;
                if(alpha<255)c=(c+mix(0,bg,256-alpha-(alpha>>7)))|0xff000000;
                *out++=c;
            }
        }
        src.UnlockBits(&read);return true;
    }
    void paintSheet(HDC screen){
        int total=px(H+header),wide=px(W);
        RECT invalid{};GetClipBox(screen,&invalid);
        bool captionOnly=header&&!animating&&!moving&&invalid.bottom<=px(header);
        // Partial paints use physical rows; cached move/animation frames stay complete.
        int start=animating||moving||invalid.top<px(header)?0:clamp(int(invalid.top),0,total);
        int rows=(animating||moving?total:clamp(int(invalid.bottom),start,total))-start;
        if(captionOnly)start=0,rows=px(header);
        if(rows<=0)return;
        // Grow in small blocks during the native sizing loop. Keep the last
        // rendered dimensions separate so an exposed frame can just be blitted.
        bool redraw=dirty||wide!=frameW||total!=frameH;
        if(frameBmp&&((!animating&&!moving&&redraw)||wide>bufferW||rows>bufferH))discardFrame();
        auto dc=CreateCompatibleDC(screen);
        if(!frameBmp){
            bufferW=moving?(wide+63)&~63:wide;
            bufferH=moving?(rows+63)&~63:rows;
            BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),bufferW,-bufferH,1,32,BI_RGB};
            frameBmp=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&framePixels,nullptr,0);
            if(!frameBmp){DeleteDC(dc);return;}
            redraw=true;
        }else if(redraw)GdiFlush();
        if(redraw){
            frameW=wide;frameH=total;dirty=false;
            paintTop=start;paintBottom=start+rows;
            Bitmap image(wide,rows,bufferW*4,PixelFormat32bppPARGB,(BYTE*)framePixels);
            Graphics g(&image);g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);g.Clear(surface());g.ScaleTransform(viewDpi/96.f,viewDpi/96.f);
            PaintPalette palette(light,look);
            if(start<px(header))caption(g);
            if(!captionOnly){g.TranslateTransform(0,float(header)-start*96.f/viewDpi);hits.clear();draw(g);}
            paintBottom=0;
        }
        auto old=SelectObject(dc,frameBmp);BitBlt(screen,0,start,wide,rows,dc,0,0,SRCCOPY);
        SelectObject(dc,old);DeleteDC(dc);
        if(!animating&&!moving)discardFrame();
    }
    HWND h=nullptr;int W=0,H=0,hover=-1;bool finished=false;
    vector<pair<Rect,int>> hits;
    virtual ~View(){discardFrame();if(h&&IsWindow(h))DestroyWindow(h);if(dpiFont)DeleteObject(dpiFont);}
    // Trackpads and precision wheels can send many small deltas per notch.
    int wheelRemainder=0;
    int wheelSteps(WPARAM w){
        wheelRemainder+=GET_WHEEL_DELTA_WPARAM(w);
        int steps=wheelRemainder/WHEEL_DELTA;
        wheelRemainder%=WHEEL_DELTA;
        return steps;
    }
    void repaint(){dirty=true;if(h)InvalidateRect(h,nullptr,FALSE);}
    virtual void repaintHover(int){repaint();}
    // Only invalidate the rows containing the old and new hover targets.
    void repaintRows(int previous){
        if(!h)return;
        for(int id:{previous,hover}){
            if(id<0)continue;
            bool found=false;
            for(auto& [box,key]:hits)if(key==id){
                RECT strip{0,px(header+box.Y-24),px(W),px(header+box.GetBottom()+24)};
                dirty=true;InvalidateRect(h,&strip,FALSE);found=true;
            }
            if(!found){repaint();return;}
        }
    }
    void repaintCaption(){
        RECT strip{0,0,px(W),px(header)};
        dirty=true;InvalidateRect(h,&strip,FALSE);
    }
    virtual int hit(int x,int y){for(auto it=hits.rbegin();it!=hits.rend();++it)if(it->first.Contains(x,y))return it->second;return -1;}
    void btn(Graphics& g,int id,Str title,Rect r,bool primary=false,bool active=false){
        hits.emplace_back(r,id);
        if(primary||look.highlight)roundBox(g,r,5,primary?(hover==id?Color(255,(tint.GetR()*3+ink.GetR())/4,(tint.GetG()*3+ink.GetG())/4,(tint.GetB()*3+ink.GetB())/4):tint):active?Color(64,tint.GetR(),tint.GetG(),tint.GetB()):Color(hover==id?38:16,ink.GetR(),ink.GetG(),ink.GetB()));
        bool bright=54*tint.GetR()+183*tint.GetG()+19*tint.GetB()>128*256;
        text(g,title,r,13,primary?Color(bright?0xff111214u:0xffffffffu):active||hover==id?tint:ink,primary,true);
    }
    virtual void draw(Graphics& g)=0;
    virtual void click(int id){}
    using Clock=std::chrono::steady_clock;
    Clock::time_point started,lastFrame{};
    bool refreshChanged=false;
    bool motion=false,closing=false,animating=false;
    float visibility=1,initial=0;
    POINT anchor{};
    int travel=6;
    bool shown=false,forceMotion=false,fadeIn=false;
    virtual void exitFrame(BYTE){}
    void finish(){finished=true;ShowWindow(h,SW_HIDE);}
    void endFadeIn(){
        SetWindowLongPtrW(h,GWL_EXSTYLE,GetWindowLongPtrW(h,GWL_EXSTYLE)&~WS_EX_LAYERED);
        BOOL off=FALSE;
        DwmSetWindowAttribute(h,DWMWA_TRANSITIONS_FORCEDISABLED,&off,sizeof off);
    }
    void frame(){
        if(!animating)return;
        lastFrame=Clock::now();
        float ms=std::chrono::duration<float,std::milli>(lastFrame-started).count();
        float t=min(1.f,ms/(sheet?(closing?116.f:fadeIn?130.f:162.f):(closing?90.f:140.f)));
        visibility=closing?initial*Flow::exitCurve(t):1-(1-t)*(1-t)*(1-t);
        BYTE opacity=BYTE(visibility*255+.5f);
        if(sheet&&!(header&&(closing||fadeIn)))flow.clip(h,anchor,visibility,closing);
        else SetLayeredWindowAttributes(h,0,opacity,LWA_ALPHA);
        if(!sheet&&travel)SetWindowPos(h,nullptr,anchor.x,anchor.y-int(round(travel*(1-visibility))),0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOACTIVATE);
        exitFrame(opacity);
        if(t>=1){
            KillTimer(h,6);animating=false;
            if(fadeIn&&!closing){
                // Return the settled panel to normal DWM glass and shell transitions.
                endFadeIn();
                RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            }
            discardFrame();
            if(closing)finish();
        }
    }
    void transition(bool exit){
        RECT r;GetWindowRect(h,&r);
        if(!animating)anchor={r.left,r.top};
        initial=visibility;closing=exit;animating=true;
        if(!exit&&fadeIn){
            if(!Flow::beginFade(h,0)){
                endFadeIn();
                animating=false;return;
            }
        }else if(exit&&sheet&&header){
            // Reverse a partial fade at its current opacity, without a bright frame.
            if(!fadeIn)initial=1;
            if(!Flow::beginFade(h,BYTE(initial*255+.5f))){KillTimer(h,6);animating=false;finish();return;}
            UpdateWindow(h);
        }
        started=Clock::now();
        if(!SetTimer(h,6,10,nullptr))started-=std::chrono::seconds(1);
        frame();
    }
    virtual void close(){
        if(closing||finished)return;
        if(motion&&shown&&!IsIconic(h))transition(true);else finish();
    }
    virtual LRESULT message(UINT m,WPARAM w,LPARAM l){
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
        if(m==WM_MOUSEMOVE){
            int id=hit(x,y);
            if(id!=hover){
                int previous=hover;hover=id;
                if(sheet&&id>=0){TRACKMOUSEEVENT e{sizeof e,TME_LEAVE,h,0};TrackMouseEvent(&e);}
                repaintHover(previous);
            }
            if(sheet&&id>=0)SetCursor(LoadCursor(nullptr,IDC_HAND));
            return 0;
        }
        if(sheet&&m==WM_MOUSELEAVE&&hover!=-1){int previous=hover;hover=-1;repaintHover(previous);return 0;}
        if(m==WM_LBUTTONUP){int id=hit(x,y);if(id>=0)click(id);return 0;}
        if(m==WM_CLOSE||(m==WM_KEYDOWN&&w==VK_ESCAPE)){close();return 0;}
        if(m==WM_SIZE){W=LOWORD(l);H=HIWORD(l);repaint();return 0;}
        if(m==WM_ERASEBKGND)return 1;
        if(m==WM_PAINT){
            PAINTSTRUCT ps;auto screen=BeginPaint(h,&ps);
            if(sheet&&W>0&&H>0)paintSheet(screen);else if(W>0&&H>0){
                auto dc=CreateCompatibleDC(screen);auto bmp=CreateCompatibleBitmap(screen,px(W),px(H));auto old=SelectObject(dc,bmp);
                {Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
                g.Clear(bg);g.ScaleTransform(viewDpi/96.f,viewDpi/96.f);hits.clear();draw(g);}
                BitBlt(screen,0,0,px(W),px(H),dc,0,0,SRCCOPY);SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
            }
            EndPaint(h,&ps);return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
    virtual void leaveTools(){}
    static LRESULT CALLBACK proc(HWND hwnd,UINT m,WPARAM w,LPARAM l){
        auto self=(View*)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
        if(m==WM_NCCREATE){self=(View*)((CREATESTRUCT*)l)->lpCreateParams;self->h=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)self);}
        if(!self)return DefWindowProcW(hwnd,m,w,l);
        ShortcutTip::event(hwnd,m);
        if(m==WM_DISPLAYCHANGE||m==WM_DPICHANGED||m==WM_EXITSIZEMOVE)self->refreshChanged=true;
        if(m==WM_DPICHANGED&&self->scaled){self->changeDpi(HIWORD(w),*(RECT*)l);return 0;}
        if(self->viewDpi!=96){
            if(m==WM_SIZE)l=MAKELPARAM(self->logical(LOWORD(l)),self->logical(HIWORD(l)));
            if(m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST&&m!=WM_MOUSEWHEEL&&m!=WM_MOUSEHWHEEL)
                l=self->logicalMouse(l);
        }
        if(m==WM_TIMER&&w==6){self->frame();return 0;}
        if(self->closing&&(m==WM_CLOSE||m==WM_KEYDOWN||(m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST)))return 0;
        if(self->animating&&!self->closing&&(m==WM_LBUTTONDOWN||m==WM_NCLBUTTONDOWN||m==WM_ENTERSIZEMOVE)){
            self->started-=std::chrono::seconds(1);self->frame();
        }
        if(!self->sheet&&(m==WM_THEMECHANGED||m==WM_SETTINGCHANGE||m==Protocol::RefreshTheme)){
            self->look=Appearance::read();self->light=Flow::light(self->look);self->glass=Flow::canBlur();self->repaint();
        }
        if(self->sheet){
            if(m==WM_GETMINMAXINFO&&self->placement.key){
                ((MINMAXINFO*)l)->ptMinTrackSize={self->px(self->minimumWidth),self->px(self->minimumHeight)};
                return 0;
            }
            if(m==WM_NCCALCSIZE){
                if(self->sizable&&IsZoomed(hwnd)){
                    auto rc=reinterpret_cast<RECT*>(l);
                    MONITORINFO mi{sizeof mi};
                    if(GetMonitorInfoW(MonitorFromRect(rc,MONITOR_DEFAULTTONEAREST),&mi))*rc=mi.rcWork;
                }
                return 0;
            }
            if(m==WM_SYSKEYDOWN&&w==VK_F4&&self->header){PostMessageW(hwnd,WM_CLOSE,0,0);return 0;}
            if(m==WM_NCACTIVATE&&self->header)return DefWindowProcW(hwnd,m,w,-1);
            if(m==WM_SYSCOMMAND&&(w&0xfff0)==SC_SIZE&&!self->sizable)return 0;
            if(m==WM_SYSCOMMAND&&(w&0xfff0)==SC_MINIMIZE&&self->header){
                if(self->closing)return 0;
                self->capHot=0;
                if(self->animating){self->started-=std::chrono::seconds(1);self->frame();}
                self->repaint();UpdateWindow(hwnd);
                return DefWindowProcW(hwnd,m,w,l);
            }
            if(m==WM_SIZE&&w==SIZE_MINIMIZED)return 0;
            // Reuse exposed pixels during a move. Size, DPI and content
            // changes invalidate this surface through the usual paint path.
            if(m==WM_ENTERSIZEMOVE){self->moving=true;self->placement.start(hwnd);}
            if(m==WM_EXITSIZEMOVE){
                self->placement.save(hwnd);
                self->moving=false;self->flow.linked=false;self->discardFrame();
                self->repaint();
            }
            if(m==WM_SETTINGCHANGE||m==WM_THEMECHANGED||m==Protocol::RefreshTheme){
                self->dirty=true;self->theme();RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
            }
            int k=self->header;
            if(m==WM_SIZE)l=MAKELPARAM(LOWORD(l),max(0,HIWORD(l)-k));
            if(m==WM_NCHITTEST&&k){
                POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(hwnd,&pt);
                int x=self->logical(pt.x),y=self->logical(pt.y);
                if(self->sizable&&!IsZoomed(hwnd)){
                    int a=x<5?0:x>=self->W-5?2:1,b=y<5?0:y>=self->H+k-5?2:1;
                    int edges[]={HTTOPLEFT,HTTOP,HTTOPRIGHT,HTLEFT,HTCLIENT,HTRIGHT,HTBOTTOMLEFT,HTBOTTOM,HTBOTTOMRIGHT};
                    if(a!=1||b!=1)return edges[a+b*3];
                }
                if(y<k&&x<self->W-(self->sizable?99:67))return HTCAPTION;
                return HTCLIENT;
            }
            if(m==WM_MOUSELEAVE&&self->capHot){self->capHot=0;self->repaintCaption();}
            if(k&&m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST&&m!=WM_MOUSEWHEEL&&m!=WM_MOUSEHWHEEL){
                int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l)-k;
                int id=y<0&&GetCapture()!=hwnd?1+(self->W-x-3)/32:0;
                if(id>(self->sizable?3:2))id=0;
                if(m==WM_MOUSEMOVE&&id!=self->capHot){
                    if(id)self->leaveTools();
                    self->capHot=id;self->repaintCaption();
                    ShortcutTip::hover(hwnd,id==1?1:-1,[]{return L"Close (Alt+F4)";});
                    if(id){TRACKMOUSEEVENT e{sizeof e,TME_LEAVE,hwnd,0};TrackMouseEvent(&e);}
                }
                if(y<0&&GetCapture()!=hwnd){
                    if(m==WM_LBUTTONUP&&id){
                        if(id==1)PostMessageW(hwnd,WM_CLOSE,0,0);
                        else if(id==2&&self->sizable)ShowWindow(hwnd,IsZoomed(hwnd)?SW_RESTORE:SW_MAXIMIZE);
                        else SendMessageW(hwnd,WM_SYSCOMMAND,SC_MINIMIZE,0);
                    }
                    return 0;
                }
                l=MAKELPARAM(x,y);
            }
        }
        LRESULT result=0;safe([&]{result=self->message(m,w,l);});return result;
    }
    void create(Str title,int width,int height,bool popup=false,int x=0,int y=0,bool resizable=false,
                LPCWSTR placementKey=nullptr,int minW=400,int minH=200){
        placement.key=placementKey;minimumWidth=minW;minimumHeight=minH;
        W=width;H=height;header=popup?0:30;sizable=resizable;
        sheet=!popup||title==L"Kitski Live Ink"||title==L"Kitski Recording";
        if(sheet)flow.read();
        WNDCLASSW c={};c.hInstance=instance;c.lpszClassName=L"Oryn.Studio";c.lpfnWndProc=proc;c.hCursor=LoadCursor(nullptr,IDC_ARROW);c.style=CS_DBLCLKS;
        c.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));
        RegisterClassW(&c);
        DWORD style=popup?WS_POPUP:Flow::frameStyle|WS_CLIPCHILDREN;
        if(resizable)style|=WS_MAXIMIZEBOX;
        scaled=sheet;
        POINT point{x,y};if(!popup)GetCursorPos(&point);
        auto display=MonitorFromPoint(point,MONITOR_DEFAULTTONEAREST);
        if(scaled){
            MONITORINFO bounds{sizeof bounds};GetMonitorInfoW(display,&bounds);
            viewDpi=std::min<int>({displayDpi(display),int((bounds.rcWork.right-bounds.rcWork.left)*96/width),
                int((bounds.rcWork.bottom-bounds.rcWork.top)*96/(height+header))});
            viewDpi=max(96,viewDpi);
            if(popup){x-=(px(width)-width)/2;y-=(px(height)-height)/2;
                x=clamp(x,int(bounds.rcWork.left),max(int(bounds.rcWork.left),int(bounds.rcWork.right)-px(width)));
                y=clamp(y,int(bounds.rcWork.top),max(int(bounds.rcWork.top),int(bounds.rcWork.bottom)-px(height)));}
        }
        RECT r{0,0,px(width),px(height+header)};
        if(!popup){
            POINT pt;GetCursorPos(&pt);MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi);
            x=(mi.rcWork.left+mi.rcWork.right-r.right+r.left)/2;y=(mi.rcWork.top+mi.rcWork.bottom-r.bottom+r.top)/2;
        }
        require(CreateWindowExW(popup?WS_EX_TOPMOST:WS_EX_APPWINDOW,c.lpszClassName,title.c_str(),style,x,y,r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,this)!=nullptr,L"Window failed.");
        if(!popup){
            int n=GetSystemMetricsForDpi(SM_CXSMICON,GetDpiForWindow(h));
            auto small=LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,n,n,LR_SHARED);
            SendMessageW(h,WM_SETICON,ICON_SMALL,(LPARAM)small);

        }
        if(sheet){theme();return;}
        look=Appearance::read();light=Flow::light(look);glass=Flow::canBlur();
        int dark=!light;DwmSetWindowAttribute(h,20,&dark,4);int mode=popup?1:2;DwmSetWindowAttribute(h,33,&mode,4);
    }
    virtual bool pre(MSG& msg){return false;}
    void show(){
        if(shown)return;
        shown=true;BOOL enabled=FALSE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0);
        if(sheet){
            if(header&&!placement.restore(h,displayDpi,minimumWidth,minimumHeight))flow.place(h);
            motion=enabled||forceMotion;
            // A changing window region synchronizes with the desktop compositor
            // on every frame. Keep the panel's placement, fade its cached pixels.
            if(header)fadeIn=true;
            if(motion)transition(false);
            Flow::showPanel(h);UpdateWindow(h);
            if(animating&&!closing)started=Clock::now();
            if(GetForegroundWindow()!=h)SetForegroundWindow(h);
            if(animating&&!closing){
                // Activation can take a refresh. Present immediately, without
                // skipping most of the opening if the foreground app is busy.
                started=max(started,Clock::now()-chrono::milliseconds(10));
                frame();
            }
            return;
        }
        if(enabled||forceMotion){
            auto style=GetWindowLongPtrW(h,GWL_EXSTYLE);
            SetWindowLongPtrW(h,GWL_EXSTYLE,style|WS_EX_LAYERED);
            motion=SetLayeredWindowAttributes(h,0,0,LWA_ALPHA)!=FALSE;
            if(!motion)SetWindowLongPtrW(h,GWL_EXSTYLE,style);
        }
        Flow::showPanel(h);SetForegroundWindow(h);UpdateWindow(h);
        if(motion)transition(false);
    }
    static double frameTime(){
        return std::chrono::duration<double,std::milli>(Clock::now().time_since_epoch()).count();
    }
    virtual UINT animationMessage()const{return 0;}
    static int refreshHz(HWND window){
        MONITORINFOEXW info{};info.cbSize=sizeof(info);
        DEVMODEW mode{};mode.dmSize=sizeof(mode);
        if(GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&info)&&
           EnumDisplaySettingsW(info.szDevice,ENUM_CURRENT_SETTINGS,&mode)&&mode.dmDisplayFrequency>=30)
            return min(240,int(mode.dmDisplayFrequency));
        return 60;
    }
    void loop(){
        show();MSG msg;
        HANDLE clock=nullptr;
        Clock::time_point next{},lastRateCheck{};
        Clock::duration period{};
        bool armed=false,active=false;
        while(!finished&&!quitting){
            UINT effect=closing||IsIconic(h)?0:animationMessage();
            if(!animating&&!effect&&active){
                if(armed)CancelWaitableTimer(clock);
                armed=active=false;
            }
            if(animating||effect){
                if(refreshChanged){
                    if(armed)CancelWaitableTimer(clock);
                    armed=active=refreshChanged=false;
                    lastRateCheck={};next={};
                }
                if(!active){
                    // A pointer can go quiet between any two frames. Reuse the
                    // handle and the next deadline without waking during idle.
                    auto now=Clock::now();
                    if(!period.count())clock=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_MODIFY_STATE|SYNCHRONIZE);
                    if(!period.count()||now-lastRateCheck>std::chrono::seconds(1)){
                        period=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1./refreshHz(h)));
                        lastRateCheck=now;
                    }
                    // The first visible frame already ran during activation.
                    // Pace the next one from that sample rather than the hidden frame.
                    if(next<=now)next=animating?max(now,lastFrame+period):now;
                    active=true;
                }
                if(clock&&!armed){
                    LARGE_INTEGER due;
                    due.QuadPart=-std::max<long long>(1,std::chrono::duration_cast<std::chrono::nanoseconds>(next-Clock::now()).count()/100);
                    armed=SetWaitableTimer(clock,&due,0,nullptr,nullptr,FALSE)!=FALSE;
                }
                // Keep deadlines aligned to the display even if a render misses a frame.
                DWORD ready=MsgWaitForMultipleObjectsEx(armed?1:0,armed?&clock:nullptr,armed?60:16,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                if(ready==WAIT_TIMEOUT||(armed&&ready==WAIT_OBJECT_0)||Clock::now()>=next){
                    if(armed&&ready!=WAIT_OBJECT_0)CancelWaitableTimer(clock);
                    armed=false;
                    if(effect)SendMessageW(h,WM_TIMER,effect,0);
                    if(animating&&!finished)frame();
                    auto now=Clock::now();
                    next+=period;
                    if(next<=now)next+=period*((now-next)/period+1);
                }
                if(finished||!PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))continue;
                if(msg.message==WM_QUIT){PostQuitMessage(int(msg.wParam));break;}
                if(msg.hwnd==h&&msg.message==WM_TIMER&&msg.wParam==6)continue;
            }else if(!nestedMessage(msg))break;
            if(closing||!pre(msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        }
        if(clock)CloseHandle(clock);
    }
};
