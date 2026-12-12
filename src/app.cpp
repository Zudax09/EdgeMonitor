#include "displays.hpp"
#include "pointer_guard.hpp"
#include "projector.hpp"
#include "probe.hpp"
#include "showcase.hpp"
#include "home_hint.hpp"
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <roapi.h>
#include <wtsapi32.h>
#include "alignment_editor.hpp"
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <memory>
#include <cwchar>
#include <cmath>
#include <stdexcept>
using desk::Point;
using desk::Rect;
using desk::Edge;
namespace fs=std::filesystem;
namespace {
constexpr UINT trayEvent=WM_APP+1;
constexpr UINT launchDemo=WM_APP+20;
constexpr UINT_PTR rescanTimer=2, healthTimer=3, tourTimer=4;
constexpr int goHome=1, pauseNav=2, scanNow=3, openSettings=4, installDriver=5, diagnostics=6, forgetPages=7, quitApp=8;
constexpr int light=10, medium=11, firm=12, videoTest=13, extendDisplays=14, demoCommand=15, selectPage=100;
constexpr int restartAdmin=16;
HINSTANCE instance;
HWND controller;
UINT taskbarCreated;
NOTIFYICONDATAW tray{};
std::wstring ini;
std::wstring problem;
std::wstring controlsHint=L"Ctrl+Alt+M opens controls.";
std::wstring lastNotice;
ULONGLONG noticeTime=0;
bool nativeTravel=false, paused=false, suspended=false, menuUp=false, ownsClip=false, ready=false;
bool elevated=false, restrictedFocus=false;
std::wstring followedSource;
RECT owned{};
RECT fullDesktop{};
int pointerHost=-1, threshold=48;
UINT generation=0;
ULONGLONG lastTransfer=0;
std::unique_ptr<Probe> probe;
UINT probeView=0, probeBase=0, generated=0;
ULONGLONG probeStart=0;
bool sampled=false,measuring=false;
std::wstring result;
desk::Pressure pressure;
struct Drag {
    HWND window;
    Rect bounds;
};
struct View {
    std::wstring source;
    Point cell{}, entry{};
    std::optional<Point> sampledCursor;
    bool followPointer=false;
    std::optional<Edge> gesture;
    std::optional<Drag> drag;
    desk::HomeRoute home;
    std::vector<HWND> hints;
    UINT id=0;
    HWND window=nullptr;
    ULONGLONG started=GetTickCount64();
    std::unique_ptr<Projector> render;
    ~View(){render.reset();if(window) DestroyWindow(window);}
};
struct Host {
    Display d;
    std::unique_ptr<View> shown, pending;
};
struct Page {std::wstring host, source; Point cell;};
std::vector<Host> hosts;
std::vector<Display> virtuals;
std::vector<Rect> geometry;
desk::Alignments alignments,alignmentChoices;
constexpr int firstAlignment=60;
std::vector<Page> pages;
std::vector<std::pair<int,Point>> choices;
constexpr UINT firstPositionCommand=10000;
std::vector<Page> positionChoices;
bool pauseShortcut=false, homeShortcut=false;
enum class TourStage { introduction, ascent, opening, arrival, writing, workspace, home, reopening,
                       revisit, videoIntro, measuring, leavePage, enterHome, results };
struct Tour {
    Showcase homeDesk,pageDesk,workspace;
    std::wstring host, source, measurement;
    Point cell{0,-1};
    int anchor=0;
    size_t typed=0;
    bool firstTrip=true;
    TourStage stage=TourStage::introduction;
    ULONGLONG started=0, deadline=0;
    explicit Tour(HINSTANCE app):homeDesk(app,Showcase::Kind::home),pageDesk(app,Showcase::Kind::page),workspace(app,Showcase::Kind::notes){}
    void wait(TourStage next,ULONGLONG duration){
        stage=next;
        started=GetTickCount64();
        deadline=started+duration;
    }
};
std::unique_ptr<Tour> tour;
HANDLE installer=nullptr;
ULONGLONG demoSetupDeadline=0, demoNextScan=0;

Point cursor(){
    POINT p{}; GetCursorPos(&p); return {p.x,p.y};
}
RECT native(Rect r){return {r.left,r.top,r.right,r.bottom};}
std::wstring wide(const char* s){return std::wstring(s,s+strlen(s));}
std::wstring hashKey(const std::wstring& k){
    unsigned long long hash=14695981039346656037ull;
    for(auto c:k){hash^=static_cast<unsigned>(towlower(c));hash*=1099511628211ull;}
    std::wostringstream w;w<<std::hex<<hash;return w.str();
}
std::wstring readSetting(const wchar_t* section,const std::wstring& key){
    wchar_t buf[512]{};GetPrivateProfileStringW(section,key.c_str(),L"",buf,512,ini.c_str());return buf;
}
void writeSetting(const wchar_t* section,const std::wstring& key,const std::wstring& value){
    if(!WritePrivateProfileStringW(section,key.c_str(),value.c_str(),ini.c_str()))
        problem=L"Windows could not save preferences. "+winError(GetLastError());
}
std::wstring alignmentKey(const desk::Alignment& pair){
    std::wostringstream key;
    for(int i:{pair.a,pair.b}){
        auto& d=hosts[i].d;
        key<<hashKey(d.key)<<L"/"<<d.rect.width()<<L"/"<<d.rect.height()<<L"/"<<d.rotation<<L"/";
    }
    auto a=geometry[pair.a],b=geometry[pair.b];
    key<<b.left-a.left<<L"/"<<b.top-a.top;
    for(int side:{0,1}){
        int start=desk::startOf(pair.edge,side?b:a);
        key<<L"/"<<pair.lo[side]-start<<L"/"<<pair.hi[side]-start;
    }
    return hashKey(key.str());
}
void readAlignments(){
    alignments.clear();
    for(auto pair:desk::availablePairs(geometry)){
        std::wistringstream data(readSetting(L"Alignment",alignmentKey(pair)));
        bool ok=true;
        for(int side:{0,1}){
            auto r=geometry[side?pair.b:pair.a];
            int a,b;
            if(!(data>>a>>b) || a<0 || b<=a || b>=desk::endOf(pair.edge,r)-desk::startOf(pair.edge,r)){
                ok=false;break;
            }
            pair.first[side]=a+desk::startOf(pair.edge,r);
            pair.second[side]=b+desk::startOf(pair.edge,r);
        }
        if(ok && pair.valid(geometry)) alignments.push_back(pair);
    }
}
bool aligned(int i){
    return std::any_of(alignments.begin(),alignments.end(),[i](auto& pair){return i==pair.a || i==pair.b;});
}
void notify(const std::wstring& text){
    if(text==lastNotice && GetTickCount64()-noticeTime<4000) return;
    lastNotice=text;noticeTime=GetTickCount64();
    tray.uFlags=NIF_INFO;
    wcsncpy_s(tray.szInfoTitle,L"EdgeMonitor",_TRUNCATE);wcsncpy_s(tray.szInfo,text.c_str(),_TRUNCATE);
    tray.dwInfoFlags=NIIF_INFO;Shell_NotifyIconW(NIM_MODIFY,&tray);
}
const wchar_t* trayTip(){
    return paused?L"EdgeMonitor · Switching paused · Click for controls":L"EdgeMonitor · Click to open pages and controls";
}
void trayIcon(){
    tray.cbSize=sizeof(tray);tray.hWnd=controller;tray.uID=1;tray.uCallbackMessage=trayEvent;
    tray.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));if(!tray.hIcon) tray.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
    wcscpy_s(tray.szTip,trayTip());
    Shell_NotifyIconW(NIM_ADD,&tray);
}
Display* source(const std::wstring& key){
    for(auto& v:virtuals) if(v.key==key) return &v;
    return nullptr;
}
const Display& effective(const Host& h){
    if(h.shown) if(auto* v=source(h.shown->source)) return *v;
    return h.d;
}
Point cellOf(const Host& h){return h.shown?h.shown->cell:Point{};}
Rect pageArea(const Host& h){return desk::fit(effective(h).rect,h.d.rect);}
Point onPanel(const Host& h,Point p){return desk::relocate(p,effective(h).rect,pageArea(h));}
Point onPage(const Host& h,Point p){return desk::relocate(p,pageArea(h),effective(h).rect);}
void guardOutputs(){
    std::vector<Rect> hidden;
    for(const auto& v:virtuals){
        if(!menuUp && pointerHost>=0 && pointerHost<int(hosts.size()) && hosts[pointerHost].shown &&
           hosts[pointerHost].shown->source==v.key) continue;
        hidden.push_back(v.rect);
    }
    pointerGuard::set(std::move(hidden));
}
void readPages(){
    pages.clear();
    for(auto& v:virtuals){
        auto data=readSetting(L"Pages",hashKey(v.key));std::wistringstream in(data);
        std::wstring host; Point cell;
        if(!(in>>host>>cell.x>>cell.y) || cell==Point{}) continue;
        for(auto& h:hosts) if(hashKey(h.d.key)==host) {pages.push_back({h.d.key,v.key,cell});break;}
    }
}
void remember(const Host& h,const View& v){
    for(auto& p:pages) if(p.source==v.source) return;
    pages.push_back({h.d.key,v.source,v.cell});
    if(tour) return; // The demo's temporary route lives only for this run.
    writeSetting(L"Pages",hashKey(v.source),hashKey(h.d.key)+L" "+std::to_wstring(v.cell.x)+L" "+std::to_wstring(v.cell.y));
}
Display* forCell(const Host& h,Point cell){
    for(auto& p:pages) if(p.host==h.d.key && p.cell==cell) return source(p.source);
    return nullptr;
}
bool enabled(){return (!paused || tour) && !suspended && !menuUp && hosts.size()>=1 && hosts.size()<=3 && !virtuals.empty();}
RECT desktopBounds(){
    int x=GetSystemMetrics(SM_XVIRTUALSCREEN),y=GetSystemMetrics(SM_YVIRTUALSCREEN);
    return {x,y,x+GetSystemMetrics(SM_CXVIRTUALSCREEN),y+GetSystemMetrics(SM_CYVIRTUALSCREEN)};
}
bool externalClip(RECT& cur){
    if(!GetClipCursor(&cur)) return true;
    return !EqualRect(&cur,&fullDesktop) && !(ownsClip && EqualRect(&cur,&owned));
}
bool externalClip(){RECT cur{};return externalClip(cur);}
struct Grip { HWND window; Point offset,size; };
std::optional<Grip> grip;
void trackGrip(USHORT buttons){
    if(!buttons) return;
    const bool swapped=GetSystemMetrics(SM_SWAPBUTTON)!=0;
    if(buttons&(swapped?RI_MOUSE_RIGHT_BUTTON_UP:RI_MOUSE_LEFT_BUTTON_UP)) grip.reset();
    if(!(buttons&(swapped?RI_MOUSE_RIGHT_BUTTON_DOWN:RI_MOUSE_LEFT_BUTTON_DOWN))) return;
    grip.reset();
    if(restrictedFocus || !enabled() || tour || probe) return;
    // A move notification can arrive before the dragged window catches up
    // with the pointer. Measure the original grab before that first move.
    DWORD pos=GetMessagePos();
    POINT p{GET_X_LPARAM(pos),GET_Y_LPARAM(pos)};
    HWND window=GetAncestor(WindowFromPoint(p),GA_ROOT);
    RECT r{};
    if(window && GetWindowRect(window,&r) && PtInRect(&r,p))
        grip=Grip{window,{p.x-r.left,p.y-r.top},{r.right-r.left,r.bottom-r.top}};
}
HWND movingWindow(){
    if(!(GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON)?VK_RBUTTON:VK_LBUTTON)&0x8000)) return nullptr;
    GUITHREADINFO info{sizeof(info)};
    if(!GetGUIThreadInfo(0,&info) || !(info.flags&GUI_INMOVESIZE)) return nullptr;
    return info.hwndMoveSize;
}
std::optional<Drag> pageDrag(int index,HWND window,Point grab,Rect page){
    RECT rect{};
    if(!window || !GetWindowRect(window,&rect)) return {};
    const bool original=grip && grip->window==window &&
        grip->size==Point{rect.right-rect.left,rect.bottom-rect.top};
    if(original) grab={rect.left+grip->offset.x,rect.top+grip->offset.y};
    // Exclude resize handles and keyboard moves.
    Rect interior{rect.left+5,rect.top+5,rect.right-5,rect.bottom-5};
    if(!interior.contains(grab)) return {};
    // Allow for a delayed window position when the press wasn't observed.
    const int pad=original?0:8;
    auto bounds=desk::dragBounds(page,{rect.left-pad,rect.top-pad,rect.right+pad,rect.bottom+pad},grab,geometry,index);
    if(bounds.width()==page.width() && bounds.height()==page.height()) return {};
    return Drag{window,bounds};
}
Rect navigationBounds(const Host& h){
    return h.shown && h.shown->drag?h.shown->drag->bounds:effective(h).rect;
}
void refreshHome(Host& h,bool entering=false){
    if(!h.shown) return;
    auto& view=*h.shown;
    auto r=navigationBounds(h);
    auto first=onPanel(h,{r.left,r.top}),last=onPanel(h,{r.right-1,r.bottom-1});
    Rect area{first.x,first.y,last.x+1,last.y+1};
    auto route=desk::homeRoute(geometry,h.d.rect,area,view.cell,alignments);
    bool changed=route.hints!=view.home.hints;
    view.home=std::move(route);
    if(!entering && !changed) return;
    for(HWND hint:view.hints) if(GetWindow(hint,GW_OWNER)==view.window) DestroyWindow(hint);
    view.hints.clear();
    if(!ready || tour || probe || restrictedFocus) return;
    for(auto span:view.home.hints)
        if(auto hint=homeHint::show(view.window,area,span)) view.hints.push_back(hint);
}
void releaseClip(){
    RECT current{};
    if(ownsClip && GetClipCursor(&current) && EqualRect(&current,&owned)) ClipCursor(nullptr);
    ownsClip=false;
}
bool applyFence(){
    if(restrictedFocus || !enabled() || pointerHost<0 || externalClip()) return false;
    auto region=desk::bounds(geometry);
    nativeTravel=!hosts[pointerHost].shown;
    // On an aligned panel, handle contact before Windows crosses at the
    // uncorrected coordinate. Pause and external confinement still win.
    if(nativeTravel && aligned(pointerHost)) region=hosts[pointerHost].d.rect;
    else if(nativeTravel) for(const auto& v:virtuals) region=desk::excludeOutput(region,hosts[pointerHost].d.rect,v.rect);
    RECT want=native(nativeTravel?region:navigationBounds(hosts[pointerHost]));
    if(!ClipCursor(&want)) return false;
    ownsClip=true;owned=want;
    return true;
}
void fence(){guardOutputs();applyFence();}
bool place(int index,Point p){
    if(externalClip()) return false;
    const bool entering=pointerHost!=index;
    if(pointerHost>=0 && pointerHost!=index && hosts[pointerHost].shown)
        hosts[pointerHost].shown->drag.reset();
    pointerHost=index;
    guardOutputs();
    auto dest=navigationBounds(hosts[index]).clamp(p);
    // Replace the old fence directly. Releasing it first lets live input
    // cross a Windows seam between the warp and the new fence.
    pressure.reset();
    if(enabled() && !applyFence()) return false;
    if(!SetCursorPos(dest.x,dest.y)) return false;
    lastTransfer=GetTickCount64();
    auto landed=cursor();
    if(hosts[index].shown) hosts[index].shown->sampledCursor=landed;
    if(entering && hosts[index].shown && IsWindowVisible(hosts[index].shown->window))
        refreshHome(hosts[index],true);
    return effective(hosts[index]).rect.contains(landed);
}
int locate(Point p){
    for(size_t i=0;i<hosts.size();i++) if(effective(hosts[i]).rect.contains(p)) return int(i);
    for(size_t i=0;i<hosts.size();i++) if(hosts[i].d.rect.contains(p)) return int(i);
    return -1;
}
void homes(){
    demoSetupDeadline=0;
    if(tour){KillTimer(controller,tourTimer);tour.reset();readPages();}
    probe.reset();
    Point old=cursor();int index=locate(old);
    auto back=index>=0?onPanel(hosts[index],old):Point{};
    releaseClip();
    for(auto& h:hosts){h.pending.reset();h.shown.reset();}
    pointerHost=-1;pressure.reset();
    guardOutputs();
    if(index>=0){if(back!=old) SetCursorPos(back.x,back.y);pointerHost=index;}
    else if(!hosts.empty() && pointerHost<0){
        auto nearest=MonitorFromPoint({old.x,old.y},MONITOR_DEFAULTTONEAREST);
        auto host=std::find_if(hosts.begin(),hosts.end(),[&](const Host& h){return h.d.monitor==nearest;});
        if(host==hosts.end()) host=std::find_if(hosts.begin(),hosts.end(),[](const Host& h){return h.d.primary;});
        if(host!=hosts.end()){auto p=host->d.rect.clamp(old);SetCursorPos(p.x,p.y);pointerHost=int(host-hosts.begin());}
    }
}
void scan(){
    fullDesktop=desktopBounds();
    auto ds=displays();
    std::vector<Display> ps,vs;
    for(auto& d:ds)(d.virt?vs:ps).push_back(d);
    auto same=[](const Display& a,const Display& b){
        return a.key==b.key && a.monitor==b.monitor && a.device==b.device && a.rotation==b.rotation &&
            a.rect.left==b.rect.left && a.rect.top==b.rect.top && a.rect.right==b.rect.right && a.rect.bottom==b.rect.bottom &&
            std::abs(a.hz-b.hz)<0.005;
    };
    bool changed=ps.size()!=hosts.size() || vs.size()!=virtuals.size();
    if(!changed){
        for(size_t i=0;i<ps.size();i++) if(!same(ps[i],hosts[i].d)) changed=true;
        for(size_t i=0;i<vs.size();i++) if(!same(vs[i],virtuals[i])) changed=true;
    }
    if(!changed) return;
    probe.reset();
    // Keep views on untouched panels alive when a different virtual output changes mode.
    const Point oldPointer=cursor();
    int oldIndex=locate(oldPointer);
    std::wstring oldKey;
    Point relative{};
    if(oldIndex>=0){
        auto& old=hosts[oldIndex];oldKey=old.d.key;
        auto r=effective(old).rect;relative={oldPointer.x-r.left,oldPointer.y-r.top};
    }
    releaseClip();
    std::vector<Host> rebuilt;
    for(auto& d:ps){
        Host next{d,{},{}};
        auto old=std::find_if(hosts.begin(),hosts.end(),[&](auto& h){return h.d.key==d.key;});
        if(old!=hosts.end() && same(old->d,d)){
            auto keep=[&](std::unique_ptr<View>& view){
                if(!view) return false;
                auto before=source(view->source);
                auto after=std::find_if(vs.begin(),vs.end(),[&](auto& v){return v.key==view->source;});
                return before && after!=vs.end() && same(*before,*after);
            };
            if(keep(old->shown)) next.shown=std::move(old->shown);
            if(keep(old->pending)) next.pending=std::move(old->pending);
        }
        rebuilt.push_back(std::move(next));
    }
    hosts=std::move(rebuilt);virtuals=std::move(vs);
    geometry.clear();for(auto& h:hosts) geometry.push_back(h.d.rect);
    readAlignments();
    for(auto& h:hosts) refreshHome(h);
    readPages();
    pointerHost=-1;
    if(enabled()){
        for(size_t i=0;i<hosts.size();i++) if(hosts[i].d.key==oldKey){
            auto r=effective(hosts[i]).rect;place(i,{r.left+relative.x,r.top+relative.y});break;
        }
    }
    if(pointerHost<0) pointerHost=locate(cursor());
    if(pointerHost<0 && enabled()){
        auto primary=std::find_if(hosts.begin(),hosts.end(),[](auto& h){return h.d.primary;});
        int target=primary==hosts.end()?0:int(primary-hosts.begin());auto r=hosts[target].d.rect;
        place(target,{r.left+r.width()/2,r.top+r.height()/2});
    }
    fence();
}
void back(int index,Point local){
    auto& h=hosts[index];bool active=pointerHost==index;
    if(h.shown && h.shown->id==probeView) probe.reset();
    h.pending.reset();
    auto retired=std::move(h.shown);
    if(!active || !place(index,{h.d.rect.left+local.x,h.d.rect.top+local.y})) fence();
}
void activate(int index,Point cell,Point local,bool followPointer=false){
    if(index<0 || index>=int(hosts.size())) return;
    if(cell==Point{}){back(index,local);return;}
    if(!enabled()) return;
    if(hosts[index].pending || cell==cellOf(hosts[index])) return;
    const bool tourRoute=tour && tour->host==hosts[index].d.key && tour->cell==cell;
    auto* target=tourRoute && !tour->source.empty()?source(tour->source):forCell(hosts[index],cell);
    if(!target){
        for(auto& v:virtuals){
            bool busy=false;
            for(const auto& page:pages) if(page.source==v.key) busy=true;
            for(const auto& host:hosts) if(host.pending && host.pending->source==v.key) busy=true;
            if(!busy && (!target || (v.rect.width()==hosts[index].d.rect.width() && v.rect.height()==hosts[index].d.rect.height()
                && refreshMatches(v.hz,hosts[index].d.hz)))) target=&v;
        }
    }
    // The tour starts with all panels home. It may borrow a saved display for this
    // demonstration without rewriting its assignment or changing its Windows mode.
    if(!target && tourRoute && !virtuals.empty()) target=&virtuals.front();
    if(!target){notify(L"All virtual displays are assigned. Push back to a saved page or use the tray menu to manage assignments.");return;}
    try{
        auto* host=&hosts[index];
        if(tour && tour->source.empty() && host->d.key==tour->host)
            tour->pageDesk.showDesk(target->rect,L"The same window enters from below.");
        auto v=std::make_unique<View>(); v->source=target->key;v->cell=cell;v->entry=local;v->id=++generation;
        v->followPointer=followPointer;
        auto r=host->d.rect;
        v->window=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,L"EdgeMonitorOutput",L"EdgeMonitor view",WS_POPUP|WS_CLIPCHILDREN,
            r.left,r.top,r.width(),r.height(),nullptr,nullptr,instance,nullptr);
        if(!v->window) throw std::runtime_error("Could not create the panel window");
        v->render=std::make_unique<Projector>(v->window,controller,target->monitor,r.width(),r.height(),v->id);
        host->pending=std::move(v);
    }catch(const std::exception& e){problem=wide(e.what());notify(problem);pressure.reset();}
}
Point panelEdge(const Host& h,Point p,Edge edge){
    Point physical=onPanel(h,p);
    switch(edge){
        case Edge::left:physical.x=h.d.rect.left;break;
        case Edge::right:physical.x=h.d.rect.right-1;break;
        case Edge::top:physical.y=h.d.rect.top;break;
        case Edge::bottom:physical.y=h.d.rect.bottom-1;break;
    }
    return physical;
}
bool stillAtEdge(const Host& h,Point p,Edge edge){
    const auto r=navigationBounds(h);
    if(!r.contains(p) || desk::crossing(geometry,alignments,panelEdge(h,p,edge),edge).index>=0) return false;
    // Allow slight hand jitter while capture starts, but honor a reversal
    // or a move onto an adjacent physical monitor before the first frame.
    constexpr int slop=4;
    switch(edge){
        case Edge::left: return p.x-r.left<=slop;
        case Edge::right: return r.right-1-p.x<=slop;
        case Edge::top: return p.y-r.top<=slop;
        case Edge::bottom: return r.bottom-1-p.y<=slop;
    }
    return false;
}
void frame(UINT id){
    for(size_t i=0;i<hosts.size();i++){
        auto& h=hosts[i];
        bool pending=h.pending && h.pending->id==id;
        auto* v=pending?h.pending.get():h.shown.get();
        if(!v || v->id!=id) continue;
        try{
            if(!v->render->present() || !pending) return;
            auto* src=source(v->source);
            if(!src) throw std::runtime_error("Display disconnected");
            const auto before=cursor();
            if((v->followPointer && !src->rect.contains(before)) ||
               (v->gesture && (restrictedFocus || pointerHost!=int(i) || externalClip() ||
                  !stillAtEdge(h,before,*v->gesture)))){
                h.pending.reset();
                return;
            }
            auto r=h.d.rect;
            bool active=pointerHost==static_cast<int>(i);
            if(v->gesture){
                auto land=desk::landing(onPanel(h,before),r,*v->gesture);
                v->entry={land.x-r.left,land.y-r.top};
            }
            auto previous=std::move(h.shown);
            h.shown=std::move(h.pending);
            if(v->followPointer){
                pointerHost=int(i);
                nativeTravel=false;
                v->sampledCursor=cursor();
                fence();
            }else if(active){
                auto dest=onPage(h,{r.left+v->entry.x,r.top+v->entry.y});
                if(v->gesture){
                    v->drag=pageDrag(int(i),movingWindow(),before,src->rect);
                    auto bounds=navigationBounds(h);
                    dest=bounds.clamp(dest);
                    // Land beyond the one-pixel return zone, even when the
                    // source and panel have different dimensions.
                    auto step=desk::step(*v->gesture);
                    dest=bounds.clamp({dest.x+4*step.x,dest.y+4*step.y});
                }
                if(!place(int(i),dest)){
                    h.shown=std::move(previous);
                    place(int(i),before);
                    return;
                }
            }else fence();
            if(!SetWindowPos(v->window,HWND_TOPMOST,r.left,r.top,r.width(),r.height(),SWP_NOACTIVATE|SWP_SHOWWINDOW)){
                h.shown=std::move(previous);
                if(active) place(int(i),before);
                else fence();
                problem=L"Windows could not show the virtual page.";
                notify(problem);
                return;
            }
            refreshHome(h,true);
            remember(h,*v);problem.clear();return;
        }catch(const std::exception& e){
            problem=wide(e.what());
            if(pending) h.pending.reset();
            else {auto p=onPanel(h,cursor());back(i,{p.x-h.d.rect.left,p.y-h.d.rect.top});}
            notify(problem);return;
        }
    }
}
void closed(UINT id){
    for(size_t i=0;i<hosts.size();i++){
        auto& h=hosts[i];
        if(h.pending && h.pending->id==id) h.pending.reset();
        else if(h.shown && h.shown->id==id){
            auto p=onPanel(h,cursor());back(i,{p.x-h.d.rect.left,p.y-h.d.rect.top});
        }else continue;
        problem=L"Windows closed the capture session. Push the edge again to reconnect.";notify(problem);return;
    }
}
void returnThroughEdge(int index,Point p,Edge edge){
    const auto& h=hosts[index];
    auto physical=onPanel(h,p);
    auto dest=desk::landing(physical,h.d.rect,edge);
    // A second push through the outside edge wraps to the shared side of
    // Home. Leave space for the held window before restoring free travel.
    if(auto drag=pageDrag(index,movingWindow(),p,h.d.rect)) dest=drag->bounds.clamp(dest);
    back(index,{dest.x-h.d.rect.left,dest.y-h.d.rect.top});
}
bool crossPanel(int index,Point p,Edge edge){
    auto& h=hosts[index];
    Point physical=panelEdge(h,p,edge);
    auto [next,crossed]=desk::crossing(geometry,alignments,physical,edge);
    if(next<0) return false;
    if(nativeTravel && PtInRect(&owned,{crossed.x,crossed.y})) pressure.reset();
    else place(next,onPage(hosts[next],crossed));
    return true;
}
bool processElevated(HANDLE process){
    HANDLE token=nullptr;
    if(!OpenProcessToken(process,TOKEN_QUERY,&token)) return false;
    TOKEN_ELEVATION elevation{};
    DWORD bytes=0;
    bool ok=GetTokenInformation(token,TokenElevation,&elevation,sizeof(elevation),&bytes);
    CloseHandle(token);
    return ok && elevation.TokenIsElevated;
}
bool foregroundElevated(){
    if(elevated) return false;
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    static DWORD previous=0;
    static bool higher=false;
    if(pid!=previous){
        previous=pid;
        HANDLE process=pid?OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid):nullptr;
        higher=process && processElevated(process);
        if(process) CloseHandle(process);
    }
    return higher;
}
void updateFocus(bool restricted){
    if(restricted==restrictedFocus) return;
    restrictedFocus=restricted;
    followedSource.clear();
    pressure.reset();
    releaseClip();
    if(!enabled() || tour || probe || externalClip()) return;
    auto p=cursor();
    pointerHost=locate(p);
    if(!restricted && pointerHost<0){
        for(const auto& h:hosts){
            if(!h.pending || !h.pending->followPointer) continue;
            auto* target=source(h.pending->source);
            if(target && target->rect.contains(p)) return;
        }
        auto primary=std::find_if(hosts.begin(),hosts.end(),[](const Host& h){return h.d.primary;});
        int index=primary==hosts.end()?0:int(primary-hosts.begin());
        place(index,onPage(hosts[index],hosts[index].d.rect.clamp(p)));
    }else if(!restricted){
        auto& h=hosts[pointerHost];
        if(h.shown && h.d.rect.contains(p)) place(pointerHost,onPage(h,p));
        else fence();
    }
}
// An elevated foreground window can suppress background raw input and deny
// SetCursorPos. Follow actual Windows crossings without moving the pointer.
void followDesktop(Point p){
    for(size_t i=0;i<hosts.size();++i){
        auto& h=hosts[i];
        if(h.pending && h.pending->followPointer){
            auto* v=source(h.pending->source);
            if(!v || !v->rect.contains(p)) h.pending.reset();
        }
        if(h.d.rect.contains(p)){
            if(h.shown || pointerHost!=int(i) || !nativeTravel){
                h.shown.reset();
                pointerHost=int(i);
                nativeTravel=true;
                guardOutputs();
            }
        }
    }
    for(const auto& page:pages){
        auto* v=source(page.source);
        if(!v || !v->rect.contains(p)) continue;
        if(followedSource==page.source) return;
        followedSource=page.source;
        for(size_t i=0;i<hosts.size();++i){
            auto& h=hosts[i];
            if(h.d.key!=page.host) continue;
            if(h.shown && h.shown->source==page.source){
                h.shown->sampledCursor=p;
                if(pointerHost!=int(i) || nativeTravel){
                    pointerHost=int(i);
                    nativeTravel=false;
                    guardOutputs();
                }
            }else if(!h.pending){
                activate(int(i),page.cell,{},true);
            }
            return;
        }
    }
    followedSource.clear();
}
bool watchPageCursor(){
    return !tour && !probe && enabled() &&
        (restrictedFocus || std::any_of(hosts.begin(),hosts.end(),[](const Host& h){return bool(h.shown);}));
}
void samplePageCursor(){
    if(restrictedFocus){followDesktop(cursor());return;}
    RECT current{};
    if(externalClip(current)) return;
    auto p=cursor();
    if(nativeTravel){
        int i=locate(p);
        if(i>=0 && hosts[i].shown && hosts[i].d.rect.contains(p))
            place(i,onPage(hosts[i],p));
        return;
    }
    for(size_t i=0;i<hosts.size();++i){
        auto& h=hosts[i];
        if(!h.shown) continue;
        if(pointerHost==int(i)){
            auto& drag=h.shown->drag;
            HWND moving=movingWindow();
            if(drag && drag->window!=moving){
                drag.reset();
                applyFence();
                refreshHome(h);
                h.shown->sampledCursor=p;
                return;
            }
            // A window can be dropped on the page and picked up again later.
            if(moving && !drag){
                auto next=pageDrag(int(i),moving,p,effective(h).rect);
                if(next && effective(h).rect.contains(p)){
                    drag=next;
                    if(applyFence()){p=cursor();refreshHome(h);}
                    else drag.reset();
                }
            }else if(ownsClip && EqualRect(&current,&fullDesktop) && navigationBounds(h).contains(p)){
                // Windows can clear confinement after the button-up packet.
                applyFence();
            }
        }
        auto r=navigationBounds(h);
        if(!r.contains(p)){h.shown->sampledCursor.reset();continue;}
        auto previous=h.shown->sampledCursor;
        h.shown->sampledCursor=p;
        if(!previous) return;
        Point delta{p.x-previous->x,p.y-previous->y};
        auto home=desk::homeCrossing(r,cellOf(h),p,delta);
        auto edge=home?home:desk::outward(r,p,delta);
        if(edge && !r.contains(desk::adjacent(p,*edge))){
            pointerHost=int(i);
            if(!crossPanel(int(i),p,*edge) && home) returnThroughEdge(int(i),p,*edge);
        }
        return;
    }
}
void motion(Point delta,ULONGLONG eventTime=GetTickCount64()){
    // Packets queued on the previous desktop must never drive the new one.
    if(eventTime<lastTransfer) return;
    if(restrictedFocus) return;
    RECT clipNow{};
    if(tour || probe || !enabled() || (!delta.x && !delta.y) || externalClip(clipNow)){pressure.reset();return;}
    Point p=cursor();
    if(pointerHost>=0){
        auto& origin=hosts[pointerHost];
        if(origin.pending && origin.pending->gesture && !stillAtEdge(origin,p,*origin.pending->gesture))
            origin.pending.reset();
    }
    if(!nativeTravel && pointerHost>=0){
        const auto& h=hosts[pointerHost];
        if(auto edge=desk::homeCrossing(navigationBounds(h),cellOf(h),p,delta)){
            if(!crossPanel(pointerHost,p,*edge)) returnThroughEdge(pointerHost,p,*edge);
            return;
        }
    }
    int index=-1;
    if(nativeTravel){
        for(size_t i=0;i<hosts.size();++i) if(hosts[i].d.rect.contains(p)){index=int(i);break;}
    }else index=locate(p);
    if(index<0){
        if(pointerHost<0) return;
        index=pointerHost;
        // An extended virtual display can occupy a gap inside the physical
        // bounding box. Keep counting outward motion at the last visible edge.
        p=effective(hosts[index]).rect.clamp(p);
        SetCursorPos(p.x,p.y);
    }
    auto& h=hosts[index];
    const auto r=navigationBounds(h);
    if(!effective(h).rect.contains(p)){place(index,onPage(h,p));return;}
    if(index!=pointerHost || !ownsClip || !EqualRect(&clipNow,&owned)){pointerHost=index;fence();pressure.reset();}
    if(h.pending) return;
    auto e=desk::outward(r,p,delta);
    if(!e){pressure.reset();return;}
    if(crossPanel(index,p,*e)) return;
    auto nextCell=desk::adjacent(cellOf(h),*e);
    int distance=(*e==Edge::left || *e==Edge::right)?std::abs(delta.x):std::abs(delta.y);
    if(!pressure.push(*e,distance,GetTickCount64(),threshold)) return;
    // A real neighbor has already won in crossPanel. Only the marked
    // section consumes this push, leaving the rest for further pages.
    if(h.shown && h.shown->home.alternate && h.shown->home.alternate->hits(*e,onPanel(h,p))){
        returnThroughEdge(index,p,*e);
        return;
    }
    activate(index,nextCell,{});
    if(h.pending) h.pending->gesture=e;
}
bool setup(){
    if(installer) return true;
    auto exe=(fs::path(moduleDirectory())/L"EdgeMonitor.exe").wstring();
    const auto dir=moduleDirectory();
    SHELLEXECUTEINFOW request{sizeof(request)};
    request.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC;
    request.hwnd=controller;request.lpVerb=L"runas";request.lpFile=exe.c_str();
    request.lpParameters=L"--install-driver";request.lpDirectory=dir.c_str();request.nShow=SW_SHOWNORMAL;
    if(!ShellExecuteExW(&request) || !request.hProcess){
        notify(L"Driver setup did not start. Use the tray controls to retry.");return false;
    }
    installer=request.hProcess;
    return true;
}
void restartAsAdmin(){
    auto exe=(fs::path(moduleDirectory())/L"EdgeMonitor.exe").wstring();
    SHELLEXECUTEINFOW request{sizeof(request)};
    request.hwnd=controller;
    request.lpVerb=L"runas";
    request.lpFile=exe.c_str();
    request.lpParameters=L"--restart-elevated";
    request.nShow=SW_SHOWNORMAL;
    if(ShellExecuteExW(&request)) DestroyWindow(controller);
    else notify(L"EdgeMonitor is still running with regular permissions.");
}
std::wstring location(Point p){
    if(p==Point{}) return L"Home";
    std::wstring s;
    if(p.x) s+=std::to_wstring(std::abs(p.x))+(p.x<0?L" left":L" right");
    if(p.x && p.y) s+=L", ";
    if(p.y) s+=std::to_wstring(std::abs(p.y))+(p.y<0?L" above":L" below");
    return s;
}
std::wstring displayLabel(const Display& d){
    auto name=d.device.substr(d.device.find_last_of(L'\\')+1);
    if(name.starts_with(L"DISPLAY")) return L"Display "+name.substr(7);
    return name;
}
std::wstring panelLabel(const Display& d){
    std::wstring label=displayLabel(d)+L" · ";
    if(hosts.size()==2 || hosts.size()==3){
        size_t left=0, right=0;
        for(const auto& h:hosts){
            const auto r=h.d.rect;
            if(r.bottom<=d.rect.top || r.top>=d.rect.bottom) continue;
            if(r.right<=d.rect.left) ++left;
            if(r.left>=d.rect.right) ++right;
        }
        if(left+right+1==hosts.size())
            label+=left==0?L"Left · ":right==0?L"Right · ":L"Center · ";
    }
    return label+d.name;
}
bool exposedSide(Rect r,Edge edge){
    bool vertical=edge==Edge::left || edge==Edge::right;
    Point p{edge==Edge::right?r.right-1:r.left,edge==Edge::bottom?r.bottom-1:r.top};
    for(int i=0;i<(vertical?r.height():r.width());++i){
        if(desk::crossing(geometry,alignments,p,edge).index<0) return true;
        if(vertical) ++p.y;else ++p.x;
    }
    return false;
}
HMENU positionMenu(){
    HMENU positions=CreatePopupMenu();
    positionChoices.clear();
    for(const auto& v:virtuals){
        HMENU panelMenu=CreatePopupMenu();
        std::wstring current=L"Unassigned";
        for(const auto& h:hosts){
            HMENU sides=CreatePopupMenu();
            for(auto [edge,label]:{std::pair{Edge::top,L"Above"},std::pair{Edge::bottom,L"Below"},
                                  std::pair{Edge::left,L"Left"},std::pair{Edge::right,L"Right"}}){
                Point cell=desk::step(edge);
                auto occupant=forCell(h,cell);
                UINT flags=MF_STRING;
                std::wstring caption=label;
                if(occupant && occupant->key==v.key) flags|=MF_CHECKED;
                else if(occupant){flags|=MF_GRAYED;caption+=L" · Used by "+displayLabel(*occupant);}
                if(!(flags&MF_GRAYED) && !exposedSide(h.d.rect,edge)) caption+=L" · Shared edge, open from menu";
                AppendMenuW(sides,flags,firstPositionCommand+positionChoices.size(),caption.c_str());
                positionChoices.push_back({h.d.key,v.key,cell});
            }
            for(const auto& p:pages) if(p.source==v.key && p.host==h.d.key)
                current=panelLabel(h.d)+L", "+location(p.cell);
            AppendMenuW(panelMenu,MF_POPUP,reinterpret_cast<UINT_PTR>(sides),panelLabel(h.d).c_str());
        }
        AppendMenuW(panelMenu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(panelMenu,MF_STRING|(current==L"Unassigned"?MF_GRAYED:0),
                    firstPositionCommand+positionChoices.size(),L"Unassign this page");
        positionChoices.push_back({L"",v.key,{}});
        auto label=displayLabel(v)+L" · "+current;
        AppendMenuW(positions,MF_POPUP,reinterpret_cast<UINT_PTR>(panelMenu),label.c_str());
    }
    return positions;
}
bool setPosition(const Page& choice){
    if(!source(choice.source)) return false;
    if(!choice.host.empty()){
        auto host=std::find_if(hosts.begin(),hosts.end(),[&](auto& h){return h.d.key==choice.host;});
        if(host==hosts.end()) return false;
        auto occupant=forCell(*host,choice.cell);
        if(occupant && occupant->key!=choice.source) return false;
    }
    auto key=hashKey(choice.source);
    auto value=hashKey(choice.host)+L" "+std::to_wstring(choice.cell.x)+L" "+std::to_wstring(choice.cell.y);
    if(!WritePrivateProfileStringW(L"Pages",key.c_str(),choice.host.empty()?nullptr:value.c_str(),ini.c_str())){
        problem=L"Windows could not save the page position. "+winError(GetLastError());
        notify(problem);return false;
    }
    for(size_t i=0;i<hosts.size();++i){
        auto& h=hosts[i];
        if(h.pending && h.pending->source==choice.source) h.pending.reset();
        if(h.shown && h.shown->source==choice.source){
            auto p=onPanel(h,cursor());back(int(i),{p.x-h.d.rect.left,p.y-h.d.rect.top});
        }
    }
    readPages();return true;
}
std::wstring details(){
    std::wostringstream s;s<<std::fixed<<std::setprecision(2);
    s<<L"Physical displays  "<<hosts.size()<<L" / 3\nVirtual displays  "<<virtuals.size()<<L"\n\n";
    s<<(elevated?L"Running as administrator\n\n":L"Running with regular permissions\n\n");
    for(auto& h:hosts){
        s<<h.d.device<<L"   "<<h.d.name<<L"\n"<<h.d.rect.width()<<L" × "<<h.d.rect.height()<<L" at "<<h.d.hz
         <<L" Hz   ("<<h.d.rect.left<<L", "<<h.d.rect.top<<L")   "<<location(cellOf(h))<<L"\n";
        if(h.shown) s<<h.shown->render->stats()<<L"\n";
    }
    for(auto& v:virtuals) s<<L"\n"<<v.device<<L"   virtual   "<<v.rect.width()<<L" × "<<v.rect.height()<<L" at "<<v.hz<<L" Hz";
    s<<L"\n\n"<<controlsHint;
    if(demoSetupDeadline) s<<L"\nProduct demo is waiting for extended virtual displays.";
    if(!result.empty()) s<<L"\n\n"<<result;
    if(!problem.empty()) s<<L"\n\nLast issue  "<<problem;
    if(hosts.size()>3) s<<L"\nNavigation supports up to three physical displays.";
    return s.str();
}
void setPaused(bool value){
    paused=value;if(value) homes();else {scan();pointerHost=locate(cursor());fence();}
    writeSetting(L"Settings",L"Paused",paused?L"1":L"0");
    tray.uFlags=NIF_TIP;wcscpy_s(tray.szTip,trayTip());Shell_NotifyIconW(NIM_MODIFY,&tray);
}
int dialog(const std::wstring& text,const wchar_t* title,UINT flags){
    Point before=cursor();
    int idx=locate(before);
    const bool previous=menuUp;menuUp=true;guardOutputs();releaseClip();
    if(idx>=0){
        auto point=onPanel(hosts[idx],before);
        SetCursorPos(point.x,point.y);
    }
    int answer=MessageBoxW(idx>=0 && hosts[idx].shown?hosts[idx].shown->window:nullptr,text.c_str(),title,flags|MB_TOPMOST);
    menuUp=previous;guardOutputs();
    if(idx>=0 && idx<int(hosts.size()) && enabled()) place(idx,before);
    return answer;
}
void startProbe(const Host& host){
    probeView=host.shown->id;
    probe=std::make_unique<Probe>(instance,effective(host).rect);
    sampled=false;measuring=false;probeStart=GetTickCount64();generated=0;
}
#include "tour.inc"
void requestDisplaySetup(bool forDemo){
    if(suspended || demoSetupDeadline) return;
    try{
        if(!installer){
            bool installed=virtualDriverInstalled();
            const wchar_t* prompt=installed?
                L"The virtual display driver is installed. Ask Windows to extend its detached displays?":
                L"Install the bundled virtual display driver and configure three screens? Windows will ask for administrator permission.";
            std::wstring message=prompt;
            if(forDemo) message+=L"\n\nThe product demo will start after a virtual display is ready.";
            if(dialog(message,L"Set up EdgeMonitor",MB_YESNO|MB_ICONQUESTION)!=IDYES) return;
            if(installed){extendVirtualDisplays();scan();}
            else if(!setup()) return;
        }
        if(forDemo){
            if(!installer && !virtuals.empty()){startTour();return;}
            demoSetupDeadline=GetTickCount64()+(installer?120000:30000);
            demoNextScan=0;
            notify(L"Waiting for a virtual display. Ctrl+Alt+Home cancels the pending demo.");
        }
        else if(!installer && virtuals.empty())
            notify(L"Extend a virtual display in Windows, then choose Display setup and repair → Refresh the display list.");
    }catch(const std::wstring& error){notify(error);}
    catch(const std::exception& e){notify(wide(e.what()));}
}
void pollDisplaySetup(){
    const auto now=GetTickCount64();
    if(demoSetupDeadline && now>=demoSetupDeadline){
        demoSetupDeadline=0;
        notify(L"Demo setup timed out. Check Windows Display Settings, then choose Watch the window-drag demo to retry.");
    }
    if(installer){
        if(WaitForSingleObject(installer,0)==WAIT_TIMEOUT) return;
        DWORD exitCode=1;
        const bool ok=GetExitCodeProcess(installer,&exitCode) && exitCode==0;
        CloseHandle(installer);installer=nullptr;
        if(demoSetupDeadline && !ok){
            demoSetupDeadline=0;
            notify(L"Driver setup ended before the demo could start. Choose Watch the window-drag demo to retry.");
        }
        if(demoSetupDeadline) demoSetupDeadline=now+30000;
    }
    if(!demoSetupDeadline) return;
    if(virtuals.empty() && now>=demoNextScan){scan();demoNextScan=now+1500;}
    if(!virtuals.empty()){
        demoSetupDeadline=0;
        startTour();
    }
}
HMENU alignmentMenu(){
    auto menu=CreatePopupMenu();
    alignmentChoices=desk::availablePairs(geometry);
    for(size_t n=0;n<alignmentChoices.size();++n){
        auto& pair=alignmentChoices[n];
        UINT flags=MF_STRING;
        for(auto& saved:alignments) if(saved.a==pair.a && saved.b==pair.b){
            pair=saved;flags|=MF_CHECKED;
        }
        auto label=displayLabel(hosts[pair.a].d)+(desk::vertical(pair.edge)?L"  ↔  ":L"  ↕  ")+
            displayLabel(hosts[pair.b].d)+L"…";
        AppendMenuW(menu,flags,firstAlignment+n,label.c_str());
    }
    if(alignmentChoices.empty()) AppendMenuW(menu,MF_GRAYED,0,L"No eligible shared edge");
    return menu;
}
void editAlignment(desk::Alignment pair){
    homes();
    menuUp=true;guardOutputs();releaseClip();
    auto key=alignmentKey(pair);
    bool vertical=desk::vertical(pair.edge);
    AlignmentEditor editor(geometry,pair,
        displayLabel(hosts[pair.a].d)+(vertical?L"   /   Right edge":L"   /   Bottom edge"),
        displayLabel(hosts[pair.b].d)+(vertical?L"   /   Left edge":L"   /   Top edge"));
    auto result=editor.run(controller);
    menuUp=false;
    if(!IsWindow(controller)) return;
    if(result){
        auto& saved=*result;
        std::wostringstream values;
        for(int i:{0,1}){
            int origin=desk::startOf(saved.edge,geometry[i?saved.b:saved.a]);
            values<<saved.first[i]-origin<<L" "<<saved.second[i]-origin<<L" ";
        }
        bool reset=!saved.valid(geometry);
        if(WritePrivateProfileStringW(L"Alignment",key.c_str(),reset?nullptr:values.str().c_str(),ini.c_str())){
            readAlignments();
            notify(reset?L"Windows pointer alignment restored.":L"Pointer alignment saved for this layout.");
        }else notify(L"Could not save alignment. "+winError(GetLastError()));
    }
    scan();
    pointerHost=locate(cursor());
    if(pointerHost<0 && enabled()) homes();
    pressure.reset();fence();
}
void menu(){
    if(menuUp) return;
    Point opened=cursor();int origin=locate(opened);
    if(origin>=0 && hosts[origin].shown) opened=onPanel(hosts[origin],opened);
    menuUp=true;guardOutputs();releaseClip();
    if(origin>=0 && hosts[origin].shown) SetCursorPos(opened.x,opened.y);
    // Menus belong to the physical tray; projection windows themselves never take focus.
    HMENU m=CreatePopupMenu();
    auto add=[&](UINT id,const wchar_t* label,UINT flags=0){
        if(tour && id!=demoCommand && id!=goHome && id!=quitApp && id!=diagnostics) flags|=MF_GRAYED;
        AppendMenuW(m,MF_STRING|flags,id,label);
    };
    add(goHome,homeShortcut?L"Bring all monitors home\tCtrl+Alt+Home":L"Bring all monitors home");
    std::wstring pauseLabel=paused?L"Resume edge switching":L"Pause switching and go home";
    if(pauseShortcut) pauseLabel+=L"\tCtrl+Alt+End";
    add(pauseNav,pauseLabel.c_str());
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    choices.clear();
    for(size_t i=0;i<hosts.size();i++){
        HMENU sub=CreatePopupMenu();
        auto item=[&](Point cell,const std::wstring& label){
            AppendMenuW(sub,MF_STRING|(cellOf(hosts[i])==cell?MF_CHECKED:0),selectPage+choices.size(),label.c_str());
            choices.push_back({int(i),cell});
        };item({},L"Home · Physical desktop");
        for(const auto& p:pages) if(p.host==hosts[i].d.key)
            if(const auto* v=source(p.source)) item(p.cell,location(p.cell)+L" · "+displayLabel(*v));
        std::wstring name=L"Open on "+panelLabel(hosts[i].d);
        AppendMenuW(m,MF_POPUP|(tour || paused || hosts.size()>3?MF_GRAYED:0),reinterpret_cast<UINT_PTR>(sub),name.c_str());
    }
    AppendMenuW(m,MF_POPUP|(tour || virtuals.empty() || hosts.empty()?MF_GRAYED:0),
                reinterpret_cast<UINT_PTR>(positionMenu()),L"Assign a virtual page to an edge");
    HMENU resistance=CreatePopupMenu();
    for(auto [id,value,label]:{std::tuple{light,24,L"Light · Short push"},std::tuple{medium,48,L"Medium · Standard push"},std::tuple{firm,96,L"Firm · Longer push"}})
        AppendMenuW(resistance,MF_STRING|(threshold==value?MF_CHECKED:0),id,label);
    AppendMenuW(m,MF_POPUP|(tour?MF_GRAYED:0),reinterpret_cast<UINT_PTR>(resistance),L"Adjust how far to push");
    if(hosts.size()>1 && hosts.size()<=3)
        AppendMenuW(m,MF_POPUP|(tour || probe || paused || restrictedFocus?MF_GRAYED:0),
                    reinterpret_cast<UINT_PTR>(alignmentMenu()),L"Align pointer between monitors");
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    add(demoCommand,tour?L"Stop the demo and go home":demoSetupDeadline?L"Cancel the waiting demo":L"Watch the window-drag demo");
    bool viewingPage=origin>=0 && hosts[origin].shown;
    add(videoTest,probe?L"Video test in progress…":viewingPage?L"Test frame rate and colors (5 seconds)":L"Video test · Open a virtual page first",
        viewingPage && !probe?0:MF_GRAYED);
    add(diagnostics,L"Display status and timing…");
    HMENU setupMenu=CreatePopupMenu();
    AppendMenuW(setupMenu,MF_STRING,openSettings,L"Open Windows Display Settings…");
    AppendMenuW(setupMenu,MF_STRING,scanNow,L"Refresh the display list");
    AppendMenuW(setupMenu,MF_STRING,extendDisplays,L"Extend disconnected virtual displays");
    if(!elevated) AppendMenuW(setupMenu,MF_STRING,restartAdmin,L"Restart as administrator for elevated apps…");
    if(virtuals.empty()) AppendMenuW(setupMenu,MF_STRING,installDriver,L"Install the virtual display driver…");
    AppendMenuW(setupMenu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(setupMenu,MF_STRING,forgetPages,L"Clear all page assignments…");
    AppendMenuW(m,MF_POPUP|(tour?MF_GRAYED:0),reinterpret_cast<UINT_PTR>(setupMenu),L"Display setup and repair");
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);add(quitApp,L"Exit EdgeMonitor");
    SetForegroundWindow(controller);
    int cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,opened.x,opened.y,0,controller,nullptr);
    DestroyMenu(m);PostMessageW(controller,WM_NULL,0,0);menuUp=false;guardOutputs();
    if(origin>=0 && origin<int(hosts.size()) && hosts[origin].shown){
        auto p=onPage(hosts[origin],opened);
        SetCursorPos(p.x,p.y);
    }
    if(cmd>=firstAlignment && size_t(cmd-firstAlignment)<alignmentChoices.size()){
        editAlignment(alignmentChoices[cmd-firstAlignment]);return;
    }else if(cmd>=int(firstPositionCommand) && size_t(cmd-firstPositionCommand)<positionChoices.size()){
        setPosition(positionChoices[cmd-firstPositionCommand]);
    }else if(cmd>=selectPage && size_t(cmd-selectPage)<choices.size()){
        auto [i,cell]=choices[cmd-selectPage];auto r=hosts[i].d.rect;
        place(i,onPage(hosts[i],{r.left+r.width()/2,r.top+r.height()/2}));
        activate(i,cell,{r.width()/2,r.height()/2});
    }else switch(cmd){
        case demoCommand: if(tour || demoSetupDeadline) homes();else PostMessageW(controller,launchDemo,0,0);break;
        case goHome: homes();break;
        case pauseNav: setPaused(!paused);break;
        case scanNow: scan();break;
        case restartAdmin: restartAsAdmin();if(IsWindow(controller)) fence();return;
        case extendDisplays: {
            int added=extendVirtualDisplays();scan();
            notify(added?L"Extended virtual displays are ready.":L"No detached virtual displays were found. Check Extend in Windows Display Settings.");break;
        }
        case installDriver: setup();break;
        case openSettings: ShellExecuteW(nullptr,L"open",L"ms-settings:display",nullptr,nullptr,SW_SHOW);break;
        case videoTest:
            if(origin>=0 && origin<int(hosts.size()) && hosts[origin].shown) try {
                startProbe(hosts[origin]);
            }catch(const std::exception& e){problem=wide(e.what());notify(problem);}
            break;
        case diagnostics: {auto s=details();dialog(s,L"EdgeMonitor · Display status",MB_OK);break;}
        case light: case medium: case firm: threshold=cmd==light?24:cmd==medium?48:96;writeSetting(L"Settings",L"Pressure",std::to_wstring(threshold));break;
        case forgetPages:
            if(dialog(L"Return all panels home and let future edge pushes assign the virtual displays again? Windows and apps stay on their current displays.",L"Clear all page assignments",MB_YESNO|MB_DEFBUTTON2)==IDYES){
                homes();WritePrivateProfileStringW(L"Pages",nullptr,nullptr,ini.c_str());readPages();
            }break;
        case quitApp: DestroyWindow(controller);return;
    }
    fence();
}
void drawProbe(){
    if(!probe) return;
    for(auto& h:hosts) if(h.shown && h.shown->id==probeView){
        auto& render=*h.shown->render;
        try{probe->draw();}catch(const std::exception& e){probe.reset();problem=wide(e.what());notify(problem);return;}
        auto now=GetTickCount64();
        if(!sampled && now-probeStart>=300){render.samplePattern();sampled=true;}
        if(!measuring && now-probeStart>=1000){
            probeBase=render.frameCount();generated=0;probeStart=now;measuring=true;
        }else if(measuring){
            ++generated;
            if(now-probeStart>=4000){
                double duration=(now-probeStart)/1000.0;
                std::wostringstream out;out<<std::fixed<<std::setprecision(1)
                    <<L"Panel "<<h.d.device<<L" at "<<h.d.hz<<L" Hz\n"
                    <<L"Animated source: "<<generated/duration<<L" frames/s\n"
                    <<L"Captured frames submitted: "<<(render.frameCount()-probeBase)/duration<<L" frames/s\n"
                    <<render.patternResult()<<L"\n"<<render.stats();
                result=out.str();probe.reset();
                if(tour){
                    std::wostringstream summary;
                    summary<<std::fixed<<std::setprecision(1)
                           <<L"Panel       "<<h.d.hz<<L" Hz\r\n"
                           <<L"Source      "<<generated/duration<<L" frames/s\r\n"
                           <<L"Submitted   "<<(render.frameCount()-probeBase)/duration<<L" frames/s\r\n\r\n"
                           <<render.patternResult();
                    tour->measurement=summary.str();
                }
                else dialog(result,L"EdgeMonitor video test",MB_OK);
            }
        }
        return;
    }
    probe.reset();
}
void health(){
    if(!restrictedFocus && nativeTravel && enabled() && ownsClip && pointerHost>=0 && !externalClip()){
        // Absolute input and programmatic pointer moves may not produce a
        // relative mouse packet. Recover a pointer that landed on a hidden output.
        auto p=cursor();
        auto host=std::find_if(hosts.begin(),hosts.end(),[&](const Host& h){return h.d.rect.contains(p);});
        if(host==hosts.end()){
            auto visible=hosts[pointerHost].d.rect.clamp(p);
            SetCursorPos(visible.x,visible.y);
        }else if(host->shown){
            place(int(host-hosts.begin()),onPage(*host,p));
        }else if(pointerHost!=int(host-hosts.begin())){
            pointerHost=int(host-hosts.begin());fence();pressure.reset();
        }
    }
    if(probe && GetTickCount64()-probeStart>7500){
        probe.reset();problem=L"The test source stopped receiving presentation events.";notify(problem);
    }
    for(auto& h:hosts) if(h.pending && GetTickCount64()-h.pending->started>4000){
        h.pending.reset();problem=L"Windows did not deliver a capture frame. Check that the virtual display is extended and unlocked.";notify(problem);
    }
}
LRESULT CALLBACK outputProc(HWND w,UINT m,WPARAM a,LPARAM b){
    if(m==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if(m==WM_ERASEBKGND){RECT r{};GetClientRect(w,&r);FillRect(reinterpret_cast<HDC>(a),&r,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));return 1;}
    return DefWindowProcW(w,m,a,b);
}
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){
    if(taskbarCreated && m==taskbarCreated){trayIcon();return 0;}
    switch(m){
    case launchDemo:
        if(ready && !menuUp && !tour && !demoSetupDeadline){
            if(virtuals.empty() || installer) requestDisplaySetup(true);else startTour();
        }
        return 0;
    case WM_INPUT:{
        RAWINPUT raw{};UINT bytes=sizeof(raw);
        if(GetRawInputData(reinterpret_cast<HRAWINPUT>(b),RID_INPUT,&raw,&bytes,sizeof(RAWINPUTHEADER))!=UINT(-1)
          && raw.header.dwType==RIM_TYPEMOUSE && !(raw.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE)){
            trackGrip(raw.data.mouse.usButtonFlags);
            auto now=GetTickCount64();
            // Message times wrap after 2^32 ms. Only subtract a positive
            // packet age, as the two clock reads may straddle a tick.
            LONG age=LONG(DWORD(now)-DWORD(GetMessageTime()));
            motion({raw.data.mouse.lLastX,raw.data.mouse.lLastY},now-std::max(0L,age));
        }
        break;
    }
    case captureClosed: closed(static_cast<UINT>(a));return 0;
    case frameAvailable: frame(static_cast<UINT>(a));return 0;
    case trayEvent: if(b==WM_RBUTTONUP || b==WM_LBUTTONUP) menu();return 0;
    case WM_HOTKEY: if(a==1){homes();notify(L"All panels are home.");}else if(a==2) menu();
        else if(a==3){if(menuUp) EndMenu();setPaused(!paused);}return 0;
    case WM_DISPLAYCHANGE: if(ready) SetTimer(w,rescanTimer,350,nullptr);return 0;
    case WM_WTSSESSION_CHANGE:
        if(a==WTS_SESSION_LOCK){suspended=true;homes();}
        if(a==WTS_SESSION_UNLOCK){suspended=false;SetTimer(w,rescanTimer,500,nullptr);}return 0;
    case WM_POWERBROADCAST:
        if(a==PBT_APMSUSPEND){suspended=true;homes();}
        if(a==PBT_APMRESUMEAUTOMATIC || a==PBT_APMRESUMESUSPEND){suspended=false;SetTimer(w,rescanTimer,500,nullptr);}return TRUE;
    case WM_TIMER:
        if(a>=firstPresentTimer){frame(static_cast<UINT>(a-firstPresentTimer));return 0;}
        if(menuUp) return 0;
        if(a==rescanTimer){KillTimer(w,rescanTimer);scan();}
        if(a==healthTimer){pollDisplaySetup();health();}
        if(a==tourTimer) advanceTour();
        return 0;
    case WM_ENDSESSION: if(a) homes();return 0;
    case WM_DESTROY: ready=false;suspended=true;homes();Shell_NotifyIconW(NIM_DELETE,&tray);
        if(installer){CloseHandle(installer);installer=nullptr;}
        UnregisterHotKey(w,1);UnregisterHotKey(w,2);UnregisterHotKey(w,3);WTSUnRegisterSessionNotification(w);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,m,a,b);
}
}
int WINAPI wWinMain(HINSTANCE app,HINSTANCE,LPWSTR args,int){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);instance=app;
    if(std::wstring(args)==L"--install-driver") return driverSetup();
    elevated=processElevated(GetCurrentProcess());
    const bool demoRequested=std::wstring(args)==L"--demo";
    const bool restarting=elevated && std::wstring(args)==L"--restart-elevated";
    HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\EdgeMonitor.Controller.v1");
    if(restarting){
        for(int attempt=0;mutex && GetLastError()==ERROR_ALREADY_EXISTS && attempt<100;++attempt){
            CloseHandle(mutex);
            Sleep(50);
            mutex=CreateMutexW(nullptr,FALSE,L"Local\\EdgeMonitor.Controller.v1");
        }
    }
    if(mutex && GetLastError()==ERROR_ALREADY_EXISTS && demoRequested){
        HWND existing=nullptr;
        for(int attempt=0;attempt<40 && !existing;++attempt){
            existing=FindWindowW(L"EdgeMonitorController",L"EdgeMonitor");
            if(!existing) Sleep(50);
        }
        const bool sent=existing && PostMessageW(existing,launchDemo,0,0);
        CloseHandle(mutex);
        return sent?0:1;
    }
    if(!mutex || GetLastError()==ERROR_ALREADY_EXISTS){MessageBoxW(nullptr,L"EdgeMonitor is already running. Use its tray icon or press Ctrl+Alt+M.",L"EdgeMonitor",MB_OK);return 0;}
    if(FAILED(RoInitialize(RO_INIT_MULTITHREADED))){MessageBoxW(nullptr,L"Windows Runtime could not start.",L"EdgeMonitor",MB_ICONERROR);return 1;}
    PWSTR folder=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&folder))) return 1;
    auto dir=fs::path(folder)/L"EdgeMonitor";CoTaskMemFree(folder);std::error_code ec;fs::create_directories(dir,ec);
    ini=(dir/L"settings.ini").wstring();paused=readSetting(L"Settings",L"Paused")==L"1";
    threshold=std::clamp(int(GetPrivateProfileIntW(L"Settings",L"Pressure",48,ini.c_str())),8,512);
    WNDCLASSW wc{};wc.hInstance=app;wc.lpfnWndProc=proc;wc.lpszClassName=L"EdgeMonitorController";RegisterClassW(&wc);
    wc.lpfnWndProc=outputProc;wc.lpszClassName=L"EdgeMonitorOutput";RegisterClassW(&wc);
    controller=CreateWindowExW(WS_EX_TOOLWINDOW,L"EdgeMonitorController",L"EdgeMonitor",WS_POPUP,0,0,0,0,nullptr,nullptr,app,nullptr);
    if(!controller) return 1;
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");trayIcon();
    RAWINPUTDEVICE mouse{1,2,RIDEV_INPUTSINK,controller};
    if(!RegisterRawInputDevices(&mouse,1,sizeof(mouse))){MessageBoxW(nullptr,L"Windows could not register mouse input.",L"EdgeMonitor",MB_ICONERROR);DestroyWindow(controller);return 1;}
    homeShortcut=RegisterHotKey(controller,1,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_HOME)!=FALSE;
    if(!homeShortcut) problem=L"Another app owns Ctrl+Alt+Home. Use the tray menu to return home.";
    pauseShortcut=RegisterHotKey(controller,3,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_END)!=FALSE;
    if(!RegisterHotKey(controller,2,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'M')){
        if(RegisterHotKey(controller,2,MOD_CONTROL|MOD_ALT|MOD_SHIFT|MOD_NOREPEAT,'M'))
            controlsHint=L"Ctrl+Alt+M is in use. Ctrl+Alt+Shift+M opens controls.";
        else controlsHint=L"The controls shortcuts are in use. Use the EdgeMonitor tray icon.";
    }
    WTSRegisterSessionNotification(controller,NOTIFY_FOR_THIS_SESSION);SetTimer(controller,healthTimer,500,nullptr);
    restrictedFocus=foregroundElevated();
    ready=true;scan();
    if(pointerGuard::start()) SetPropW(controller,L"EdgeMonitor.HiddenOutputGuard",reinterpret_cast<HANDLE>(1));
    else {problem=L"Windows could not start the hidden-output mouse guard.";notify(problem);}
    if(demoRequested) PostMessageW(controller,launchDemo,0,0);
    else if(virtuals.empty()) requestDisplaySetup(false);
    else if(std::wstring(args)!=L"--quiet-start") notify(controlsHint);
    MSG msg{};bool running=true;
    ULONGLONG nextCursorSample=0;
    while(running){
        HANDLE pacing=probe?probe->event():nullptr;
        // The shell can own input at the taskbar. Sample the actual pointer even
        // when there are no further relative packets or capture notifications.
        auto now=GetTickCount64();
        DWORD timeout=watchPageCursor()?DWORD(nextCursorSample>now?nextCursorSample-now:0):INFINITE;
        if(!elevated && enabled() && !tour && !probe) timeout=std::min(timeout,DWORD(60));
        auto wait=MsgWaitForMultipleObjectsEx(pacing?1:0,pacing?&pacing:nullptr,timeout,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(wait==WAIT_FAILED) break;
        if(pacing && wait==WAIT_OBJECT_0) drawProbe();
        for(int batch=0;batch<(probe?1:128) && PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);batch++){
            if(msg.message==WM_QUIT){running=false;break;}
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        now=GetTickCount64();
        if(running && !menuUp && !tour && !probe && !suspended && now>=nextCursorSample)
            updateFocus(foregroundElevated());
        if(running && now>=nextCursorSample && watchPageCursor()){
            samplePageCursor();
            nextCursorSample=now+16;
        }else if(now>=nextCursorSample) nextCursorSample=now+32;
    }
    if(IsWindow(controller)) DestroyWindow(controller);
    pointerGuard::stop();RoUninitialize();CloseHandle(mutex);return 0;
}
