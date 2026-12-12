#pragma once
#include "layout.hpp"
#include <windows.h>

// Owned by the projection window. Never activate, intercept a click, or draw
// on a user's virtual desktop. The timer belongs to the hint itself.
namespace homeHint {
using desk::Edge;
constexpr COLORREF key=RGB(255,0,255);
inline void paint(HWND window,HDC dc){
    auto edge=Edge(GetWindowLongPtrW(window,GWLP_USERDATA));
    bool vertical=desk::vertical(edge);
    RECT r{};
    GetClientRect(window,&r);
    int w=r.right,h=r.bottom;
    const int dpi=GetDpiForWindow(window);
    auto px=[dpi](int n){return MulDiv(n,dpi,96);};
    auto brush=static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
    auto fill=[&](RECT box,COLORREF c){SetDCBrushColor(dc,c);FillRect(dc,&box,brush);};
    fill(r,key);
    int x=edge==Edge::right?w-px(5):0,y=edge==Edge::bottom?h-px(5):0;
    RECT rail{x,y,vertical?x+px(5):w,vertical?h:y+px(5)};
    constexpr auto ink=RGB(23,25,34),accent=RGB(123,243,204);
    fill(rail,ink);
    InflateRect(&rail,-px(1),-px(1));
    fill(rail,accent);
    int bw=px(88),bh=px(32);
    if(w<bw || h<bh) return;
    int bx=vertical?(edge==Edge::left?w-bw:0):(w-bw)/2;
    int by=vertical?(h-bh)/2:(edge==Edge::top?h-bh:0);
    auto shape=CreateRoundRectRgn(bx,by,bx+bw+1,by+bh+1,px(14),px(14));
    SetDCBrushColor(dc,ink);FillRgn(dc,shape,brush);
    SetDCBrushColor(dc,accent);FrameRgn(dc,shape,brush,1,1);DeleteObject(shape);
    auto font=CreateFontW(-px(15),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    auto old=SelectObject(dc,font);
    SetTextColor(dc,RGB(249,249,246));SetBkMode(dc,TRANSPARENT);
    RECT label{bx,by,bx+bw,by+bh};
    const auto text=edge==Edge::left?L"←  Home":edge==Edge::right?L"Home  →":
                    edge==Edge::top?L"↑  Home":L"↓  Home";
    DrawTextW(dc,text,-1,&label,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    SelectObject(dc,old);DeleteObject(font);
}
inline LRESULT CALLBACK proc(HWND window,UINT msg,WPARAM a,LPARAM b){
    switch(msg){
    case WM_NCHITTEST:return HTTRANSPARENT;
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_TIMER:DestroyWindow(window);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps{};auto dc=BeginPaint(window,&ps);
        paint(window,dc);EndPaint(window,&ps);return 0;
    }
    }
    return DefWindowProcW(window,msg,a,b);
}
inline HWND show(HWND owner,desk::Rect area,desk::Segment span){
    static const ATOM name=[](){
        WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);
        wc.lpfnWndProc=proc;wc.lpszClassName=L"EdgeMonitorHomeHint";
        return RegisterClassW(&wc);
    }();
    if(!name) return nullptr;
    bool vertical=desk::vertical(span.edge);
    int dpi=GetDpiForWindow(owner);
    int w=vertical?std::min(area.width(),MulDiv(102,dpi,96)):span.size();
    int h=vertical?span.size():std::min(area.height(),MulDiv(46,dpi,96));
    int x=vertical?(span.edge==Edge::left?area.left:area.right-w):span.start;
    int y=vertical?span.start:(span.edge==Edge::top?area.top:area.bottom-h);
    auto hint=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST|
        WS_EX_LAYERED|WS_EX_TRANSPARENT,MAKEINTATOM(name),L"Home",WS_POPUP,
        x,y,w,h,owner,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!hint) return nullptr;
    SetWindowLongPtrW(hint,GWLP_USERDATA,LONG_PTR(span.edge));
    if(!SetLayeredWindowAttributes(hint,key,255,LWA_COLORKEY) || !SetTimer(hint,1,1900,nullptr)){
        DestroyWindow(hint);return nullptr;
    }
    ShowWindow(hint,SW_SHOWNOACTIVATE);
    UpdateWindow(hint);
    return hint;
}
}
