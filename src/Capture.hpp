#pragma once
#include "Studio.hpp"
#include "FileActivity.hpp"
#include "Vision.hpp"
static void smartSelection(HWND owner,Pic image,bool tableOnly);
static void translateCapture(Pic image,int left,int top);

static Rect bounds(Point a,Point b){return Rect(min(a.X,b.X),min(a.Y,b.Y),abs(a.X-b.X),abs(a.Y-b.Y));}
static Pic freeze(int x,int y,int w,int h){
    auto screen=GetDC(nullptr);auto dc=CreateCompatibleDC(screen);
    auto bitmap=CreateCompatibleBitmap(screen,w,h);auto old=SelectObject(dc,bitmap);
    BOOL ok=BitBlt(dc,0,0,w,h,screen,x,y,SRCCOPY|CAPTUREBLT);
    SelectObject(dc,old);
    Pic pixels(Bitmap::FromHBITMAP(bitmap,nullptr));
    DeleteObject(bitmap);DeleteDC(dc);ReleaseDC(nullptr,screen);
    require(ok&&pixels&&pixels->GetLastStatus()==Ok,L"Could not capture this display.");return pixels;
}
static Str hexColor(Color c){wchar_t value[12];swprintf(value,12,L"#%02X%02X%02X",c.GetR(),c.GetG(),c.GetB());return value;}
static void exportPNG(HWND parent,Pic p){
    wchar_t name[MAX_PATH];SYSTEMTIME t;GetLocalTime(&t);
    swprintf(name,MAX_PATH,L"Kitski %04d-%02d-%02d %02d-%02d-%02d.png",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
    OPENFILENAMEW d{sizeof d};d.hwndOwner=parent;d.lpstrFile=name;d.nMaxFile=MAX_PATH;d.lpstrFilter=L"PNG image\0*.png\0\0";d.lpstrDefExt=L"png";
    d.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
    if(GetSaveFileNameW(&d)){savePic(p,Path(name));FileActivity::remember(FileActivity::Screen,name);}
}
struct Pin:View{
    Pic pic;int opacity=255;bool privatePin=false;
    void exitFrame(BYTE alpha)override{
        if(opacity!=255)SetLayeredWindowAttributes(h,0,BYTE(alpha*opacity/255),LWA_ALPHA);
    }
    void draw(Graphics& g)override{fit(g,pic,{0,0,W,H});}
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_MOUSEMOVE)ShortcutTip::hover(h,0,[]{return L"Copy (C)   Save (S)   Capture privacy (H)";});
        if(m==WM_LBUTTONDOWN){ReleaseCapture();SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,l);return 0;}
        if(m==WM_RBUTTONUP||m==WM_LBUTTONDBLCLK){close();return 0;}
        if(m==WM_KEYDOWN&&w=='S'){exportPNG(h,pic);return 0;}
        if(m==WM_KEYDOWN&&w=='H'){
            if(SetWindowDisplayAffinity(h,privatePin?0:0x11))privatePin=!privatePin;
            else report(L"Capture exclusion unavailable.");return 0;
        }
        if(m==WM_KEYDOWN&&w=='C'){copyPic(h,pic);return 0;}
        if(m==WM_MOUSEWHEEL){
            if(w&MK_CONTROL){
                opacity=clamp(opacity+(GET_WHEEL_DELTA_WPARAM(w)>0?18:-18),48,255);
                SetWindowLongPtrW(h,GWL_EXSTYLE,GetWindowLongPtrW(h,GWL_EXSTYLE)|WS_EX_LAYERED);
                SetLayeredWindowAttributes(h,0,BYTE(opacity),LWA_ALPHA);return 0;
            }
            double factor=GET_WHEEL_DELTA_WPARAM(w)>0?1.1:.91;
            int nw=int(W*factor),nh=int(double(nw)*pic->GetHeight()/pic->GetWidth());
            if(nw>=40&&nh>=16&&nw<=GetSystemMetrics(SM_CXSCREEN)&&nh<=GetSystemMetrics(SM_CYSCREEN))SetWindowPos(h,nullptr,0,0,nw,nh,SWP_NOMOVE|SWP_NOZORDER);
            return 0;
        }
        return View::message(m,w,l);
    }
    void start(Pic image,int x,int y,bool exact=false){
        pic=image;double s=exact?1.:min({1.,950./pic->GetWidth(),680./pic->GetHeight()});
        create(L"Kitski Pin",max(1,int(pic->GetWidth()*s)),max(1,int(pic->GetHeight()*s)),true,x,y);loop();
    }
};
static void pinHere(Pic pic){
    POINT p;GetCursorPos(&p);MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
    Pin().start(pic,mi.rcWork.left+36,mi.rcWork.top+60);
}
enum Tool {Arrow=1,Box,PenTool,Marker,Step,Type,CircleTool=15};
struct Mark {
    int tool;Point a,b;Color color;int width;vector<Point> points;Str label;
    void paint(Graphics& g,bool dashed=false,bool both=false)const{
        Pen pen(color,float(width));pen.SetLineJoin(LineJoinRound);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
        if(dashed){pen.SetDashStyle(DashStyleDash);pen.SetDashCap(DashCapRound);}
        Rect r=bounds(a,b);SolidBrush solid(color);
        if(tool==Arrow){
            double angle=atan2(b.Y-a.Y,b.X-a.X);double k=min(hypot(b.Y-a.Y,b.X-a.X)*.5,11.+width*2.);
            PointF corners[3]={{float(b.X),float(b.Y)},{float(b.X-k*cos(angle-.46)),float(b.Y-k*sin(angle-.46))},{float(b.X-k*cos(angle+.46)),float(b.Y-k*sin(angle+.46))}};
            double start=both?k*.6:0;
            g.DrawLine(&pen,float(a.X+start*cos(angle)),float(a.Y+start*sin(angle)),float(b.X-k*.6*cos(angle)),float(b.Y-k*.6*sin(angle)));g.FillPolygon(&solid,corners,3);
            if(both){
                for(auto& p:corners)p=PointF(a.X+b.X-p.X,a.Y+b.Y-p.Y);
                g.FillPolygon(&solid,corners,3);
            }
        }else if(tool==CircleTool)g.DrawEllipse(&pen,r);
        else if(tool==Box)g.DrawRectangle(&pen,r);
        else if(tool==Marker){SolidBrush b(Color(96,color.GetR(),color.GetG(),color.GetB()));g.FillRectangle(&b,r);}
        else if(tool==PenTool&&points.size()>2)g.DrawCurve(&pen,points.data(),int(points.size()),.3f);
        else if(tool==PenTool&&points.size()==2)g.DrawLines(&pen,points.data(),2);
        else if(tool==Step){
            int radius=12+width;Rect dot(a.X-radius,a.Y-radius,radius*2,radius*2);
            g.FillEllipse(&solid,dot);Pen border(Color::White,1.5);g.DrawEllipse(&border,dot);
            text(g,label,dot,float(radius),color.GetG()>175?Color::Black:Color::White,true,true);
        }else if(tool==Type){
            int size=14+width*2;Rect labelBox(a.X,a.Y,max(50,int(label.size())*(size+1)),size+14);
            int length=typography?typography->widthOf(label,float(size),true):0;
            if(!length){
                Font f(L"Segoe UI Semibold",float(size),FontStyleRegular,UnitPixel);RectF measured;
                g.MeasureString(label.c_str(),-1,&f,PointF(0,0),&measured);length=int(ceil(measured.Width));
            }
            labelBox.Width=length+14;
            roundBox(g,labelBox,6,Color(241,22,24,30));text(g,label,labelBox,float(size),color,true,true);
        }
    }
};
static void toolChip(View& view,Graphics& g,int action,int id,Rect r,bool active,int weight,bool secondary=false,bool flat=false){
    view.hits.emplace_back(r,action);
    if(id==120){
        SolidBrush disk(Color(view.hover==action?62:32,tint.GetR(),tint.GetG(),tint.GetB()));
        g.FillEllipse(&disk,r);
    }else if(view.look.highlight&&!flat&&(active||view.hover==action))roundBox(g,r,5,active?Color(65,tint.GetR(),tint.GetG(),tint.GetB()):Color(34,ink.GetR(),ink.GetG(),ink.GetB()));
    auto c=(active||view.hover==action)?tint:secondary&&view.hover!=action?muted:ink;
    auto save=g.Save();g.TranslateTransform(float(r.X+r.Width/2),float(r.Y+r.Height/2));
    Pen pen(c,1.75f);pen.SetLineJoin(LineJoinRound);pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
    if(id==Arrow){g.DrawLine(&pen,-8,8,6,-6);softGlyph(g,pen,{{-3,-7},{7,-7},{7,3}});}
    if(id==Box)glyphBox(g,pen,-8,-7,16,14);
    if(id==CircleTool)g.DrawEllipse(&pen,-8,-8,16,16);
    if(id==Step){g.DrawEllipse(&pen,-9,-9,18,18);text(g,L"1",{-9,-10,18,20},12,c,true,true);}
    if(id==PenTool||id==Marker){
        auto rotated=g.Save();g.RotateTransform(39);int a=id==PenTool?3:5;
        softGlyph(g,pen,{{-a,-9},{a,-9},{a,4},{0,10},{-a,4}},true);g.DrawLine(&pen,-a,4,a,4);
        g.Restore(rotated);if(id!=PenTool)g.DrawLine(&pen,-8,9,8,9);
    }
    if(id==Type){g.DrawLine(&pen,-7,-7,7,-7);g.DrawLine(&pen,0,-7,0,8);g.DrawLine(&pen,-4,8,4,8);}
    if(id==8||id==12){
        g.DrawEllipse(&pen,-5,-5,10,10);
        if(id==12)g.DrawEllipse(&pen,-9,-9,18,18);
        else for(int t=0;t<8;t++){g.DrawLine(&pen,7,0,10,0);g.RotateTransform(45);}
    }
    if(id==0){Point pts[]={{-6,-9},{8,2},{1,2},{-3,9}};softGlyph(g,pen,pts,true);}
    auto line=[&](int a,int b,int x,int y){g.DrawLine(&pen,a,b,x,y);};
    switch(id){
        case 185:
            g.DrawBezier(&pen,-10,5,-4,5,-5,-7,0,-7);
            g.DrawBezier(&pen,0,-7,5,-7,3,6,10,6);break;
        case 184:
            for(int x:{-1,1})for(int y:{-1,1})
                softGlyph(g,pen,{{x*3,y*8},{x*8,y*8},{x*8,y*3}});
            g.DrawEllipse(&pen,-2,-2,4,4);break;
        case 181:for(int x:{-9,-2,5})line(x,0,x+4,0);break;
        case 182:
            line(-9,0,9,0);softGlyph(g,pen,{{-4,-5},{-9,0},{-4,5}});
            softGlyph(g,pen,{{4,-5},{9,0},{4,5}});break;
        case 183:
            softGlyph(g,pen,{{-9,2},{2,-9},{9,-2},{-2,9}},true);
            line(-5,-2,2,5);line(4,9,9,9);break;
        case 175:
            for(int y:{-6,0,6}){
                int x=y?-3:4;
                line(-9,y,x-2,y);line(x+2,y,9,y);g.DrawEllipse(&pen,x-2,y-2,4,4);
            }break;
        case 176:
            g.DrawBezier(&pen,0,-10,-2,-6,-7,-2,-7,3);
            g.DrawArc(&pen,-7,-4,14,14,0,180);
            g.DrawBezier(&pen,7,3,7,-2,2,-6,0,-10);g.DrawArc(&pen,-3,0,6,6,110,65);break;
        case 177:
            glyphBox(g,pen,-9,-7,18,14);line(0,-10,0,10);break;
        case 178:
            for(int i:{-1,1})for(int j:{-1,1}){
                line(i*9,j*9,i*4,j*9);line(i*9,j*9,i*9,j*4);
            }
            g.DrawEllipse(&pen,-4,-4,8,8);break;
        case 173:
            softGlyph(g,pen,{{-9,-3},{-6,-3},{-1,-7},{-1,7},{-6,3},{-9,3}},true);
            line(4,-3,10,3);line(4,3,10,-3);break;
        case 174:
            softGlyph(g,pen,{{-10,0},{-1,-7},{-1,7}},true);
            softGlyph(g,pen,{{0,0},{9,-7},{9,7}},true);break;
        case 171:
            softGlyph(g,pen,{{-9,2},{-9,9},{-2,9}});
            softGlyph(g,pen,{{2,-9},{9,-9},{9,-2}});line(-8,8,8,-8);break;
        case 172:
            line(0,-10,0,10);
            for(int sign:{-1,1})softGlyph(g,pen,{{sign*4,-6},{sign*10,6},{sign*4,6}},true);
            break;
        case 170: // Paintbrush
            g.DrawBezier(&pen,-4,1,0,-4,7,-11,9,-9);
            g.DrawBezier(&pen,9,-9,11,-7,4,0,-1,4);
            g.DrawBezier(&pen,-4,1,-10,1,-6,7,-10,9);
            g.DrawBezier(&pen,-10,9,-3,10,0,8,-1,4);
            line(-4,1,-1,4);break;
        case 82:case 120:{
            softGlyph(g,pen,{{-10,-8},{-3,-8},{0,-5},{10,-5},{10,8},{-10,8}},true,3.2f);
            if(id==120){line(0,-2,0,4);softGlyph(g,pen,{{-3,1},{0,4},{3,1}});}
            else line(-10,-3,9,-3);
            break;
        }
        case 121:{
            line(-7,-8,7,-8);line(-7,8,7,8);
            g.DrawBezier(&pen,-5,-8,-5,1,5,-1,5,8);
            g.DrawBezier(&pen,5,-8,5,1,-5,-1,-5,8);break;
        }
        case 9:{Point eraser[]={{-9,3},{2,-8},{9,-1},{0,8},{-4,8}};softGlyph(g,pen,eraser,true);line(-4,-2,3,5);line(0,8,9,8);break;}
        case 10:glyphBox(g,pen,-8,-7,16,11);line(-10,-8,10,-8);line(0,4,-5,9);line(0,4,5,9);break;
        case 20:{g.RotateTransform(40);Point pin[]={{-5,-8},{5,-8},{4,-7},{4,-1},{7,3},{-7,3},{-4,-1},{-4,-7}};
            softGlyph(g,pen,pin,true);line(0,3,0,10);break;}
        case 21:line(0,-9,0,2);softGlyph(g,pen,{{-5,-2},{0,3},{5,-2}});softGlyph(g,pen,{{-8,4},{-8,8},{8,8},{8,4}});break;
        case 22:glyphBox(g,pen,-4,-4,12,13);softGlyph(g,pen,{{-8,4},{-8,-8},{4,-8}});break;
        case 33:line(-9,-5,9,-5);line(-3,-8,3,-8);softGlyph(g,pen,{{-6,-4},{-5,8},{5,8},{6,-4}});line(-2,-1,-2,4);line(2,-1,2,4);break;
        case 36:line(-6,-8,6,-8);line(-6,8,6,8);line(-5,-6,5,6);line(5,-6,-5,6);break;
        case 37:pen.SetWidth(3);line(-4,-7,-4,7);line(4,-7,4,7);break;
        case 80:softGlyph(g,pen,{{3,-6},{-3,0},{3,6}});break;
        case 81:softGlyph(g,pen,{{-3,-6},{3,0},{-3,6}});break;
        case 83:softGlyph(g,pen,{{-9,0},{-4,0},{-2,3},{2,3},{4,0},{9,0},{9,8},{-9,8}},true);line(0,-9,0,-2);line(-3,-6,3,-6);break;
        case 84:{Point triangle[]={{-5,-8},{8,0},{-5,8}};softGlyph(g,pen,triangle,true);break;}
        case 85:line(-6,0,6,0);break;
        case 118:glyphBox(g,pen,-9,-8,18,16);line(-9,-3,9,-3);line(-9,2,9,2);line(-2,-8,-2,8);break;
        case 122:softGlyph(g,pen,{{-9,-4},{-9,-9},{-4,-9}});softGlyph(g,pen,{{4,9},{9,9},{9,4}});
            softGlyph(g,pen,{{-6,0},{-2,-2},{0,-7},{2,-2},{7,0},{2,2},{0,7},{-2,2}},true);break;
        case 90:line(-5,-6,5,-6);line(0,-6,0,6);line(-3,6,3,6);for(int i=0;i<4;i++){softGlyph(g,pen,{{-9,-5},{-9,-9},{-5,-9}});g.RotateTransform(90);}break;
        case 91:glyphBox(g,pen,-8,-8,6,6);glyphBox(g,pen,2,-8,6,6);glyphBox(g,pen,-8,2,6,6);softGlyph(g,pen,{{2,2},{5,2},{5,6}});line(3,8,8,8);break;
        case 92:{Point path[]={{0,-9},{8,-6},{7,3},{0,9},{-7,3},{-8,-6}};softGlyph(g,pen,path,true);softGlyph(g,pen,{{-3,0},{-1,3},{4,-3}});break;}
        case 93:g.RotateTransform(-40);glyphBox(g,pen,-10,-4,20,8);for(int i=-6;i<=6;i+=4)line(i,-4,i,-1);break;
        case 94:g.DrawEllipse(&pen,-8,-8,13,13);line(4,4,9,9);break;
        case 95:{Point star[10];for(int i=0;i<10;i++){float r=i%2?4.6f:10;star[i]={int(round(sin(i*.6283185)*r)),int(round(-cos(i*.6283185)*r))};}softGlyph(g,pen,star,true);break;}
        case 103:g.DrawEllipse(&pen,-9,-9,18,18);line(0,-8,0,8);{SolidBrush fill(c);g.FillPie(&fill,-7,-7,14,14,-90,180);}break;
        case 96:line(-7,6,7,-6);softGlyph(g,pen,{{-8,-2},{-8,7},{1,7}});softGlyph(g,pen,{{8,2},{8,-7},{-1,-7}});break;
        case 97:glyphBox(g,pen,-9,-6,18,12);line(-5,2,5,2);for(int x=-6;x<=6;x+=4)line(x,-2,x+1,-2);break;
        case 101:softGlyph(g,pen,{{-8,-4},{8,-4},{4,-8}});softGlyph(g,pen,{{8,4},{-8,4},{-4,8}});break;
        case 102:softGlyph(g,pen,{{-6,-6},{-9,-6},{-9,8},{4,8},{4,5}});glyphBox(g,pen,-5,-9,8,5);line(-1,0,8,0);softGlyph(g,pen,{{5,-4},{9,0},{5,4}});break;
        case 99:g.DrawEllipse(&pen,-9,-9,18,18);g.DrawEllipse(&pen,-4,-9,8,18);line(-8,-3,8,-3);line(-8,3,8,3);break;
        case 123:g.DrawArc(&pen,-8,-8,16,16,-150,292);softGlyph(g,pen,{{-8,-9},{-8,-3},{-2,-3}});break;
        case 124:{
            g.DrawArc(&pen,-9,-6,15,15,0,264);
            softGlyph(g,pen,{{5,-10},{6,-7},{10,-5},{6,-4},{5,0},{4,-4},{0,-5},{4,-7}},true);
            break;
        }
        case 98:g.DrawEllipse(&pen,-8,-8,16,16);line(0,-4,0,4);line(-4,0,4,0);break;
        case 87:softGlyph(g,pen,{{-8,0},{-2,6},{8,-6}});break;
        case 160:softGlyph(g,pen,{{2,-10},{-7,1},{0,1},{-2,10},{8,-2},{1,-2}},true,1.2f);break;
        case 86:line(-6,0,6,0);line(0,-6,0,6);break;
        case 150:{
            g.DrawArc(&pen,-8,-8,16,16,22,316);
            Point head[]={{2,-3},{8,-3},{8,-9}};
            g.DrawLines(&pen,head,3);break;
        }
        case 152:glyphBox(g,pen,-7,-9,14,18);softGlyph(g,pen,{{-4,0},{-1,3},{4,-3}});break;
        case 153:g.DrawBezier(&pen,-9,6,2,-12,0,-11,-3,2);g.DrawBezier(&pen,-3,2,-6,12,3,-2,3,3);softGlyph(g,pen,{{3,3},{4,6},{9,4}});line(-9,9,9,9);break;
        case 154:for(int x:{-8,2})for(int y:{-8,2})glyphBox(g,pen,x,y,6,6);break;
        case 151:softGlyph(g,pen,{{-9,6},{3,-6},{6,-3},{-6,9}},true);line(4,5,10,5);line(7,2,7,8);line(-9,-5,-3,-5);line(-6,-8,-6,-2);break;
        case 60:line(-7,0,7,0);softGlyph(g,pen,{{-1,-6},{-7,0},{-1,6}});break;
        case 61:for(int x:{-8,2})for(int y:{-8,2})glyphBox(g,pen,x,y,6,6);break;
        case 62:pen.SetWidth(float(weight));line(-7,0,7,0);break;
        case 40:pen.SetWidth(1);line(-7,-7,7,-7);pen.SetWidth(2);line(-7,-2,7,-2);
            pen.SetWidth(float(min(7,weight)));line(-7,5,7,5);break;
        case 42:g.ScaleTransform(-1,1);[[fallthrough]];
        case 41:softGlyph(g,pen,{{-3,-9},{-8,-4},{-3,1}});line(-8,-4,2,-4);g.DrawArc(&pen,-4,-4,12,12,-90,180);line(2,8,-3,8);break;
        case 43:softGlyph(g,pen,{{-5,-9},{-5,5},{9,5}});softGlyph(g,pen,{{-9,-5},{5,-5},{5,9}});break;
        case 44:line(-6,-6,6,6);line(-6,6,6,-6);break;
        case 110:{
            glyphBox(g,pen,-9,-6,12,12);softGlyph(g,pen,{{3,-2},{9,-6},{9,6},{3,2}});
            SolidBrush dot(Color(255,255,96,105));g.FillEllipse(&dot,-6,-3,6,6);break;
        }
        case 111:g.DrawArc(&pen,-3,-9,6,6,180,180);line(-3,-6,-3,0);line(3,-6,3,0);g.DrawArc(&pen,-3,-3,6,6,0,180);g.DrawArc(&pen,-6,-6,12,12,0,180);line(0,6,0,9);break;
        case 113:g.DrawBezier(&pen,-10,0,-5,-10,5,-10,10,0);g.DrawBezier(&pen,-10,0,-5,10,5,10,10,0);g.DrawEllipse(&pen,-3,-3,6,6);break;
        case 112:softGlyph(g,pen,{{-9,-3},{-6,-3},{-1,-7},{-1,7},{-6,3},{-9,3}},true);g.DrawArc(&pen,-3,-5,9,10,-55,110);g.DrawArc(&pen,-5,-8,15,16,-55,110);break;
        case 114:{SolidBrush b(Color(255,255,85,95));g.FillEllipse(&b,-6,-6,12,12);pen.SetColor(Color(255,255,100,106));g.DrawEllipse(&pen,-9,-9,18,18);break;}
        case 115:roundBox(g,{-6,-6,12,12},2,Color(255,255,91,99));break;
        case 116:line(-10,-2,-10,2);line(-7,-7,-7,7);line(-4,-3,-4,3);line(0,-4,0,-6);line(0,-6,10,-6);line(10,-6,10,-4);line(5,-6,5,6);line(3,6,7,6);break;
        case 117:line(-9,-9,-3,-3);softGlyph(g,pen,{{-2,-8},{-2,-2},{-8,-2}});line(9,9,3,3);softGlyph(g,pen,{{8,2},{2,2},{2,8}});break;
        case 51:for(int i=0;i<4;i++){softGlyph(g,pen,{{-8,-3},{-8,-8},{-3,-8}});g.RotateTransform(90);}break;
        case 52:glyphBox(g,pen,-9,-7,18,14);line(-9,-3,9,-3);break;
        case 53:glyphBox(g,pen,-9,-7,18,12);line(0,5,0,8);line(-4,8,4,8);break;
        case 54:glyphBox(g,pen,-10,-6,8,11);glyphBox(g,pen,2,-6,8,11);line(-7,8,7,8);break;
    }
    g.Restore(save);
}
struct Strip{
    View& v;Graphics& g;int x,y;
    int pitch=34;
    void icon(int action,bool on=false,int symbol=-1,int weight=3){
        toolChip(v,g,action,symbol<0?action:symbol,{x,y,32,34},on,weight);x+=pitch;
    }
    void divider(){Pen p(Color(58,220,230,255));g.DrawLine(&p,x+5,y+7,x+5,y+27);x+=12;}
    void palette(Color* colors,int selected,int base){
        for(int i=0;i<6;i++,x+=20){
            v.hits.emplace_back(Rect(x,y,20,34),base+i);
            if(selected==i||v.hover==base+i)roundBox(g,{x,y+3,20,28},6,selected==i?ink:muted);
            if(i==5)roundBox(g,{x+1,y+4,18,26},5,muted);
            roundBox(g,{x+2,y+5,16,24},4,colors[i]);
            if(selected==i){
                Pen p(i==5||i==0?Color::White:Color::Black,1.7f);
                softGlyph(g,p,{{x+5,y+17},{x+9,y+21},{x+15,y+13}});
            }
        }
    }
};
struct ToolView:View{
    HWND tip=nullptr;
    static LRESULT CALLBACK labelProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
        if(msg==WM_NCHITTEST)return HTTRANSPARENT;
        if(msg!=WM_PAINT)return DefWindowProcW(hwnd,msg,w,l);
        PAINTSTRUCT ps;auto dc=BeginPaint(hwnd,&ps);RECT r;GetClientRect(hwnd,&r);
        wchar_t label[1024]{};GetWindowTextW(hwnd,label,1024);
        {Graphics g(dc);g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
            auto look=Appearance::read();bool light=Flow::light(look);
            g.Clear(Color(0xff000000u|look.surfaceRGB(light)));
            Color fg(light?0xff16171bu:0xfff7f8fau);
            if(wcschr(label,L'\n')){
                std::wistringstream input(label);std::wstring lines[3];
                for(auto& line:lines)std::getline(input,line,L'\n');
                float scale=float(r.bottom)/100;
                g.ScaleTransform(scale,scale);int width=int(r.right/scale)-32;
                if(!lines[0].empty()){
                    text(g,lines[0],{16,9,width,23},13,tint,true);
                    text(g,lines[1],{16,33,width,28},16,fg,true);
                    text(g,lines[2],{16,63,width,24},13,Color(light?0xff50535bu:0xffb9bbc4u));
                }
            }else text(g,label,{0,0,int(r.right),int(r.bottom)},13,fg,false,true);}
        EndPaint(hwnd,&ps);return 0;
    }
    void hideTip(){
        KillTimer(h,17);
        if(tip&&!name.empty()){ShowWindow(tip,SW_HIDE);name.clear();}
    }
    void close()override{hideTip();View::close();}
    void leaveTools()override{
        hideTip();
        if(hover>=0){int previous=hover;hover=-1;repaintHover(previous);}
    }
    Str name;
    virtual Str toolName(int id)=0;
    static Str symbolName(int id){
        switch(id){
            case 0:return L"Cursor";case Arrow:return L"Arrow";case Box:return L"Rectangle";
            case PenTool:return L"Pen";case Marker:return L"Highlighter";case Step:return L"Number";
            case Type:return L"Text";case CircleTool:return L"Ellipse";
            case 8:return L"Laser";case 9:return L"Eraser";case 12:return L"Spotlight";
            case 20:return L"Pin (P)";case 21:return L"Save (Ctrl+S)";case 22:return L"Copy (Ctrl+C)";
            case 41:return L"Undo (Ctrl+Z)";case 42:return L"Redo (Ctrl+Y)";case 43:return L"Reselect";case 44:return L"Close (Esc)";
            case 51:return L"Region (R)";case 52:return L"Window (W)";case 53:return L"Display (F)";case 54:return L"All displays (A)";
        }
        return {};
    }
    void track(UINT m,LPARAM l,WPARAM w){
        if(closing)return;
        if(m==WM_TIMER&&w==17){
            KillTimer(h,17);POINT p;GetCursorPos(&p);ScreenToClient(h,&p);p.x=logical(p.x);p.y=logical(p.y)-header;
            if(hit(p.x,p.y)!=hover||GetCapture()==h)return;
            m=WM_MOUSEHOVER;
        }
        if(!h)return;
        if(m==WM_MOUSEHOVER&&hover>=0){
            name=toolName(hover);if(name.empty())return;
            if(!tip){
                WNDCLASSW cls{};cls.hInstance=instance;cls.lpfnWndProc=labelProc;cls.lpszClassName=L"Oryn.ToolLabel";
                RegisterClassW(&cls);
                tip=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_TRANSPARENT,cls.lpszClassName,
                    nullptr,WS_POPUP,0,0,0,0,h,nullptr,instance,nullptr);
            }
            if(!tip)return;
            SetWindowDisplayAffinity(tip,0x11);
            SetWindowTextW(tip,name.c_str());
            POINT pt;GetCursorPos(&pt);
            for(auto& [r,id]:hits)if(id==hover){pt={px(r.X+r.Width/2),px(r.GetBottom()+header)};ClientToScreen(h,&pt);break;}
            MONITORINFO mi={sizeof mi};GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi);
            if(name.find(L'\n')!=Str::npos){
                int width=min(px(356),int(mi.rcWork.right-mi.rcWork.left)-8),height=px(100);
                int x=clamp(int(pt.x)-width/2,int(mi.rcWork.left)+4,int(mi.rcWork.right)-width-4);
                int y=pt.y+px(6);if(y+height>mi.rcWork.bottom)y=pt.y-height-px(74);
                ownedRegion(tip,CreateRoundRectRgn(0,0,width+1,height+1,px(18),px(18)),FALSE);
                SetWindowPos(tip,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
                InvalidateRect(tip,nullptr,FALSE);UpdateWindow(tip);return;
            }
            int width=typography?typography->widthOf(name,13):0;
            if(!width){
                RectF measured;Graphics g(h);Font font(L"Segoe UI",13,FontStyleRegular,UnitPixel);
                g.MeasureString(name.c_str(),int(name.size()),&font,PointF(0,0),&measured);
                width=int(ceil(measured.Width));
            }
            width+=18;
            int x=clamp(int(pt.x)-width/2,int(mi.rcMonitor.left)+4,int(mi.rcMonitor.right)-width-4);
            int y=pt.y+12;if(y+30>mi.rcMonitor.bottom)y=pt.y-76;
            ownedRegion(tip,CreateRoundRectRgn(0,0,width+1,29,10,10),FALSE);
            SetWindowPos(tip,HWND_TOPMOST,x,y,width,28,SWP_NOACTIVATE|SWP_SHOWWINDOW);
            InvalidateRect(tip,nullptr,FALSE);UpdateWindow(tip);
        }else if(m==WM_MOUSELEAVE||m==WM_LBUTTONDOWN||m==WM_KEYDOWN||m==WM_MOUSEMOVE){
            int id=m==WM_MOUSEMOVE?hit(GET_X_LPARAM(l),GET_Y_LPARAM(l)):-1;
            if(m==WM_MOUSEMOVE&&id==hover)return;
            hideTip();
            if(id>=0){SetTimer(h,17,310,nullptr);TRACKMOUSEEVENT e{sizeof e,TME_LEAVE,h,0};TrackMouseEvent(&e);}
            if(m==WM_MOUSELEAVE&&hover!=-1){int previous=hover;hover=-1;repaintHover(previous);}
        }
    }
};
struct Prompt:ToolView{
    bool multiline=false,snippet=false;
    HFONT editFont=nullptr;
    ~Prompt(){if(edit&&IsWindow(edit))DestroyWindow(edit);if(editFont)DeleteObject(editFont);}
    Str toolName(int id)override{return id==1?L"Cancel (Esc)":snippet?L"Apply (Ctrl+Enter)":multiline?L"Save to Notes (Ctrl+Enter)":L"Apply (Enter)";}
    Color field()const{return Color(0xff000000u|look.surfaceRGB(light));}
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_CTLCOLOREDIT){
            auto dc=(HDC)w;auto c=field().ToCOLORREF();
            SetTextColor(dc,light?RGB(19,28,42):RGB(248,248,250));
            SetBkColor(dc,c);SetDCBrushColor(dc,c);
            return (LRESULT)GetStockObject(DC_BRUSH);
        }
        track(m,l,w);return View::message(m,w,l);
    }
    Str label,value;HWND edit=nullptr;bool ok=false;
    void draw(Graphics& g)override{
        text(g,label,{18,0,W-76,32},15,ink,true);
        Pen rule(Color(45,ink.GetR(),ink.GetG(),ink.GetB()),1);
        if(multiline)g.DrawLine(&rule,18,37,W-18,37);
        else g.DrawLine(&rule,18,68,W-66,68);
        toolChip(*this,g,2,87,{W-52,multiline?0:32,34,32},true,3,false,true);
    }
    void click(int id)override{
        if(id==2){value.resize(GetWindowTextLengthW(edit)+1);GetWindowTextW(edit,value.data(),int(value.size()));value.resize(wcslen(value.c_str()));ok=true;}
        close();
    }
    bool pre(MSG& m)override{
        if(m.message!=WM_KEYDOWN)return false;
        if(m.wParam=='A'&&GetKeyState(VK_CONTROL)<0){SendMessageW(edit,EM_SETSEL,0,-1);return true;}
        if(multiline&&m.wParam==VK_RETURN&&GetKeyState(VK_CONTROL)>=0)return false;
        if(m.wParam==VK_RETURN||m.wParam==VK_ESCAPE){click(m.wParam==VK_RETURN?2:1);return true;}
        return false;
    }
    Str ask(Str title,Str initial,bool lines=false){
        label=title;multiline=lines;opaqueEditor=true;
        create(L"Kitski",440,lines?174:84);
        DWORD style=WS_CHILD|WS_VISIBLE|(lines?ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN:ES_AUTOHSCROLL);
        edit=CreateWindowW(L"EDIT",initial.c_str(),style,px(18),px(header+(lines?49:38)),
            px(W-(lines?36:84)),px(lines?108:22),h,nullptr,instance,nullptr);
        require(edit!=nullptr,L"Could not open the input field.");
        SetWindowTextW(h,(L"Kitski "+label).c_str());
        editFont=CreateFontW(-px(16),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        if(editFont)SendMessageW(edit,WM_SETFONT,(WPARAM)editFont,TRUE);
        SendMessageW(edit,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,0);
        show();SetFocus(edit);SendMessageW(edit,EM_SETSEL,0,-1);loop();require(ok,L"");return value;
    }
};

// A frozen desktop and one reusable drawing surface, shared by the two independent tools.
struct DesktopView:ToolView{
    int ox=0,oy=0;
    Point mouse;Rect monitor;
    Pic desktop;
    HDC buffer=nullptr;
    HBITMAP bitmap=nullptr,old=nullptr;
    HRGN updates=CreateRectRgn(0,0,0,0);
    DesktopView(){travel=0;}
    ~DesktopView(){
        if(buffer){SelectObject(buffer,old);DeleteObject(bitmap);DeleteDC(buffer);}
        DeleteObject(updates);
    }
    void dirty(Rect r){
        if(r.Width<=0||r.Height<=0)return;
        RECT area{r.X,r.Y,r.GetRight(),r.GetBottom()};InvalidateRect(h,&area,FALSE);
    }
    void background(Graphics& g){
        Rect r;g.GetVisibleClipBounds(&r);
        auto state=g.Save();
        g.SetCompositingMode(CompositingModeSourceCopy);
        g.SetInterpolationMode(InterpolationModeNearestNeighbor);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.DrawImage(desktop.get(),r,r.X,r.Y,r.Width,r.Height,UnitPixel);
        g.Restore(state);
    }
    LRESULT paintDesktop(){
        alignas(RGNDATA) BYTE data[sizeof(RGNDATAHEADER)+sizeof(RECT)*24];
        auto regions=(RGNDATA*)data;
        bool split=GetUpdateRgn(h,updates,FALSE)==COMPLEXREGION&&GetRegionData(updates,sizeof data,regions);
        PAINTSTRUCT ps;auto screen=BeginPaint(h,&ps);
        if(!buffer){
            buffer=CreateCompatibleDC(screen);bitmap=CreateCompatibleBitmap(screen,W,H);old=(HBITMAP)SelectObject(buffer,bitmap);
        }
        auto paintRect=[&](RECT r){
            int w=r.right-r.left,height=r.bottom-r.top;
            if(w<=0||height<=0)return;
            {
                Graphics g(buffer);g.SetClip(Rect(r.left,r.top,w,height));g.SetSmoothingMode(SmoothingModeAntiAlias);
                g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
                hits.clear();draw(g);
            }
            BitBlt(screen,r.left,r.top,w,height,buffer,r.left,r.top,SRCCOPY);
        };
        if(split){for(DWORD i=0;i<regions->rdh.nCount;i++)paintRect(((RECT*)regions->Buffer)[i]);}
        else paintRect(ps.rcPaint);
        EndPaint(h,&ps);return 0;
    }
};
struct Picker:DesktopView{
    Str toolName(int)override{return {};}
    Str sample(){
        Color c;require(desktop->GetPixel(mouse.X,mouse.Y,&c)==Ok,L"Pixel unavailable");return hexColor(c);
    }
    void locate(){
        POINT pt{mouse.X+ox,mouse.Y+oy};MONITORINFO mi={sizeof mi};GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi);
        auto r=mi.rcMonitor;monitor={r.left-ox,r.top-oy,r.right-r.left,r.bottom-r.top};
    }
    Rect lens(){
        int x=mouse.X+24,y=mouse.Y+24;if(x+149>monitor.GetRight())x=mouse.X-172;if(y+156>monitor.GetBottom())y=mouse.Y-180;
        return {x-2,y-2,150,152};
    }
    void draw(Graphics& g)override{
        background(g);
        auto r=lens();int x=r.X+2,y=r.Y+2;
        roundBox(g,{x,y,146,148},14,bg);
        auto old=g.Save();g.SetInterpolationMode(InterpolationModeNearestNeighbor);g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.DrawImage(desktop.get(),Rect(x+10,y+9,126,105),mouse.X-9,mouse.Y-7,18,15,UnitPixel);g.Restore(old);
        Pen black(Color::Black,3),white(Color::White,1);g.DrawRectangle(&black,x+73,y+58,7,7);g.DrawRectangle(&white,x+73,y+58,7,7);
        Color c;desktop->GetPixel(mouse.X,mouse.Y,&c);
        text(g,hexColor(c),{x+5,y+114,136,31},13,ink,true,true);
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_PAINT)return paintDesktop();
        if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN){
            auto before=lens();mouse={clamp(int(GET_X_LPARAM(l)),0,W-1),clamp(int(GET_Y_LPARAM(l)),0,H-1)};
            locate();dirty(before);dirty(lens());SetCursor(LoadCursor(nullptr,IDC_CROSS));
        }
        if(m==WM_LBUTTONDOWN||(m==WM_KEYDOWN&&(w==VK_RETURN||(w=='C'&&GetKeyState(VK_CONTROL)<0)))){
            copyText(h,sample());close();return 0;
        }
        if(m==WM_RBUTTONUP){close();return 0;}
        return View::message(m,w,l);
    }
    void start(){
        DwmFlush();ox=GetSystemMetrics(SM_XVIRTUALSCREEN);oy=GetSystemMetrics(SM_YVIRTUALSCREEN);
        W=GetSystemMetrics(SM_CXVIRTUALSCREEN);H=GetSystemMetrics(SM_CYVIRTUALSCREEN);
        POINT p;GetCursorPos(&p);mouse={p.x-ox,p.y-oy};locate();desktop=freeze(ox,oy,W,H);
        create(L"Kitski Colour",W,H,true,ox,oy);loop();
    }
};
struct Capture:DesktopView{
    inline static constexpr int numberTools[]={Arrow,Box,CircleTool,PenTool,Marker,Step,Type};
    bool video=false,record=false,voice=false,sound=false,fast=false;
    bool measuring=false,extended=false,translateOnSelect=false;int afterSelection=0;
    Str dimensions(){return to_wstring(region.Width)+L" × "+to_wstring(region.Height)+L" px";}
    void ruler(Graphics& g){
        int x=region.X,y=region.Y;
        Pen p(tint,1);
        for(int i=0;i<region.Width;i+=10)g.DrawLine(&p,x+i,y,x+i,y+(i%50?5:12));
        for(int i=0;i<region.Height;i+=10)g.DrawLine(&p,x,y+i,x+(i%50?5:12),y+i);
        g.DrawLine(&p,x,y,region.GetRight(),region.GetBottom());
        Rect tag(clamp(x,0,max(0,W-256)),y>=40?y-38:y+16,254,30);
        roundBox(g,tag,6,bg);
        text(g,dimensions()+L"     ↗ "+to_wstring(int(round(hypot(region.Width,region.Height))))+L" px",tag,13,ink,true,true);
    }
    Str toolName(int id)override{
        if(id==110)return video?L"Switch to screenshot (V)":L"Quick Record (V)";
        if(id==111)return voice?L"Microphone on":L"Microphone off";
        if(id==112)return sound?L"System audio on":L"System audio off";
        if(id==113)return fast?L"60 fps":L"30 fps";
        if(id==114)return L"Start recording";
        if(id==99)return L"Translate (T)";
        if(id==122)return L"Smart Capture (S)";
        if(id==118)return L"Copy table";
        if(id==90)return L"Copy text (O)";
        if(id==91)return L"Read QR (Q)";
        if(id==93)return L"Pixel ruler (M)";
        if(id==61)return L"More tools";
        if(id==60)return L"Back";
        if(id==22&&measuring)return L"Copy dimensions (Ctrl+C)";
        if(!selecting&&!video)for(int i=0;i<7;++i)
            if(id==numberTools[i])return symbolName(id)+L" ("+to_wstring(i+1)+L")";
        if(id==40)return L"Stroke width   "+to_wstring(width)+L" px";
        if(id>=30&&id<36)return hexColor(colors[id-30]);
        return symbolName(id);
    }

    int tool=Arrow,width=3,palette=0,pressed=-1;
    bool hideBar=false,selecting=true,down=false,pin=false,windowMode=false,move=false;
    Color colors[6]={Color(255,255,82,89),Color(255,255,215,68),Color(255,95,223,172),Color(255,71,162,255),Color::White,Color::Black};
    Point a;Rect region;
    Pic result;vector<Mark> history,redo;vector<Rect> windows;
    Mark current{};
    static BOOL CALLBACK collect(HWND hwnd,LPARAM l){
        auto self=(Capture*)l;if(!IsWindowVisible(hwnd)||IsIconic(hwnd)||(GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&WS_EX_TOOLWINDOW))return TRUE;
        DWORD cloaked=0;DwmGetWindowAttribute(hwnd,14,&cloaked,sizeof cloaked);if(cloaked)return TRUE;
        RECT r;if(FAILED(DwmGetWindowAttribute(hwnd,9,&r,sizeof r)))GetWindowRect(hwnd,&r);
        Rect local(r.left-self->ox,r.top-self->oy,r.right-r.left,r.bottom-r.top);
        local.Intersect(Rect(0,0,self->W,self->H));if(local.Width>20&&local.Height>20)self->windows.push_back(local);
        return TRUE;
    }
    void locate(){
        POINT pt{mouse.X+ox,mouse.Y+oy};MONITORINFO mi={sizeof mi};GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi);
        auto r=mi.rcMonitor;monitor={r.left-ox,r.top-oy,r.right-r.left,r.bottom-r.top};
        static HMONITOR prior=nullptr;static int dpi=96;
        auto display=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
        if(display!=prior){prior=display;dpi=displayDpi(display);}
        barScale=dpi/96.f;
        if(windowMode&&!down){region=monitor;for(auto win:windows)if(win.Contains(mouse)){region=win;break;}}
    }
    bool offerRecord()const{return !translateOnSelect&&!afterSelection&&!measuring;}
    float barScale=1;
    struct BarTransform{
        Capture& c; Graphics& g; GraphicsState state;size_t start;int x,y;float k;
        BarTransform(Capture& owner,Graphics& graphics,int left,int top,float scale)
            :c(owner),g(graphics),state(g.Save()),start(c.hits.size()),x(left),y(top),k(scale){
            g.TranslateTransform(float(x),float(y));g.ScaleTransform(k,k);
        }
        ~BarTransform(){
            g.Restore(state);
            for(size_t i=start;i<c.hits.size();++i){
                auto& r=c.hits[i].first;
                r=Rect(x+int(round(r.X*k)),y+int(round(r.Y*k)),int(round(r.Width*k)),int(round(r.Height*k)));
            }
        }
    };
    float stripScale(int width)const{return min(barScale,max(.5f,(monitor.Width-16.f)/width));}
    Rect modeBar()const{
        int width=offerRecord()?246:200;
        float k=stripScale(width);width=int(round(width*k));
        return {monitor.X+(monitor.Width-width)/2,monitor.Y+int(30*k),width,int(round(50*k))};
    }
    // Apply the tint to the toolbar layer.
    Color barSurface()const{
        return Color((DWORD(look.surfaceAlpha(light,glass)*90+165)<<24)|look.surfaceRGB(light));
    }
    void modeToolbar(Graphics& g){
        PaintPalette toolbarColors(light,look);
        Rect bar=modeBar();
        int width=offerRecord()?246:200;
        BarTransform transform(*this,g,bar.X,bar.Y,stripScale(width));
        roundBox(g,{0,0,width,50},14,barSurface());
        Strip row{*this,g,10,8};
        row.icon(51,!windowMode);row.icon(52,windowMode);row.icon(53);row.icon(54);
        row.divider();
        if(offerRecord()){row.icon(110,video);row.divider();}
        row.icon(44);
    }
    void selectionChange(Rect before){
        // Subtract the unchanged interior; keep both old and new borders.
        Rect common=before;common.Intersect(region);common.Inflate(-6,-6);
        for(Rect r:{before,region}){
            r.Inflate(6,6);
            if(common.Width<=0||common.Height<=0){dirty(r);continue;}
            dirty({r.X,r.Y,r.Width,common.Y-r.Y});
            dirty({r.X,common.GetBottom(),r.Width,r.GetBottom()-common.GetBottom()});
            dirty({r.X,common.Y,common.X-r.X,common.Height});
            dirty({common.GetRight(),common.Y,r.GetRight()-common.GetRight(),common.Height});
        }
    }
    void select(Rect r){
        r.Intersect(Rect(0,0,W,H));if(r.Width<2||r.Height<2)return;
        region=r;selecting=down=windowMode=false;hover=-1;repaint();
        if(translateOnSelect||afterSelection){PostMessageW(h,Protocol::CaptureAction,translateOnSelect?99:afterSelection,0);translateOnSelect=false;afterSelection=0;}
    }
    void reset(){
        history.clear();redo.clear();hideBar=false;selecting=true;windowMode=down=false;region={};repaint();
    }
    void paintMarks(Graphics& g){
        for(auto& m:history)m.paint(g);
        if(down&&!move)current.paint(g);
    }
    Pic flatten(){
        auto pic=crop(desktop,region);Graphics g(pic.get());g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.TranslateTransform(float(-region.X),float(-region.Y));paintMarks(g);return pic;
    }
    void toolbar(Graphics& g){
        PaintPalette toolbarColors(light,look);
        int widthDip=video?252:extended?268:820;
        float k=stripScale(widthDip);
        int barW=int(round(widthDip*k)),barH=int(round(50*k));
        int left=clamp(region.X+region.Width/2-barW/2,monitor.X+8,max(monitor.X+8,monitor.GetRight()-barW-8));
        int y=region.GetBottom()+14;
        if(y+barH>monitor.GetBottom()-8)y=region.Y>monitor.Y+barH+16?region.Y-barH-12:monitor.GetBottom()-barH-14;
        rectBar={left,y,barW,barH};
        BarTransform transform(*this,g,left,y,k);
        left=y=0;
        roundBox(g,{-1,-1,widthDip+2,52},15,Color(120,188,195,210));roundBox(g,{0,0,widthDip,50},14,barSurface());
        Strip row{*this,g,left+9,y+8};
        if(video){
            row.icon(60);row.divider();row.icon(111,voice);row.icon(112,sound);
            Rect r(row.x,y+8,40,34);hits.emplace_back(r,113);
            text(g,fast?L"60":L"30",r,14,hover==113?tint:ink,true,true);
            row.x+=40;row.divider();row.icon(114);row.icon(44);return;
        }
        if(extended){
            row.icon(60);row.divider();row.icon(91);row.icon(118);row.icon(93,measuring);
            row.icon(43);row.icon(22);row.icon(44);return;
        }
        for(int id:{Arrow,Box,CircleTool,PenTool,Marker,Step,Type})row.icon(id,tool==id);
        row.divider();row.palette(colors,palette,30);row.icon(40,false,40,width);
        row.divider();for(int id:{41,42})row.icon(id);
        row.divider();for(int id:{122,90,99,61,110,20,21,22,44})row.icon(id);
    }
    Rect rectBar;
    void draw(Graphics& g)override{
        background(g);
        {
            auto state=g.Save();g.ExcludeClip(region);SolidBrush shade(Color(138,5,8,15));g.FillRectangle(&shade,0,0,W,H);g.Restore(state);
            if(region.Width>0){
                if(!selecting&&!video){auto s=g.Save();g.SetClip(region,CombineModeIntersect);paintMarks(g);g.Restore(s);}
                Pen p(tint,2);g.DrawRectangle(&p,region);
                for(int x:{region.X,region.GetRight()})for(int y:{region.Y,region.GetBottom()})roundBox(g,{x-4,y-4,8,8},3,ink);
            }
            if(measuring&&region.Width>0)ruler(g);
            if(!selecting){if(!hideBar)toolbar(g);else rectBar={};return;}
            if(!down)modeToolbar(g);
        }
    }
    void click(int id)override{
        if(id==110||id==60&&video){video=!video;extended=measuring=false;hover=-1;repaint();return;}
        if(video&&id>=111&&id<=114){
            if(id==111)voice=!voice;
            if(id==112)sound=!sound;
            if(id==113)fast=!fast;
            if(id==114){record=true;hideTip();finish();return;}
            hideTip();repaint();return;
        }
        if(id==61||id==60){extended=id==61;if(!extended)measuring=false;hover=-1;repaint();return;}
        if(id==93){measuring=!measuring;extended=true;repaint();return;}
        if(id==99){auto image=flatten();ShowWindow(h,SW_HIDE);safe([&]{translateCapture(image,ox+region.X,oy+region.Y);});finish();return;}
        if(id==122||id==118){
            auto image=flatten();hideTip();ShowWindow(h,SW_HIDE);
            safe([&]{smartSelection(h,image,id==118);});finish();return;
        }
        if(id==90){Vision::copyOCR(h,flatten());close();return;}
        if(id==91){copyText(h,Vision::scan(flatten()));close();return;}
        if(measuring&&id==22){copyText(h,dimensions());close();return;}
        if((id>=1&&id<=6)||id==CircleTool)tool=id;
        if(id>=30&&id<36)palette=id-30;
        if(id==40)width=width==3?6:width==6?10:width==10?2:3;
        if(id==41&&!history.empty()){redo.push_back(history.back());history.pop_back();}
        if(id==42&&!redo.empty()){history.push_back(redo.back());redo.pop_back();}
        if(id==43)reset();
        if(id==44)close();
        if(id==51||id==52){windowMode=id==52;region={};locate();}
        if(id==53)select(monitor);if(id==54)select({0,0,W,H});
        if(id==22||id==20||id==21){
            result=flatten();
            if(id==21){exportPNG(h,result);return;}
            if(id==22)copyPic(h,result);else pin=true;
            close();
        }
        repaint();
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==Protocol::CaptureAction){if(w==122||w==118||w==99||(w>=90&&w<=91))click(int(w));return 0;}
        if(m==WM_PAINT)return paintDesktop();
        track(m,l,w);
        if(m==WM_KEYDOWN){
            bool ctrl=GetKeyState(VK_CONTROL)<0;
            if(w==VK_ESCAPE){close();return 0;}
            if(w=='V'&&!ctrl&&!down&&(!selecting||offerRecord())){
                if(!(l&(1LL<<30)))click(110);
                return 0;
            }
            if(selecting){
                if(w=='W')click(52);if(w=='R')click(51);if(w=='F')click(53);if(w=='A')click(54);
            }else if(!down){
                if(video)return 0;
                if(w=='S'&&!ctrl){click(122);return 0;}
                if(w=='T'){click(99);return 0;}
                if(w=='O'||w=='Q'||w=='M'){click(w=='O'?90:w=='Q'?91:93);return 0;}
                if(w==VK_TAB){hideBar=!hideBar;repaint();return 0;}
                if(w==VK_RETURN||(ctrl&&w=='C'))click(22);if(ctrl&&w=='S')click(21);
                if(ctrl&&w=='Z')click(41);if(ctrl&&w=='Y')click(42);if(w=='P')click(20);
                if(w>='1'&&w<='7')click(numberTools[w-'1']);
                int dx=(w==VK_RIGHT)-(w==VK_LEFT),dy=(w==VK_DOWN)-(w==VK_UP);
                if(dx||dy){
                    if(GetKeyState(VK_SHIFT)<0){region.Width=clamp(region.Width+dx,2,W-region.X);region.Height=clamp(region.Height+dy,2,H-region.Y);}
                    else{region.X=clamp(region.X+dx,0,W-region.Width);region.Y=clamp(region.Y+dy,0,H-region.Height);}
                    repaint();
                }
            }
            return 0;
        }
        if(m==WM_RBUTTONUP){if(selecting)close();else click(41);return 0;}
        if(m==WM_MOUSEMOVE||m==WM_LBUTTONDOWN||m==WM_LBUTTONUP){
            Rect prior=region,oldMonitor=monitor;int previous=hover;Point priorMouse=mouse;
            mouse={clamp(int(GET_X_LPARAM(l)),0,W-1),clamp(int(GET_Y_LPARAM(l)),0,H-1)};
            if(selecting&&!down&&(windowMode||!monitor.Contains(mouse)))locate();
            int id=hit(mouse.X,mouse.Y);hover=id;SetCursor(LoadCursor(nullptr,id>=0?IDC_HAND:IDC_CROSS));
            if(m==WM_MOUSEMOVE&&!down){
                if(selecting&&!monitor.Equals(oldMonitor)){repaint();return 0;}
                if(windowMode&&!region.Equals(prior))selectionChange(prior);
                if(previous!=id)dirty(selecting?modeBar():rectBar);
                return 0;
            }
            if(m==WM_LBUTTONDOWN){
                if(id>=0){pressed=id;return 0;}
                if(video&&!selecting){reset();return 0;}
                if(windowMode){select(region);return 0;}
                if(measuring&&!selecting&&!rectBar.Contains(mouse)){
                    if(!history.empty()||!redo.empty())return 0;
                    reset();rectBar={};
                }
                if(!selecting&&(!region.Contains(mouse)||rectBar.Contains(mouse)))return 0;
                a=mouse;current={tool,a,a,colors[palette],width,{a},L""};
                if(!selecting&&tool==Type){
                    current.label=Prompt().ask(L"Add text",L"");if(!current.label.empty()){history.push_back(current);redo.clear();}
                    repaint();return 0;
                }
                if(!selecting&&tool==Step)current.label=to_wstring(1+count_if(history.begin(),history.end(),[](auto& i){return i.tool==Step;}));
                down=true;SetCapture(h);if(selecting)dirty(modeBar());
            }
            if(down){
                if(selecting)region=bounds(a,mouse);
                else{current.b=mouse;if(tool==PenTool)current.points.push_back(mouse);}
            }
            if(down&&m==WM_MOUSEMOVE){
                if(selecting){if(measuring){Rect r;Rect::Union(r,prior,region);r.Inflate(270,48);dirty(r);}else selectionChange(prior);}
                else if(tool==PenTool){
                    auto& pts=current.points;
                    Rect r=bounds(pts[pts.size()>3?pts.size()-4:0],mouse);
                    for(size_t i=1;i<=min<size_t>(4,pts.size());i++){auto p=pts[pts.size()-i];Rect::Union(r,r,Rect(p.X,p.Y,1,1));}
                    r.Inflate(24,24);dirty(r);
                }else{
                    Rect r=bounds(a,priorMouse);Rect::Union(r,r,bounds(a,mouse));r.Inflate(42,42);dirty(r);
                }
                return 0;
            }
            if(m==WM_LBUTTONUP){
                if(pressed>=0){int prev=pressed;pressed=-1;if(id==prev)click(id);return 0;}
                if(down){ReleaseCapture();down=false;if(selecting){locate();select(region);}else{history.push_back(current);redo.clear();}}
            }
            repaint();return 0;
        }
        return View::message(m,w,l);
    }
    void start(){
        DwmFlush();
        ox=GetSystemMetrics(SM_XVIRTUALSCREEN);oy=GetSystemMetrics(SM_YVIRTUALSCREEN);
        W=GetSystemMetrics(SM_CXVIRTUALSCREEN);H=GetSystemMetrics(SM_CYVIRTUALSCREEN);
        POINT p;GetCursorPos(&p);mouse={p.x-ox,p.y-oy};locate();
        EnumWindows(collect,(LPARAM)this);
        desktop=freeze(ox,oy,W,H);
        create(L"Kitski Capture",W,H,true,ox,oy);loop();desktop.reset();
        if(pin)Pin().start(result,region.X+ox,region.Y+oy);
    }
};
