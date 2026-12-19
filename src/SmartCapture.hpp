#pragma once
#include "Exchange.hpp"
namespace Insight {
struct Cell {Rect box;Str value;};
inline vector<Cell> cells(const Vision::Readout& r){
    vector<Cell> out;wistringstream input(r.body);Str text;
    for(auto b:r.boxes){
        if(!getline(input,text))break;
        if(!text.empty()&&text.back()=='\r')text.pop_back();
        replace(text.begin(),text.end(),L'\t',L' ');
        if(b.Width>0&&b.Height>0&&!Calc::trim(text).empty())out.push_back({b,Str(Calc::trim(text))});
    }
    return out;
}
inline Str safeCell(Str s){
    // Keep pasted OCR text from being evaluated as a spreadsheet formula.
    auto i=s.find_first_not_of(L" \t\r\n\u00a0\ufeff");
    if(i!=Str::npos&&wcschr(L"=+-@",s[i])){
        if(s[i]!='-'||s.find_first_not_of(L"0123456789.,",i+1)!=Str::npos)s.insert(0,1,L'\'');
    }
    return s;
}
inline Str table(const Vision::Readout& read){
    auto v=cells(read);
    if(v.size()<4||v.size()>4096)return {};
    auto mid=[](const Cell& c){return c.box.Y+c.box.Height/2;};
    sort(v.begin(),v.end(),[&](auto& a,auto& b){return mid(a)<mid(b);});
    vector<vector<Cell>> rows;
    for(auto& c:v){
        if(rows.empty()||mid(c)-mid(rows.back()[0])>min(c.box.Height,rows.back()[0].box.Height)*.52)
            rows.emplace_back();
        rows.back().push_back(c);
    }
    if(rows.size()<2)return {};
    size_t cols=0,matched=0;
    for(auto& row:rows){
        sort(row.begin(),row.end(),[](auto& a,auto& b){return a.box.X<b.box.X;});
        cols=max(cols,row.size());
    }
    if(cols<2||cols>64)return {};
    auto& ref=*find_if(rows.begin(),rows.end(),[&](auto& r){return r.size()==cols;});
    Str out;
    for(auto& row:rows){
        vector<Str> fields(cols);size_t next=0;
        for(size_t i=0;i<row.size();i++){
            auto b=row[i].box;int best=INT_MAX;size_t column=next;
            for(size_t j=next;j<=cols-row.size()+i;j++){
                auto a=ref[j].box;
                int score=min({abs(a.X-b.X),abs(a.GetRight()-b.GetRight()),abs(a.X+a.Width/2-b.X-b.Width/2)});
                if(score<best){best=score;column=j;}
            }
            if(best<max(8,b.Height))matched++;
            fields[column]=safeCell(row[i].value);next=column+1;
        }
        if(!out.empty())out+=L"\r\n";
        for(size_t i=0;i<cols;i++){if(i)out+='\t';out+=fields[i];}
    }
    return matched>cols&&matched*3>=2*v.size()?out:Str{};
}
inline Str units(Str line){
    auto text=lower(line);
    if(text.size()>90||text.find_first_of(L"0123456789")==Str::npos)return {};
    if(text.back()==L'"'||text.back()==L'″'||text.find(L" ft ")!=Str::npos)return L"cm";
    auto name=Calc::amountUnit(text);
    auto u=Calc::unit(name);if(!u)return {};
    Str label=u->label;
    switch(u->kind){
        case 1:return label==L"ft"||label==L"in"?L"cm":label==L"mi"?L"km":label==L"km"?L"mi":L"ft";
        case 2:return label==L"lb"||label==L"oz"?L"kg":L"lb";
        case 3:return label==L"°F"?L"c":L"f";
        case 4:return label==L"min"?L"h":L"min";
        case 5:return label==L"MB"?L"MiB":L"MB";
        case 6:return label==L"L"||label==L"mL"?L"cups":L"ml";
        case 7:return label==L"mph"?L"km/h":L"mph";
        case 8:return label==L"ft²"?L"m2":L"ft2";
        case 9:return label==L"rad"?L"deg":L"rad";
        case 10:return label==L"kcal"?L"kj":L"kcal";
        default:return {};
    }
}
inline Calc::Answer calculation(Str line){
    replace(line.begin(),line.end(),L'′',L'\'');replace(line.begin(),line.end(),L'″',L'"');
    auto dest=units(line);
    if(!dest.empty()&&line.find(L" to ")==Str::npos&&line.find(L" in ")==Str::npos)line+=L" to "+dest;
    auto answer=Calc::evaluate(line);
    if(answer.valid&&line.find_first_not_of(L"0123456789., +-")==Str::npos&&line.find_first_of(L"+-",1)==Str::npos)return {};
    return answer;
}
inline Str phone(const Str& line){
    if(line.empty()||line.size()>30||line.find_first_not_of(L" +0123456789().-")!=Str::npos)return {};
    Str digits;
    for(auto c:line)if(Calc::digit(c))digits+=c;
    if(line.front()!='+'&&count_if(line.begin(),line.end(),[](wchar_t c){return c==' '||c=='-'||c=='('||c=='.';})<2)return {};
    if(digits.size()<7||digits.size()>15||(line.front()!=L'+'&&line.find_first_of(L"()- ")==Str::npos))return {};
    return (line.front()==L'+'?L"+":L"")+digits;
}
inline Str price(const Str& line){
    if(auto amount=Rates::price(line);!amount.empty())return amount;
    wistringstream in(line);Str prev,word;
    while(in>>word){
        if(auto amount=Rates::price(word);!amount.empty())return amount;
        if(!prev.empty())if(auto amount=Rates::price(prev+L" "+word);!amount.empty())return amount;
        prev=word;
    }
    return {};
}
inline void configure(){
    Str name=lower(Prompt().ask(L"Base currency (code or name)",Rates::baseCurrency()));
    auto code=Calc::currency(Calc::trim(name));
    require(!code.empty(),L"Enter a currency code such as PKR, USD or GBP.");
    require(RegSetKeyValueW(HKEY_CURRENT_USER,Rates::key,L"BaseCurrency",REG_SZ,code.c_str(),DWORD((code.size()+1)*2))==ERROR_SUCCESS,L"Could not save the currency.");
    report(L"Base currency: "+code);
}
inline void show(HWND owner,const Vision::Readout& read,bool tableOnly){
    require(!read.body.empty(),L"No text recognized.");
    auto grid=table(read);
    if(tableOnly){require(!grid.empty(),L"Select a table with aligned rows and columns.");copyText(owner,grid);report(L"Table copied");return;}
    vector<pair<Str,int>> rows;vector<Str> values;
    auto add=[&](Str label,int icon,Str value){
        if(!value.empty()&&find(values.begin(),values.end(),value)==values.end()){
            rows.emplace_back(label,icon);values.push_back(value);
        }
    };
    auto base=Rates::baseCurrency();Str money;
    if(!grid.empty()){
        auto rowsFound=1+count(grid.begin(),grid.end(),L'\n');
        auto columns=1+count(grid.begin(),find(grid.begin(),grid.end(),L'\r'),L'\t');
        add(L"Copy table    "+to_wstring(rowsFound)+L" \u00d7 "+to_wstring(columns),118,move(grid));
    }
    for(auto& cell:cells(read)){
        if(rows.size()>=5)break;
        auto s=cell.value;
        if(s.size()>2048)continue;
        auto number=phone(s);
        if(!number.empty()){add(L"Copy phone number",22,number);continue;}
        if(money.empty()){
            auto amount=price(s);
            if(!amount.empty()&&amount.substr(amount.size()-3)!=base)money=amount+L" to "+base;
        }
        if(s.size()<=96){
            auto ans=calculation(s);
            if(ans.valid)add(L"Copy  "+ans.title,22,ans.copy);
        }
        wistringstream words(s);Str word;
        while(words>>word&&rows.size()<5){
            auto at=word.find('@');
            if(word.rfind(L"https://",0)==0||word.rfind(L"http://",0)==0){
                add(L"Copy clean link",96,cleanURL(word));add(L"Copy link",22,word);
            }else if(at!=Str::npos&&at>0&&word.find('.',at+2)!=Str::npos)add(L"Copy email address",22,word);
        }
    }
    int exchange=-1;
    if(!money.empty()){
        exchange=int(rows.size());rows.emplace_back(L"Convert to "+base,96);values.push_back({});
    }
    rows.emplace_back(L"Copy text",90);values.push_back(read.body);
    int config=int(rows.size());rows.emplace_back(L"Base currency    "+base,82);
    int pick=Choices().choose(L"Smart Capture",Str(Calc::trim(read.body.substr(0,read.body.find_first_of(L"\r\n")))),rows);
    if(pick<0)return;
    if(pick==config){configure();return;}
    if(pick==exchange){
        Calc::Answer result;
        Transfer exchangeTask;
        exchangeTask.run(L"Converting to "+base,[&]{
            result=Calc::evaluate(money,NAN,[](double n,const Str& from,const Str& to){
                if(Rates::ecb(from)&&Rates::ecb(to))Rates::european.prepare();else Rates::global.prepare();
                return Rates::convert(n,from,to);
            });
        });
        exchangeTask.check();
        require(result.valid,result.title);
        if(Choices().choose(L"Exchange",result.detail,{{L"Copy  "+result.title,22}})!=0)return;
        copyText(owner,result.copy);
    }else copyText(owner,values.at(pick));
}
}
static void smartSelection(HWND owner,Pic image,bool tableOnly){
    Vision::Readout read;
    Transfer task;
    task.run(L"Reading selection",[&]{read=Vision::read(image,nullptr,nullptr,true,nullptr,true);});
    task.check();
    Insight::show(owner,read,tableOnly);
}
