#pragma once
#include "layout.hpp"
#include <windows.h>

// A foreground window can release ClipCursor. Keep the hidden-output check
// on its own message thread so capture and modal menus cannot delay input.
namespace pointerGuard {
inline SRWLOCK lock=SRWLOCK_INIT;
inline std::vector<desk::Rect> blocked;
inline HANDLE worker=nullptr,started=nullptr;
inline DWORD threadId=0;
inline bool installed=false;
inline void set(std::vector<desk::Rect> next){
    AcquireSRWLockExclusive(&lock);blocked.swap(next);ReleaseSRWLockExclusive(&lock);
}
inline bool excludes(desk::Point p){
    AcquireSRWLockShared(&lock);
    bool hit=std::any_of(blocked.begin(),blocked.end(),[&](auto r){return r.contains(p);});
    ReleaseSRWLockShared(&lock);return hit;
}
inline bool blocksMove(desk::Point proposed){
    if(!excludes(proposed)) return false;
    // A low-level hook sees the proposed position before Windows applies
    // ClipCursor. Let Windows land on the last visible pixel when the clip
    // already excludes the hidden output, even for a large movement.
    RECT clip{};
    if(!GetClipCursor(&clip) || IsRectEmpty(&clip)) return true;
    desk::Rect bounds{clip.left,clip.top,clip.right,clip.bottom};
    return excludes(bounds.clamp(proposed));
}
inline LRESULT CALLBACK mouse(int code,WPARAM message,LPARAM data){
    if(code==HC_ACTION && message==WM_MOUSEMOVE){
        auto p=reinterpret_cast<const MSLLHOOKSTRUCT*>(data)->pt;
        if(blocksMove({p.x,p.y})) return 1;
    }
    return CallNextHookEx(nullptr,code,message,data);
}
inline DWORD WINAPI run(void*){
    MSG msg{};PeekMessageW(&msg,nullptr,0,0,PM_NOREMOVE);
    HHOOK hook=SetWindowsHookExW(WH_MOUSE_LL,mouse,GetModuleHandleW(nullptr),0);
    installed=hook!=nullptr;SetEvent(started);
    if(!hook) return 1;
    while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    UnhookWindowsHookEx(hook);return 0;
}
inline bool start(){
    started=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!started) return false;
    worker=CreateThread(nullptr,0,run,nullptr,0,&threadId);
    if(worker) WaitForSingleObject(started,INFINITE);
    CloseHandle(started);started=nullptr;return installed;
}
inline void stop(){
    if(worker){PostThreadMessageW(threadId,WM_QUIT,0,0);WaitForSingleObject(worker,INFINITE);CloseHandle(worker);worker=nullptr;}
}
}
