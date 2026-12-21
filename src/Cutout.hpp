#pragma once
namespace Matte {
struct Pixels {
    Pic pic; BitmapData bits{};
    Pixels(Pic p,UINT access):pic(p){
        Rect rect(0,0,p->GetWidth(),p->GetHeight());
        require(pic->LockBits(&rect,access,PixelFormat32bppARGB,&bits)==Ok,L"Cannot access image pixels.");
    }
    BYTE* row(int y){return (BYTE*)bits.Scan0+y*bits.Stride;}
    ~Pixels(){pic->UnlockBits(&bits);}
};
inline BYTE sample(const vector<BYTE>& mask,int w,int h,float x,float y){
    x=clamp(x,0.f,float(w-1));y=clamp(y,0.f,float(h-1));
    int i=int(x),j=int(y);float fx=x-i,fy=y-j;
    auto line=[&](int v){return mask[v*w+i]*(1-fx)+mask[v*w+min(i+1,w-1)]*fx;};
    return BYTE(.5f+line(j)*(1-fy)+line(min(j+1,h-1))*fy);
}
inline Pic composite(Pic image,const vector<BYTE>& alpha,int mw,int mh,bool trim=false){
    int w=image->GetWidth(),h=image->GetHeight(),l=w,r=-1,t=h,b=-1;
    require(alpha.size()==size_t(mw)*mh,L"Invalid cutout mask.");
    auto result=canvas(w,h);
    {
        Pixels src(image,ImageLockModeRead),dst(result,ImageLockModeWrite);
        for(int y=0;y<h;y++){
            auto a=src.row(y),p=dst.row(y);float v=(y+.5f)*mh/h-.5f;
            for(int x=0;x<w;x++,p+=4,a+=4){
                BYTE m=sample(alpha,mw,mh,(x+.5f)*mw/w-.5f,v);
                p[3]=BYTE((m*a[3]+127)/255);
                for(int c=0;c<3;c++)p[c]=p[3]?a[c]:0;
                if(trim&&p[3]>3){l=min(l,x);r=max(r,x);t=min(t,y);b=max(b,y);}
            }
        }
    }
    if(trim&&r>=l&&b>=t){
        Pic cropped(result->Clone(l,t,r-l+1,b-t+1,PixelFormat32bppARGB));
        require(cropped&&cropped->GetWidth(),L"Could not trim cutout.");return cropped;
    }
    return result;
}
}
static Pic removeBackground(Pic pic,Vision::Batch* batch=nullptr){
    vector<BYTE> mask;DWORD status=1;
    Vision::paddle(pic,&status,nullptr,&mask,true,nullptr,batch);
    require(!status&&mask.size()==1024*1024,L"Cutout could not start. Check the installed models.");
    return Matte::composite(pic,mask,1024,1024);
}
