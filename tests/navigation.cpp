// Integration fixture for the Windows controller. All display changes and capture
// notifications are simulated. The Windows message/window APIs and INI storage are real.
#include <windows.h>
// Exercise confinement and handoff entirely in memory, without taking the
// operator's pointer or presenting a topmost window on their working desktop.
static POINT simulatedPointer{600,500};
static RECT desktop{-1920,-2407,3000,1433},clip=desktop;
static unsigned releases=0;
static bool failWarp=false;
static BOOL testGetCursor(POINT* p){*p=simulatedPointer;return TRUE;}
static BOOL testSetCursor(int x,int y){
    if(failWarp){failWarp=false;return FALSE;}
    simulatedPointer={x,y};return TRUE;
}
static BOOL testGetClip(RECT* r){*r=clip;return TRUE;}
static BOOL testClip(const RECT* r){
    if(!r) ++releases;
    clip=r?*r:desktop;return TRUE;
}
static int testMetric(int n){
    switch(n){
        case SM_XVIRTUALSCREEN:return desktop.left;case SM_YVIRTUALSCREEN:return desktop.top;
        case SM_CXVIRTUALSCREEN:return desktop.right-desktop.left;
        case SM_CYVIRTUALSCREEN:return desktop.bottom-desktop.top;
        default:return GetSystemMetrics(n);
    }
}
#define GetCursorPos testGetCursor
#define SetCursorPos testSetCursor
#define GetClipCursor testGetClip
#define ClipCursor testClip
#define GetSystemMetrics testMetric
#define SetWindowPos(w,a,x,y,cx,cy,flags) (TRUE)
#include "../src/app.cpp"
#include <cassert>
#include <iostream>
static std::vector<Display> fixture;
static bool failCapture=false;
std::vector<Display> displays(){return fixture;}
int extendVirtualDisplays(){return 0;}
int driverSetup(){return 0;}
bool virtualDriverInstalled(){return false;}
std::wstring moduleDirectory(){return L".";}
std::wstring winError(DWORD n){return std::to_wstring(n);}
struct Projector::Impl{};
Projector::Projector(HWND,HWND,HMONITOR,int,int,UINT){if(failCapture)throw std::runtime_error("Injected capture failure");}
Projector::~Projector()=default;
bool Projector::present(){return true;}
std::wstring Projector::stats(){return {};}
unsigned Projector::frameCount() const{return 0;}
void Projector::samplePattern(){}
std::wstring Projector::patternResult() const{return {};}
struct Probe::Data{};
Probe::Probe(HINSTANCE,Rect){}
Probe::~Probe()=default;
void Probe::draw(){}
HANDLE Probe::event() const{return nullptr;}
static Display screen(const std::wstring& key,Rect r,bool v){
    Display d;d.key=d.name=d.device=key;d.virt=v;d.rect=r;d.hz=60;
    return d;
}
int main(){
    instance=GetModuleHandleW(nullptr);
    WNDCLASSW wc{};wc.hInstance=instance;wc.lpfnWndProc=DefWindowProcW;wc.lpszClassName=L"EdgeMonitorOutput";
    assert(RegisterClassW(&wc));
    wchar_t temp[MAX_PATH]{},file[MAX_PATH]{};GetTempPathW(MAX_PATH,temp);GetTempFileNameW(temp,L"edg",0,file);
    ini=file;
    fixture={screen(L"left",{-1920,0,0,1080},false),screen(L"centre",{0,0,1920,1080},false),
        screen(L"right",{1920,-420,3000,1500},false),screen(L"v1",{3000,0,4920,1080},true),
        screen(L"v2",{4920,0,6840,1080},true),screen(L"v3",{6840,0,7920,1920},true)};
    scan();assert(hosts.size()==3 && virtuals.size()==3);
    activate(1,{0,-1},{600,1078});assert(hosts[1].pending && !hosts[1].shown);
    const UINT first=hosts[1].pending->id;
    frame(first+1000);assert(!hosts[1].shown && pages.empty());
    frame(first);assert((cellOf(hosts[1])==Point{0,-1}) && pages.size()==1);
    auto firstSource=hosts[1].shown->source;
    activate(2,{1,0},{1,800});assert(hosts[2].pending);
    frame(hosts[2].pending->id);assert(hosts[1].shown && hosts[2].shown && pages.size()==2);
    auto spare=std::find_if(fixture.begin(),fixture.end(),[&](auto& d){
        return d.virt && d.key!=firstSource && d.key!=hosts[2].shown->source;
    });
    assert(spare!=fixture.end());spare->rect.left+=1;spare->rect.right+=1;
    scan();assert(hosts[1].shown && hosts[1].shown->id==first && hosts[2].shown);
    failCapture=true;activate(1,{0,-2},{20,20});
    assert(hosts[1].shown && hosts[1].shown->id==first && !hosts[1].pending);
    failCapture=false;
    homes();readPages();assert(forCell(hosts[1],{0,-1})->key==firstSource);
    failCapture=true;activate(1,{0,-1},{20,20});assert(!hosts[1].pending && pages.size()==2);
    failCapture=false;activate(1,{0,-1},{20,20});auto stale=hosts[1].pending->id;
    homes();frame(stale);assert(!hosts[1].shown);
    activate(1,{0,-1},{20,20});frame(hosts[1].pending->id);
    closed(stale);assert(hosts[1].shown);
    closed(hosts[1].shown->id);assert(!hosts[1].shown);
    activate(1,{0,-1},{20,20});frame(hosts[1].pending->id);
    auto gone=hosts[1].shown->source;
    fixture.erase(std::remove_if(fixture.begin(),fixture.end(),[&](auto& d){return d.key==gone;}),fixture.end());
    scan();assert(!hosts[1].shown && virtuals.size()==2);
    homes();
    fixture={screen(L"left",{-1920,0,0,1080},false),screen(L"centre",{0,0,1920,1080},false),
        screen(L"right",{1920,-487,3000,1433},false),screen(L"v1",{0,-1219,1920,-139},true),
        screen(L"v2",{1920,-2407,3000,-487},true),screen(L"v3",{-1920,-1219,0,-139},true)};
    scan();
    assert(nativeTravel && clip.left==-1920 && clip.right==3000);
    assert(!exposedSide(hosts[1].d.rect,Edge::right));
    assert(exposedSide(hosts[2].d.rect,Edge::left));
    assert(stillAtEdge(hosts[2],{1920,-15},Edge::left));
    assert(!stillAtEdge(hosts[2],{1920,15},Edge::left));
    for(int x:{-5,5,1915,1925,1910,-10}){
        testSetCursor(x,540);motion({4,0});
        assert(simulatedPointer.x==x && nativeTravel);
        Rect safe{clip.left,clip.top,clip.right,clip.bottom};
        assert(safe.contains({x,540}));
        for(const auto& v:virtuals) assert(!desk::intersects(safe,v.rect));
    }
    place(2,{1920,540});motion({-8,0});
    assert(pointerHost==1 && simulatedPointer.x==1919); // shared border beyond the portrait fence
    testSetCursor(650,1);motion({0,1});
    testSetCursor(650,-143);motion({0,-120});
    assert(simulatedPointer.y==0 && pointerHost==1);
    testSetCursor(650,-145);health();assert(simulatedPointer.y==0);
    WritePrivateProfileStringW(L"Pages",nullptr,nullptr,ini.c_str());readPages();
    auto pickMenu=positionMenu();
    assert(GetMenuItemCount(pickMenu)==3);
    auto panelMenu=GetSubMenu(GetSubMenu(pickMenu,0),1);
    auto cmd=GetMenuItemID(panelMenu,0);
    assert(cmd>=firstPositionCommand && cmd-firstPositionCommand<positionChoices.size());
    auto choice=positionChoices[cmd-firstPositionCommand];
    assert((choice.source==L"v1" && choice.host==L"centre" && choice.cell==Point{0,-1}));
    DestroyMenu(pickMenu);
    assert(setPosition(choice));readPages();
    assert(forCell(hosts[1],{0,-1})->key==L"v1");
    assert(!setPosition({L"centre",L"v2",{0,-1}}));
    pickMenu=positionMenu();
    assert(GetMenuState(GetSubMenu(GetSubMenu(pickMenu,0),1),0,MF_BYPOSITION)&MF_CHECKED);
    assert(GetMenuState(GetSubMenu(GetSubMenu(pickMenu,1),1),0,MF_BYPOSITION)&MF_GRAYED);
    DestroyMenu(pickMenu);
    activate(1,{0,-1},{600,1078});assert(hosts[1].pending);frame(hosts[1].pending->id);
    assert(hosts[1].shown && !nativeTravel);
    assert(!pointerGuard::excludes({600,-1190}));
    assert(pointerGuard::excludes({-600,-1190}));
    testSetCursor(1919,-1219+540);motion({8,0});
    assert(pointerHost==2 && nativeTravel && simulatedPointer.x==1920);
    testSetCursor(1915,540);motion({-8,0});
    assert(pointerHost==1 && !nativeTravel && simulatedPointer.y==-1219+540);
    // Sampled movement must cross a shared seam even when no final relative
    // packet arrives. A page assigned past that seam must not swallow the exit.
    assert(setPosition({L"centre",L"v3",{1,-1}}));
    const auto originalView=hosts[1].shown->id;
    for(int y:{2,540,1075}){
        testSetCursor(1850,-1219+y);samplePageCursor();
        testSetCursor(1919,-1219+y);samplePageCursor();
        assert(pointerHost==2 && nativeTravel && simulatedPointer.x==1920 && simulatedPointer.y==y);
        assert(hosts[1].shown->id==originalView && !hosts[1].pending);
        testSetCursor(1916,y);samplePageCursor();
        assert(pointerHost==1 && !nativeTravel && simulatedPointer.y==-1219+y);
    }
    testSetCursor(65,-1219+400);samplePageCursor();
    testSetCursor(0,-1219+400);samplePageCursor();assert(pointerHost==0 && nativeTravel);
    testSetCursor(2,400);samplePageCursor();assert(pointerHost==1 && !nativeTravel);
    assert(setPosition({L"",L"v3",{}}));
    proc(nullptr,WM_HOTKEY,3,0);
    assert(paused && !hosts[1].shown && !ownsClip && EqualRect(&clip,&desktop));
    MSLLHOOKSTRUCT move{};move.pt={600,-1190};
    assert(pointerGuard::mouse(HC_ACTION,WM_MOUSEMOVE,reinterpret_cast<LPARAM>(&move))==1);
    assert(!pointerGuard::excludes({0,500}));
    proc(nullptr,WM_HOTKEY,3,0);assert(!paused && nativeTravel);
    assert(setPosition({L"right",L"v1",{1,0}}));readPages();
    assert(!forCell(hosts[1],{0,-1}) && forCell(hosts[2],{1,0}));
    assert(setPosition({L"",L"v1",{}}));assert(pages.empty());
    // The saved desk route is DISPLAY6 above the left panel. Its Windows source
    // actually borders the right portrait monitor along the lower edge.
    fixture[4]=screen(L"v2",{1920,-1567,3840,-487},true);
    scan();assert(setPosition({L"left",L"v2",{0,-1}}));
    for(int scenario=0;scenario<4;++scenario){
        place(0,{-1320,0});
        motion({0,-8});motion({0,-60});assert(hosts[0].pending);
        frame(hosts[0].pending->id);assert(hosts[0].shown);
        auto generationId=hosts[0].shown->id;
        motion({0,-7});assert(hosts[0].shown); // continuing upward after entry
        testSetCursor(2520,-700);motion({0,24});assert(hosts[0].shown);
        if(scenario==0){testSetCursor(2520,-488);motion({0,9});} // one downward push
        if(scenario==1){testSetCursor(2520,-489);motion({0,6});} // sample just before contact
        if(scenario==2){clip=desktop;testSetCursor(2520,-484);motion({0,12});} // clip cleared at seam
        if(scenario==3){testSetCursor(3839,-488);motion({15,8});} // diagonal at the corner
        if(hosts[0].shown){
            std::cerr<<"FAIL: upper page stayed open in return scenario "<<scenario<<std::endl;
            return 2;
        }
        assert(!hosts[0].pending && pointerHost==0 && nativeTravel);
        assert(simulatedPointer.y==1 && simulatedPointer.x==(scenario==3?-1:-1320));
        assert(clip.left==-1920 && clip.right==3000);
        frame(generationId);motion({0,24});assert(!hosts[0].shown && !hosts[0].pending);
        assert(forCell(hosts[0],{0,-1})->key==L"v2");
    }
    std::cout<<"Left-panel upward entry and downward return passed, including corner and released-clip crossings.\n";
    for(int x:{1,300,700,960,1150,1300,1490,1800,1918}){
        place(0,{-1920+x,0});motion({0,-8});motion({0,-60});
        assert(hosts[0].pending);frame(hosts[0].pending->id);
        assert(watchPageCursor());samplePageCursor();assert(hosts[0].shown);
        auto r=effective(hosts[0]).rect;
        testSetCursor(r.left+x,r.bottom-50);samplePageCursor();assert(hosts[0].shown);
        testSetCursor(r.left+x+(x==1918?-1:1),r.bottom-50);samplePageCursor();assert(hosts[0].shown);
        testSetCursor(r.left+x,r.bottom-1); // no WM_INPUT at contact
        samplePageCursor();
        assert(!hosts[0].shown && nativeTravel && !watchPageCursor());
        assert(simulatedPointer.x==-1920+x && simulatedPointer.y==1);
    }
    std::cout<<"Same-column return without raw input passed at nine taskbar positions.\n";
    assert(setPosition({L"right",L"v1",{1,0}}));
    place(2,{2500,600});
    activate(2,{1,0},{540,960});assert(hosts[2].pending);
    assert(pointerGuard::excludes({700,-1000})); // capture has not presented yet
    frame(hosts[2].pending->id);assert(hosts[2].shown);
    auto fitted=pageArea(hosts[2]);assert(fitted.width()==1080 && fitted.height()==607);
    assert(onPanel(hosts[2],effective(hosts[2]).rect.clamp({0,-1219})).y==fitted.top);
    assert(!pointerGuard::excludes({700,-1000}) && pointerGuard::excludes({2100,-600}));
    homes();assert(pointerGuard::excludes({700,-1000}));
    // The elevated foreground owns pointer movement. Windows can carry a
    // title bar onto the adjacent output without delivering any WM_INPUT.
    fixture[4]=screen(L"v2",{-1920,-1080,0,0},true);
    scan();
    place(0,{-900,10});
    assert(pointerGuard::excludes({-900,-3}));
    assert(!pointerGuard::blocksMove({-900,-3}));
    assert(!pointerGuard::blocksMove({-900,-150}));
    clip=desktop;
    assert(pointerGuard::blocksMove({-900,-3}));
    fence();
    updateFocus(true);
    assert(!ownsClip && watchPageCursor() && EqualRect(&clip,&desktop));
    testSetCursor(-900,-150);samplePageCursor();
    assert(hosts[0].pending && hosts[0].pending->followPointer);
    auto cancelled=hosts[0].pending->id;
    testSetCursor(-900,12);samplePageCursor();frame(cancelled);
    assert(!hosts[0].pending && !hosts[0].shown);
    testSetCursor(-900,-215);samplePageCursor();
    assert(hosts[0].pending);
    testSetCursor(-875,-343);frame(hosts[0].pending->id);
    assert(hosts[0].shown && !hosts[1].shown && !hosts[2].shown);
    assert(simulatedPointer.x==-875 && simulatedPointer.y==-343 && !ownsClip);
    testSetCursor(-860,12);samplePageCursor();
    assert(!hosts[0].shown && simulatedPointer.x==-860 && simulatedPointer.y==12);
    testSetCursor(650,100);updateFocus(false);
    assert(pointerHost==1 && nativeTravel && ownsClip);
    testSetCursor(650,0);motion({0,-8});motion({0,-60});
    assert(hosts[1].pending);
    homes();
    assert(setPosition({L"left",L"v2",{0,-1}}));
    place(0,{-900,15});updateFocus(true);
    testSetCursor(-900,-12);samplePageCursor();
    assert(hosts[0].pending);
    testSetCursor(-900,20);frame(hosts[0].pending->id);
    assert(!hosts[0].shown && !hosts[0].pending);
    samplePageCursor();
    testSetCursor(-900,-120);samplePageCursor();
    assert(hosts[0].pending);
    updateFocus(false);
    frame(hosts[0].pending->id);
    assert(hosts[0].shown && simulatedPointer.x==-900 && simulatedPointer.y==-120 && ownsClip);
    homes();
    std::cout<<"Elevated focus, direct drag, reversal, stale frame and normal gesture recovery passed.\n";
    // The center panel's logical route stays the same across full, partial,
    // portrait-adjacent and remote Windows display placements.
    WritePrivateProfileStringW(L"Pages",nullptr,nullptr,ini.c_str());
    fixture[5]=screen(L"v3",{-1920,-2160,0,-1080},true);
    for(Rect sourceRect:std::vector<Rect>{{0,-1080,1920,0},{710,-1080,2630,0},
                                         {1080,-1567,3000,-487},{3000,0,4920,1080}}){
        fixture[3]=screen(L"v1",sourceRect,true);
        int top=sourceRect.left==710?0:-487;
        fixture[2]=screen(L"right",{1920,top,3000,top+1920},false);
        desktop={-1920,-2160,std::max(3000,sourceRect.right),top+1920};
        clip=desktop;
        scan();readPages();assert(setPosition({L"centre",L"v1",{0,-1}}));
        auto pushUp=[](){
            place(1,{1010,0});
            motion({0,-8});motion({0,-60});
            assert(hosts[1].pending);
            return hosts[1].pending->id;
        };
        auto id=pushUp();
        testSetCursor(1010,64);frame(id);
        assert(!hosts[1].shown && !hosts[1].pending && simulatedPointer.y==64);
        id=pushUp();testSetCursor(1010,50);motion({0,50});
        testSetCursor(1010,0);frame(id);
        assert(!hosts[1].shown && !hosts[1].pending);
        id=pushUp();testSetCursor(1921,20);frame(id);
        assert(!hosts[1].shown && simulatedPointer.x==1921);
        id=pushUp();failWarp=true;frame(id);
        assert(!hosts[1].shown && nativeTravel && simulatedPointer.y==0);
        for(int cycle=0;cycle<50;++cycle){
            id=pushUp();
            auto prior=releases;
            testSetCursor(1074,0);frame(id);
            assert(hosts[1].shown && pointerHost==1 && releases==prior);
            assert(simulatedPointer.x==sourceRect.left+1074 && simulatedPointer.y<sourceRect.bottom-2);
            motion({0,1});assert(hosts[1].shown);
            testSetCursor(sourceRect.left+1074,sourceRect.bottom-1);
            motion({0,25},lastTransfer-1);assert(hosts[1].shown);
            motion({0,5});assert(!hosts[1].shown && releases==prior);
            assert(simulatedPointer.x==1074 && simulatedPointer.y==1);
            assert(!hosts[0].shown && !hosts[2].shown);
        }
    }
    std::cout<<"Rapid transitions, blocked warps and stale inputs passed in four display layouts.\n";
    // Three equal panels. The entire return edge leads to a real screen.
    // Keep a separate page visible while visiting and returning from the right.
    homes();WritePrivateProfileStringW(L"Pages",nullptr,nullptr,ini.c_str());
    fixture[2]=screen(L"right",{1920,0,3840,1080},false);
    fixture[3]=screen(L"v1",{3840,0,5760,1080},true);
    desktop={-1920,-2160,5760,1080};clip=desktop;scan();readPages();
    assert(setPosition({L"right",L"v1",{1,0}}));
    assert(setPosition({L"left",L"v3",{0,-1}}));
    activate(0,{0,-1},{500,500});frame(hosts[0].pending->id);
    auto other=hosts[0].shown->id;
    place(2,{3839,500});motion({10,0});motion({60,0});
    assert(hosts[2].pending);frame(hosts[2].pending->id);
    assert(hosts[2].shown && hosts[2].shown->home.alternate);
    testSetCursor(3840,500);motion({-8,0});
    assert(pointerHost==1 && simulatedPointer.x==1919 && hosts[2].shown);
    testSetCursor(1925,500);motion({6,0});
    assert(pointerHost==2 && !nativeTravel);
    testSetCursor(5759,500);motion({10,0});assert(hosts[2].shown);
    motion({60,0});assert(!hosts[2].shown && !hosts[2].pending && pointerHost==2);
    assert(simulatedPointer.x==1921 && hosts[0].shown->id==other && pages.size()==2);
    // Outside the Home strip, further page assignments still work.
    activate(2,{1,0},{500,500});frame(hosts[2].pending->id);
    testSetCursor(5759,30);motion({10,0});motion({60,0});
    assert((hosts[2].pending && hosts[2].pending->cell==Point{2,0}));
    homes();
    assert(setPosition({L"centre",L"v1",{1,0}}));
    place(1,{600,500});activate(1,{1,0},{600,500});frame(hosts[1].pending->id);
    assert(hosts[1].shown->home.alternate->edge==Edge::top);
    testSetCursor(4800,0);motion({0,-10});motion({0,-60});
    assert(!hosts[1].shown && pointerHost==1 && simulatedPointer.y==1078);
    std::cout<<"Three equal monitors, shared exits, outer and center Home gestures passed.\n";
    homes();
    auto pair=desk::availablePairs(geometry).back();
    assert(pair.a==1 && pair.b==2);
    auto key=alignmentKey(pair);
    WritePrivateProfileStringW(L"Alignment",key.c_str(),L"216 863 0 0",ini.c_str());
    readAlignments();assert(alignments.empty());
    WritePrivateProfileStringW(L"Alignment",key.c_str(),L"216 863 140 900",ini.c_str());
    readAlignments();assert(alignments.size()==1);
    place(1,{1919,216});motion({8,0});
    assert(pointerHost==2 && simulatedPointer.y==140 && clip.left==1920);
    motion({-8,0});
    assert(pointerHost==1 && simulatedPointer.y==216 && clip.right==1920);
    updateFocus(true);assert(!ownsClip && EqualRect(&clip,&desktop));
    updateFocus(false);assert(ownsClip && clip.right==1920);
    fixture[2].rotation=2;scan();assert(alignments.empty());
    fixture[2].rotation=0;scan();assert(alignments.size()==1);
    fixture[2].rect={1920,-10,3840,1070};scan();assert(alignments.empty());
    auto right=fixture[2];fixture.erase(fixture.begin()+2);scan();
    assert(alignments.empty() && hosts.size()==2);
    right.rect={1920,0,3840,1080};fixture.insert(fixture.begin()+2,right);scan();
    assert(alignments.size()==1 && hosts.size()==3);
    setPaused(true);assert(!ownsClip && EqualRect(&clip,&desktop));
    setPaused(false);assert(ownsClip);
    std::cout<<"Saved calibration, pause, focus, rotation, layout and reconnect recovery passed.\n";
    std::cout<<"Hidden outputs blocked before presentation, after return and while paused; fitted landscape page on portrait host passed.\n";
    homes();DeleteFileW(file);
    std::cout<<"Desk geometry, shared crossings, hidden output recovery, position menus, saved edits and keyboard release passed.\n";
    std::cout<<"Windows controller fixture: independent views, first-frame handoff, saved routes, capture failure, cancelled frames and unplug passed.\n";
}
