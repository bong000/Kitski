#pragma once
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <string>
#include <string_view>
#include <vector>

namespace Calc {
using std::wstring;
using View=std::wstring_view;
struct Answer {
    wstring title,copy,detail;
    double value=0;
    bool valid=false;
};
inline Answer hint(const wchar_t* text){return {text,{},{}};}
inline wstring format(double n,bool grouped=false,bool shortUnit=false){
    wchar_t buf[64];
    auto pattern=std::trunc(n)==n&&std::abs(n)<=9007199254740991.?L"%.0f":shortUnit?L"%.10g":L"%.14g";
    swprintf(buf,64,pattern,n==0?0.:n);
    wstring s=buf;
    if(grouped&&s.find(L'e')==s.npos){
        int end=int(s.substr(0,s.find(L'.')).size());
        for(int i=end-3;i>int(n<0);i-=3)s.insert(i,1,L',');
    }
    return s;
}
inline Answer result(double n,wstring suffix={},wstring detail={}){
    if(!std::isfinite(n))return hint(L"Outside numeric range");
    return {format(n,true,!suffix.empty())+suffix,format(n),detail,n,true};
}
inline bool digit(wchar_t c){return c>=L'0'&&c<=L'9';}
inline bool letter(wchar_t c){return c>=L'a'&&c<=L'z';}
inline View trim(View v){
    while(!v.empty()&&v.front()==L' ')v.remove_prefix(1);
    while(!v.empty()&&v.back()==L' ')v.remove_suffix(1);
    return v;
}
struct Parser {
    View s;
    double last;
    int depth=0;
    bool percent=false,worked=false;
    const wchar_t* error=nullptr;
    static constexpr double pi=3.14159265358979323846;
    wchar_t peek(){while(!s.empty()&&s.front()==L' ')s.remove_prefix(1);return s.empty()?0:s.front();}
    bool eat(View word){
        peek();
        if(s.substr(0,word.size())!=word)return false;
        s.remove_prefix(word.size());return true;
    }
    double fail(const wchar_t* why=L"Finish the expression"){if(!error)error=why;return 0;}
    double atom(){
        percent=false;
        if(eat(L"(")){
            worked=true;double x=sum();
            if(!eat(L")"))return fail(L"Missing closing parenthesis");
            percent=false;return x;
        }
        if(eat(L"√")){worked=true;return std::sqrt(unary());}
        if(letter(peek())){
            size_t len=0;while(len<s.size()&&letter(s[len]))++len;
            if(s.substr(0,len)==L"log"&&s.substr(len,1)==L"2")++len;
            auto name=s.substr(0,len);s.remove_prefix(len);
            if(name==L"pi")return pi;
            if(name==L"e")return std::exp(1.);
            if(name==L"ans")return std::isfinite(last)?last:fail(L"No previous answer");
            if(!eat(L"("))return fail();
            worked=true;
            double x=sum();
            if(!eat(L")"))return fail(L"Missing closing parenthesis");
            percent=false;
            if(name==L"sqrt")return std::sqrt(x);
            if(name==L"cbrt")return std::cbrt(x);
            if(name==L"abs")return std::abs(x);
            if(name==L"ln")return std::log(x);
            if(name==L"log2")return std::log2(x);
            if(name==L"log")return std::log10(x);
            if(name==L"exp")return std::exp(x);
            if(name==L"sin")return std::sin(x);
            if(name==L"cos")return std::cos(x);
            if(name==L"tan")return std::tan(x);
            if(name==L"round")return std::round(x);
            if(name==L"floor")return std::floor(x);
            if(name==L"ceil")return std::ceil(x);
            return fail(L"Unknown function");
        }
        if(s.substr(0,2)==L"0x"||s.substr(0,2)==L"0b"){
            int base=s[1]=='x'?16:2;s.remove_prefix(2);
            double x=0;int n=0;
            while(!s.empty()){
                wchar_t c=s.front();int d=digit(c)?c-'0':c>='a'&&c<='f'?c-'a'+10:16;
                if(d>=base)break;
                s.remove_prefix(1);x=x*base+d;++n;
            }
            worked=true;return n?x:fail();
        }
        size_t n=0;bool dot=false;
        while(n<s.size()){
            if(s[n]=='.'&&!dot)dot=true;
            else if(!digit(s[n]))break;
            ++n;
        }
        if(n<=size_t(dot))return fail();
        if(n<s.size()&&s[n]=='e'){
            size_t j=n+1;
            if(j<s.size()&&(s[j]=='+'||s[j]=='-'))++j;
            if(j<s.size()&&digit(s[j])){while(j<s.size()&&digit(s[j]))++j;n=j;}
        }
        auto value=std::wcstod(wstring(s.substr(0,n)).c_str(),nullptr);
        s.remove_prefix(n);return value;
    }
    double unary(){
        if(++depth>32){--depth;return fail(L"Expression too deep");}
        double x=0;
        if(eat(L"-"))x=-unary();
        else if(eat(L"+"))x=unary();
        else{
            x=atom();
            while(!error){
                if(eat(L"%")||eat(L"percent")){x/=100;percent=true;}
                else if(eat(L"°"))x*=pi/180;
                else if(eat(L"²"))x*=x;
                else if(eat(L"³"))x*=x*x;
                else if(eat(L"!")){
                    if(x<0||x>170||x!=floor(x)){fail(L"Use a whole number from 0 to 170");break;}
                    double v=1;for(int i=2;i<=int(x);i++)v*=i;x=v;
                }else break;
                worked=true;
            }
            if(!error&&eat(L"^")){worked=true;double power=unary();x=std::pow(x,power);percent=false;}
        }
        --depth;return x;
    }
    double product(){
        double x=unary();
        while(!error){
            if(eat(L"/")){double d=unary();if(!d&&!error)return fail(L"Cannot divide by zero");x/=d;}
            else if(eat(L"mod")){double d=unary();if(!d&&!error)return fail(L"Cannot divide by zero");x=std::fmod(x,d);}
            else if(percent&&eat(L"off"))x=(1-x)*unary();
            else if(eat(L"*")||eat(L"of")||peek()=='('||s.substr(0,2)==L"pi"||
                    (peek()=='x'&&s.size()>1&&!letter(s[1])&&eat(L"x")))x*=unary();
            else break;
            worked=true;percent=false;
        }
        return x;
    }
    double sum(){
        double x=product();
        while(!error){
            bool minus=eat(L"-");if(!minus&&!eat(L"+"))break;
            double y=product();if(percent)y*=x;
            x+=minus?-y:y;worked=true;percent=false;
        }
        return x;
    }
};

struct Unit {const wchar_t* aliases;const wchar_t* label;int kind;double scale,offset=0;};
inline constexpr Unit units[]={
        {L"mm millimeter millimeters millimetre millimetres",L"mm",1,.001},
        {L"cm centimeter centimeters centimetre centimetres",L"cm",1,.01},
        {L"m meter meters metre metres",L"m",1,1},{L"km kilometers kilometer kilometres kilometre",L"km",1,1000},
        {L"ft feet foot '",L"ft",1,.3048},{L"in inch inches \"",L"in",1,.0254},
        {L"yd yards yard",L"yd",1,.9144},{L"mi miles mile",L"mi",1,1609.344},
        {L"g gram grams",L"g",2,1},{L"kg kilo kilos kilogram kilograms",L"kg",2,1000},{L"mg milligram milligrams",L"mg",2,.001},
        {L"lb lbs pounds pound",L"lb",2,453.59237},{L"oz ounces ounce",L"oz",2,28.349523125},
        {L"st stone stones",L"st",2,6350.29318},
        {L"c °c celsius centigrade degrees_celsius degree_celsius degrees_c degree_c",L"°C",3,1},{L"f °f fahrenheit degrees_fahrenheit degree_fahrenheit degrees_f degree_f",L"°F",3,5./9,-32*5./9},{L"k kelvin kelvins",L"K",3,1,-273.15},
        {L"s seconds second sec secs",L"s",4,1},{L"min minutes minute mins",L"min",4,60},{L"ms millisecond milliseconds",L"ms",4,.001},
        {L"h hours hour hr hrs",L"h",4,3600},{L"d day days",L"days",4,86400},{L"wk weeks week wks",L"weeks",4,604800},
        {L"bit bits",L"bits",5,.125},{L"b byte bytes",L"B",5,1},{L"kb kilobytes kilobyte",L"KB",5,1e3},{L"mb megabytes megabyte",L"MB",5,1e6},
        {L"gb gigabytes gigabyte",L"GB",5,1e9},{L"tb terabytes terabyte",L"TB",5,1e12},{L"kib kibibytes kibibyte",L"KiB",5,1024},{L"mib mebibytes mebibyte",L"MiB",5,1048576},
        {L"gib gibibytes gibibyte",L"GiB",5,1073741824},{L"tib tebibytes tebibyte",L"TiB",5,1099511627776.},
        {L"l liter liters litre litres",L"L",6,1},{L"ml milliliters milliliter millilitres millilitre",L"mL",6,.001},
        {L"gal gallons gallon us_gallons us_gallon",L"US gal",6,3.785411784},{L"cup cups us_cups us_cup",L"US cups",6,.2365882365},
        {L"mph miles_per_hour mile_per_hour",L"mph",7,.44704},{L"kph km/h kmh kilometers_per_hour kilometres_per_hour",L"km/h",7,1./3.6},{L"m/s mps meters_per_second metres_per_second",L"m/s",7,1},
        {L"m2 m² sqm square_meters square_metres square_meter square_metre sq_m",L"m²",8,1},{L"ft2 ft² sqft square_feet square_foot sq_ft",L"ft²",8,.09290304},{L"acre acres",L"acres",8,4046.8564224},
        {L"ha hectare hectares",L"ha",8,10000},{L"km² km2 square_kilometers square_kilometres",L"km²",8,1e6},
        {L"deg degrees degree °",L"°",9,Parser::pi/180},{L"rad radians radian",L"rad",9,1},
        {L"j joules joule",L"J",10,1},{L"kj kilojoules kilojoule",L"kJ",10,1000},{L"kcal calories kilocalories calorie",L"kcal",10,4184},
        {L"t tonne tonnes metric_tons",L"t",2,1e6},
        {L"tsp teaspoons teaspoon",L"tsp",6,.00492892159375},
        {L"tbsp tablespoons tablespoon",L"tbsp",6,.01478676478125},
        {L"floz fluid_ounces fluid_ounce fl_oz",L"US fl oz",6,.0295735295625},
        {L"pt pints pint",L"US pt",6,.473176473},
        {L"qt quarts quart",L"US qt",6,.946352946},
        {L"yr years year",L"years",4,31536000},
        {L"kbps kilobits_per_second",L"kbps",11,1000},
        {L"mbps megabits_per_second",L"Mbps",11,1e6},
        {L"gbps gigabits_per_second",L"Gbps",11,1e9},
        {L"bps bits_per_second",L"bps",11,1},
        {L"mb/s megabytes_per_second",L"MB/s",11,8e6},
        {L"megabits megabit mbit",L"Mbit",5,125000},
        {L"gigabits gigabit gbit",L"Gbit",5,125000000}
    };
#include "CalcLanguage.hpp"
#include "Currencies.hpp"
using Exchange=Answer(*)(double,const wstring&,const wstring&);
inline Answer evaluate(wstring input,double last=NAN,Exchange exchange=nullptr,wstring* suffix=nullptr,Options* options=nullptr){
    if(options)options->clear();
    if(suffix)suffix->clear();
    if(input.size()>96)return {};
    for(auto& c:input){
        if(c>='A'&&c<='Z')c+=32;
        else if(c==L'×'||c==L'·')c='*';
        else if(c==L'÷')c='/';
        else if(c==L'−')c='-';
        else if(c==L'\t'||c==L'\n'||c==L'\r'||c==0xa0)c=' ';
        else if(c>=0x660&&c<=0x669)c-=0x660-'0';
        else if(c==0x66b)c='.';
    }
    if(input.find(L"  ")!=input.npos)
        input.erase(std::unique(input.begin(),input.end(),[](auto a,auto b){return a==' '&&b==' ';}),input.end());
    View q=trim(input);
    if(!q.empty()&&letter(q.front())&&ends(q,L"?"))q=trim(q.substr(0,q.size()-1));
    if(q.empty())return {};
    bool forced=q.front()=='=';
    if(forced)q=trim(q.substr(1));
    if(!q.empty()&&q.back()=='='){forced=true;q=trim(q.substr(0,q.size()-1));}
    if(q.empty())return forced?hint(L"Type a calculation"):Answer{};
    for(View prefix:{L"how much is ",L"how much are ",L"convert ",L"what is ",L"what's ",L"calculate "})
        if(starts(q,prefix)){q=trim(q.substr(prefix.size()));break;}
    if(starts(q,L"the "))q=trim(q.substr(4));
    if(q.empty())return {};
    wstring phrasing;
    bool reversed=false;
    if(starts(q,L"how many ")){
        q.remove_prefix(9);
        for(View join:{L" are there in ",L" are in ",L" is in ",L" in "}){
            auto pos=q.find(join);if(pos==q.npos)continue;
            auto amount=trim(q.substr(pos+join.size()));
            if(starts(amount,L"a ")||starts(amount,L"an "))amount=amount.substr(amount.find(' ')+1);
            if(unit(amount))phrasing=L"1 ";
            phrasing+=amount;phrasing+=L" to ";phrasing+=q.substr(0,pos);
            q=phrasing;reversed=true;break;
        }
    }
    if(q.empty())return {};
    wstring numbers;
    if(q.find(' ')!=q.npos){
        numbers=simpleNumbers(q);q=numbers;
    }
    wstring words;
    bool percentage=starts(q,L"what percent")||q.find(L" is what percent")!=q.npos;
    if((q.find(L" to ")==q.npos&&q.find(L" in ")==q.npos&&q.find(L" into ")==q.npos)||
       q.find(L" to the power of ")!=q.npos||q.find(L" raised to ")!=q.npos){
        if(q.find(' ')!=q.npos){
            words=mathWords(q);q=words;
            if(q.empty())return hint(L"Enter a number");
        }
        if(q.size()>=3&&letter(q.front())&&suffix){
            suggestMath(q,suffix);
            if(!suffix->empty())return hint(L"Enter a number");
        }
    }
    bool numeric=digit(q.front())||View(L".+-($£€¥₹√").find(q.front())!=q.npos;
    if(!numeric&&!forced&&q.find(wchar_t(0x3c0))==q.npos&&q.find('(')==q.npos&&q!=L"pi"&&q!=L"ans"&&q.substr(0,3)!=L"ans"&&
       q.substr(0,2)!=L"pi"&&q.find(L" to ")==q.npos&&q.find(L" in ")==q.npos&&q.find(L" into ")==q.npos)return {};
    wstring normalized;
    if(q.find_first_of(L",π")!=q.npos){
        size_t digits=0;bool grouped=false;
        for(size_t i=0;i<q.size();i++){
            if(q[i]==','){
                if(!digits||digits>3||i+3>=q.size()||!digit(q[i+1])||!digit(q[i+2])||!digit(q[i+3])||
                   (i+4<q.size()&&digit(q[i+4]))||grouped)return hint(L"Check number separators");
                digits=0;continue;
            }
            if(!digit(q[i])){digits=0;grouped=q[i]=='.'||q[i]=='e';}else ++digits;
            if(q[i]==L'π')normalized+=L"pi";else normalized+=q[i];
        }
        q=normalized;
    }
    auto split=q.rfind(L" to ");if(split==q.npos)split=q.rfind(L" in ");
    if(split==q.npos)split=q.rfind(L" into ");
    if(split!=q.npos){
        View left=trim(q.substr(0,split)),right=trim(q.substr(split+(q.substr(split,6)==L" into "?6:4)));
        if(left.empty()||right.empty())return {};
        // Try the source dimension first: "pounds in kg" is mass,
        // while "pounds in euros" goes through the currency resolver.
        const Unit *a=nullptr,*b=nullptr;
        View amount=left;
        double n=0;
        bool combined=false;
        if(numeric){
            for(size_t i=1;i<left.size();i++){
                if(left[i]==' '||letter(left[i-1]))continue;
                if((b=unit(left.substr(i)))){amount=trim(left.substr(0,i));break;}
            }
            auto firstUnit=left.find_first_of(L"abcdefghijklmnopqrstuvwxyz'\"");
            if(firstUnit!=left.npos&&left.find_first_of(L"0123456789",firstUnit)!=left.npos){
                const Unit* first=nullptr;
                combined=compound(left,n,first);
                if(combined)b=first;
            }
        }
        wstring tail;
        if(b){
            a=unit(right,b->kind,&tail,reversed?nullptr:options);
            if(options&&!options->empty())return hint(L"Choose a unit");
        }
        wstring from,to;
        if(!a){
            from=sourceCurrency(left);
            if(!from.empty()){
                to=currency(right,&tail);
                if(to.empty())return hint(L"Choose a currency");
                amount=left.empty()?View(L"1"):left;
            }else{
                if(b)return hint(L"Check the units");
                if(!numeric&&!forced)return {};
                if(starts(L"binary",right)){tail=View(L"binary").substr(right.size());right=L"bin";}
                else if(starts(L"decimal",right)){tail=View(L"decimal").substr(right.size());right=L"dec";}
                else if(starts(L"hexadecimal",right)){tail=View(L"hexadecimal").substr(right.size());right=L"hex";}
                else return hint(L"Unknown unit or currency");
            }
        }
        if(!combined){
            wstring expression;
            if(amount.find(' ')!=amount.npos){expression=mathWords(amount);amount=expression;}
            Parser p{amount,last};n=p.sum();
            if(p.error||!trim(p.s).empty()||!std::isfinite(n))
                return numeric?hint(L"Check the amount"):Answer{};
        }
        if(suffix&&!reversed)*suffix=tail;
        if(a){
            double v=(n*b->scale+b->offset-a->offset)/a->scale;
            if(a->kind==3&&std::abs(v)<1e-12)v=0;
            wstring detail;
            if(View(a->label)==L"ft"&&v>=0&&v<10000){
                auto inches=std::round(v*12);
                detail=format(floor(inches/12))+L"′ "+format(fmod(inches,12))+L"″";
            }
            return result(v,L" "+wstring(a->label),detail);
        }
        if(!to.empty())return exchange?exchange(n,from,to):hint(L"Rates unavailable");
        if(right==L"dec")return result(n);
        if(n<0||n>9007199254740991.||floor(n)!=n)return hint(L"Use a positive whole number");
        unsigned base=right==L"hex"?16:2;
        auto v=static_cast<unsigned long long>(n);wstring repr;
        do{repr+=L"0123456789ABCDEF"[v%base];v/=base;}while(v);
        std::reverse(repr.begin(),repr.end());repr=(base==16?L"0x":L"0b")+repr;
        if(repr.size()>28)return {repr.substr(0,28),repr,repr.substr(28),n,true};
        return {repr,repr,{},n,true};
    }
    if(numeric&&suffix){
        auto name=amountUnit(q);
        if(!name.empty()&&letter(name.front())&&q.find_first_of(L"()+-*/^%")==q.npos){
            if(unit(name,0,suffix,options))return hint(L"Convert with in or to");
            if(options&&!options->empty())return hint(L"Choose a unit");
        }
        suggestMath(q,suffix);
    }
    Parser p{q,last};double value=p.sum();
    if(p.error||!trim(p.s).empty()){
        if(!numeric&&!forced&&!p.worked)return {};
        return hint(p.error?p.error:L"Check the expression");
    }
    if(!p.worked&&!numeric&&!forced&&q!=L"pi"&&q!=L"ans")return {};
    if(std::isnan(value))return hint(L"No real result");
    return result(value,percentage?L"%":L"");
}
}
