#pragma once
#include <future>
// A short-lived, cancellable task. Avoid flashing a window for fast local copies.
struct Transfer:View{
    atomic<bool> stop{false},complete{false};
    atomic<uint64_t> bytes{0},total{0};
    Str title;
    void close()override{if(complete)View::close();else{stop=true;cancelled=true;repaint();}}
    void click(int id)override{if(id==1)close();}
    void draw(Graphics& g)override{
        auto done=bytes.load(),size=total.load();
        text(g,stop?L"Cancelling…":title,{20,10,W-40,28},16,ink,true);
        roundBox(g,{20,49,W-40,4},2,panel);
        if(size)roundBox(g,{20,49,int((W-40)*min(1.,double(done)/size)),4},2,tint);
        text(g,size?sizeText(done)+L" of "+sizeText(size):done?sizeText(done):L"Preparing…",{20,66,W-145,34},13,muted);
        btn(g,1,L"Cancel",{W-106,66,86,32});
    }
    LRESULT message(UINT m,WPARAM w,LPARAM l)override{
        if(m==WM_TIMER&&w==72){if(complete){KillTimer(h,72);View::close();}else repaint();return 0;}
        return View::message(m,w,l);
    }
    template<class F>void run(Str label,F task){
        title=label;cancelled=false;
        exception_ptr error;
        auto work=async(launch::async,[&]{try{task();}catch(...){error=current_exception();}complete=true;});
        if(work.wait_for(chrono::milliseconds(80))!=future_status::ready){
            create(L"Kitski",346,116);
            if(SetTimer(h,72,65,nullptr))loop();
            if(!complete){stop=true;cancelled=true;}
        }
        work.get();cancelled=false;
        if(error)rethrow_exception(error);
    }
    void check(){if(stop||cancelled)throw Str();}
    struct Progress{Transfer* task;uint64_t base;};
    static DWORD CALLBACK tick(LARGE_INTEGER,LARGE_INTEGER transferred,LARGE_INTEGER,LARGE_INTEGER,
        DWORD,DWORD,HANDLE,HANDLE,LPVOID context){
        auto& p=*static_cast<Progress*>(context);
        p.task->bytes=p.base+transferred.QuadPart;
        return p.task->stop||cancelled?PROGRESS_CANCEL:PROGRESS_CONTINUE;
    }
    Path copy(const Items& sources,const Path& folder){
        struct Stage{unique_ptr<Temp> temp;Path target;bool published=false;};
        vector<Stage> batch;
        require(!sources.empty(),L"Choose a file or folder.");
        uint64_t sum=0;
        auto scan=[&](const Path& src,Path out){
            check();
            require(!(GetFileAttributesW(src.c_str())&FILE_ATTRIBUTE_REPARSE_POINT),L"Copy linked files in Explorer instead.");
            if(fs::is_directory(src)){
                if(!out.empty())require(fs::create_directory(out),L"Cannot create folder.");
            }else if(out.empty())sum+=fs::file_size(src);
            else{
                Progress p{this,bytes.load()};
                auto ok=CopyFileExW(src.c_str(),out.c_str(),tick,&p,nullptr,COPY_FILE_FAIL_IF_EXISTS);
                check();require(ok,L"Could not copy "+src.filename().wstring()+L". Check permissions and disk space.");
            }
        };
        auto walk=[&](const Path& src,const Path& out){
            scan(src,out);
            if(fs::is_directory(src))for(auto& e:fs::recursive_directory_iterator(src))
                scan(e.path(),out.empty()?Path{}:out/e.path().lexically_relative(src));
        };
        for(auto& src:sources){
            auto dir=folder.empty()?src.parent_path():folder;
            require(!src.filename().empty(),L"Select a file or folder, not a drive.");
            if(fs::is_directory(src))for(auto d=fs::canonical(dir);;d=d.parent_path()){
                require(!fs::equivalent(d,src),L"Choose a destination outside this folder.");
                if(d==d.root_path())break;
            }
            walk(src,{});
        }
        total=sum;
        for(auto& src:sources){
            auto dir=folder.empty()?src.parent_path():folder;
            batch.push_back({make_unique<Temp>(dir),dir/src.filename()});
            walk(src,batch.back().temp->root/L"item");
        }
        check();
        try{
            for(auto& b:batch){
                check();
                b.target=available(b.target);
                require(MoveFileW((b.temp->root/L"item").c_str(),b.target.c_str()),L"Could not finish the copy.");
                b.published=true;
            }
        }catch(...){
            for(auto& b:batch)if(b.published)MoveFileW(b.target.c_str(),(b.temp->root/L"item").c_str());
            throw;
        }
        return batch.back().target;
    }
};
