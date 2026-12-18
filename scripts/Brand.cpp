// Build-time artwork for the native icon resource. Coordinates in a 64-unit grid.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
using namespace std;
struct RGB {double r,g,b;};
RGB mix(RGB a,RGB b,double t){
    t=clamp(t,0.,1.);
    return {a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t};
}
bool logo(double x,double y,RGB& c){
    double edge=hypot(max(0.,abs(x)-16),max(0.,abs(y)-16));
    if(edge>15)return false;
    c=mix({40,112,213},{26,18,87},.52+(x*.4+y)/73);
    if(edge>14.2)c=mix(c,{145,204,255},.32);
    double u=.8660254*x-.5*y,v=.5*x+.8660254*y;
    double ellipse=hypot(u/27,v/9);
    bool orbit=ellipse<1.06&&hypot(u/24,v/5.6)>1;
    double radius=hypot(x,y);
    if(orbit)c={122,193,255};
    if(radius<18.6){
        double t=hypot(x+7,y+14)/32;
        c=t<.53?mix({191,252,255},{53,189,255},t/.53):mix({53,189,255},{101,73,240},(t-.53)/.47);
        if(v>0&&ellipse<1.38&&ellipse>1)c=mix(c,{21,38,135},.5*(1.38-ellipse)/.38);
    }
    if(orbit&&v>=0)c=mix({252,255,255},{183,237,255},(u+27)/54);
    return true;
}
int main(){
    ofstream f("assets/Oryn.ico",ios::binary);
    auto word=[&](int v,int count=2){while(count--){f.put(char(v&255));v>>=8;}};
    int sizes[]={16,20,24,32,40,48,64,128,256};
    word(0);word(1);word(9);
    int offset=6+9*16;
    for(int n:sizes){
        int bytes=40+n*(n*4+(n+31)/32*4);
        word(n,1);word(n,1);word(0);word(1);word(32);word(bytes,4);word(offset,4);offset+=bytes;
    }
    for(int n:sizes){
        word(40,4);word(n,4);word(n*2,4);word(1);word(32);word(0,4);word(n*n*4,4);word(0,16);
        for(int y=n-1;y>=0;y--)for(int x=0;x<n;x++){
            RGB sum{};int a=0;
            for(int i=0;i<8;i++)for(int j=0;j<8;j++){
                RGB c;
                if(logo((x+(i+.5)/8)*64/n-32,(y+(j+.5)/8)*64/n-32,c)){
                    a++;sum.r+=c.r;sum.g+=c.g;sum.b+=c.b;
                }
            }
            for(double v:{sum.b,sum.g,sum.r})word(int(v/max(1,a)+.5),1);
            word((a*255+32)/64,1);
        }
        word(0,n*((n+31)/32)*4);
    }
    return !f;
}
