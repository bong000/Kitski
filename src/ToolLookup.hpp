#pragma once
// Shared by setup and the runtime. Never run a candidate during discovery.
inline Path findTool(const Path& home,const Str& name){
    const Str file=name+L".exe";
    auto existsFile=[](const Path& path){
        DWORD attributes=GetFileAttributesW(path.c_str());
        return attributes!=INVALID_FILE_ATTRIBUTES&&!(attributes&FILE_ATTRIBUTE_DIRECTORY);
    };
    auto local=home/file;if(existsFile(local))return local;
    wchar_t sys[MAX_PATH];UINT len=GetSystemDirectoryW(sys,MAX_PATH);
    if(len&&len<MAX_PATH){auto system=Path(sys)/file;if(existsFile(system))return system;}
    auto search=[&](const wchar_t* paths)->Path{
        wistringstream list(paths);Str part;
        while(getline(list,part,L';')){
            if(part.size()>=2&&part.front()=='"'&&part.back()=='"')part=part.substr(1,part.size()-2);
            Path folder(part);
            if(!folder.is_absolute())continue;
            auto candidate=folder/file;if(existsFile(candidate))return candidate;
        }
        return {};
    };
    vector<wchar_t> env(32768);
    DWORD n=GetEnvironmentVariableW(L"PATH",env.data(),DWORD(env.size()));
    if(n&&n<env.size()){
        auto found=search(env.data());if(!found.empty())return found;
    }
    // A running tray can inherit a versioned PATH that predates a package update.
    auto current=[&](HKEY root,LPCWSTR key)->Path{
        DWORD bytes=DWORD(env.size()*sizeof(wchar_t));
        if(RegGetValueW(root,key,L"Path",RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ,
                        nullptr,env.data(),&bytes)!=ERROR_SUCCESS)return {};
        return search(env.data());
    };
    auto found=current(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment");
    if(found.empty())found=current(HKEY_CURRENT_USER,L"Environment");
    if(!found.empty())return found;
    return {};
}
inline bool mediaPair(const Path& exe){
    std::error_code ec;
    return !exe.empty()&&fs::is_regular_file(exe.parent_path()/L"ffprobe.exe",ec);
}
