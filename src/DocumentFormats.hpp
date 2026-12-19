#pragma once
namespace Office {
enum Family {Writer,Calc,Slides};
static Family family(Path p){
    auto e=lower(p.extension().wstring());
    if(e==L".xls"||e==L".xlsx"||e==L".ods")return Calc;
    if(e==L".ppt"||e==L".pptx"||e==L".odp")return Slides;
    return Writer;
}
static LPCWSTR prog(Family f){
    return f==Calc?L"Excel.Application":f==Slides?L"PowerPoint.Application":L"Word.Application";
}
static OfficeEngine::Preference engine(Family f){
    using namespace OfficeEngine;
    auto pref=preference();
    if(pref!=Libre&&RegGetValueW(HKEY_CLASSES_ROOT,(Str(prog(f))+L"\\CLSID").c_str(),nullptr,RRF_RT_REG_SZ,nullptr,nullptr,nullptr)==ERROR_SUCCESS)return OfficeEngine::Microsoft;
    if(pref!=OfficeEngine::Microsoft&&!libre().empty())return Libre;
    return Automatic; // unavailable
}
static bool supported(Path source,Str ext){
    if(!PathMatchSpecW(source.filename().c_str(),L"*.doc;*.docx;*.odt;*.rtf;*.xls;*.xlsx;*.ods;*.ppt;*.pptx;*.odp;*.pdf;*.html"))return false;
    if(lower(source.extension().wstring())==ext)return false;
    if(ext==L".pdf")return true;
    switch(family(source)){
    case Writer:return ext==L".odt"||ext==L".docx"||ext==L".txt"||ext==L".rtf";
    case Calc:return ext==L".xlsx"||ext==L".ods"||ext==L".csv";
    case Slides:return ext==L".pptx"||ext==L".odp"||ext==L".mp4";
    }
    return false;
}
static void libreExport(Path source,Path dest,int sheet){
    auto dir=dest.parent_path(),profile=dir/L"profile";
    fs::create_directories(profile/L"user");
    writeText(profile/L"user/registrymodifications.xcu",LR"(<oor:items xmlns:oor="http://openoffice.org/2001/registry">
<item oor:path="/org.openoffice.Setup/Office"><prop oor:name="ooSetupInstCompleted" oor:op="fuse"><value>true</value></prop></item>
<item oor:path="/org.openoffice.Office.Common/Security/Scripting">
<prop oor:name="MacroSecurityLevel" oor:op="fuse"><value>3</value></prop>
<prop oor:name="DisableMacrosExecution" oor:op="fuse"><value>true</value></prop>
</item></oor:items>)");
    wchar_t url[8192]{};DWORD len=8192;
    require(SUCCEEDED(UrlCreateFromPathW(profile.c_str(),url,&len,0)),L"Cannot create the conversion profile.");
    auto input=dir/(L"output"+lower(source.extension().wstring()));
    fs::copy_file(source,input);
    SetFileAttributesW(input.c_str(),FILE_ATTRIBUTE_NORMAL);
    Str fmt=dest.extension().wstring().substr(1);
    if(fmt==L"txt")fmt=L"txt:Text (encoded):UTF8";
    if(fmt==L"csv")fmt=L"csv:Text - txt - csv (StarCalc):44,34,76,1,,0,false,true,true,false,false,"+to_wstring(sheet?sheet:-1);
    // Only affects the disposable worker and its headless child.
    SetEnvironmentVariableW(L"SAL_DISABLESKIA",L"1");
    SetEnvironmentVariableW(L"SAL_DISABLE_OPENCL",L"1");
    auto exe=OfficeEngine::libre();
    Str cmd=Child::quote(exe.wstring())+L" "+Child::quote(Str(L"-env:UserInstallation=")+url)+
        L" --headless --norestore --nodefault --nofirststartwizard --convert-to "+Child::quote(fmt)+L" --outdir "+Child::quote(dir.wstring())+L" "+Child::quote(input.wstring());
    HANDLE job=CreateJobObjectW(nullptr,nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
    info.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    PROCESS_INFORMATION pi{};
    if(!job||!SetInformationJobObject(job,JobObjectExtendedLimitInformation,&info,sizeof info)||
       !Child::start(exe.c_str(),cmd,dir.c_str(),pi,nullptr,nullptr,CREATE_SUSPENDED)){
        if(job)CloseHandle(job);
        throw Str(L"Cannot launch LibreOffice.");
    }
    bool started=AssignProcessToJobObject(job,pi.hProcess)&&ResumeThread(pi.hThread)!=DWORD(-1);
    if(!started)TerminateProcess(pi.hProcess,1);
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess,INFINITE);
    DWORD code=1;GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hProcess);CloseHandle(job);
    require(started&&!code,L"LibreOffice could not export the document.");
    if(dest.extension()==L".csv"){
        Items csv;
        for(auto& item:fs::directory_iterator(dir))if(item.path().extension()==L".csv")csv.push_back(item.path());
        require(!csv.empty(),L"Check the worksheet number.");
        sort(csv.begin(),csv.end(),[](auto& a,auto& b){return StrCmpLogicalW(a.c_str(),b.c_str())<0;});
        int i=0;
        for(auto& path:csv){
            Str id=L"sheet"+to_wstring(++i),stem=path.stem().wstring();
            if(stem.rfind(L"output-",0)==0)writeText(dir/(id+L".txt"),stem.substr(7));
            fs::rename(path,dir/(id+L".csv"));
        }
    }
}
}
