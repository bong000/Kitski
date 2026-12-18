// Deterministic area-weighted palette: 1024 samples, 5 clusters. Runs only on a new cover.
struct AlbumPalette {
    ColorF dark=ColorF(0x141519),body=ColorF(0x292a2c),highlight=ColorF(0xebebeb);
    explicit AlbumPalette(const std::vector<DWORD>& pixels){
        struct Group{float r=0,g=0,b=0;int n=0;};
        Group clusters[5]{};
        auto sample=[&](int i){return ColorF(pixels[((i/32)*6+3)*192+(i%32)*6+3]&0xffffff);};
        auto distance=[](ColorF c,Group a){
            auto sq=[](float f){return f*f;};
            return sq(c.r-a.r)+sq(c.g-a.g)+sq(c.b-a.b);
        };
        for(int k=0;k<5;k++){
            float furthest=-1;
            for(int i=0;i<1024;i++){
                ColorF c=sample(i);float d=4;
                for(int j=0;j<k;j++)d=std::min(d,distance(c,clusters[j]));
                if(d>furthest){clusters[k]={c.r,c.g,c.b};furthest=d;}
            }
        }
        for(int pass=0;pass<6;pass++){
            Group sums[5]{};
            for(int i=0;i<1024;i++){
                ColorF c=sample(i);int best=0;
                for(int k=1;k<5;k++)if(distance(c,clusters[k])<distance(c,clusters[best]))best=k;
                auto& g=sums[best];g.r+=c.r;g.g+=c.g;g.b+=c.b;g.n++;
            }
            for(int j=0;j<5;j++){
                auto s=sums[j];if(s.n)clusters[j]={s.r/s.n,s.g/s.n,s.b/s.n,s.n};
            }
        }
        auto saturation=[](Group c){return std::max({c.r,c.g,c.b})-std::min({c.r,c.g,c.b});};
        auto peak=[](Group c){return std::max({.1f,c.r,c.g,c.b});};
        auto weight=[&](Group c){return c.n*(.6f+1.8f*saturation(c))*(.6f+std::min(.4f,peak(c)));};
        std::sort(clusters,clusters+5,[&](auto a,auto b){return weight(a)>weight(b);});
        auto main=clusters[0],second=clusters[1].n>80?clusters[1]:main,detail=main;
        for(auto c:clusters)if(c.n>=88&&saturation(c)>saturation(detail))detail=c;
        auto tone=[&](Group c,float value,float offset){
            float k=value/peak(c);
            return ColorF(offset+k*c.r,offset+k*c.g,offset+k*c.b);
        };
        body=tone(main,.30f,.045f);dark=tone(second,.115f,.034f);
        highlight=tone(detail,.53f,.45f);
    }
};
