#pragma once
#include "layout.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <stdexcept>
#include <string>

class Showcase {
    static constexpr COLORREF paper=RGB(248,248,246), ink=RGB(25,28,32);
    static constexpr COLORREF muted=RGB(76,82,89), accent=RGB(54,68,159);
    static constexpr COLORREF well=RGB(234,237,246), rule=RGB(207,210,213);
    static constexpr int stopId=1201;
    HWND window{}, brand{}, phase{}, title{}, description{}, reading{}, stop{};
    std::array<HFONT,5> fonts{};
    bool stopped=false;
    int stage=0, pad=0, mast=0, detailTop=0, detailBottom=0, foot=0;
    double scale=1;
    std::wstring headingText, bodyText, readingText;
    int px(int v) const {return int(v*scale+0.5);}
    static void fill(HDC dc,RECT r,COLORREF color){
        HBRUSH brush=CreateSolidBrush(color);FillRect(dc,&r,brush);DeleteObject(brush);
    }
    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM b){
        auto self=reinterpret_cast<Showcase*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            self=static_cast<Showcase*>(reinterpret_cast<CREATESTRUCTW*>(b)->lpCreateParams);
            self->window=w;SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        if(!self) return DefWindowProcW(w,msg,a,b);
        switch(msg){
        case WM_COMMAND:
            if(LOWORD(a)!=stopId || HIWORD(a)!=BN_CLICKED) break;
            [[fallthrough]];
        case WM_CLOSE:
            self->stopped=true;ShowWindow(w,SW_HIDE);return 0;
        case WM_KEYDOWN:
            if(a==VK_ESCAPE){SendMessageW(w,WM_CLOSE,0,0);return 0;}break;
        case WM_SETFOCUS:
            if(self->stop) SetFocus(self->stop);
            return 0;
        case WM_CTLCOLORSTATIC:{
            auto dc=reinterpret_cast<HDC>(a);auto control=reinterpret_cast<HWND>(b);
            COLORREF back=control==self->reading?well:paper;
            SetBkColor(dc,back);SetDCBrushColor(dc,back);
            SetTextColor(dc,control==self->phase?accent:control==self->description?muted:ink);
            return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
        }
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);
            self->paint(dc);EndPaint(w,&ps);return 0;
        }}
        return DefWindowProcW(w,msg,a,b);
    }
    void paint(HDC dc){
        RECT r{};GetClientRect(window,&r);
        fill(dc,r,paper);
        fill(dc,{0,0,r.right,px(5)},stage==6?RGB(169,67,37):accent);
        // Two exposed screen corners form the EdgeMonitor mark.
        int x=pad, y=px(24);
        fill(dc,{x,y+px(7),x+px(23),y+px(25)},ink);
        fill(dc,{x+px(4),y+px(11),x+px(19),y+px(21)},paper);
        fill(dc,{x+px(10),y,x+px(32),y+px(17)},accent);
        fill(dc,{x+px(14),y+px(4),x+px(28),y+px(13)},paper);
        fill(dc,{pad,mast,r.right-pad,mast+1},rule);
        if(!readingText.empty()){
            fill(dc,{pad,detailTop,r.right-pad,detailBottom},well);
            fill(dc,{pad,detailTop,pad+px(3),detailBottom},accent);
        }
        fill(dc,{pad,foot,r.right-pad,foot+1},rule);
        int width=std::min(px(300),int(r.right)-2*pad-px(140)), gap=px(4);
        int segment=std::max(1,(width-5*gap)/6);
        for(int i=0;i<6;i++){
            int l=pad+i*(segment+gap), top=foot+px(25);
            fill(dc,{l,top,l+segment,top+px(5)},i<stage?RGB(129,138,191):i==stage?accent:rule);
        }
    }
    HWND label(HINSTANCE app){
        HWND h=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|WS_VISIBLE|SS_LEFT|SS_NOPREFIX,
            0,0,1,1,window,nullptr,app,nullptr);
        if(!h) throw std::runtime_error("Cannot create showcase label");
        return h;
    }
    void setupFonts(){
        constexpr int sizes[]={19,14,36,19,16};
        constexpr int weights[]={650,650,650,400,400};
        HWND controls[]={brand,phase,title,description,reading};
        for(int i=0;i<5;i++){
            HFONT fresh=CreateFontW(-px(sizes[i]),0,0,0,weights[i],FALSE,FALSE,FALSE,
                DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,
                DEFAULT_PITCH,i==4?L"Consolas":L"Segoe UI");
            SendMessageW(controls[i],WM_SETFONT,reinterpret_cast<WPARAM>(fresh),FALSE);
            if(i==1) SendMessageW(stop,WM_SETFONT,reinterpret_cast<WPARAM>(fresh),FALSE);
            if(fonts[i]) DeleteObject(fonts[i]);
            fonts[i]=fresh;
        }
    }
    int textHeight(const std::wstring& text,int font,int width){
        if(text.empty()) return 0;
        HDC dc=GetDC(window);HGDIOBJ previous=SelectObject(dc,fonts[font]);
        RECT box{0,0,width,0};
        DrawTextW(dc,text.c_str(),int(text.size()),&box,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX|DT_EDITCONTROL);
        SelectObject(dc,previous);ReleaseDC(window,dc);
        return box.bottom+px(3);
    }
    static void move(HWND h,int x,int y,int w,int ht){
        SetWindowPos(h,nullptr,x,y,w,ht,SWP_NOZORDER|SWP_NOACTIVATE);
    }
    void layout(desk::Rect area){
        // Monitor geometry is physical pixels because the controller is per-monitor DPI aware.
        scale=std::min({GetDpiForWindow(window)/96.0,(area.width()-16)/690.0,(area.height()-20)/510.0});
        scale=std::max(.55,scale);
        setupFonts();
        int width=std::min(area.width()-16,px(798));
        pad=px(32);mast=px(70);
        int content=width-2*pad, y=mast+px(21);
        int titleHeight=textHeight(headingText,2,content), bodyHeight=textHeight(bodyText,3,content);
        int resultHeight=textHeight(readingText,4,content-2*px(16));
        detailTop=y+px(29)+titleHeight+px(10)+bodyHeight+px(18);
        detailBottom=detailTop+(readingText.empty()?0:resultHeight+2*px(12));
        foot=std::max(px(291),detailBottom+px(22));
        int height=foot+px(56);
        RECT frame{0,0,width,height};
        AdjustWindowRectExForDpi(&frame,WS_POPUP|WS_BORDER,FALSE,WS_EX_TOOLWINDOW,GetDpiForWindow(window));
        int outerW=frame.right-frame.left,outerH=frame.bottom-frame.top;
        SetWindowPos(window,HWND_TOPMOST,area.left+(area.width()-outerW)/2,
            area.top+(area.height()-outerH)/2,outerW,outerH,SWP_NOACTIVATE);
        move(brand,pad+px(44),px(22),content-px(44),px(30));
        move(phase,pad,y,content,px(24));y+=px(29);
        move(title,pad,y,content,titleHeight);y+=titleHeight+px(10);
        move(description,pad,y,content,bodyHeight);
        move(reading,pad+px(16),detailTop+px(12),content-2*px(16),resultHeight);
        move(stop,width-pad-px(116),foot+px(10),px(116),px(36));
        RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
    }
    void release(){
        if(window) DestroyWindow(window);
        for(auto font:fonts) if(font) DeleteObject(font);
    }
public:
    explicit Showcase(HINSTANCE app){
        WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=app;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        wc.lpszClassName=L"EdgeMonitorShowcase";
        if(!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
            throw std::runtime_error("Cannot register the showcase window");
        try{
            window=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,L"EdgeMonitor product demo",
                WS_POPUP|WS_BORDER|WS_CLIPCHILDREN,0,0,1,1,nullptr,nullptr,app,this);
            if(!window) throw std::runtime_error("Cannot open the showcase window");
            brand=label(app);phase=label(app);title=label(app);description=label(app);reading=label(app);
            SetWindowTextW(brand,L"EdgeMonitor");
            stop=CreateWindowExW(0,L"BUTTON",L"Stop demo",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_PUSHBUTTON,
                0,0,1,1,window,reinterpret_cast<HMENU>(stopId),app,nullptr);
            if(!stop) throw std::runtime_error("Cannot create the Stop demo button");
        }catch(...){release();throw;}
    }
    Showcase(const Showcase&)=delete;
    Showcase& operator=(const Showcase&)=delete;
    ~Showcase(){release();}
    bool cancelled() const{return stopped;}
    HWND handle() const{return window;}
    void hide(){ShowWindow(window,SW_HIDE);}
    void show(desk::Rect area,const std::wstring& heading,const std::wstring& desc,
              const std::wstring& detail,int step){
        if(stopped)return;
        stage=std::clamp(step,0,6);headingText=heading;bodyText=desc;readingText=detail;
        static constexpr const wchar_t* phases[]={
            L"01 / 06    HOME",L"02 / 06    VIRTUAL PAGE",L"03 / 06    RETURN HOME",
            L"04 / 06    REVISIT",L"05 / 06    VIDEO TEST",L"06 / 06    RESULTS",L"DEMO INTERRUPTED"
        };
        SetWindowTextW(phase,phases[stage]);SetWindowTextW(title,heading.c_str());
        SetWindowTextW(description,desc.c_str());SetWindowTextW(reading,detail.c_str());
        layout(area);ShowWindow(window,SW_SHOWNOACTIVATE);UpdateWindow(window);
    }
};
