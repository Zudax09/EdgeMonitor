#pragma once
#include "layout.hpp"
#include <windows.h>
#include <string>
#include <cmath>
#include <vector>
struct Display {
    std::wstring device, key, name;
    HMONITOR monitor{};
    desk::Rect rect{};
    bool virt=false, primary=false;
    double hz=0;
    DWORD rotation=0;
};
// Allow the nominal integer mode for a near-integer physical panel clock.
inline bool refreshMatches(double actual,double desired){
    return std::abs(actual-desired)<=0.01 ||
        (std::abs(actual-std::round(desired))<=0.001 && std::abs(actual-desired)<=0.1);
}
// Only extended outputs can have independent content.
std::vector<Display> displays();
int extendVirtualDisplays();
std::wstring winError(DWORD code);
std::wstring moduleDirectory();
int driverSetup();
bool virtualDriverInstalled();
