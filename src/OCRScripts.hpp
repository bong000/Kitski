#pragma once
static bool arabic(wchar_t c){return c>=0x600&&c<=0x6ff;}
static bool latinDigit(wchar_t c){
    return (c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z');
}
static wstring logicalRTL(wstring s){
    // The recognizer emits visual order. Preserve LTR runs, including
    // interior punctuation in decimal numbers, times and identifiers.
    reverse(s.begin(),s.end());
    auto ltr=[](wchar_t c){return latinDigit(c)||(c>=0x660&&c<=0x669)||(c>=0x6f0&&c<=0x6f9);};
    for(size_t i=0,j;i<s.size();i=j){
        j=i+1;if(!ltr(s[i]))continue;
        while(j<s.size()){
            if(ltr(s[j]))++j;
            else if(j+1<s.size()&&wcschr(L".,:/-_\u066b\u066c",s[j])&&ltr(s[j+1]))j+=2;
            else break;
        }
        reverse(s.begin()+i,s.begin()+j);
    }
    return s;
}
static Box slice(Box b,int left,int right,int pad){
    int x=max(0,left-pad);
    return {b.x+x,b.y,min(b.w,right+pad)-x,b.h};
}
// Treat spaces as possible script boundaries. Accept Latin spans only with
// strong independent evidence; read surrounding Arabic in context.
static wstring mixedLine(OCRData& d,Box b,Model& en,Model& ar,int& budget){
    auto runs=inkRuns(d,b,max(3,int(b.h*.21f)));
    if(runs.size()<2||runs.size()>14||int(2*runs.size())>budget)return {};
    int pad=max(2,b.h/10);
    vector<wstring> words(runs.size());
    bool found=false;
    for(size_t i=0;i<runs.size();++i){
        auto r=runs[i];if(r.w<b.h*.35f)continue;
        --budget;
        auto [p,s]=en.recognize(d,slice(b,r.x,r.x+r.w,pad));
        if(p>.97f&&count_if(s.begin(),s.end(),latinDigit)>=2&&
           all_of(s.begin(),s.end(),[](wchar_t c){return latinDigit(c)||wcschr(L".,:/-_+@%$",c);})){
            words[i]=s;found=true;
        }
    }
    if(!found)return {};
    wstring line;
    for(int end=int(runs.size());end>0;){
        bool leftToRight=!words[end-1].empty();
        int begin=end-1;
        while(begin>0&&(!words[begin-1].empty())==leftToRight)--begin;
        if(!line.empty())line+=L' ';
        if(leftToRight){
            for(int j=begin;j<end;++j){if(j>begin)line+=L' ';line+=words[j];}
        }else{
            --budget;
            auto& last=runs[end-1];
            auto [p,s]=ar.recognize(d,slice(b,runs[begin].x,last.x+last.w,pad));
            if(p<.70f||!any_of(s.begin(),s.end(),arabic))return {};
            line+=logicalRTL(s);
        }
        end=begin;
    }
    return any_of(line.begin(),line.end(),arabic)?line:L"";
}
static void mathSymbols(OCRData& d,Box b,Model& en,wstring& line,int& budget){
    // OCR sometimes emits a brace followed by a guess for a raised digit.
    // Require both a formula and a physically elevated, legible glyph.
    if(!budget||b.h<12||b.band||line.find_first_of(L"=+\u2212\u00d7\u00f7")==wstring::npos)return;
    auto spans=inkRuns(d,b,1);
    // Use only one-to-one glyph alignment for lowered indices.
    if(count_if(line.begin(),line.end(),[](wchar_t c){return c!=' ';})==int(spans.size())){
        size_t j=0;
        for(size_t i=0;i<line.size();++i){
            if(line[i]==' ')continue;
            auto g=spans[j++];
            if(!i||j<2||!iswalpha(line[i-1]))continue;
            auto p=spans[j-2];
            if(g.x-p.x-p.w>b.h*.13||g.y<=p.y||g.h>=p.h*.9||g.y+g.h<=p.y+p.h)continue;
            if(line[i]=='i'&&g.w<=g.h*.4)line[i]=0x1d62;
            else if(line[i]>='0'&&line[i]<='9')line[i]=0x2080+line[i]-'0';
        }
    }
    if(line.find(L'{')==wstring::npos)return;
    wstring supers;
    for(size_t i=1;i<spans.size()&&budget;++i){
        auto r=spans[i],prev=spans[i-1];
        if(r.x-prev.x-prev.w>b.h*.16f||r.y+r.h>b.h*.55f||r.h>b.h*.5f||r.h<b.h*.18f||
           prev.y+prev.h-r.y-r.h<b.h*.22f||prev.h<r.h)continue;
        --budget;
        int end=r.x+r.w;
        auto glyph=slice(b,r.x,end,max(1,b.h/10));
        auto [p,s]=en.recognize(d,glyph);
        if(p<.96f||s.size()!=1||!iswdigit(s[0])||s[0]>L'9')return;
        supers+=L"\u2070\u00b9\u00b2\u00b3\u2074\u2075\u2076\u2077\u2078\u2079"[s[0]-L'0'];
    }
    if(supers.empty()||size_t(count(line.begin(),line.end(),L'{'))!=supers.size())return;
    wstring result;size_t n=0;
    for(size_t i=0;i<line.size();i++){
        if(line[i]!=L'{'){result+=line[i];continue;}
        if(!i||!latinDigit(line[i-1])||i+1>=line.size()||!wcschr(L"0123456789$",line[i+1]))return;
        result+=supers[n++];++i;
        if(i+1<line.size()&&line[i+1]==L'}')++i;
        if(i+2<line.size()&&line[i+1]==L'='&&line[i+2]==L' ')result+=L' ';
    }
    line=move(result);
}
