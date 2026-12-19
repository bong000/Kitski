#pragma once
// One process tree per profile. Keep the job open until process exit.
namespace BenchLimits {
static DWORD threads=0,rate=0;
static HANDLE job=nullptr;
static bool apply(const std::wstring& profile){
    DWORD_PTR allowed=0,system=0,mask=0;
    if(!GetProcessAffinityMask(GetCurrentProcess(),&allowed,&system))return false;
    bool native=profile==L"native";
    unsigned wanted=native?64:profile==L"older"?4:profile==L"budget"?2:profile==L"potato"?1:0;
    while(allowed&&threads<wanted){
        mask|=allowed&(-allowed);allowed&=allowed-1;++threads;
    }
    if(native)return threads>0;
    DWORD total=GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    if(!wanted||threads!=wanted||!total||total>64)return false;
    if(!SetProcessAffinityMask(GetCurrentProcess(),mask))return false;
    job=CreateJobObjectW(nullptr,nullptr);
    if(!job)return false;
    JOBOBJECT_CPU_RATE_CONTROL_INFORMATION cpu{};
    cpu.ControlFlags=JOB_OBJECT_CPU_RATE_CONTROL_ENABLE|JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP;
    cpu.CpuRate=rate=(threads*(wanted==1?3500:wanted==2?5500:8000)+total/2)/total;
    return SetInformationJobObject(job,JobObjectCpuRateControlInformation,&cpu,sizeof cpu)
        &&AssignProcessToJobObject(job,GetCurrentProcess());
}
}
