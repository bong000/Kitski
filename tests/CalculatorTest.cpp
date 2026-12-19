#define NOMINMAX
#include <windows.h>
#include <chrono>
#include <iostream>
#include <fstream>
#include "Exchange.hpp"

int main(int argc,char** argv){
    int checks=0;
    auto check=[&](bool ok){if(!ok){std::cerr<<"Failed check "<<checks+1<<"\n";exit(1);}++checks;};
    auto answer=[](const wchar_t* q){return Calc::evaluate(q,42,Rates::convert);};
    auto expect=[&](const wchar_t* q,double value){
        auto a=answer(q);
        if(!a.valid||std::abs(a.value-value)>1e-9){std::wcerr<<q<<L": "<<a.title<<L"\n";exit(1);}
        ++checks;
    };
    expect(L"1250 * 1.15",1437.5);expect(L"15% of 840",126);expect(L"15% off 200",170);expect(L"12 percent of 50",6);
    expect(L"100 + 15%",115);expect(L"80 - 25%",60);expect(L"4 * 50%",2);
    expect(L"=sqrt(144)",12);expect(L"√144",12);expect(L"(12+4)/2",8);
    expect(L"2(3+4)",14);expect(L"pi * 2",2*Calc::Parser::pi);expect(L"π",Calc::Parser::pi);
    expect(L"sin(30°)",.5);expect(L"cos(pi)",-1);expect(L"2^3^2",512);
    expect(L"-2^2",-4);expect(L"2^-3",.125);expect(L"2³+3²",17);
    expect(L"1.2e-3 x 10",.012);expect(L"10 mod 3",1);expect(L"5!",120);
    expect(L"ans/2",21);expect(L"log2(8)",3);expect(L"1,234,567 + 2",1234569);
    expect(L"١٢ × ٣",36);expect(L"180 cm in ft",180/30.48);expect(L"2 GiB in MB",2147.483648);
    expect(L"1 GB to MB",1000);expect(L"1 kg to g",1000);expect(L"32°F to °C",0);
    expect(L"-40 c in f",-40);expect(L"10 m/s to km/h",36);expect(L"2 hours to min",120);
    expect(L"1 ft to in",12);expect(L"1 acre to m2",4046.8564224);
    expect(L"2+3 km in m",5000);expect(L"0xff to dec",255);expect(L"0b100 to hex",4);
    check(answer(L"180 cm in ft").detail==L"5′ 11″");
    check(answer(L"0.1+0.2").copy==L"0.3");
    check(answer(L"2 GiB in MB").copy==L"2147.483648");
    check(answer(L"255 to hex").copy==L"0xFF");
    auto bits=answer(L"2^47 to bin");check(bits.title+bits.detail==bits.copy&&bits.copy.size()==50);
    check(answer(L"0x1FFFFFFFFFFFFF").copy==L"9007199254740991");
    for(auto q:{L"2+",L"1/0",L"sqrt(-1)",L"12 ft to kg",L"1,,3",L"1e999",L"(-1)!",L"1+()",L"0x",L"2*3+4?",L"1..2",L"1..",L"2^99999",L"1/0+1",L"(((((((((((((((((((((((((((((((((((((3"} )
        check(!answer(q).valid);
    for(auto q:{L"capture",L"pick colour",L"png to jpg",L"move to shelf",L"music",L"screen",L"convert",L"timer"})
        check(answer(q).title.empty());
    Rates::Table t;
    check(!Rates::parse("<html>unavailable</html>",t));
    if(argc>=2){
        if(std::string(argv[1])=="fetch")check(Rates::download(t));
        else{
            std::ifstream f(argv[1]);std::string xml((std::istreambuf_iterator<char>(f)),{});
            check(Rates::parse(xml,t));
        }
        std::cout<<t.date<<" USD "<<t.lookup(L"USD")<<" GBP "<<t.lookup(L"GBP")<<"\n";
    }else{
        t.data[0]={"USD",1.2};t.data[1]={"GBP",.9};t.fetched=Rates::now();
    }
    Rates::european.loaded=true;Rates::european.cache=t;
    double gbp=std::round(10000*t.lookup(L"GBP")/t.lookup(L"USD"))/100;
    expect(L"100 USD to GBP",gbp);expect(L"$100 in GBP",gbp);expect(L"usd 100 in gbp",gbp);
    Rates::european.cache.fetched=1;expect(L"100 usd in gbp",gbp);
    check(!answer(L"1 GBP to XYZ").valid);
    Rates::World world{};
    if(argc==2&&std::string(argv[1])=="fetch")check(Rates::download(world));
    else if(argc==3){
        std::ifstream f(argv[2]);std::string json((std::istreambuf_iterator<char>(f)),{});
        check(Rates::parseWorld(json,world));
        check(!Rates::parseWorld(json.substr(0,100),world));
    }else{
        world.data[0]={"USD","2026-01-01",1.25};world.data[1]={"PKR","2026-01-02",350};
        world.data[2]={"EUR","2026-01-01",1};world.fetched=Rates::now();
    }
    Rates::global.loaded=true;Rates::global.cache=world;
    auto pkr=std::round(10000*world.find(L"PKR")->value/world.find(L"USD")->value)/100;
    for(auto q:{L"100 usd in pakistani",L"100 usd in pak",L"100 usd in pa",L"100 usd to pakistan",
                L"100 US dollars into Pakistani rupees",L"100 dollars to PKR",L"how much is $100 in pakistani rupee",
                L"100 american in pakistani r",L"100 USD in Pakistani Rupees"})expect(q,pkr);
    expect(L"100 pakistani rupees in us dollars",std::round(10000*world.find(L"USD")->value/world.find(L"PKR")->value)/100);
    std::wstring tail;
    auto autocompleted=Calc::evaluate(L"100 usd in pakistani",42,Rates::convert,&tail);
    check(autocompleted.valid&&tail==L" rupees"&&autocompleted.title.find(L"PKR")!=std::wstring::npos);
    check(!answer(L"100 USD in rupees").valid);
    int offered=0;
    Calc::choices(L"100 USD in rupees",[&](auto,const wchar_t* code){
        if(std::wstring(code)==L"PKR"||std::wstring(code)==L"INR")offered++;
    });
    check(offered==2);
    check(!answer(L"100 USD in p").valid);
    expect(L"100 dollars in pounds",gbp);
    expect(L"100 kg to pounds",100000/453.59237);
    expect(L"how many feet are in 180 centimeters?",180/30.48);
    expect(L"how many minutes in an hour",60);
    expect(L"convert five miles into kilometers",8.04672);
    expect(L"how much is thirty two degrees fahrenheit in celsius",0);
    expect(L"180 cm in f",180/30.48);
    expect(L"20 c in f",68);
    expect(L"2 gigabytes in megaBYTES",2000);
    expect(L"1 square meter in square feet",1/.09290304);
    expect(L"60 miles per hour to kilometers per hour",96.56064);
    expect(L"5 feet 11 inches to cm",180.34);
    expect(L"1 hour 30 minutes in seconds",5400);
    expect(L"2 pounds 8 ounces to lb",2.5);
    expect(L"100 pounds in kg",45.359237);
    expect(L"10 pounds in dollars",std::round(1000*t.lookup(L"USD")/t.lookup(L"GBP"))/100);
    expect(L"5'11\" in cm",180.34);
    expect(L"5 ft 11 to cm",180.34);
    expect(L"1h 30m to minutes",90);
    expect(L"2 plus 3 miles in km",8.04672);
    expect(L"10 times five",50);
    expect(L"what is the square root of 144?",12);
    expect(L"cube root of 27",3);
    expect(L"sine of 30 degrees",.5);
    expect(L"what is twenty five plus seven",32);
    expect(L"8 times 3 minus 1",23);
    expect(L"12 divided by 4",3);
    expect(L"2 to the power of 8",256);
    expect(L"five squared",25);
    expect(L"half of 50",25);
    expect(L"what percent of 200 is 40",20);
    expect(L"40 is what percentage of 200",20);
    expect(L"twenty percent off 200",160);
    expect(L"2 gibibytes to megaby",2147.483648);
    Calc::Options options;
    auto complete=[&](const wchar_t* q){return Calc::evaluate(q,42,Rates::convert,&tail,&options);};
    auto suggestion=[&](const wchar_t* q,const wchar_t* rest){
        complete(q);if(tail!=rest){std::wcerr<<q<<L" gave ["<<tail<<L"]\n";exit(1);}++checks;
    };
    suggestion(L"180 cm in f",L"eet");
    suggestion(L"20 c to f",L"ahrenheit");
    suggestion(L"1 kg in pou",L"nds");
    suggestion(L"2 kilom",L"eters");
    suggestion(L"square ro",L"ot of ");
    suggestion(L"42 div",L"ided by ");
    suggestion(L"15 perc",L"ent ");
    suggestion(L"255 to he",L"xadecimal");
    check(!complete(L"1 hour to mi").valid&&options.size()>=2);
    check(complete(L"convert files").title.empty());
    check(complete(L"png to jpg").title.empty());
    std::cout<<checks<<" checks passed\n";
    auto start=std::chrono::steady_clock::now();size_t count=0;
    for(int i=0;i<20000;i++)for(auto s:{L"1250 * 1.15",L"sqrt(144)",L"15% of 840",L"2 GiB in MB",L"100 USD to GBP"})
        count+=answer(s).valid;
    check(count==100000);
    std::cout<<std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/count<<" us per evaluation\n";
}
