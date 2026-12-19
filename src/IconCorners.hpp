#pragma once
#include <algorithm>
#include <cmath>

// Trim only straight joins. Short details and acute tips need less rounding.
namespace IconCorners {
template<class Point> struct Turn { Point in,out; };
template<class Point>
Turn<Point> bend(Point a,Point b,Point c,float radius=2.8f){
    float ax=a.x-b.x,ay=a.y-b.y,cx=c.x-b.x,cy=c.y-b.y;
    float u=std::sqrt(ax*ax+ay*ay),v=std::sqrt(cx*cx+cy*cy);
    if(u<.01f||v<.01f)return {b,b};
    float cosAngle=(ax*cx+ay*cy)/(u*v);
    if(cosAngle<-.999f)return {b,b};
    float t=(std::min)(radius,.46f*(std::min)(u,v))*(1.f-.54f*(std::max)(0.f,cosAngle));
    return {{b.x+ax*t/u,b.y+ay*t/u},{b.x+cx*t/v,b.y+cy*t/v}};
}
}
