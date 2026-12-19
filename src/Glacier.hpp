#pragma once
namespace Glacier {
    // Point Glacier, kept vector-sharp at the monitor's DPI.
    static void symbol(Graphics& g,int W,float size,float y,float t){
        auto state=g.Save();
        g.TranslateTransform(W*.5f,y);
        g.RotateTransform(-18.f*(1-t));
        float scale=size*(.76f+.24f*t)/100;
        g.ScaleTransform(scale,scale);
        g.TranslateTransform(-50.f,-50.f);
        GraphicsPath mark;
        mark.AddArc(3.f,3.f,92.f,92.f,90.f,270.f);
        mark.AddArc(23.f,23.f,52.f,52.f,-13.4f,-243.2f);
        mark.CloseFigure();
        Point arrow[]={{43,43},{97,59},{76,67},{94,85},{85,94},{67,76},{59,97}};
        mark.AddPolygon(arrow,7);
        LinearGradientBrush paint(Point(18,6),Point(81,92),Color(255,219,254,255),Color(255,81,106,255));
        Color stops[]={Color(255,219,254,255),Color(255,117,206,255),Color(255,81,106,255)};
        REAL at[]={0,.49f,1};
        paint.SetWrapMode(WrapModeTileFlipXY);
        paint.SetInterpolationColors(stops,at,3);
        g.FillPath(&paint,&mark);
        g.Restore(state);
    }
    static float entranceMark(Graphics& g,int W,bool light,bool motion,float entrance){
        float t=1-powf(1-min(1.f,entrance*1.55f),3);
        const int mid=W/2;
        // Render a click behind the mark. (43,43) is the pointer tip in
        // Symbol.svg. Match the icon transform throughout the entrance.
        if(motion&&entrance<1.f){
            float angle=-.314159265f*(1-t);
            float d=-7.f*.88f*(.76f+.24f*t);
            float x=mid+d*(cosf(angle)-sinf(angle));
            float y=125.f+d*(sinf(angle)+cosf(angle));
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
        symbol(g,W,88,125,t);
        return t;
    }
}
