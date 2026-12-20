#pragma once
// Inside LocalSearch. Everything 1.4 QUERY2W, full paths only.
// https://www.voidtools.com/support/everything/sdk/ipc/
struct EverythingSearch {
    static constexpr DWORD limit=128,fullPath=4;
    struct Request {DWORD window,cookie,flags,offset,limit,fields,sort;wchar_t text[320];};
    struct Header {DWORD total,count,offset,fields,sort;};
    struct Item {DWORD flags,offset;};
    Results found;
    const Query& q;
    DWORD cookie=GetTickCount()|1;
    bool received=false;
    explicit EverythingSearch(const Query& query):q(query){}
    static bool local(const wstring& path){
        return path.size()>3&&((path[0]>='A'&&path[0]<='Z')||(path[0]>='a'&&path[0]<='z'))&&
            path[1]==':'&&path[2]=='\\'&&path.find_first_of(L":*?\"<>|/",2)==wstring::npos&&
            path.find(L"\\..\\")==wstring::npos&&path.back()!=L'.'&&path.back()!=L' ';
    }
    bool read(const COPYDATASTRUCT& data){
        if(data.dwData!=cookie||!data.lpData||data.cbData<sizeof(Header)||data.cbData>1024*1024)return false;
        auto bytes=static_cast<const BYTE*>(data.lpData);
        Header header;memcpy(&header,bytes,sizeof header);
        if(header.count>limit||header.fields!=fullPath||sizeof(Header)+header.count*sizeof(Item)>data.cbData)return false;
        Results matches;
        for(unsigned i=0;i<header.count;i++){
            Item item;memcpy(&item,bytes+sizeof(Header)+i*sizeof(Item),sizeof item);
            if(item.offset<sizeof(Header)+header.count*sizeof(Item)||item.offset>data.cbData-4)return false;
            DWORD n;memcpy(&n,bytes+item.offset,4);
            if(n>32767||2*(n+1)>data.cbData-item.offset-4)return false;
            wstring path(n,L'\0');memcpy(path.data(),bytes+item.offset+4,n*2);
            if(!local(path)||path.find(L'\0')!=wstring::npos)continue;
            auto name=path.substr(path.rfind(L'\\')+1);
            if(name.empty()||name[0]=='.')continue;
            auto score=q.score(lower(name));if(score<0)continue;
            if(score>1)score+=3;
            if(q.scope==Query::All&&score>1)score+=5;
            insert(matches,{{item.flags&1?Folder:Document,name,path,{}},score});
        }
        found=std::move(matches);return true;
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT message,WPARAM w,LPARAM l){
        if(message==WM_NCCREATE)SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
        if(message==WM_COPYDATA&&l){
            auto p=(EverythingSearch*)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
            if(p&&!p->received){
                try{p->received=p->read(*(COPYDATASTRUCT*)l);}catch(...){return FALSE;}
                return p->received;
            }
        }
        return DefWindowProcW(hwnd,message,w,l);
    }
    bool run(const std::atomic<unsigned>& seq,unsigned token){
        HWND peer=FindWindowW(L"EVERYTHING_TASKBAR_NOTIFICATION",nullptr);
        if(!peer)return false;
        DWORD pid=0;GetWindowThreadProcessId(peer,&pid);
        HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
        if(!process)return false;
        wchar_t exe[1024];DWORD len=1024;
        bool valid=QueryFullProcessImageNameW(process,0,exe,&len)&&!_wcsicmp(PathFindFileNameW(exe),L"Everything.exe");
        CloseHandle(process);if(!valid)return false;
        DWORD_PTR reply=0;
        if(!SendMessageTimeoutW(peer,WM_USER,401,0,SMTO_ABORTIFHUNG,100,&reply)||!reply)return false;
        // Quote every term so punctuation cannot invoke Everything functions or macros.
        wstring text;
        for(auto ch:q.text){
            if(ch==L'"'||ch<32)return false;
            if(ch==' '){if(!text.empty()&&text.back()!=' ')text+=L"\" ";continue;}
            if(text.empty()||text.back()==' ')text+='"';
            text+=ch;
        }
        if(text.empty()||text.size()>=318)return false;
        text+='"';
        WNDCLASSW wc{};wc.lpszClassName=L"Oryn.FileReply";wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);
        if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
        auto receiver=CreateWindowExW(0,wc.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,wc.hInstance,this);
        if(!receiver)return false;
        Request request{HandleToULong(receiver),cookie,0,0,limit,fullPath,1,{}};
        memcpy(request.text,text.c_str(),(text.size()+1)*sizeof(wchar_t));
        COPYDATASTRUCT data{18,DWORD(offsetof(Request,text)+(text.size()+1)*sizeof(wchar_t)),&request};
        auto end=GetTickCount64()+350;
        if(SendMessageTimeoutW(peer,WM_COPYDATA,(WPARAM)receiver,(LPARAM)&data,SMTO_ABORTIFHUNG,150,&reply)&&reply){
            MSG m;
            while(!received&&seq==token&&GetTickCount64()<end){
                MsgWaitForMultipleObjectsEx(0,nullptr,20,QS_SENDMESSAGE,MWMO_INPUTAVAILABLE);
                PeekMessageW(&m,receiver,0,0,PM_NOREMOVE);
            }
        }
        DestroyWindow(receiver);return received;
    }
};
