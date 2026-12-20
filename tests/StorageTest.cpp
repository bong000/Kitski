#include "Studio.hpp"
#include "StorageData.hpp"
#include "IndexBuilder.hpp"
#include "StorageRecycle.hpp"
#include "StorageQuery.hpp"
#include <psapi.h>
#include <iostream>
#include <cassert>
using namespace Storage;
static void fixture(){
    Progress p;
    ix::Bytes stream;
    for(auto n:{0ull,4096ull,1040384ull,1044480ull,666ull,1ull<<40})
        ix::Allocation{0x123456abcdef,n}.append(stream);
    const char* cursor=stream.data();
    auto end=cursor+stream.size();
    for(auto n:{0ull,4096ull,1040384ull,1044480ull,666ull,1ull<<40}){
        ix::Allocation a;
        assert(a.read(cursor,end)&&a.key==0x123456abcdef&&a.bytes==n);
        assert(!a.read(cursor,cursor));
    }
    assert(cursor==end);
    Collector disk{{L"C:\\Test\\",true},p,1};
    assert(disk.enter(disk.req.root));
    disk.indexedFile("a",{1,1,100},{21,4096});
    disk.indexedFile("b",{1,1,100},{21,4096});
    disk.indexedFile("c",{1,1,200},{22,0});
    assert(disk.out.lists[Contents].size==4096&&disk.out.lists[Contents].count==2);
    disk.indexedFile("packed.zip",{1,1,8000000},{23,4000000});
    auto report=disk.finish();
    for(auto view:{Contents,FilesBySize,Old}){
        auto& top=report.lists[view].items.front();
        assert(top.size==4000000&&top.logical==8000000&&top.showBoth());
    }
    assert(report.byType[4].items.front().showBoth());
    assert(!report.lists[Types].items.front().showBoth());
    assert(!report.lists[Contents].items.back().showBoth());
    Collector c{{L"C:\\Test\\"},p,1};
    assert(!c.enter(L"C:\\Test2\\"));
    assert(!c.enter(L"C:\\Test\\..\\"));
    assert(c.enter(L"C:\\Test\\"));
    c.file("show.MP4",{c.now-1,c.now,200});
    assert(c.enter(L"C:\\Test\\a\\b\\"));
    c.file("x.zip",{1,1,500});
    c.file("..\\outside",{1,1,100});
    for(int i=0;i<300;i++)c.file("a.txt",{1,1,1});
    auto r=c.finish();
    assert(r.lists[Contents].size==1000&&r.lists[Folders].size==800);
    assert(r.lists[FilesBySize].items.size()==180&&r.lists[FilesBySize].items[0].size==500);
    assert(r.lists[Old].size==800&&r.lists[Recent].size==200);
    assert(r.lists[Types].items[0].type==4&&r.lists[Types].items[2].type==0);
    assert(StorageQuery::parse(L"What's taking up space on D:?").op()==L"Storage:0D");
    assert(StorageQuery::parse(L"largest folders in downloads").op()==L"Storage:5*");
    assert(StorageQuery::parse(L"videos bigger than 2gb").mode==-1);
    p.epoch++;assert(c.stopped());
}
static void parallelScan(ix::Volume& volume,const fs::path& root){
    // Include empty folders and a directory spanning several reader batches.
    Temp fixture(root);
    auto tree=fixture.root/L"input";
    fs::create_directory(tree);
    for(int i=0;i<16;i++){
        auto sub=tree/to_wstring(i);
        fs::create_directories(sub/L"empty");
        for(int j=0;j<(i==0?521:7);j++)ofstream(sub/(to_wstring(j)+L".txt"))<<"sample";
    }
    volume.root=tree.wstring()+L"\\";
    Progress p;
    Request req{volume.root,false,false};
    auto live=run(req,p,1);
    assert(volume.refresh());
    for(auto workers:{1u,4u,8u}){
        auto path=fixture.root/to_wstring(workers);
        ix::Builder b;
        assert(b.build(volume,path.wstring(),atomic<bool>{false},workers));
        b.out.close();
        assert(b.head.count==521+15*7+32);
        Collector c{req,p,1};
        assert(c.snapshot(path.wstring()));
        auto report=c.finish();
        for(auto mode:{Contents,FilesBySize,Folders}){
            assert(report.lists[mode].count==live.lists[mode].count);
            assert(report.lists[mode].size==live.lists[mode].size);
        }
    }
    ix::Builder cancelled;
    assert(!cancelled.build(volume,(fixture.root/L"cancel").wstring(),atomic<bool>{true},4));
    cout<<"Single and parallel index builds agree with direct scan; cancellation passed"<<endl;
}
// Index only the temporary fixture. No pre-existing Oryn index required.
static void changes(){
    auto path=fs::absolute(L"checks")/(L"storage-test-"+to_wstring(GetCurrentProcessId()));
    ix::Volume volume;
    if(!volume.open(path.wstring().front())){cout<<"Skipped: no readable NTFS journal"<<endl;return;}
    if(!fs::create_directory(path))throw runtime_error("fixture exists");
    parallelScan(volume,path);
    assert(volume.refresh());
    volume.root=path.wstring()+L"\\";
    auto snapshot=path; snapshot+=L".oxi5";
    {
        ix::Builder seed;
        assert(seed.build(volume,snapshot.wstring(),atomic<bool>{false}));
    }
    auto file=path/L"sample.bin",link=path/L"link.bin";
    Progress p;
    auto compare=[&](bool disk,int count){
        Request req{path.wstring()+L"\\",disk};
        Collector fast{req,p,1};
        assert(fast.snapshot(snapshot.wstring()));
        auto cached=fast.finish();req.useIndex=false;
        auto direct=run(req,p,1);
        cout<<"mode "<<disk<<" cached "<<cached.lists[0].size<<" live "<<direct.lists[0].size<<endl;
        assert(cached.indexed&&cached.lists[0].count==count);
        assert(direct.lists[0].size==cached.lists[0].size);
        return cached.lists[0].size;
    };
    ofstream(file,ios::binary)<<string(8310,'a');
    fs::create_hard_link(file,link);
    auto initial=compare(true,1);
    assert(compare(false,2)==16620);
    ofstream(file,ios::binary|ios::app)<<string(500000,'b');
    auto after=compare(true,1);
    assert(compare(false,2)==1016620);
    ofstream(file,ios::binary)<<string(8310,'a');
    assert(compare(true,1)==initial);
    assert(compare(false,2)==16620);
    fs::remove(link);fs::remove(file);
    assert(compare(true,0)==0);
    auto left=path/L"left",right=path/L"right",old=left/L"old",dest=right/L"new";
    fs::create_directories(old/L"nested");
    fs::create_directory(right);
    ofstream(old/L"nested"/L"test.bin",ios::binary)<<string(50000,'x');
    fs::remove(snapshot);assert(volume.refresh());
    ix::Builder builder;
    assert(builder.build(volume,snapshot.wstring(),atomic<bool>{false}));
    builder.out.close();
    fs::rename(old,dest);
    auto verify=[&](){
        for(auto root:{left,right,path})for(bool physical:{false,true}){
            Request req{root.wstring()+L"\\",physical,false};
            Collector fast{req,p,1};
            assert(fast.snapshot(snapshot.wstring()));
            auto a=fast.finish(),b=run(req,p,1);
            assert(a.lists[Contents].count==b.lists[Contents].count);
            assert(a.lists[Contents].size==b.lists[Contents].size);
        }
    };
    verify();
    auto renamed=right/L"NEW";
    fs::rename(dest,renamed);
    verify();
    dest=renamed;
    fs::create_directory(old);
    ofstream(old/L"replacement.bin",ios::binary)<<string(9000,'z');
    verify();
    fs::remove(snapshot);
    fs::remove(old/L"replacement.bin");fs::remove(old);fs::remove(left);
    fs::remove(dest/L"nested"/L"test.bin");fs::remove(dest/L"nested");fs::remove(dest);fs::remove(right);
    fs::remove(path);
    assert(after>initial);
    cout<<"Journal, hard links, growth, deletion, folder move, case rename and path reuse passed"<<endl;
}
static void stats(){
    PROCESS_MEMORY_COUNTERS_EX a{};GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&a,sizeof a);
    cout<<" private "<<a.PrivateUsage/1048576.<<" WS "<<a.WorkingSetSize/1048576.<<" peak "<<a.PeakWorkingSetSize/1048576.<<endl;
}
int main(int argc,char** argv){
    if(argc==2&&string(argv[1])=="--bin-test"){
        OleInitialize(nullptr);
        RecycleGuard guard;
        auto dir=fs::absolute(L"checks")/(L"Oryn-Recycle-Test-"+to_wstring(GetCurrentProcessId()));
        if(!fs::create_directory(dir))return 1;
        auto file=dir/L"oryn-test.txt",folder=dir/L"oryn-test-folder";
        fs::create_directory(folder);
        ofstream(file)<<"Temporary test file";ofstream(folder/L"example.txt")<<"Temporary test file";
        vector<Item> items{{L"file",file.wstring(),20,1},{L"folder",folder.wstring(),20,1,true}};
        try{
            auto targets=guard.prepare(items);
            bool rejected=false;
            try{guard.prepare({items.front(),items.front()});}catch(const Str&){rejected=true;}
            assert(rejected);
            BinSink sink(targets);
            assert(sink.PreDeleteItem(0,nullptr)==E_ABORT);
            ofstream(file,ios::app)<<"changed";
            assert(!RecycleGuard::unchanged(targets[0]));
            targets=guard.prepare(items);
            auto ok=toBin(nullptr,targets);
            cout<<"recycled: "<<ok<<" file remains "<<fs::exists(file)<<" folder remains "<<fs::exists(folder)<<endl;
            if(!ok||fs::exists(file)||fs::exists(folder))return 2;
            fs::remove(dir);
        }catch(Str& msg){wcerr<<msg;return 3;}
        OleUninitialize();return 0;
    }
    OleInitialize(nullptr);
    RecycleGuard guard;
    for(Str path:{L"C:\\",L"D:\\Projects",L"C:\\Windows\\System32",L"C:\\Users\\Person",L"C:\\Program Files\\Example",L"C:\\Users\\Person\\AppData\\Local"})
        assert(!guard.allowed({L"",path,1,1,true}));
    assert(guard.allowed({L"",L"D:\\Projects\\Sample",1,1,true}));
    OleUninitialize();
    fixture();cout<<"fixture passed";stats();
    if(argc<2)return 0;
    OleInitialize(nullptr);
    if(string(argv[1])=="--changes"){changes();OleUninitialize();return 0;}
    Progress p;
    Request req{Str(1,argv[1][0])+L":\\",argc>2};
    req.useIndex=argc<4;
    for(int n=0;n<(req.useIndex?4:1);n++){
        auto t=chrono::steady_clock::now();
        auto r=run(req,p,1);
        double ms=chrono::duration<double,milli>(chrono::steady_clock::now()-t).count();
        auto& a=r.lists[Contents];
        cout<<argv[1][0]<<" "<<(r.indexed?"index":"walk")<<(req.disk?" allocated ":" logical ")<<ms<<" ms "<<a.count<<" files "<<a.size<<" bytes "<<r.skipped<<" skipped";
        stats();
        assert(a.size==r.lists[FilesBySize].size&&a.size==r.lists[Types].size&&a.size>0);
        if(n==1&&!r.lists[Folders].items.empty())req.root=r.lists[Folders].items[0].path+L"\\";
    }
    OleUninitialize();
}
