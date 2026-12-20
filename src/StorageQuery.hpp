#pragma once
struct StorageQuery {
    int mode=-1; // Contents, files, recent, types, old, folders
    wchar_t drive=0;
    bool downloads=false;
    static StorageQuery parse(std::wstring q){
        StorageQuery r;
        if(q.size()<8)return r;
        CharLowerBuffW(q.data(),DWORD(q.size()));
        while(!q.empty()&&wcschr(L" ?:",q.back()))q.pop_back();
        if(q.size()>10&&q.compare(q.size()-10,10,L" downloads")==0){
            r.downloads=true;q.resize(q.size()-10);
        }else if(q.size()>2&&q[q.size()-2]==' '&&q.back()>='a'&&q.back()<='z'){
            r.drive=q.back()-32;q.resize(q.size()-2);
        }
        if(r.drive||r.downloads){
            if(q.size()>6&&q.compare(q.size()-6,6,L" drive")==0)q.resize(q.size()-6);
            if(q.size()>3&&(q.compare(q.size()-3,3,L" on")==0||q.compare(q.size()-3,3,L" in")==0))q.resize(q.size()-3);
            else return {};
        }
        if(q==L"what's taking up space"||q==L"whats taking up space"||q==L"what is taking up space"||q==L"disk usage"||q==L"storage map"||q==L"storage usage")r.mode=0;
        if(q==L"largest files"||q==L"biggest files")r.mode=1;
        if(q==L"biggest files from this week"||q==L"largest files this week"||q==L"recent large files"||q==L"recent growth")r.mode=2;
        if(q==L"files i haven't modified in a year"||q==L"files older than a year"||q==L"files i havent modified in a year")r.mode=4;
        if(q==L"largest folders"||q==L"biggest folders")r.mode=5;
        return r;
    }
    std::wstring op()const{return L"Storage:"+std::to_wstring(mode)+(downloads?L"*":drive?std::wstring(1,drive):L"");}
    std::wstring title()const{
        const wchar_t* names[]={L"Storage map",L"Largest files",L"Added in the last 7 days",L"File types",L"Unmodified for a year",L"Largest folders"};
        return std::wstring(names[mode])+(downloads?L" in Downloads":drive?L" on "+std::wstring(1,drive)+L":":L"");
    }
};
