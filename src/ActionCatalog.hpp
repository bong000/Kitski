#pragma once
namespace ActionCatalog {
using std::wstring;
inline constexpr wchar_t key[]=L"Software\\Oryn\\Actions";
constexpr int limit=12;
struct Entry {int id;wstring name;};
inline wstring slot(int id){return L"Action"+std::to_wstring(id);}
inline std::vector<Entry> list(){
    std::vector<Entry> out;HKEY h;
    if(RegOpenKeyExW(HKEY_CURRENT_USER,key,0,KEY_QUERY_VALUE,&h))return out;
    for(int i=0;i<limit;i++){
        wchar_t value[42]{};DWORD n=sizeof value;
        if(!RegGetValueW(h,nullptr,slot(i).c_str(),RRF_RT_REG_SZ,nullptr,value,&n)&&*value)
            out.push_back({i,value});
    }
    RegCloseKey(h);return out;
}
struct Intent {wstring op,title;};
inline Intent parse(wstring q){
    if(q.empty())return {};
    CharLowerBuffW(q.data(),DWORD(q.size()));
    auto starts=[&](LPCWSTR s){return q.rfind(s,0)==0;};
    if(q==L"prepare for web"||q==L"optimise for web"||q==L"optimize for web")return {L"WebRecipe",L"Prepare for web"};
    if(q==L"zip these"||q==L"zip selected files")return {L"PackFiles",L"Create ZIP"};
    bool resize=starts(L"resize ")||starts(L"scale ");
    if(!resize&&!starts(L"compress ")&&!starts(L"make ")&&!starts(L"shrink "))return {};
    auto pos=q.find_first_of(L"0123456789");
    if(pos==wstring::npos||pos==0||q[pos-1]!=' ')return {};
    auto end=q.find_first_not_of(L"0123456789",pos);
    auto digits=q.substr(pos,end-pos);
    if(digits.size()>5||digits[0]=='0')return {};
    int value=_wtoi(digits.c_str());
    auto unit=end==wstring::npos?wstring():q.substr(end);
    if(!unit.empty()&&unit[0]==' ')unit.erase(0,1);
    if(!resize&&(unit==L"mb"||unit==L"mb each"||unit==L"megabytes")){
        if(q.find(L" last recording ")<pos)
            return {L"RecentLimit:"+digits,L"Compress last recording to "+digits+L" MB"};
        return {L"Limit:"+digits,L"Compress to "+digits+L" MB each"};
    }
    if(resize&&(unit==L"%"||unit==L"percent")&&value<=400)
        return {L"ScaleBy:"+digits,L"Resize to "+digits+L"%"};
    if(resize&&(unit.empty()||unit==L"px"||unit==L"pixels"||unit==L"px wide")&&value<=16384)
        return {L"Width:"+digits,L"Resize to "+digits+L" px wide"};
    return {};
}
}
