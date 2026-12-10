#include "displays.hpp"
#include <setupapi.h>
#include <newdev.h>
#include <devguid.h>
#include <shlobj.h>
#include <filesystem>
#include <fstream>
#include <set>
#include <cmath>
#include <sstream>
namespace fs=std::filesystem;
namespace {
constexpr wchar_t hardware[]=L"Root\\MttVDD\0";
struct Set {
    HDEVINFO h=INVALID_HANDLE_VALUE;
    ~Set(){if(h!=INVALID_HANDLE_VALUE) SetupDiDestroyDeviceInfoList(h);}
};
void demand(BOOL okay,const wchar_t* step){
    if(!okay){DWORD error=GetLastError();throw std::wstring(step)+L"\n"+winError(error);}
}
bool present(){
    Set set{SetupDiGetClassDevsW(&GUID_DEVCLASS_DISPLAY,nullptr,nullptr,DIGCF_PRESENT)};
    demand(set.h!=INVALID_HANDLE_VALUE,L"Read display adapters");
    SP_DEVINFO_DATA dev{sizeof(dev)};
    for(DWORD i=0;SetupDiEnumDeviceInfo(set.h,i,&dev);i++){
        wchar_t ids[2048]{};
        if(SetupDiGetDeviceRegistryPropertyW(set.h,&dev,SPDRP_HARDWAREID,nullptr,
            reinterpret_cast<BYTE*>(ids),sizeof(ids)-sizeof(wchar_t),nullptr)){
            for(auto p=ids;*p;p+=wcslen(p)+1) if(!_wcsicmp(p,hardware)) return true;
        }
    }
    return false;
}
fs::path configDir(){
    wchar_t path[32768]{}; DWORD size=sizeof(path);
    if(RegGetValueW(HKEY_LOCAL_MACHINE,L"SOFTWARE\\MikeTheTech\\VirtualDisplayDriver",L"VDDPATH",
        RRF_RT_REG_SZ,nullptr,path,&size)==ERROR_SUCCESS && *path) return path;
    return L"C:\\VirtualDisplayDriver";
}
void writeModes(const fs::path& file){
    const auto templatePath=fs::path(moduleDirectory())/L"driver"/L"vdd_settings.xml";
    std::ifstream input(templatePath, std::ios::binary);
    if(!input) throw std::runtime_error("Cannot read the bundled virtual display settings");
    std::string xml((std::istreambuf_iterator<char>(input)), {});
    auto replaceContents=[&](const std::string& tag,const std::string& content){
        auto open=xml.find("<"+tag+">");
        if(open==std::string::npos) throw std::runtime_error("Incomplete bundled display settings");
        open+=tag.size()+2;
        auto close=xml.find("</"+tag+">",open);
        if(close==std::string::npos) throw std::runtime_error("Incomplete bundled display settings");
        xml.replace(open,close-open,content);
    };
    // This driver version computes its pixel clock with a 32-bit intermediate.
    // A fractional numerator such as 165003 can overflow even at 1080p.
    std::set<std::tuple<int,int,int>> modes={{1920,1080,60},{1080,1920,60}};
    std::tuple<int,int,int> preferred{1920,1080,60};
    for(const auto& d:displays()) if(!d.virt){
        int w=d.rect.width(),h=d.rect.height(),rate=d.hz>1?int(std::lround(d.hz)):60;
        modes.emplace(w,h,rate);
        modes.emplace(h,w,rate);
        if(d.primary) preferred={w,h,rate};
    }
    std::ostringstream list;
    auto append=[&](const auto& mode){
        auto [w,h,rate]=mode;
        list<<"\n<resolution><width>"<<w<<"</width><height>"<<h<<"</height><refresh_rate>"
            <<rate<<"</refresh_rate></resolution>";
    };
    append(preferred);
    modes.erase(preferred);
    for(const auto& mode:modes) append(mode);
    replaceContents("count","3");
    replaceContents("global","");
    replaceContents("resolutions",list.str());
    std::ofstream out(file,std::ios::binary);
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out<<xml;
    out.close();
}
void install(){
    if(present()) throw std::wstring(L"The virtual display driver is already installed. In Windows Display Settings, extend its displays, then choose Rescan in EdgeMonitor. Existing driver settings were preserved.");
    auto inf=fs::path(moduleDirectory())/L"driver"/L"MttVDD.inf";
    if(!fs::exists(inf)) throw std::wstring(L"Extract the whole ZIP before starting EdgeMonitor. The driver folder is missing.");
    auto dir=configDir(); fs::create_directories(dir);
    auto config=dir/L"vdd_settings.xml"; bool created=false, registered=false;
    Set set{SetupDiCreateDeviceInfoList(&GUID_DEVCLASS_DISPLAY,nullptr)};
    demand(set.h!=INVALID_HANDLE_VALUE,L"Open display installation");
    SP_DEVINFO_DATA dev{sizeof(dev)};
    try{
        if(!fs::exists(config)){
            // Reserve a new file atomically. Never truncate a pre-existing configuration.
            HANDLE h=CreateFileW(config.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
            demand(h!=INVALID_HANDLE_VALUE,L"Create virtual mode configuration"); CloseHandle(h); created=true;
            writeModes(config);
        }
        demand(SetupDiCreateDeviceInfoW(set.h,L"Display",&GUID_DEVCLASS_DISPLAY,nullptr,nullptr,DICD_GENERATE_ID,&dev),L"Create virtual display adapter");
        demand(SetupDiSetDeviceRegistryPropertyW(set.h,&dev,SPDRP_HARDWAREID,reinterpret_cast<const BYTE*>(hardware),sizeof(hardware)),L"Set virtual adapter hardware ID");
        demand(SetupDiCallClassInstaller(DIF_REGISTERDEVICE,set.h,&dev),L"Register virtual display adapter"); registered=true;
        BOOL reboot=FALSE;
        demand(UpdateDriverForPlugAndPlayDevicesW(nullptr,hardware,inf.c_str(),0,&reboot),L"Windows could not install the signed display driver");
        if(!reboot) extendVirtualDisplays();
        MessageBoxW(nullptr,reboot?L"Windows requests a restart. Run EdgeMonitor again after restarting.":L"Virtual display driver installed. EdgeMonitor will rescan. If Windows asks, choose Extend for the new displays.",L"EdgeMonitor",MB_OK);
    }catch(...){
        if(registered) SetupDiCallClassInstaller(DIF_REMOVE,set.h,&dev);
        if(created) {std::error_code ec;fs::remove(config,ec);}
        throw;
    }
}
}
bool virtualDriverInstalled(){return present();}
int driverSetup(){
    try{install();return 0;}
    catch(const std::wstring& error){MessageBoxW(nullptr,error.c_str(),L"EdgeMonitor setup",MB_ICONINFORMATION);}
    catch(const std::exception& error){MessageBoxA(nullptr,error.what(),"EdgeMonitor setup",MB_ICONERROR);}
    return 1;
}
