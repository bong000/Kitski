#pragma once
// Isolated from the tray instance, its shortcuts, saved preferences and clipboard.
static int materialBench(HINSTANCE inst,int style){
    if(style<0||style>4)return 40;
    testing=true;
    WNDCLASSW cls={};cls.lpfnWndProc=proc;cls.hInstance=inst;cls.lpszClassName=L"Oryn.Native.Bench";
    RegisterClassW(&cls);host=CreateWindowW(cls.lpszClassName,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,inst,nullptr);
    if(!host||!initRing(inst,style)||!History::store.create())return 41;
    if(style!=4&&!frosted)return 42;
    CreateDirectoryW(L"checks",nullptr);
    std::ofstream log("checks/material-"+std::to_string(style)+".csv");
    log<<"style,trial,dpi,submit_ms,flush_ms,settled_ms,frames,open_ws,open_commit,idle_ws,idle_commit,peak_ws\n";
    auto memory=[](){
        PROCESS_MEMORY_COUNTERS_EX m={};m.cb=sizeof m;
        GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&m,sizeof m);return m;
    };
    drain(220);
    for(int trial=0;trial<=10;trial++){
        drain(35+trial%7);
        double start=nowMs();
        openRing(TOOLS);
        double shown=nowMs();
        if(!visible||FAILED(DwmFlush()))return 43;
        double flush=nowMs();
        while(queuedFrame&&nowMs()-start<1000){
            MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
            if(queuedFrame&&WaitForSingleObject(frameTimer,1)==WAIT_OBJECT_0)animate();
        }
        double done=nowMs();
        if(!visible||reveal!=1||queuedFrame)return 44;
        auto open=memory();
        dismiss();prime(false);drain(65);
        auto idle=memory();
        log<<style<<','<<trial<<','<<paint.scale*96<<','<<shown-start<<','<<flush-start<<','<<done-start<<','<<frameCount<<','
           <<open.WorkingSetSize<<','<<open.PrivateUsage<<','<<idle.WorkingSetSize<<','<<idle.PrivateUsage<<','<<idle.PeakWorkingSetSize<<std::endl;
    }
    return log?0:45;
}
