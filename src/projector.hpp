#pragma once
#include <windows.h>
#include <memory>
#include <string>
constexpr UINT frameAvailable=WM_APP+12, captureClosed=WM_APP+13;
constexpr UINT_PTR firstPresentTimer=0x10000;
// All callbacks notify the controller using a generation ID so late frames are harmless.
class Projector {
    struct Impl;
    std::shared_ptr<Impl> state;
public:
    Projector(HWND output, HWND controller, HMONITOR source, int width, int height, UINT id);
    ~Projector();
    Projector(const Projector&)=delete;
    bool present();
    std::wstring stats();
    unsigned frameCount() const;
    void samplePattern();
    std::wstring patternResult() const;
};
