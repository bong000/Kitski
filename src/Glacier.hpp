#pragma once
namespace Glacier {
    // Decode once per window. GDI+ requires the stream to outlive the bitmap.
    struct Mark {
        ComPtr<IStream> stream;
        std::unique_ptr<Bitmap> fox;
        Bitmap* get(){
            if(!fox){
                auto res=FindResourceW(nullptr,MAKEINTRESOURCEW(102),RT_RCDATA);
                if(!res)return nullptr;
                auto bytes=static_cast<const BYTE*>(LockResource(LoadResource(nullptr,res)));
                if(!bytes)return nullptr;
                stream.Attach(SHCreateMemStream(bytes,SizeofResource(nullptr,res)));
                if(!stream)return nullptr;
                fox=std::make_unique<Bitmap>(stream.Get());
            }
            return fox.get();
        }
    };
    // Three 256-unit layers from the logo, hinged at the shoulder and ear.
    static void symbol(Mark& mark,Graphics& g,int W,float size,float y,float t,
                       float curl=0,float nod=0,float flick=0){
        auto fox=mark.get();
        if(!fox)return;
        auto state=g.Save();
        float side=size*(.91f+.09f*t);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.TranslateTransform((W-side)*.5f,y-side*.5f);
        g.ScaleTransform(side/256,side/256);
        auto pivot=[&](float x,float y,float angle){
            g.TranslateTransform(x,y);
            g.RotateTransform(angle);
            g.TranslateTransform(-x,-y);
        };
        auto layer=[&](int index){
            g.DrawImage(fox,RectF(0,0,256,256),index*256.f,0.f,256.f,256.f,UnitPixel);
        };
        auto body=g.Save();
        pivot(112,64,curl);
        layer(0);
        g.Restore(body);
        pivot(106,70,nod);
        auto ear=g.Save();
        pivot(155,48,flick);
        layer(1);
        g.Restore(ear);
        layer(2);
        g.Restore(state);
    }
    static float entranceMark(Mark& mark,Graphics& g,int W,bool motion,float entrance){
        float u=motion?std::clamp(entrance,0.f,1.f):1.f;
        auto ease=[&](float from,float to){
            float x=std::clamp((u-from)/(to-from),0.f,1.f);
            return x*x*(3-2*x);
        };
        // The tail lifts first. The muzzle follows, then one sleepy ear twitch.
        float t=1-powf(1-min(1.f,u*2.15f),3);
        float curl=11*(1-ease(0,.48f))-1.5f*(ease(.25f,.48f)-ease(.48f,.72f));
        float nod=-11*(1-ease(.12f,.64f))+2*(ease(.43f,.64f)-ease(.64f,.87f));
        float flick=-14*(ease(.57f,.70f)-ease(.70f,.84f))+4*(ease(.76f,.86f)-ease(.86f,1));
        symbol(mark,g,W,88,125-5*(1-t),t,curl,nod,flick);
        return t;
    }
}
