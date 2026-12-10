// Integration fixture for the Windows controller. All display changes and capture
// notifications are simulated. The Windows message/window APIs and INI storage are real.
#include "../src/app.cpp"
#include <cassert>
#include <iostream>
static std::vector<Display> fixture;
static bool failCapture=false;
std::vector<Display> displays(){return fixture;}
int extendVirtualDisplays(){return 0;}
void matchMode(const Display&,const Display&){}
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
    homes();DeleteFileW(file);
    std::cout<<"Windows controller fixture: independent views, first-frame handoff, saved routes, capture failure, cancelled frames and unplug passed.\n";
}
