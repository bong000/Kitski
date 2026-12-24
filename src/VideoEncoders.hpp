#pragma once
#include <windows.h>
#include <shlwapi.h>
#include <array>
#include <algorithm>

// Prefer detected hardware without starting a codec probe. Keep all fallbacks
// for hybrid and headless PCs whose adapter list may be incomplete.
static std::array<const wchar_t*,4> h264Encoders(){
    std::array<const wchar_t*,4> order{L"h264_nvenc",L"h264_qsv",L"h264_amf",L"libx264"};
    bool present[3]={};
    DISPLAY_DEVICEW adapter{};
    adapter.cb=sizeof adapter;
    for(DWORD i=0;EnumDisplayDevicesW(nullptr,i,&adapter,0);++i){
        present[0]|=StrStrIW(adapter.DeviceID,L"VEN_10DE")!=nullptr;
        present[1]|=StrStrIW(adapter.DeviceID,L"VEN_8086")!=nullptr;
        present[2]|=StrStrIW(adapter.DeviceID,L"VEN_1002")!=nullptr;
    }
    int next=0;
    for(int i=0;i<3;i++)if(present[i]){
        std::rotate(order.begin()+next,order.begin()+i,order.begin()+i+1);
        ++next;
    }
    return order;
}
