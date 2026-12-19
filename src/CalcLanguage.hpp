#pragma once
// Included inside Calc after the unit definitions. All parsing is local and
// bounded by Search's input length. Suggestions append to the user's text.
struct Suggestion {wstring title,tail;};
using Options=std::vector<Suggestion>;
inline bool starts(View text,View prefix){return text.substr(0,prefix.size())==prefix;}
inline bool ends(View text,View suffix){
    return text.size()>=suffix.size()&&text.substr(text.size()-suffix.size())==suffix;
}
inline bool matchesName(View alias,View text){
    if(alias.size()<text.size())return false;
    for(size_t i=0;i<text.size();i++)
        if((alias[i]=='_'?' ':alias[i])!=text[i])return false;
    return true;
}
inline wstring readable(View alias){
    wstring s(alias);std::replace(s.begin(),s.end(),L'_',L' ');return s;
}
inline const Unit* unit(View name,int kind=0,wstring* tail=nullptr,Options* options=nullptr){
    if(name.empty()||name.size()>32)return nullptr;
    const Unit* exact=nullptr;
    const Unit* candidate=nullptr;
    View unique;
    size_t count=0;
    bool simpleMatch=false;
    for(auto& u:units){
        if(kind&&u.kind!=kind)continue;
        View aliases=u.aliases,best;
        while(!aliases.empty()){
            auto sep=aliases.find(' ');auto word=aliases.substr(0,sep);
            if(matchesName(word,name)){
                if(word.size()==name.size()){
                    if(!tail)return &u;
                    exact=&u;
                }else if(tail&&(best.empty()||(best.size()<4&&word.size()>=4)))best=word;
            }
            if(sep==aliases.npos)break;
            aliases.remove_prefix(sep+1);
        }
        if(exact==&u){
            if(options)options->clear();
            if(!best.empty())*tail=readable(best.substr(name.size()));
            return exact;
        }
        if(!best.empty()){
            bool single=best.find('_')==View::npos;
            if(!single&&simpleMatch)continue;
            if(single&&!simpleMatch){
                simpleMatch=true;count=0;
                if(options)options->clear();
            }
            candidate=&u;unique=best;++count;
            if(options)options->push_back({readable(best),readable(best.substr(name.size()))});
        }
    }
    if(count!=1)return nullptr;
    if(options)options->clear();
    *tail=readable(unique.substr(name.size()));
    return candidate;
}
inline View amountUnit(View text){
    auto i=text.find_last_of(L"0123456789)%!");
    return i==View::npos?View{}:trim(text.substr(i+1));
}
// Normalize compound heights, durations and weights into the first unit.
inline bool compound(View left,double& total,const Unit*& base){
    double sign=1;
    if(starts(left,L"-")){sign=-1;left=trim(left.substr(1));}
    int parts=0;
    while(!left.empty()){
        size_t i=0;while(i<left.size()&&(digit(left[i])||left[i]=='.'))++i;
        if(!i)return false;
        Parser p{left.substr(0,i),NAN};
        double n=p.sum();if(p.error||!p.s.empty())return false;
        left=trim(left.substr(i));
        auto next=left.find_first_of(L"0123456789");
        auto name=trim(left.substr(0,next));
        if(base&&base->kind==4&&name==L"m")name=L"min";
        if(base&&name.empty()&&View(base->label)==L"h")name=L"min";
        if(base&&View(base->label)==L"ft"&&name.empty())name=L"in";
        auto u=unit(name);
        if(!u||u->kind==3||(base&&u->kind!=base->kind))return false;
        if(!base)base=u;
        total+=sign*n*(u->scale/base->scale);++parts;
        if(next==left.npos)break;
        left=left.substr(next);
    }
    return parts>=2;
}
struct Phrase {View words,op;};
inline constexpr Phrase functions[]={
    {L"square root of ",L"sqrt"},{L"cube root of ",L"cbrt"},{L"sqrt of ",L"sqrt"},
    {L"absolute value of ",L"abs"},{L"natural log of ",L"ln"},{L"log of ",L"log"},
    {L"sine of ",L"sin"},{L"cosine of ",L"cos"},{L"tangent of ",L"tan"},
    {L"round up ",L"ceil"},{L"round down ",L"floor"},{L"round ",L"round"}
};
inline constexpr Phrase operators[]={
    {L"to the power of",L"^"},{L"raised to",L"^"},{L"divided by",L"/"},
    {L"multiplied by",L"*"},{L"times",L"*"},{L"plus",L"+"},{L"minus",L"-"},
    {L"over",L"/"},{L"squared",L"²"},{L"cubed",L"³"},{L"factorial",L"!"},
    {L"percent off",L"% off"},{L"percent of",L"% of"},{L"percent",L"%"},
    {L"modulo",L" mod "},{L"degrees",L"°"}
};
inline wstring mathWords(View text){
    for(auto f:functions)if(starts(text,f.words)){
        auto arg=trim(text.substr(f.words.size()));
        if(arg.empty())return {};
        if(ends(arg,L" degrees"))return wstring(f.op)+L"("+wstring(arg.substr(0,arg.size()-8))+L"°)";
        return wstring(f.op)+L"("+wstring(arg)+L")";
    }
    if(starts(text,L"half of "))return L"0.5*("+wstring(text.substr(8))+L")";
    if(starts(text,L"double "))return L"2*("+wstring(text.substr(7))+L")";
    if(starts(text,L"what percent of ")||starts(text,L"what percentage of ")){
        auto begin=text.find(L" of ")+4;
        auto pos=text.find(L" is ",begin);
        if(pos!=text.npos)return L"("+wstring(text.substr(pos+4))+L")/("+wstring(text.substr(begin,pos-begin))+L")*100";
    }
    for(View phrase:{L" is what percent of ",L" is what percentage of "}){
        auto pos=text.find(phrase);
        if(pos!=text.npos)return L"("+wstring(text.substr(0,pos))+L")/("+wstring(text.substr(pos+phrase.size()))+L")*100";
    }
    wstring out;
    while(!text.empty()){
        if(letter(text.front())&&(out.empty()||out.back()==' ')){
            bool replaced=false;
            for(auto p:operators)if(starts(text,p.words)&&
               (text.size()==p.words.size()||text[p.words.size()]==' ')){
                out+=p.op;text.remove_prefix(p.words.size());replaced=true;break;
            }
            if(replaced)continue;
        }
        out+=text.front();text.remove_prefix(1);
    }
    return out;
}
inline void suggestMath(View text,wstring* tail){
    if(!tail||text.size()<2)return;
    for(auto f:functions)if(starts(f.words,text)&&text.size()>=3){
        *tail=f.words.substr(text.size());return;
    }
    if(!digit(text.front()))return;
    auto pos=text.find_last_of(L"0123456789)");
    auto part=trim(text.substr(pos+1));
    if(part.size()<2)return;
    View match;
    for(auto p:operators)if(starts(p.words,part)){
        if(p.words==part)return;
        if(!match.empty()){if(starts(p.words,L"percent")&&starts(match,L"percent")){match=L"percent";continue;}return;}
        match=p.words;
    }
    if(!match.empty())*tail=wstring(match.substr(part.size()))+L" ";
}
inline wstring simpleNumbers(View s){
    constexpr View words[]={L"zero",L"one",L"two",L"three",L"four",L"five",L"six",L"seven",L"eight",
        L"nine",L"ten",L"eleven",L"twelve",L"thirteen",L"fourteen",L"fifteen",L"sixteen",L"seventeen",
        L"eighteen",L"nineteen",L"twenty",L"thirty",L"forty",L"fifty",L"sixty",L"seventy",L"eighty",L"ninety"};
    wstring out;
    while(!s.empty()){
        auto pos=s.find(' ');View token=s.substr(0,pos);
        auto it=std::find(std::begin(words),std::end(words),token);
        if(it==std::end(words))out+=token;
        else{
            int index=int(it-words);int n=index<20?index:(index-18)*10;
            if(index>=20&&pos!=s.npos){
                auto rest=s.substr(pos+1);auto ones=rest.substr(0,rest.find(' '));
                auto j=std::find(words+1,words+10,ones);
                if(j!=words+10){n+=int(j-words);pos+=1+ones.size();if(pos==s.size())pos=s.npos;}
            }
            out+=std::to_wstring(n);
        }
        if(pos==s.npos)break;
        out+=' ';s.remove_prefix(pos+1);
    }
    return out;
}
