#pragma once
#include <string>
namespace OrynVersion {
constexpr unsigned current=7000; // major * 1000000 + minor * 1000 + patch
inline std::wstring version(unsigned n){
    return std::to_wstring(n/1000000)+L"."+std::to_wstring(n/1000%1000)+L"."+std::to_wstring(n%1000);
}
}
