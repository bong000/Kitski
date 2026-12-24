#pragma once
struct Book {
    static DATA_BLOB domain(){
        static BYTE label[]="Oryn.Notes.v1";
        return {sizeof label,label};
    }
    std::vector<wstring> pages{L""};
    size_t index=0;
    std::map<size_t,wstring> audio;
    std::map<size_t,wstring> names;
    static constexpr size_t maxName=64;
    static constexpr DWORD limit=8*1024*1024;
    // Large notebooks checkpoint just the active text during typing. The
    // encrypted snapshot remains authoritative for titles, order and audio.
    // Bind the checkpoint to the exact saved blob so an interrupted cleanup
    // can't replay an older edit over a later save or a deleted page.
    static constexpr size_t tagBytes=16;
    BYTE snapshot[tagBytes]{};
    DWORD snapshotBytes=0;
    bool checkpointed=false;
    void remember(const BYTE* bytes,DWORD n){
        snapshotBytes=n;
        if(n>=tagBytes)memcpy(snapshot,bytes+n-tagBytes,tagBytes);
        checkpointed=false;
    }
    bool checkpoint(){
        if(snapshotBytes<128*1024||serializedSize()*2+4096>limit||pages[index].size()>32767)return save();
        const auto& text=pages[index];
        std::vector<BYTE> buffer(tagBytes+sizeof(DWORD)+text.size()*2);
        ScopedWipe wipe{buffer};
        memcpy(buffer.data(),snapshot,tagBytes);
        DWORD page=DWORD(index);
        memcpy(buffer.data()+tagBytes,&page,sizeof page);
        memcpy(buffer.data()+tagBytes+sizeof page,text.data(),text.size()*2);
        DATA_BLOB input{DWORD(buffer.size()),buffer.data()},sealed{};
        auto salt=editDomain();
        if(!CryptProtectData(&input,L"Kitski Notes",&salt,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&sealed))return save();
        bool ok=!RegSetKeyValueW(HKEY_CURRENT_USER,key,L"PendingEdit",REG_BINARY,sealed.pbData,sealed.cbData);
        LocalFree(sealed.pbData);
        if(!ok)return save();
        checkpointed=true;return true;
    }
    static DATA_BLOB editDomain(){
        static BYTE label[]="Kitski.Notes.Edit.v1";
        return {sizeof label,label};
    }
    bool recover(){
        DWORD n=0;
        auto rc=RegGetValueW(HKEY_CURRENT_USER,key,L"PendingEdit",RRF_RT_REG_BINARY,nullptr,nullptr,&n);
        if(rc==ERROR_FILE_NOT_FOUND)return true;
        if(rc||!n||n>70*1024)return false;
        std::vector<BYTE> bytes(n);
        if(RegGetValueW(HKEY_CURRENT_USER,key,L"PendingEdit",RRF_RT_REG_BINARY,nullptr,bytes.data(),&n))return false;
        DATA_BLOB input{n,bytes.data()},plain{};
        auto salt=editDomain();
        if(!CryptUnprotectData(&input,nullptr,&salt,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain))return false;
        constexpr size_t header=tagBytes+sizeof(DWORD);
        bool ok=plain.cbData>=header&&plain.cbData<=header+32767*2&&plain.cbData%2==0;
        if(ok&&!memcmp(plain.pbData,snapshot,tagBytes)){
            DWORD page;memcpy(&page,plain.pbData+tagBytes,sizeof page);
            ok=page<pages.size();
            if(ok){
                index=page;pages[index].assign((wchar_t*)(plain.pbData+header),(plain.cbData-header)/2);
                checkpointed=true;
            }
        }
        SecureZeroMemory(plain.pbData,plain.cbData);LocalFree(plain.pbData);return ok;
    }
    wstring title(size_t which=SIZE_MAX)const{
        if(which==SIZE_MAX)which=index;
        if(auto it=names.find(which);it!=names.end())return it->second;
        auto& s=pages[which];
        auto i=s.find_first_not_of(L" \r\n\t");
        if(i==wstring::npos)return audio.count(which)?L"Voice note":L"New note";
        auto line=s.substr(i,std::min<size_t>(64,s.find_first_of(L"\r\n",i)-i));
        if(IS_HIGH_SURROGATE(line.back()))line.pop_back();
        return line;
    }
    bool load(){
        DWORD n=0;
        auto rc=RegGetValueW(HKEY_CURRENT_USER,key,L"Book",RRF_RT_REG_BINARY,nullptr,nullptr,&n);
        if(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND)return true;
        if(rc||!n||n>limit)return false;
        std::vector<BYTE> bytes(n);
        if(RegGetValueW(HKEY_CURRENT_USER,key,L"Book",RRF_RT_REG_BINARY,nullptr,bytes.data(),&n))return false;
        DATA_BLOB input{n,bytes.data()},plain{};
        auto salt=domain();
        if(!CryptUnprotectData(&input,nullptr,&salt,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain)&&
           !CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain))return false;
        wstring data((wchar_t*)plain.pbData,plain.cbData/2);SecureZeroMemory(plain.pbData,plain.cbData);LocalFree(plain.pbData);
        ScopedWipe wipe{data};
        if(data.size()<3||data[0]<1||data[0]>3||data.back())return false;
        std::vector<wstring> next;std::map<size_t,wstring> clips,titles;
        for(size_t i=2;i<data.size();){
            if(data[0]>=2){
                auto n=data[i++];if(n!=0&&n!=38)return false;
                if(n){auto id=data.substr(i,n);if(voicePath(id).empty())return false;clips[next.size()]=id;i+=n;}
            }
            if(data[0]==3){
                auto end=data.find(L'\0',i);if(end==wstring::npos||end-i>maxName)return false;
                if(end>i)titles[next.size()]=data.substr(i,end-i);
                i=end+1;
            }
            auto end=data.find(L'\0',i);if(end==wstring::npos||end-i>32767)return false;
            next.emplace_back(data,i,end-i);i=end+1;
        }
        if(data[1]>=next.size())return false;
        index=data[1];pages.swap(next);audio.swap(clips);names.swap(titles);
        remember(bytes.data(),n);return recover();
    }
    size_t serializedSize()const{
        size_t count=2+pages.size()*2+audio.size()*38;
        if(!names.empty()){
            count+=pages.size();
            for(auto& [i,name]:names)count+=name.size();
        }
        for(auto& page:pages)count+=page.size();
        return count;
    }
    bool save(){
        size_t count=serializedSize();
        if(count>limit/sizeof(wchar_t))return false;
        wstring data;data.reserve(count);data+=wchar_t(names.empty()?2:3);data+=wchar_t(index);
        for(size_t i=0;i<pages.size();++i){
            auto clip=audio.find(i);
            if(clip==audio.end())data+=wchar_t(0);
            else {data+=wchar_t(clip->second.size());data+=clip->second;}
            if(!names.empty()){
                if(auto it=names.find(i);it!=names.end())data+=it->second;
                data+=L'\0';
            }
            data+=pages[i];data+=L'\0';}
        DATA_BLOB input{DWORD(data.size()*2),(BYTE*)data.data()},sealed{};
        auto salt=domain();
        BOOL encrypted=CryptProtectData(&input,L"Kitski Notes",&salt,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&sealed);
        SecureZeroMemory(data.data(),input.cbData);
        if(!encrypted)return false;
        bool ok=sealed.cbData<=limit&&!RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Book",REG_BINARY,sealed.pbData,sealed.cbData);
        if(ok){
            if(checkpointed)RegDeleteKeyValueW(HKEY_CURRENT_USER,key,L"PendingEdit");
            remember(sealed.pbData,sealed.cbData);
        }
        LocalFree(sealed.pbData);return ok;
    }
};
