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
    static void symbol(Mark& mark,Graphics& g,int W,float size,float y,float t,float awake=0){
        auto fox=mark.get();
        if(!fox)return;
        auto state=g.Save();
        float side=size*(.85f+.15f*t);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.DrawImage(fox,RectF((W-side)/2,y-side/2,side,side));
        if(awake>0){
            // Extend the tapered eyelid into a brief blink as the cursor settles.
            g.TranslateTransform((W-side)*.5f,y-side*.5f);
            g.ScaleTransform(side/256,side/256);
            GraphicsPath eye;
            eye.AddBezier(152.f,98.f,161.f,106-17*awake,171.f,110-20*awake,182.f,105.f);
            eye.AddBezier(182.f,105.f,177.f,118.f,159.f,115.f,152.f,98.f);
            SolidBrush brush(bg);g.FillPath(&brush,&eye);
        }
        g.Restore(state);
    }
    static float entranceMark(Mark& mark,Graphics& g,int W,bool light,bool motion,float entrance){
        float t=1-powf(1-min(1.f,entrance*1.55f),3);
        const int mid=W/2;
        // The fox's tail ends at (225,123) in the 256-unit vector.
        if(motion&&entrance<1.f){
            float scale=88.f*(.85f+.15f*t)/256;
            float x=mid+97*scale,y=125.f-5*scale;
            for(int i=0;i<2;++i){
                float delay=.08f+.19f*i;
                float u=(entrance-delay)/(1.f-delay);
                if(u<=0||u>=1)continue;
                float r=103*u*(2-u);
                int alpha=int((i?92:126)*min(1.f,u*10)*(1-u)*(1-u));
                if(!alpha||r<2)continue;
                GraphicsPath pool;
                pool.AddEllipse(x-r,y-r,2*r,2*r);
                PathGradientBrush wave(&pool);
                Color hue=light?Color(255,33,108,195):Color(255,113,202,255);
                auto tintAt=[&](int a){return Color(BYTE(a),hue.GetR(),hue.GetG(),hue.GetB());};
                Color colors[]={tintAt(0),tintAt(alpha/6),tintAt(alpha),tintAt(alpha/4),tintAt(0)};
                REAL stops[]={0,.055f,.095f,.16f,1.f};
                wave.SetInterpolationColors(colors,stops,5);
                g.FillPath(&wave,&pool);
            }
        }
        symbol(mark,g,W,88,125,t,motion?max(0.f,1.f-fabsf(entrance-.64f)*4):0);
        return t;
    }
}
