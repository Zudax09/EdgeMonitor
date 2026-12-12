#pragma once
#include "layout.hpp"
#include <windows.h>
#include <windowsx.h>
#include <string>

// A temporary pair of physical surfaces. All edits stay local until Save.
class AlignmentEditor {
    using Rect=desk::Rect;
    using Edge=desk::Edge;
    enum {save=101,reset=102,cancel=103};
    static constexpr COLORREF ink=RGB(23,25,34),white=RGB(249,249,246),
        muted=RGB(185,192,212),mint=RGB(123,243,204),blue=RGB(178,173,255);
    struct Panel {
        AlignmentEditor* editor;
        int side;
        HWND window{};
        HBITMAP buffer{};
        HFONT small{},body{},heading{};
        int width{},height{},unit{},reach{};
        int px(int n) const {return MulDiv(n,unit,100);}
    };
    Panel panels[2]{{this,0},{this,1}};
    const std::vector<Rect>& screens;
    desk::Alignment marks;
    bool vertical,done=false,dragging=false;
    int selected=0,preview=-1;
    int values[2]{};
    int answer=cancel;
    std::wstring names[2];
    Rect bounds(int side) const {return screens[side?marks.b:marks.a];}
    int local(int side,int n) const {return n-desk::startOf(marks.edge,bounds(side));}
    int mark(int side,int number) const {return local(side,number?marks.second[side]:marks.first[side]);}
    static void fill(HDC dc,RECT r,COLORREF color){
        SetDCBrushColor(dc,color); FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    static void label(HDC dc,RECT r,HFONT font,COLORREF color,const wchar_t* text){
        auto old=SelectObject(dc,font);SetTextColor(dc,color);SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,text,-1,&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
        SelectObject(dc,old);
    }
    static HFONT font(int size,int weight){
        return CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    }
    void paint(Panel& p,HDC dc){
        int w=p.width,h=p.height,i=p.side;
        auto px=[&](int n){return p.px(n);};
        fill(dc,{0,0,w,h},ink);
        // Local coordinates along the seam and inward from the facing edge.
        auto band=[&](int low,int high,int in,int out)->RECT{
            const int extent=vertical?w:h;
            int l=i?in:extent-out,r=i?out:extent-in;
            return vertical?RECT{l,low,r,high}:RECT{low,l,high,r};
        };
        int length=vertical?h:w;
        int lo=local(i,marks.lo[i]),hi=local(i,marks.hi[i]);
        for(int n=lo,k=0;n<hi;n+=px(16),++k)
            fill(dc,band(n,n+1,0,k%5==0?px(19):px(8)),RGB(80,85,108));
        if(lo>0 || hi<length) fill(dc,band(lo,hi,0,px(2)),RGB(101,108,139));
        if(preview>=0 && values[i]>=lo && values[i]<hi)
            fill(dc,band(values[i],values[i]+px(2),0,p.reach),white);
        for(int k=0;k<2;++k){
            int n=mark(i,k);
            auto color=k?blue:mint;
            fill(dc,band(n-px(1),n+px(2),0,p.reach),color);
            int center=std::clamp(n,px(22),length-px(22));
            int pos=p.reach-px(17);
            auto tag=band(center-px(17),center+px(17),pos-px(17),pos+px(17));
            fill(dc,tag,color);
            label(dc,tag,p.body,ink,k?L"2":L"1");
            if(selected==2*i+k){
                InflateRect(&tag,px(4),px(4));
                SetDCBrushColor(dc,white);FrameRect(dc,&tag,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            }
        }
        int cx=w/2+(vertical?(i?1:-1)*p.reach/2:0);
        int cy=h/2+(!vertical?(i?1:-1)*p.reach/2:0);
        auto line=[&](int offset,HFONT f,COLORREF color,const wchar_t* text){
            label(dc,{cx-px(310),cy+px(offset-22),cx+px(310),cy+px(offset+22)},f,color,text);
        };
        line(-127,p.small,mint,names[i].c_str());
        line(-80,p.heading,white,L"Line up your screens");
        line(-32,p.body,muted,L"Drag the numbered lines on either screen.");
        line(-6,p.body,muted,L"Match 1 with 1 and 2 with 2 across the gap.");
        if(!marks.valid(screens))
            line(37,p.small,RGB(255,190,120),L"Spread the marks farther apart before saving.");
        else line(37,p.small,white,L"Move the pointer to preview the crossing in white.");
        line(137,p.small,muted,L"Tab selects a mark    ·    Arrow keys adjust    ·    Esc cancels");
    }
    void redraw(){
        for(auto& p:panels) if(p.window){
            auto button=GetDlgItem(p.window,save);
            if(bool(IsWindowEnabled(button))!=marks.valid(screens)){
                EnableWindow(button,marks.valid(screens));InvalidateRect(p.window,nullptr,FALSE);
            }else{
                RECT r{0,0,p.width,p.height};
                if(vertical){if(p.side) r.right=p.reach+12;else r.left=p.width-p.reach-12;}
                else {if(p.side) r.bottom=p.reach+12;else r.top=p.height-p.reach-12;}
                InvalidateRect(p.window,&r,FALSE);
            }
        }
    }
    void adjust(int value){
        int side=selected/2;
        auto& a=marks.first[side];auto& b=marks.second[side];
        if(selected%2) b=std::clamp(value,a+48,marks.hi[side]-1);
        else a=std::clamp(value,marks.lo[side],b-48);
        preview=-1;redraw();
    }
    void finish(int action){
        if(action==save && !marks.valid(screens)) return;
        answer=action;done=true;
    }
    void controls(Panel& p){
        auto px=[&](int n){return p.px(n);};
        int x=p.width/2+(vertical?(p.side?1:-1)*p.reach/2:0)-px(223);
        int y=p.height/2+(!vertical?(p.side?1:-1)*p.reach/2:0)+px(70);
        for(int id:{save,reset,cancel}){
            int width=px(id==save?148:id==reset?174:100);
            auto button=CreateWindowW(L"BUTTON",id==save?L"Save alignment":id==reset?L"Use Windows layout":L"Cancel",
                WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,x,y,width,px(40),p.window,
                reinterpret_cast<HMENU>(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
            if(!button) finish(cancel);
            x+=width+px(12);
        }
    }
    static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){
        auto panel=reinterpret_cast<Panel*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(m==WM_NCCREATE){
            panel=static_cast<Panel*>(reinterpret_cast<CREATESTRUCTW*>(b)->lpCreateParams);
            SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(panel));
        }
        if(!panel) return DefWindowProcW(w,m,a,b);
        auto& p=*panel;
        auto& s=*p.editor;
        switch(m){
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);
            auto buf=CreateCompatibleDC(dc);
            if(!p.buffer) p.buffer=CreateCompatibleBitmap(dc,p.width,p.height);
            auto old=SelectObject(buf,p.buffer);
            auto r=ps.rcPaint;
            IntersectClipRect(buf,r.left,r.top,r.right,r.bottom);s.paint(p,buf);
            BitBlt(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,buf,r.left,r.top,SRCCOPY);
            SelectObject(buf,old);DeleteDC(buf);EndPaint(w,&ps);return 0;
        }
        case WM_DRAWITEM:{
            auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(b);
            wchar_t text[64]{};GetWindowTextW(item.hwndItem,text,64);
            bool primary=item.CtlID==save && !(item.itemState&ODS_DISABLED);
            fill(item.hDC,item.rcItem,(item.itemState&ODS_SELECTED)?RGB(106,132,151):primary?mint:RGB(47,51,68));
            label(item.hDC,item.rcItem,p.small,primary?ink:white,text);
            return TRUE;
        }
        case WM_COMMAND:if(HIWORD(a)==BN_CLICKED) s.finish(LOWORD(a));return 0;
        case WM_MOUSEMOVE:case WM_LBUTTONDOWN:{
            int x=GET_X_LPARAM(b),y=GET_Y_LPARAM(b),i=p.side;
            int n=s.vertical?y:x;
            int depth=s.vertical?(i?x:p.width-x):(i?y:p.height-y);
            int value=desk::startOf(s.marks.edge,s.bounds(i))+n;
            if(m==WM_LBUTTONDOWN && depth<=p.reach+p.px(10) && s.marks.contains(i,value)){
                s.selected=2*i+(std::abs(n-s.mark(i,1))<std::abs(n-s.mark(i,0)));
                SetCapture(w);s.dragging=true;
            }
            if(s.dragging){s.adjust(value);return 0;}
            if(s.preview!=i || s.values[i]!=n){
                s.preview=s.marks.contains(i,value)?i:-1;s.values[i]=n;
                s.values[1-i]=s.local(1-i,s.marks.map(i,value));s.redraw();
            }
            if(depth<=p.reach+p.px(10) && s.marks.contains(i,value)) SetCursor(LoadCursorW(nullptr,s.vertical?IDC_SIZENS:IDC_SIZEWE));
            return 0;
        }
        case WM_LBUTTONUP:if(s.dragging) ReleaseCapture();return 0;
        case WM_CAPTURECHANGED:s.dragging=false;return 0;
        case WM_DISPLAYCHANGE:case WM_CLOSE:s.finish(cancel);return 0;
        }
        return DefWindowProcW(w,m,a,b);
    }
public:
    AlignmentEditor(const std::vector<Rect>& rects,desk::Alignment pair,std::wstring a,std::wstring b):
        screens(rects),marks(pair),vertical(desk::vertical(pair.edge)),names{std::move(a),std::move(b)}{}
    // nullopt cancels. A zero-length first interval requests Windows defaults.
    std::optional<desk::Alignment> run(HWND controller){
        WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=proc;
        wc.lpszClassName=L"EdgeMonitorAlignment";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        if(!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return {};
        for(auto& p:panels){
            auto r=bounds(p.side);
            p.width=r.width();p.height=r.height();
            p.reach=(vertical?p.width:p.height)/5;
            p.window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"EdgeMonitor · Align screens",
                WS_POPUP|WS_CLIPCHILDREN,r.left,r.top,p.width,p.height,nullptr,nullptr,wc.hInstance,&p);
            if(!p.window){finish(cancel);break;}
            p.unit=std::min({int(GetDpiForWindow(p.window)*100/96),
                (p.width-(vertical?p.reach:0))*100/495,(p.height-(vertical?0:p.reach))*100/340});
            if(p.unit<40){finish(cancel);break;}
            p.small=font(p.px(15),FW_SEMIBOLD);p.body=font(p.px(18),FW_NORMAL);p.heading=font(p.px(34),FW_SEMIBOLD);
            controls(p);
        }
        if(!done){
            for(auto& p:panels) ShowWindow(p.window,SW_SHOWNOACTIVATE);
            SetForegroundWindow(panels[0].window);
        }
        MSG msg{};
        while(!done && IsWindow(controller)){
            int status=GetMessageW(&msg,nullptr,0,0);
            if(status<=0){if(!status) PostQuitMessage(int(msg.wParam));break;}
            if(msg.message==WM_DISPLAYCHANGE || msg.message==WM_WTSSESSION_CHANGE ||
               msg.message==WM_POWERBROADCAST || msg.message==WM_HOTKEY) finish(cancel);
            if(msg.message==WM_KEYDOWN){
                auto key=msg.wParam;
                if(key==VK_ESCAPE){finish(cancel);continue;}
                if(key==VK_RETURN){finish(save);continue;}
                if(key==VK_TAB){selected=(selected+((GetKeyState(VK_SHIFT)&0x8000)?3:1))%4;redraw();continue;}
                if(key==VK_UP || key==VK_LEFT || key==VK_DOWN || key==VK_RIGHT){
                    auto n=(selected%2?marks.second:marks.first)[selected/2];
                    adjust(n+(key==VK_UP || key==VK_LEFT?-1:1));continue;
                }
            }
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        for(auto& p:panels){
            if(p.window) DestroyWindow(p.window);
            if(p.buffer) DeleteObject(p.buffer);
            for(auto f:{p.small,p.body,p.heading}) if(f) DeleteObject(f);
        }
        if(answer==cancel) return {};
        if(answer==reset) marks.second[0]=marks.first[0];
        return marks;
    }
};
