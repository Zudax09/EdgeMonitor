#pragma once
#include "layout.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>

// The backgrounds and the scratchpad are ordinary Win32 windows. Only the scratchpad
// moves between displays; the virtual background is captured by the usual projector.
class Showcase {
public:
    enum class Kind { notes, home, page };
private:
    Kind kind;
    HWND window{}, title{}, text{}, stop{};
    std::array<HFONT,3> fonts{};
    int width=0,height=0;
    double scale=1;
    bool stopped=false, clipped=false, travelling=false;
    COLORREF paper() const {return kind==Kind::notes?RGB(249,249,246):
                                   kind==Kind::home?RGB(23,25,34):RGB(42,47,89);}
    int px(int n) const {return int(std::lround(n*scale));}
    static void fill(HDC dc,RECT r,COLORREF color){
        SetDCBrushColor(dc,color);FillRect(dc,&r,reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM b){
        auto* self=reinterpret_cast<Showcase*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            self=static_cast<Showcase*>(reinterpret_cast<CREATESTRUCTW*>(b)->lpCreateParams);
            self->window=w;SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        if(!self) return DefWindowProcW(w,msg,a,b);
        switch(msg){
        case WM_COMMAND:
            if(LOWORD(a)!=1201 || HIWORD(a)!=BN_CLICKED) break;
            [[fallthrough]];
        case WM_CLOSE: self->stopped=true;return 0;
        case WM_KEYDOWN:
            if(a==VK_ESCAPE){self->stopped=true;return 0;}break;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:{
            HDC dc=reinterpret_cast<HDC>(a);
            bool note=self->kind==Kind::notes;
            COLORREF bg=note && reinterpret_cast<HWND>(b)==self->title?RGB(226,230,250):self->paper();
            SetBkColor(dc,bg);SetDCBrushColor(dc,bg);SetTextColor(dc,note?RGB(30,34,45):RGB(244,245,255));
            return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
        }
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);self->paint(dc);EndPaint(w,&ps);return 0;
        }
        }
        return DefWindowProcW(w,msg,a,b);
    }
    void paint(HDC dc){
        RECT r{};GetClientRect(window,&r);
        fill(dc,r,paper());
        if(kind==Kind::notes){
            fill(dc,{0,0,r.right,px(60)},RGB(226,230,250));
            fill(dc,{0,px(60),r.right,px(61)},RGB(187,194,218));
            fill(dc,{px(22),px(16),px(44),px(44)},RGB(55,68,159));
            for(int y:{24,29,34}) fill(dc,{px(27),px(y),px(39),px(y+1)},RGB(242,244,255));
            if(travelling) DrawIconEx(dc,width-px(54),px(15),LoadCursorW(nullptr,IDC_HAND),px(30),px(30),0,nullptr,DI_NORMAL);
            return;
        }
        const auto grid=kind==Kind::home?RGB(36,39,50):RGB(54,59,104);
        const int step=std::max(24,px(64));
        for(int x=step/2;x<r.right;x+=step)
            for(int y=step/2;y<r.bottom;y+=step) fill(dc,{x,y,x+2,y+2},grid);
        // The top of Home and bottom of the page are the two faces of the same edge.
        const int y=kind==Kind::home?0:r.bottom-px(5);
        fill(dc,{r.right/2-px(90),y,r.right/2+px(90),y+px(5)},RGB(182,192,255));
    }
    HWND child(HINSTANCE app,const wchar_t* cls,const wchar_t* label,DWORD style,int id=0){
        HWND h=CreateWindowExW(0,cls,label,WS_CHILD|WS_VISIBLE|style,0,0,0,0,window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),app,nullptr);
        if(!h) throw std::runtime_error("Cannot create a demo control");
        return h;
    }
    void font(int i,HWND control,int size,int weight,const wchar_t* family){
        HFONT fresh=CreateFontW(-px(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,family);
        SendMessageW(control,WM_SETFONT,reinterpret_cast<WPARAM>(fresh),FALSE);
        if(fonts[i]) DeleteObject(fonts[i]);
        fonts[i]=fresh;
    }
    static void moveChild(HWND h,int x,int y,int w,int ht){
        SetWindowPos(h,nullptr,x,y,w,ht,SWP_NOZORDER|SWP_NOACTIVATE);
    }
    void release(){
        if(window) DestroyWindow(window);
        for(auto f:fonts) if(f) DeleteObject(f);
    }
public:
    Showcase(HINSTANCE app,Kind role):kind(role){
        WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=app;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        wc.lpszClassName=kind==Kind::notes?L"EdgeMonitorShowcase":L"EdgeMonitorDemoDesk";
        if(!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
            throw std::runtime_error("Cannot register the demo window");
        bool notes=kind==Kind::notes;
        const wchar_t* name=notes?L"Workspace notes.txt":kind==Kind::home?L"EdgeMonitor · Home desktop":L"EdgeMonitor · Page above";
        try{
            window=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,name,WS_POPUP|WS_CLIPCHILDREN|(notes?WS_BORDER:0),
                0,0,1,1,nullptr,nullptr,app,this);
            if(!window) throw std::runtime_error("Cannot open the demo window");
            title=child(app,L"STATIC",name,SS_LEFT|SS_NOPREFIX);
            if(notes) text=child(app,L"EDIT",L"Display check\r\n\r\n",ES_MULTILINE|ES_AUTOVSCROLL|ES_READONLY);
            else{
                text=child(app,L"STATIC",L"",SS_LEFT|SS_NOPREFIX);
                stop=child(app,L"BUTTON",L"Stop demo",BS_PUSHBUTTON|WS_TABSTOP,1201);
            }
        }catch(...){release();throw;}
    }
    ~Showcase(){release();}
    Showcase(const Showcase&)=delete;
    Showcase& operator=(const Showcase&)=delete;
    bool cancelled() const{return stopped;}
    HWND handle() const{return window;}
    void caption(const wchar_t* s){SetWindowTextW(text,s);}
    void showDesk(desk::Rect area,const wchar_t* captionText){
        scale=std::clamp(std::min(area.width()/1280.0,area.height()/800.0),.65,1.6);
        width=area.width();height=area.height();
        font(0,title,21,600,L"Segoe UI");font(1,text,22,500,L"Segoe UI");font(2,stop,14,500,L"Segoe UI");
        moveChild(title,px(38),px(25),width-px(200),px(48));
        moveChild(stop,width-px(134),px(22),px(104),px(32));
        moveChild(text,px(38),height-px(68),width-px(76),px(50));
        caption(captionText);
        SetWindowPos(window,HWND_TOPMOST,area.left,area.top,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
        UpdateWindow(window);
    }
    void prepareNotes(desk::Rect area){
        scale=std::clamp(std::min(area.width()/1400.0,area.height()/850.0),.6,1.55);
        width=std::min(area.width()-10,px(550));height=std::min(area.height()-10,px(278));
        font(0,title,19,650,L"Segoe UI");font(1,text,20,400,L"Consolas");
        moveChild(title,px(60),px(16),width-px(140),px(32));
        moveChild(text,px(26),px(84),width-px(52),height-px(100));
        SetWindowPos(window,nullptr,0,0,width,height,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    }
    int noteHeight() const{return height;}
    int lip() const{return px(20);}
    void grab(bool active){travelling=active;InvalidateRect(window,nullptr,FALSE);}
    int centerY(desk::Rect area) const{return (area.height()-height)/2;}
    // Constrain the visible portion to the participating display during the crossing.
    // This also keeps a partially offscreen note away from a neighboring real panel.
    void slide(desk::Rect area,int anchor,int y){
        int x=area.left+std::clamp(anchor-width/2,0,std::max(0,area.width()-width));
        const int top=std::clamp(-y,0,height), bottom=std::clamp(area.height()-y,0,height);
        if(top>=bottom){ShowWindow(window,SW_HIDE);return;}
        if(top!=0 || bottom!=height){
            HRGN region=CreateRectRgn(0,top,width,bottom);
            if(!SetWindowRgn(window,region,FALSE)) DeleteObject(region);
            clipped=true;
        }else if(clipped){SetWindowRgn(window,nullptr,TRUE);clipped=false;}
        SetWindowPos(window,HWND_TOPMOST,x,area.top+y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    }
    void writeNote(const std::wstring& value){SetWindowTextW(text,value.c_str());}
};
