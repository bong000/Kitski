#pragma once
// Use the monitor interface path rather than DISPLAY1, which Windows can
// renumber when displays are unplugged. Never store the virtual desktop origin.
namespace DockMotion {
struct Position {
    DWORD version=1,side=0;
    LONG offset=0,travel=0;
    wchar_t device[128]{};
    static LPCWSTR name(Slot id){
        return id==Music?L"MusicEdge":id==Notes?L"NotesEdge":L"TimerEdge";
    }
    static bool identity(HMONITOR mon,wchar_t (&out)[128]){
        MONITORINFOEXW info{};info.cbSize=sizeof info;
        if(!GetMonitorInfoW(mon,&info))return false;
        DISPLAY_DEVICEW screen{};screen.cb=sizeof screen;
        if(EnumDisplayDevicesW(info.szDevice,0,&screen,EDD_GET_DEVICE_INTERFACE_NAME)&&screen.DeviceID[0])
            lstrcpynW(out,screen.DeviceID,128);
        else lstrcpynW(out,info.szDevice,128);
        return out[0]!=0;
    }
    bool valid()const{
        return version==1&&side<=1&&travel>0&&travel<=1000000&&offset>=0&&offset<=travel&&device[0]&&!device[127];
    }
    bool load(Slot id,LPCWSTR key=Appearance::key){
        Position next{};DWORD n=sizeof next;
        if(RegGetValueW(HKEY_CURRENT_USER,key,name(id),RRF_RT_REG_BINARY,nullptr,&next,&n)||
           n!=sizeof next||!next.valid())return false;
        *this=next;return true;
    }
    HMONITOR resolve(HMONITOR fallback)const{
        if(!valid())return fallback;
        struct Match{const wchar_t* device;HMONITOR result;};
        Match match{device,nullptr};
        EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR h,HDC,LPRECT,LPARAM param)->BOOL{
            auto& m=*reinterpret_cast<Match*>(param);
            wchar_t id[128]{};
            if(!identity(h,id)||_wcsicmp(m.device,id))return TRUE;
            m.result=h;return FALSE;
        },reinterpret_cast<LPARAM>(&match));
        return match.result?match.result:fallback;
    }
    static LONG range(RECT work,float scale){
        return std::max(0L,work.bottom-work.top-LONG(tab*scale+.5f));
    }
    LONG y(RECT work,float scale)const{
        LONG available=range(work,scale);
        return work.top+(available==travel?offset:MulDiv(offset,available,travel));
    }
    bool save(Slot id,RECT work,float scale,bool right,LONG top,LPCWSTR key=Appearance::key){
        Position next{};next.travel=range(work,scale);next.offset=top-work.top;next.side=right;
        auto mon=MonitorFromRect(&work,MONITOR_DEFAULTTONULL);
        if(!mon||!identity(mon,next.device)||!next.valid())return false;
        *this=next;
        return RegSetKeyValueW(HKEY_CURRENT_USER,key,name(id),REG_BINARY,&next,sizeof next)==ERROR_SUCCESS;
    }
};
}
