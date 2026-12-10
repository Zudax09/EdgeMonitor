#pragma once
#include <memory>
#include <windows.h>
#include "layout.hpp"
// A short, animated SDR test source on a real virtual monitor. Its swap chain paces the pattern.
class Probe {
    struct Data;
    std::unique_ptr<Data> data;
public:
    Probe(HINSTANCE app,desk::Rect r);
    ~Probe();
    HANDLE event() const;
    void draw();
};
