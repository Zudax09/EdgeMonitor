#include "displays.hpp"
#include "projector.hpp"
#include "probe.hpp"
#include "showcase.hpp"
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <roapi.h>
#include <wtsapi32.h>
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
constexpr UINT_PTR rescanTimer=2, healthTimer=3;
constexpr int goHome=1, pauseNav=2, scanNow=3, openSettings=4, installDriver=5, diagnostics=6, forgetPages=7, quitApp=8;
constexpr int light=10, medium=11, firm=12, videoTest=13, extendDisplays=14, demoCommand=15, selectPage=100;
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
RECT owned{};
int pointerHost=-1, threshold=48;
UINT generation=0;
std::unique_ptr<Probe> probe;
UINT probeView=0, probeBase=0, generated=0;
ULONGLONG probeStart=0;
bool sampled=false,measuring=false;
std::wstring result;
desk::Pressure pressure;
struct View {
    std::wstring source;
    Point cell{}, entry{};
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
std::vector<Page> pages;
std::vector<std::pair<int,Point>> choices;
enum class TourStage { introduction, opening, workspace, home, reopening, revisit, videoIntro, measuring, results };
struct Tour {
    Showcase workspace;
    std::unique_ptr<Showcase> homeCard;
    std::wstring host, source, measurement;
    Point cell{0,-1};
    TourStage stage=TourStage::introduction;
    ULONGLONG deadline=0;
    explicit Tour(HINSTANCE app):workspace(app){}
    void wait(TourStage next,ULONGLONG duration){
        stage=next;
        deadline=GetTickCount64()+duration;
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
void notify(const std::wstring& text){
    if(text==lastNotice && GetTickCount64()-noticeTime<4000) return;
    lastNotice=text;noticeTime=GetTickCount64();
    tray.uFlags=NIF_INFO;
    wcsncpy_s(tray.szInfoTitle,L"EdgeMonitor",_TRUNCATE);wcsncpy_s(tray.szInfo,text.c_str(),_TRUNCATE);
    tray.dwInfoFlags=NIIF_INFO;Shell_NotifyIconW(NIM_MODIFY,&tray);
}
void trayIcon(){
    tray.cbSize=sizeof(tray);tray.hWnd=controller;tray.uID=1;tray.uCallbackMessage=trayEvent;
    tray.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));if(!tray.hIcon) tray.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
    wcscpy_s(tray.szTip,L"EdgeMonitor · Display navigation");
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
bool externalClip(){
    RECT cur{},full=desktopBounds();
    if(!GetClipCursor(&cur)) return true;
    return !EqualRect(&cur,&full) && !(ownsClip && EqualRect(&cur,&owned));
}
void releaseClip(){
    RECT current{};
    if(ownsClip && GetClipCursor(&current) && EqualRect(&current,&owned)) ClipCursor(nullptr);
    ownsClip=false;
}
void fence(){
    if(!enabled() || pointerHost<0 || externalClip()) return;
    auto region=desk::bounds(geometry);
    nativeTravel=std::none_of(hosts.begin(),hosts.end(),[](auto& h){return bool(h.shown);}) &&
        std::none_of(virtuals.begin(),virtuals.end(),[&](auto& v){return desk::intersects(region,v.rect);});
    RECT want=native(nativeTravel?region:effective(hosts[pointerHost]).rect);
    if(ClipCursor(&want)) {ownsClip=true;owned=want;}
}
void place(int index,Point p){
    releaseClip();
    pointerHost=index;
    auto dest=effective(hosts[index]).rect.clamp(p);
    SetCursorPos(dest.x,dest.y);fence();pressure.reset();
}
int locate(Point p){
    for(size_t i=0;i<hosts.size();i++) if(effective(hosts[i]).rect.contains(p)) return int(i);
    for(size_t i=0;i<hosts.size();i++) if(hosts[i].d.rect.contains(p)) return int(i);
    return -1;
}
void homes(){
    demoSetupDeadline=0;
    if(tour){tour.reset();readPages();}
    probe.reset();
    Point old=cursor();int index=locate(old);
    auto back=index>=0?desk::relocate(old,effective(hosts[index]).rect,hosts[index].d.rect):Point{};
    releaseClip();
    for(auto& h:hosts){h.pending.reset();h.shown.reset();}
    pointerHost=-1;pressure.reset();
    if(index>=0){SetCursorPos(back.x,back.y);pointerHost=index;}
}
void scan(){
    auto ds=displays();
    std::vector<Display> ps,vs;
    for(auto& d:ds)(d.virt?vs:ps).push_back(d);
    auto same=[](const Display& a,const Display& b){
        return a.key==b.key && a.monitor==b.monitor && a.device==b.device &&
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
    if(active) releaseClip();
    if(h.shown && h.shown->id==probeView) probe.reset();
    h.pending.reset();h.shown.reset();
    if(active) place(index,{h.d.rect.left+local.x,h.d.rect.top+local.y});else fence();
}
void activate(int index,Point cell,Point local){
    if(index<0 || index>=int(hosts.size())) return;
    if(cell==Point{}){back(index,local);return;}
    if(!enabled()) return;
    const auto hostKey=hosts[index].d.key;
    if(hosts[index].pending || cell==cellOf(hosts[index])) return;
    auto* target=forCell(hosts[index],cell);
    if(!target){
        for(auto& v:virtuals){
            bool busy=false;
            for(const auto& page:pages) if(page.source==v.key) busy=true;
            for(const auto& host:hosts) if(host.pending && host.pending->source==v.key) busy=true;
            if(!busy && (!target || (v.rect.width()==hosts[index].d.rect.width() && v.rect.height()==hosts[index].d.rect.height()
                && refreshMatches(v.hz,hosts[index].d.hz)))) target=&v;
        }
    }
    if(!target){notify(L"All virtual displays are assigned. Push back to a saved page or use the tray menu to manage assignments.");return;}
    auto key=target->key;
    try{
        const auto oldHost=hosts[index].d;
        if(target->rect.width()!=oldHost.rect.width() || target->rect.height()!=oldHost.rect.height() ||
           !refreshMatches(target->hz,oldHost.hz)){
            matchMode(*target,oldHost);
            // Windows may reposition other outputs when it resizes a virtual one.
            scan();
        }
        auto host=std::find_if(hosts.begin(),hosts.end(),[&](auto& h){return h.d.key==hostKey;});
        if(host==hosts.end() || !(target=source(key))) throw std::runtime_error("Display disconnected during the switch");
        if(target->rect.width()!=host->d.rect.width() || target->rect.height()!=host->d.rect.height())
            throw std::runtime_error("Windows has not applied the matching pixel dimensions. Rescan and try again.");
        if(!refreshMatches(target->hz,host->d.hz)) throw std::runtime_error("Windows selected a different refresh rate. Check Advanced display settings.");
        auto v=std::make_unique<View>(); v->source=key;v->cell=cell;v->entry=local;v->id=++generation;
        auto r=host->d.rect;
        v->window=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,L"EdgeMonitorOutput",L"EdgeMonitor view",WS_POPUP,
            r.left,r.top,r.width(),r.height(),nullptr,nullptr,instance,nullptr);
        if(!v->window) throw std::runtime_error("Could not create the panel window");
        v->render=std::make_unique<Projector>(v->window,controller,target->monitor,r.width(),r.height(),v->id);
        host->pending=std::move(v);
    }catch(const std::exception& e){problem=wide(e.what());notify(problem);pressure.reset();}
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
            auto r=h.d.rect;
            SetWindowPos(v->window,HWND_TOPMOST,r.left,r.top,r.width(),r.height(),SWP_NOACTIVATE|SWP_SHOWWINDOW);
            bool active=pointerHost==static_cast<int>(i);
            if(active) releaseClip();
            h.shown=std::move(h.pending);
            if(active) place(i,{src->rect.left+v->entry.x,src->rect.top+v->entry.y});else fence();
            remember(h,*v);problem.clear();return;
        }catch(const std::exception& e){
            problem=wide(e.what());
            if(pending) h.pending.reset();
            else {auto p=cursor();auto r=effective(h).rect;back(i,{p.x-r.left,p.y-r.top});}
            notify(problem);return;
        }
    }
}
void closed(UINT id){
    for(size_t i=0;i<hosts.size();i++){
        auto& h=hosts[i];
        if(h.pending && h.pending->id==id) h.pending.reset();
        else if(h.shown && h.shown->id==id){
            auto p=cursor();auto r=effective(h).rect;back(i,{p.x-r.left,p.y-r.top});
        }else continue;
        problem=L"Windows closed the capture session. Push the edge again to reconnect.";notify(problem);return;
    }
}
void motion(Point delta){
    if(tour || probe || !enabled() || externalClip() || (!delta.x && !delta.y)){pressure.reset();return;}
    Point p=cursor();
    int index=locate(p);
    if(index<0){
        if(pointerHost>=0) place(pointerHost,effective(hosts[pointerHost]).rect.clamp(p));
        return;
    }
    auto& h=hosts[index];
    RECT clipNow{};GetClipCursor(&clipNow);
    if(index!=pointerHost || !ownsClip || !EqualRect(&clipNow,&owned)){pointerHost=index;fence();pressure.reset();}
    if(h.pending) return;
    const auto r=effective(h).rect;
    if(!r.contains(p)){place(index,desk::relocate(p,h.d.rect,r));return;}
    auto e=desk::outward(r,p,delta);
    if(!e){pressure.reset();return;}
    Point physical=desk::relocate(p,r,h.d.rect);
    int next=desk::neighbor(geometry,physical,*e);
    auto nextCell=desk::adjacent(cellOf(h),*e);
    // From a virtual page, the route home (or to an existing adjacent page) takes priority.
    bool pageRoute=h.shown && (nextCell==Point{} || forCell(h,nextCell));
    if(next>=0 && nativeTravel){pressure.reset();return;}
    if(next>=0 && !pageRoute){
        Point crossed=desk::adjacent(physical,*e);
        place(next,desk::relocate(crossed,hosts[next].d.rect,effective(hosts[next]).rect));return;
    }
    int distance=(*e==Edge::left || *e==Edge::right)?std::abs(delta.x):std::abs(delta.y);
    if(!pressure.push(*e,distance,GetTickCount64(),threshold)) return;
    auto land=desk::landing(physical,h.d.rect,*e);
    activate(index,nextCell,{land.x-h.d.rect.left,land.y-h.d.rect.top});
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
std::wstring location(Point p){
    if(p==Point{}) return L"Home";
    std::wstring s;
    if(p.x) s+=std::to_wstring(std::abs(p.x))+(p.x<0?L" left":L" right");
    if(p.x && p.y) s+=L", ";
    if(p.y) s+=std::to_wstring(std::abs(p.y))+(p.y<0?L" above":L" below");
    return s;
}
std::wstring details(){
    std::wostringstream s;s<<std::fixed<<std::setprecision(2);
    s<<L"Physical displays  "<<hosts.size()<<L" / 3\nVirtual displays  "<<virtuals.size()<<L"\n\n";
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
}
int dialog(const std::wstring& text,const wchar_t* title,UINT flags){
    Point before=cursor();
    int idx=locate(before);
    const bool previous=menuUp;menuUp=true;releaseClip();
    if(idx>=0){
        auto point=desk::relocate(before,effective(hosts[idx]).rect,hosts[idx].d.rect);
        SetCursorPos(point.x,point.y);
    }
    int answer=MessageBoxW(idx>=0 && hosts[idx].shown?hosts[idx].shown->window:nullptr,text.c_str(),title,flags|MB_TOPMOST);
    menuUp=previous;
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
            notify(L"Open Windows Display Settings, extend a virtual display, then choose Rescan displays.");
    }catch(const std::wstring& error){notify(error);}
    catch(const std::exception& e){notify(wide(e.what()));}
}
void pollDisplaySetup(){
    const auto now=GetTickCount64();
    if(demoSetupDeadline && now>=demoSetupDeadline){
        demoSetupDeadline=0;
        notify(L"Demo setup timed out. Check Windows Display Settings and choose Run product demo to retry.");
    }
    if(installer){
        if(WaitForSingleObject(installer,0)==WAIT_TIMEOUT) return;
        DWORD exitCode=1;
        const bool ok=GetExitCodeProcess(installer,&exitCode) && exitCode==0;
        CloseHandle(installer);installer=nullptr;
        if(demoSetupDeadline && !ok){
            demoSetupDeadline=0;
            notify(L"Driver setup ended before the demo could start. Choose Run product demo to retry.");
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
void menu(){
    if(menuUp) return;
    Point opened=cursor();int origin=locate(opened);
    if(origin>=0 && hosts[origin].shown) opened=desk::relocate(opened,effective(hosts[origin]).rect,hosts[origin].d.rect);
    menuUp=true;releaseClip();
    if(origin>=0 && hosts[origin].shown) SetCursorPos(opened.x,opened.y);
    // Menus belong to the physical tray; projection windows themselves never take focus.
    HMENU m=CreatePopupMenu();
    auto add=[&](UINT id,const wchar_t* label,UINT flags=0){
        if(tour && id!=demoCommand && id!=goHome && id!=quitApp && id!=diagnostics) flags|=MF_GRAYED;
        AppendMenuW(m,MF_STRING|flags,id,label);
    };
    add(demoCommand,tour?L"Stop product demo":demoSetupDeadline?L"Cancel pending demo":L"Run product demo");
    add(goHome,L"Return all panels home   Ctrl+Alt+Home");
    add(pauseNav,paused?L"Resume edge navigation":L"Pause edge navigation");
    choices.clear();
    for(size_t i=0;i<hosts.size();i++){
        HMENU sub=CreatePopupMenu();
        auto item=[&](Point cell){
            AppendMenuW(sub,MF_STRING|(cellOf(hosts[i])==cell?MF_CHECKED:0),selectPage+choices.size(),location(cell).c_str());
            choices.push_back({int(i),cell});
        };item({});
        for(auto& p:pages) if(p.host==hosts[i].d.key) item(p.cell);
        std::wstring name=hosts[i].d.device+L"   "+hosts[i].d.name;
        AppendMenuW(m,MF_POPUP|(tour?MF_GRAYED:0),reinterpret_cast<UINT_PTR>(sub),name.c_str());
    }
    HMENU resistance=CreatePopupMenu();
    for(auto [id,value,label]:{std::tuple{light,24,L"Light"},std::tuple{medium,48,L"Medium"},std::tuple{firm,96,L"Firm"}})
        AppendMenuW(resistance,MF_STRING|(threshold==value?MF_CHECKED:0),id,label);
    AppendMenuW(m,MF_POPUP|(tour?MF_GRAYED:0),reinterpret_cast<UINT_PTR>(resistance),L"Edge resistance");
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    add(videoTest,L"Run 5-second video test",origin>=0 && hosts[origin].shown && !probe?0:MF_GRAYED);
    add(diagnostics,L"Display status and timing…");add(openSettings,L"Windows Display Settings…");
    add(scanNow,L"Rescan displays");add(extendDisplays,L"Enable detached virtual displays");if(virtuals.empty()) add(installDriver,L"Install virtual displays…");
    add(forgetPages,L"Reset page assignments…");
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);add(quitApp,L"Exit EdgeMonitor");
    SetForegroundWindow(controller);
    int cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,opened.x,opened.y,0,controller,nullptr);
    DestroyMenu(m);PostMessageW(controller,WM_NULL,0,0);menuUp=false;
    if(origin>=0 && origin<int(hosts.size()) && hosts[origin].shown){
        auto p=desk::relocate(opened,hosts[origin].d.rect,effective(hosts[origin]).rect);
        SetCursorPos(p.x,p.y);
    }
    if(cmd>=selectPage && size_t(cmd-selectPage)<choices.size()){
        auto [i,cell]=choices[cmd-selectPage];auto r=hosts[i].d.rect;
        place(i,{effective(hosts[i]).rect.left+r.width()/2,effective(hosts[i]).rect.top+r.height()/2});
        activate(i,cell,{r.width()/2,r.height()/2});
    }else switch(cmd){
        case demoCommand: if(tour || demoSetupDeadline) homes();else PostMessageW(controller,launchDemo,0,0);break;
        case goHome: homes();break;
        case pauseNav: setPaused(!paused);break;
        case scanNow: scan();break;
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
            if(dialog(L"Return all panels home and let future edge pushes assign the virtual displays again? Windows and apps stay on their current displays.",L"Reset page assignments",MB_YESNO|MB_DEFBUTTON2)==IDYES){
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
                if(tour) tour->measurement=result;
                else dialog(result,L"EdgeMonitor video test",MB_OK);
            }
        }
        return;
    }
    probe.reset();
}
void health(){
    if(probe && GetTickCount64()-probeStart>7500){
        probe.reset();problem=L"The test source stopped receiving presentation events.";notify(problem);
    }
    for(auto& h:hosts) if(h.pending && GetTickCount64()-h.pending->started>4000){
        h.pending.reset();problem=L"Windows did not deliver a capture frame. Check that the virtual display is extended and unlocked.";notify(problem);
    }
}
LRESULT CALLBACK outputProc(HWND w,UINT m,WPARAM a,LPARAM b){
    if(m==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if(m==WM_ERASEBKGND) return 1;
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
          && raw.header.dwType==RIM_TYPEMOUSE && !(raw.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE))
            motion({raw.data.mouse.lLastX,raw.data.mouse.lLastY});
        break;
    }
    case captureClosed: closed(static_cast<UINT>(a));return 0;
    case frameAvailable: frame(static_cast<UINT>(a));return 0;
    case trayEvent: if(b==WM_RBUTTONUP || b==WM_LBUTTONUP) menu();return 0;
    case WM_HOTKEY: if(a==1){homes();notify(L"All panels are home.");}else if(a==2) menu();return 0;
    case WM_DISPLAYCHANGE: if(ready) SetTimer(w,rescanTimer,350,nullptr);return 0;
    case WM_WTSSESSION_CHANGE:
        if(a==WTS_SESSION_LOCK){suspended=true;homes();}
        if(a==WTS_SESSION_UNLOCK){suspended=false;SetTimer(w,rescanTimer,500,nullptr);}return 0;
    case WM_POWERBROADCAST:
        if(a==PBT_APMSUSPEND){suspended=true;homes();}
        if(a==PBT_APMRESUMEAUTOMATIC || a==PBT_APMRESUMESUSPEND){suspended=false;SetTimer(w,rescanTimer,500,nullptr);}return TRUE;
    case WM_TIMER:
        if(menuUp) return 0;
        if(a==rescanTimer){KillTimer(w,rescanTimer);scan();}
        if(a==healthTimer){pollDisplaySetup();health();advanceTour();}return 0;
    case WM_ENDSESSION: if(a) homes();return 0;
    case WM_DESTROY: ready=false;suspended=true;homes();Shell_NotifyIconW(NIM_DELETE,&tray);
        if(installer){CloseHandle(installer);installer=nullptr;}
        UnregisterHotKey(w,1);UnregisterHotKey(w,2);WTSUnRegisterSessionNotification(w);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,m,a,b);
}
}
int WINAPI wWinMain(HINSTANCE app,HINSTANCE,LPWSTR args,int){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);instance=app;
    if(std::wstring(args)==L"--install-driver") return driverSetup();
    const bool demoRequested=std::wstring(args)==L"--demo";
    HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\EdgeMonitor.Controller.v1");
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
    if(!RegisterHotKey(controller,1,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_HOME)) problem=L"Another app owns Ctrl+Alt+Home. Use the tray menu to return home.";
    if(!RegisterHotKey(controller,2,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'M')){
        if(RegisterHotKey(controller,2,MOD_CONTROL|MOD_ALT|MOD_SHIFT|MOD_NOREPEAT,'M'))
            controlsHint=L"Ctrl+Alt+M is in use. Ctrl+Alt+Shift+M opens controls.";
        else controlsHint=L"The controls shortcuts are in use. Use the EdgeMonitor tray icon.";
    }
    WTSRegisterSessionNotification(controller,NOTIFY_FOR_THIS_SESSION);SetTimer(controller,healthTimer,500,nullptr);
    ready=true;scan();
    if(demoRequested) PostMessageW(controller,launchDemo,0,0);
    else if(virtuals.empty()) requestDisplaySetup(false);
    else notify(L"Ctrl+Alt+Home returns home. "+controlsHint);
    MSG msg{};bool running=true;
    while(running){
        HANDLE pacing=probe?probe->event():nullptr;
        auto wait=MsgWaitForMultipleObjectsEx(pacing?1:0,pacing?&pacing:nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(wait==WAIT_FAILED) break;
        if(pacing && wait==WAIT_OBJECT_0) drawProbe();
        for(int batch=0;batch<(probe?1:128) && PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);batch++){
            if(msg.message==WM_QUIT){running=false;break;}
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
    }
    if(IsWindow(controller)) DestroyWindow(controller);
    RoUninitialize();CloseHandle(mutex);return 0;
}
