#include "displays.hpp"
#include <cmath>
#include <cwctype>
#include <stdexcept>
#include <map>
#include <setupapi.h>
#include <algorithm>
#include <filesystem>

std::wstring winError(DWORD code) {
    wchar_t* msg=nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER|FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,code,0,reinterpret_cast<wchar_t*>(&msg),0,nullptr);
    std::wstring text=msg?msg:L"Windows error"; LocalFree(msg);
    return text+L" ("+std::to_wstring(code)+L")";
}
std::wstring moduleDirectory(){
    std::wstring p(32768,0); DWORD n=GetModuleFileNameW(nullptr,p.data(),p.size());
    p.resize(n); return std::filesystem::path(p).parent_path().wstring();
}
static bool managedAdapter(const std::wstring& path){
    if(path.empty()) return false;
    HDEVINFO list=SetupDiCreateDeviceInfoList(nullptr,nullptr);
    if(list==INVALID_HANDLE_VALUE) return false;
    SP_DEVICE_INTERFACE_DATA iface{sizeof(iface)};
    SP_DEVINFO_DATA node{sizeof(node)};
    bool managed=false;
    if(SetupDiOpenDeviceInterfaceW(list,path.c_str(),0,&iface)){
        DWORD bytes=0;
        SetupDiGetDeviceInterfaceDetailW(list,&iface,nullptr,0,&bytes,nullptr);
        std::vector<BYTE> buf(bytes);
        if(bytes>=sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)){
            auto* detail=reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buf.data());
            detail->cbSize=sizeof(*detail);
            if(SetupDiGetDeviceInterfaceDetailW(list,&iface,detail,bytes,nullptr,&node)){
                wchar_t ids[2048]{};
                if(SetupDiGetDeviceRegistryPropertyW(list,&node,SPDRP_HARDWAREID,nullptr,reinterpret_cast<BYTE*>(ids),sizeof(ids)-sizeof(wchar_t),nullptr))
                    for(const wchar_t* id=ids;*id;id+=wcslen(id)+1)
                        if(!_wcsicmp(id,L"Root\\MttVDD") || !_wcsicmp(id,L"MttVDD")) managed=true;
            }
        }
    }
    SetupDiDestroyDeviceInfoList(list);
    return managed;
}
struct Target {std::wstring name,key,connector; double rate=0; bool managed=false,clone=false;};
static std::map<std::wstring,Target> targets(){
    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    for(;;){
        UINT32 np=0,nm=0;
        if(GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&np,&nm)!=ERROR_SUCCESS) return {};
        paths.resize(np); modes.resize(nm);
        auto result=QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&np,paths.data(),&nm,modes.data(),nullptr);
        if(result==ERROR_INSUFFICIENT_BUFFER) continue;
        if(result!=ERROR_SUCCESS) return {};
        paths.resize(np); break;
    }
    std::map<std::wstring,Target> out;
    for(const auto& path:paths){
        DISPLAYCONFIG_SOURCE_DEVICE_NAME src{};
        src.header={DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,sizeof(src),path.sourceInfo.adapterId,path.sourceInfo.id};
        DISPLAYCONFIG_TARGET_DEVICE_NAME dst{};
        dst.header={DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME,sizeof(dst),path.targetInfo.adapterId,path.targetInfo.id};
        DISPLAYCONFIG_ADAPTER_NAME adapter{};
        adapter.header={DISPLAYCONFIG_DEVICE_INFO_GET_ADAPTER_NAME,sizeof(adapter),path.targetInfo.adapterId,0};
        if(DisplayConfigGetDeviceInfo(&src.header) || DisplayConfigGetDeviceInfo(&dst.header)) continue;
        DisplayConfigGetDeviceInfo(&adapter.header);
        auto rate=path.targetInfo.refreshRate;
        if(!rate.Numerator && path.targetInfo.modeInfoIdx<modes.size()){
            const auto& m=modes[path.targetInfo.modeInfoIdx];
            if(m.infoType==DISPLAYCONFIG_MODE_INFO_TYPE_TARGET) rate=m.targetMode.targetVideoSignalInfo.vSyncFreq;
        }
        std::wstring key=dst.monitorDevicePath;
        if(key.empty()) key=std::wstring(adapter.adapterDevicePath)+L"@"+std::to_wstring(dst.connectorInstance);
        const auto connector=std::wstring(adapter.adapterDevicePath)+L"@"+std::to_wstring(path.targetInfo.id);
        if(auto prior=out.find(src.viewGdiDeviceName);prior!=out.end()){
            prior->second.managed=false;prior->second.clone=true;continue;
        }
        out[src.viewGdiDeviceName]={dst.monitorFriendlyDeviceName,key,connector,rate.Denominator?double(rate.Numerator)/rate.Denominator:0,managedAdapter(adapter.adapterDevicePath)};
    }
    return out;
}
struct EnumState {const std::map<std::wstring,Target>& info; std::vector<Display> result;};
static BOOL CALLBACK collect(HMONITOR hm,HDC,LPRECT,LPARAM data){
    auto& state=*reinterpret_cast<EnumState*>(data);
    MONITORINFOEXW mi{}; mi.cbSize=sizeof(mi);
    if(!GetMonitorInfoW(hm,&mi)) return TRUE;
    Display d; d.device=mi.szDevice; d.monitor=hm;
    d.rect={mi.rcMonitor.left,mi.rcMonitor.top,mi.rcMonitor.right,mi.rcMonitor.bottom};
    d.primary=mi.dwFlags&MONITORINFOF_PRIMARY;
    auto found=state.info.find(d.device);
    if(found!=state.info.end()){d.key=found->second.key; d.name=found->second.name; d.hz=found->second.rate;d.virt=found->second.managed;}
    // DisplayConfig identifies the output. GDI supplies the adapter's driver description.
    for(DWORD i=0;;i++){
        DISPLAY_DEVICEW a{}; a.cb=sizeof(a);
        if(!EnumDisplayDevicesW(nullptr,i,&a,0)) break;
        if(d.device!=a.DeviceName) continue;
        std::wstring hw=a.DeviceID; std::transform(hw.begin(),hw.end(),hw.begin(),::towlower);
        d.virt=d.virt || hw.find(L"mttvdd")!=hw.npos || _wcsicmp(a.DeviceString,L"Virtual Display Driver")==0;
        break;
    }
    if(found!=state.info.end() && found->second.clone) d.virt=false;
    if(d.virt && found!=state.info.end()) d.key=found->second.connector;
    if(d.key.empty()) d.key=d.device;
    if(d.name.empty()) d.name=d.device;
    DEVMODEW mode{}; mode.dmSize=sizeof(mode);
    if(d.hz<=0 && EnumDisplaySettingsW(d.device.c_str(),ENUM_CURRENT_SETTINGS,&mode)) d.hz=mode.dmDisplayFrequency;
    state.result.push_back(d); return TRUE;
}
std::vector<Display> displays(){
    auto info=targets(); EnumState data{info,{}};
    EnumDisplayMonitors(nullptr,nullptr,collect,reinterpret_cast<LPARAM>(&data));
    std::sort(data.result.begin(),data.result.end(),[](const auto& a,const auto& b){return a.key<b.key;});
    return data.result;
}
// Attach only dormant outputs from the bundled adapter. Preserve all active Windows paths.
int extendVirtualDisplays(){
    std::vector<std::wstring> detached;
    for(DWORD i=0;;i++){
        DISPLAY_DEVICEW d{};d.cb=sizeof(d);
        if(!EnumDisplayDevicesW(nullptr,i,&d,0)) break;
        std::wstring id=d.DeviceID;
        std::transform(id.begin(),id.end(),id.begin(),::towlower);
        if(!(d.StateFlags&DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) &&
           (id.find(L"mttvdd")!=id.npos || !_wcsicmp(d.DeviceString,L"Virtual Display Driver")))
            detached.emplace_back(d.DeviceName);
    }
    int added=0;
    for(auto& name:detached){
        auto ds=displays();if(ds.empty()) continue;
        auto edge=std::max_element(ds.begin(),ds.end(),[](auto& a,auto& b){return a.rect.right<b.rect.right;});
        DEVMODEW mode{};mode.dmSize=sizeof(mode);
        if(!EnumDisplaySettingsW(name.c_str(),ENUM_REGISTRY_SETTINGS,&mode) || !mode.dmPelsWidth || !mode.dmPelsHeight){
            mode={};mode.dmSize=sizeof(mode);
            if(!EnumDisplaySettingsW(name.c_str(),0,&mode)) continue;
        }
        mode.dmPosition={edge->rect.right,edge->rect.top};
        mode.dmFields=DM_POSITION|DM_PELSWIDTH|DM_PELSHEIGHT;
        if(ChangeDisplaySettingsExW(name.c_str(),&mode,nullptr,CDS_TEST,nullptr)==DISP_CHANGE_SUCCESSFUL &&
           ChangeDisplaySettingsExW(name.c_str(),&mode,nullptr,CDS_UPDATEREGISTRY,nullptr)==DISP_CHANGE_SUCCESSFUL) ++added;
    }
    return added;
}
// DEVMODE reports integer rates. Ask CCD for the host fraction when two modes have the same integer label.
static void matchFraction(const std::wstring& device,double hz){
    UINT32 np=0,nm=0;
    if(GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&np,&nm)!=ERROR_SUCCESS) return;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(np);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(nm);
    if(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&np,paths.data(),&nm,modes.data(),nullptr)!=ERROR_SUCCESS) return;
    for(UINT32 i=0;i<np;i++){
        auto& path=paths[i];
        DISPLAYCONFIG_SOURCE_DEVICE_NAME src{};
        src.header={DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,sizeof(src),path.sourceInfo.adapterId,path.sourceInfo.id};
        if(DisplayConfigGetDeviceInfo(&src.header) || src.viewGdiDeviceName!=device) continue;
        auto current=path.targetInfo.refreshRate;
        if(current.Denominator && refreshMatches(double(current.Numerator)/current.Denominator,hz)) return;
        path.targetInfo.modeInfoIdx=DISPLAYCONFIG_PATH_MODE_IDX_INVALID;
        path.targetInfo.refreshRate={UINT32(std::llround(hz*10000.0)),10000};
        path.targetInfo.scanLineOrdering=DISPLAYCONFIG_SCANLINE_ORDERING_UNSPECIFIED;
        auto flags=SDC_USE_SUPPLIED_DISPLAY_CONFIG;
        if(SetDisplayConfig(np,paths.data(),nm,modes.data(),flags|SDC_VALIDATE)==ERROR_SUCCESS)
            SetDisplayConfig(np,paths.data(),nm,modes.data(),flags|SDC_APPLY);
        return;
    }
}
void matchMode(const Display& src,const Display& host){
    if(!src.virt || host.virt) throw std::runtime_error("Invalid display pairing");
    if(src.rect.width()==host.rect.width() && src.rect.height()==host.rect.height() && refreshMatches(src.hz,host.hz)) return;
    DEVMODEW current{}; current.dmSize=sizeof(current);
    if(!EnumDisplaySettingsW(src.device.c_str(),ENUM_CURRENT_SETTINGS,&current)) throw std::runtime_error("Cannot read virtual mode");
    DEVMODEW best{}; double delta=2.1;
    for(DWORD i=0;;i++){
        DEVMODEW m{}; m.dmSize=sizeof(m); if(!EnumDisplaySettingsW(src.device.c_str(),i,&m)) break;
        if(int(m.dmPelsWidth)!=host.rect.width() || int(m.dmPelsHeight)!=host.rect.height() || m.dmBitsPerPel!=32) continue;
        double diff=std::abs(double(m.dmDisplayFrequency)-host.hz);
        if(diff<delta){best=m; delta=diff;}
    }
    if(delta>1.1) throw std::runtime_error("No matching pixel size and refresh rate. Add the panel mode to the virtual driver settings.");
    current.dmPelsWidth=best.dmPelsWidth; current.dmPelsHeight=best.dmPelsHeight;
    current.dmDisplayFrequency=best.dmDisplayFrequency; current.dmBitsPerPel=32;
    current.dmFields=DM_PELSWIDTH|DM_PELSHEIGHT|DM_DISPLAYFREQUENCY|DM_BITSPERPEL;
    if(ChangeDisplaySettingsExW(src.device.c_str(),&current,nullptr,CDS_TEST,nullptr)!=DISP_CHANGE_SUCCESSFUL ||
       ChangeDisplaySettingsExW(src.device.c_str(),&current,nullptr,0,nullptr)!=DISP_CHANGE_SUCCESSFUL)
        throw std::runtime_error("Windows declined the requested virtual display mode");
    matchFraction(src.device,host.hz);
}
