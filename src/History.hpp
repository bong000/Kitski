#pragma once
#include "Protocol.hpp"
#include <vector>
#include <algorithm>
#include <cstring>
// Anonymous, pagefile-backed section. Only the tray and its own tools process
// receive handles. No clipboard payload is sent in window messages.
namespace History {
constexpr UINT changed=Protocol::HistoryChanged,toggle=Protocol::HistoryToggle;
constexpr DWORD limit=8*1024*1024, maxEntries=40;
struct Record {DWORD bytes,image; ULONGLONG serial;};
struct State {DWORD used,count,epoch;BOOL recording;ULONGLONG revision;};
struct Guard {
    HANDLE lock;bool held=false;
    Guard(HANDLE m,State* p):lock(m){
        if(!m)return;
        auto result=WaitForSingleObject(m,200);
        held=result==WAIT_OBJECT_0||result==WAIT_ABANDONED;
        if(result==WAIT_ABANDONED&&p){p->used=p->count=0;p->epoch++;p->revision++;}
    }
    ~Guard(){if(held)ReleaseMutex(lock);}
};
struct Store {
    HANDLE section=nullptr,mutex=nullptr;
    State* state=nullptr;
    // The header stays mapped for callers waiting on the mutex. Only the
    // payload view changes, and only while the history mutex is held.
    BYTE* view=nullptr;
    DWORD highWater=0;
    bool deferCleanup=false;
    ~Store(){if(deferCleanup)return;if(view)UnmapViewOfFile(view);if(state)UnmapViewOfFile(state);if(section)CloseHandle(section);if(mutex)CloseHandle(mutex);}
    bool attach(HANDLE mapping,HANDLE sync){
        section=mapping;mutex=sync;
        if(!section||!mutex)return false;
        state=(State*)MapViewOfFile(section,FILE_MAP_WRITE,0,0,sizeof(State));
        if(!state)return false;
        view=(BYTE*)MapViewOfFile(section,FILE_MAP_WRITE,0,0,sizeof(State)+limit);
        if(!view){UnmapViewOfFile(state);state=nullptr;return false;}
        return true;
    }
    bool create(){
        SECURITY_ATTRIBUTES sa={sizeof sa,nullptr,TRUE};
        if(!attach(CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE|SEC_RESERVE,0,sizeof(State)+limit,nullptr),
                   CreateMutexW(&sa,FALSE,nullptr)))return false;
        if(!VirtualAlloc(state,sizeof(State),MEM_COMMIT,PAGE_READWRITE)){UnmapViewOfFile(state);state=nullptr;return false;}
        return true;
    }
    BYTE* data(){return view+sizeof(State);}
    void releaseUnused(){
        if(highWater<state->used+1024*1024)return;
        auto next=(BYTE*)MapViewOfFile(section,FILE_MAP_WRITE,0,0,sizeof(State)+limit);
        if(!next)return;
        if(!UnmapViewOfFile(view)){UnmapViewOfFile(next);return;}
        view=next;highWater=state->used;
    }
    static DWORD span(DWORD bytes){return DWORD(sizeof(Record))+((bytes+7)&~7u);}
    bool valid(){
        if(!state||state->used>limit||state->count>maxEntries)return false;
        DWORD at=0;
        for(DWORD i=0;i<state->count;i++){
            if(at+sizeof(Record)>state->used)return false;
            auto& r=*(Record*)(data()+at);
            if(!r.bytes||r.bytes>limit||span(r.bytes)>state->used-at||(!r.image&&r.bytes%2))return false;
            at+=span(r.bytes);
        }
        return at==state->used;
    }
    DWORD epoch(){
        Guard g(mutex,state);return state&&g.held&&state->recording?state->epoch:0;
    }
    void enable(bool on){
        Guard g(mutex,state);if(!state||!g.held)return;
        state->recording=on;state->epoch++;state->revision++;
    }
    void trimIfEmpty(){
        Guard g(mutex,state);
        if(g.held&&state&&!state->used)releaseUnused();
    }
    void clear(){
        Guard g(mutex,state);if(!state||!g.held)return;
        if(state->used<=limit)SecureZeroMemory(data(),state->used);
        state->used=state->count=0;state->epoch++;state->revision++;releaseUnused();
    }
    bool add(bool image,const void* src,size_t bytes,DWORD expected=0){
        if(!state||!bytes||bytes>limit-sizeof(Record)||(!image&&bytes%2))return false;
        Guard g(mutex,state);
        if(!g.held||!valid()||(expected&&(!state->recording||expected!=state->epoch)))return false;
        DWORD size=span(DWORD(bytes)),old=state->used;
        // Plan the move before committing pages. Leave history intact if
        // commitment fails, even if a large insert evicts several entries.
        DWORD duplicate=old;
        for(DWORD at=0;at<old;){
            auto& r=*(Record*)(data()+at);
            if(r.image==image&&r.bytes==bytes&&!memcmp(&r+1,src,bytes)){
                if(at+size==old)return true;
                duplicate=at;break;
            }
            at+=span(r.bytes);
        }
        DWORD skip=0,count=state->count,keep=old;
        if(duplicate<old){--count;keep-=size;}
        while(count>=maxEntries||keep+size>limit){
            DWORD n=span(((Record*)(data()+skip))->bytes);
            keep-=n;skip+=n;--count;
        }
        DWORD required=keep+size;
        if(required>old&&!VirtualAlloc(view,sizeof(State)+required,MEM_COMMIT,PAGE_READWRITE))return false;
        if(skip&&duplicate>skip)memmove(data(),data()+skip,duplicate-skip);
        if(duplicate<old)memmove(data()+duplicate,data()+duplicate+size,old-duplicate-size);
        state->used=keep;state->count=count;
        auto& next=*(Record*)(data()+state->used);
        next={DWORD(bytes),DWORD(image),++state->revision};
        memcpy(&next+1,src,bytes);state->used+=size;state->count++;
        if(old>state->used)SecureZeroMemory(data()+state->used,old-state->used);
        highWater=std::max(highWater,std::max(old,state->used));
        if(state->used<highWater/2)releaseUnused();
        return true;
    }
};
inline Store store;
inline HWND tray=nullptr;
inline bool excluded(){
    static UINT exclude=RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    static UINT allowed=RegisterClipboardFormatW(L"CanIncludeInClipboardHistory");
    if(IsClipboardFormatAvailable(exclude))return true;
    if(!IsClipboardFormatAvailable(allowed))return false;
    auto flag=GetClipboardData(allowed);
    if(!flag||GlobalSize(flag)<sizeof(DWORD))return true;
    auto p=(DWORD*)GlobalLock(flag);bool skip=!p||!*p;
    if(p)GlobalUnlock(flag);return skip;
}
}
