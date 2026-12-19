#pragma once
// Included inside Calc. Each row lists the code, a preferred completion,
// then common names, country names and symbols. Only the target can be partial.
struct Currency {const wchar_t* code;const wchar_t* names;};
inline constexpr Currency currencies[]={
    {L"PKR",L"pakistani rupees|pkr|pakistan|pakistani|pak rupees|pak|پاکستانی روپے"},
    {L"USD",L"us dollars|united states|american dollars|american|america|us|usa|dollars|bucks|$|us$"},
    {L"GBP",L"british pounds|british|england|britain|united kingdom|uk|pounds|pounds sterling|sterling|quid|£"},
    {L"EUR",L"euros|europe|european|germany|france|spain|italy|ireland|netherlands|portugal|€"},
    {L"INR",L"indian rupees|india|indian|₹"},
    {L"NPR",L"nepalese rupees|nepali rupees|nepali|nepal"},
    {L"LKR",L"sri lankan rupees|sri lanka|sri lankan"},
    {L"MUR",L"mauritian rupees|mauritius|mauritian"},
    {L"SCR",L"seychellois rupees|seychelles"},
    {L"BDT",L"bangladeshi taka|bangladesh|bangladeshi|taka|৳"},
    {L"AED",L"uae dirhams|emirati dirhams|emirati|dirhams|uae|dubai|united arab emirates"},
    {L"SAR",L"saudi riyals|saudi arabia|saudi|riyals"},
    {L"QAR",L"qatari riyals|qatar|qatari"},
    {L"KWD",L"kuwaiti dinars|kuwait|kuwaiti"},
    {L"BHD",L"bahraini dinars|bahrain|bahraini"},
    {L"OMR",L"omani rials|oman|omani"},
    {L"JOD",L"jordanian dinars|jordan|jordanian"},
    {L"EGP",L"egyptian pounds|egyptian|egypt"},
    {L"JPY",L"japanese yen|japan|japanese|yen|¥"},
    {L"CNY",L"chinese yuan|china|chinese|yuan|renminbi|rmb"},
    {L"KRW",L"south korean won|korean won|won|korea|south korea|korean|₩"},
    {L"CAD",L"canadian dollars|canada|canadian|c$"},
    {L"AUD",L"australian dollars|australia|australian|aussie|a$"},
    {L"NZD",L"new zealand dollars|new zealand|kiwi"},
    {L"HKD",L"hong kong dollars|hong kong|hk"},
    {L"SGD",L"singapore dollars|singapore|singaporean"},
    {L"TWD",L"taiwanese dollars|taiwan|taiwanese"},
    {L"CHF",L"swiss francs|swiss|switzerland|francs"},
    {L"SEK",L"swedish kronor|sweden|swedish"},
    {L"NOK",L"norwegian kroner|norway|norwegian"},
    {L"DKK",L"danish kroner|denmark|danish"},
    {L"ISK",L"icelandic krona|iceland|icelandic"},
    {L"PLN",L"polish zloty|poland|polish|zloty"},
    {L"CZK",L"czech koruna|czechia|czech republic|czech"},
    {L"HUF",L"hungarian forints|hungary|hungarian|forints"},
    {L"RON",L"romanian lei|romania|romanian"},
    {L"TRY",L"turkish lira|turkey|turkish|lira|₺"},
    {L"BRL",L"brazilian reais|brazilian real|brazil|brazilian"},
    {L"MXN",L"mexican pesos|mexico|mexican"},
    {L"ARS",L"argentine pesos|argentina|argentinian"},
    {L"CLP",L"chilean pesos|chile|chilean"},
    {L"COP",L"colombian pesos|colombia|colombian"},
    {L"PHP",L"philippine pesos|philippines|filipino|₱"},
    {L"THB",L"thai baht|thai|thailand|baht"},
    {L"IDR",L"indonesian rupiah|indonesia|indonesian|rupiah"},
    {L"MYR",L"malaysian ringgit|malaysia|malaysian|ringgit"},
    {L"VND",L"vietnamese dong|vietnam|vietnamese|dong|₫"},
    {L"ZAR",L"south african rand|south africa|south african|rand"},
    {L"NGN",L"nigerian naira|nigeria|nigerian|naira|₦"},
    {L"KES",L"kenyan shillings|kenya|kenyan"},
    {L"GHS",L"ghanaian cedi|ghana|cedi"},
    {L"MAD",L"moroccan dirhams|morocco|moroccan"},
    {L"ILS",L"israeli shekels|israel|israeli|shekels|₪"},
    {L"RUB",L"russian rubles|russia|russian|rubles|roubles|₽"},
    {L"UAH",L"ukrainian hryvnia|ukraine|ukrainian"},
};
inline bool ecb(View code){
    constexpr View codes=L" EUR USD JPY CZK DKK GBP HUF PLN RON SEK CHF ISK NOK TRY AUD BRL CAD CNY HKD IDR ILS INR KRW MXN MYR NZD PHP SGD THB ZAR ";
    return code.size()==3&&codes.find(code)!=codes.npos;
}
inline wstring codeOf(View s){
    if(s.size()!=3||!std::all_of(s.begin(),s.end(),letter))return {};
    wstring code(s);for(auto& c:code)c-=32;
    constexpr View more=L" AFN ALL AMD ANG AOA AWG AZN BAM BBD BIF BMD BND BOB BSD BTN BWP BYN BZD CDF CRC CUP CVE DJF DOP DZD ERN ETB FJD FKP GEL GIP GMD GNF GTQ GYD HNL HTG IQD IRR JMD KGS KHR KMF KPW KYD KZT LAK LBP LRD LSL LYD MDL MGA MKD MMK MNT MOP MRU MVR MWK MZN NAD NIO PAB PEN PGK PYG RSD RWF SBD SDG SLE SOS SRD SSP STN SVC SYP SZL TJS TMT TND TOP TTD TZS UGX UYU UZS VES VUV WST XAF XCD XCG XOF XPF YER ZMW ZWG ";
    if(more.find(code)!=more.npos)return code;
    for(auto& row:currencies)if(code==row.code)return code;
    return {};
}
inline View preferred(const Currency& row){
    View names=row.names;
    return names.substr(0,names.find('|'));
}
inline wstring currency(View s,wstring* completion=nullptr){
    if(s.empty()||s.size()>32)return {};
    if(auto code=codeOf(s);!code.empty())return code;
    const Currency* match=nullptr;
    View suggestion;
    bool ambiguous=false;
    for(auto& row:currencies){
        View names=row.names;
        while(!names.empty()){
            auto end=names.find('|');auto word=names.substr(0,end);
            if(word==s||(word.back()=='s'&&word.size()>3&&word.substr(0,word.size()-1)==s)){
                if(completion&&preferred(row).substr(0,s.size())==s)*completion=preferred(row).substr(s.size());
                return row.code;
            }
            if(completion&&s.size()>=2&&word.substr(0,s.size())==s){
                if(match&&match!=&row)ambiguous=true;
                if(!match){match=&row;suggestion=word;}
            }
            if(end==names.npos)break;
            names.remove_prefix(end+1);
        }
    }
    if(match&&!ambiguous){*completion=suggestion.substr(s.size());return match->code;}
    return {};
}
// For ambiguous targets such as "rupees", offer the matching currencies
// instead of assuming a country. No rates are requested until a choice is made.
template<class Add> inline void choices(wstring query,Add add){
    for(auto& c:query)if(c>='A'&&c<='Z')c+=32;
    View text=trim(query);
    for(View separator:{L" to ",L" in ",L" into "}){
        auto pos=text.rfind(separator);
        if(pos==text.npos)continue;
        auto part=trim(text.substr(pos+separator.size()));
        if(part.empty())return;
        for(auto& row:currencies){
            View names=row.names;
            bool match=false;
            for(size_t i=0;i<names.size();i++){
                if(i&&names[i-1]!='|'&&names[i-1]!=' ')continue;
                if(names.substr(i,part.size())==part){match=true;break;}
            }
            if(match)add(wstring(preferred(row)),row.code);
        }
        return;
    }
}
inline wstring sourceCurrency(View& amount){
    // Only scan the name before or after the arithmetic expression.
    size_t begin=amount.find_first_of(L"0123456789(+-.");
    if(begin!=0){
        if(auto code=currency(trim(amount.substr(0,begin)));!code.empty()){
            amount=begin==amount.npos?View{}:trim(amount.substr(begin));return code;
        }
    }
    size_t end=amount.find_last_of(L"0123456789)%!");
    if(end!=amount.npos&&end+1<amount.size()){
        auto code=currency(trim(amount.substr(end+1)));
        if(!code.empty())amount=trim(amount.substr(0,end+1));
        return code;
    }
    return {};
}
