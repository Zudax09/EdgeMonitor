#include "projector.hpp"
#include "layout.hpp"
#include <d3d11_4.h>
#include <dxgi1_6.h>
#include <roapi.h>
#include <winstring.h>
#include <windows.graphics.capture.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <wrl/client.h>
#include <atomic>
#include <stdexcept>
#include <sstream>
#include <iomanip>
#include <cmath>
using Microsoft::WRL::ComPtr;
namespace cap=ABI::Windows::Graphics::Capture;
namespace dx=ABI::Windows::Graphics::DirectX;
namespace fnd=ABI::Windows::Foundation;
using FrameHandler=__FITypedEventHandler_2_Windows__CGraphics__CCapture__CDirect3D11CaptureFramePool_IInspectable;

static void check(HRESULT hr,const char* call) {
    if(FAILED(hr)){std::ostringstream msg; msg<<call<<" (0x"<<std::hex<<static_cast<unsigned>(hr)<<")"; throw std::runtime_error(msg.str());}
}
template<class T> static ComPtr<T> factory(const wchar_t* name){
    HSTRING str{}; check(WindowsCreateString(name,wcslen(name),&str),"WindowsCreateString");
    ComPtr<T> result; HRESULT hr=RoGetActivationFactory(str,IID_PPV_ARGS(result.GetAddressOf()));
    WindowsDeleteString(str); check(hr,"Windows Graphics Capture activation"); return result;
}
template<class T> static void closeWinRT(ComPtr<T>& p){
    ComPtr<fnd::IClosable> closer;
    if(p && SUCCEEDED(p.As(&closer))) closer->Close();
    p.Reset();
}

template<class Handler,class Sender,UINT message> class Notify final : public Handler {
    std::atomic<ULONG> refs{1};
    HWND receiver;
    UINT id;
public:
    std::atomic<bool> pending{false};
    Notify(HWND window,UINT generation):receiver(window),id(generation){}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(iid!=__uuidof(IUnknown) && iid!=__uuidof(Handler) && iid!=__uuidof(IAgileObject)) return E_NOINTERFACE;
        *out=static_cast<Handler*>(this); AddRef(); return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return ++refs;}
    ULONG STDMETHODCALLTYPE Release() override {auto count=--refs; if(!count) delete this; return count;}
    HRESULT STDMETHODCALLTYPE Invoke(Sender*,IInspectable*) override {
        if(!pending.exchange(true) && !PostMessageW(receiver,message,id,0)) pending=false;
        return S_OK;
    }
};
using FrameNotify=Notify<FrameHandler,cap::IDirect3D11CaptureFramePool,frameAvailable>;
using CloseHandler=__FITypedEventHandler_2_Windows__CGraphics__CCapture__CGraphicsCaptureItem_IInspectable;
using CloseNotify=Notify<CloseHandler,cap::IGraphicsCaptureItem,captureClosed>;
// Windows 11 24H2 added this optional interface after the SDK headers used here.
struct SessionInterval : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_MinUpdateInterval(fnd::TimeSpan*)=0;
    virtual HRESULT STDMETHODCALLTYPE put_MinUpdateInterval(fnd::TimeSpan)=0;
};
constexpr GUID intervalId={0x67c0ea62,0x1f85,0x5061,{0x92,0x5a,0x23,0x9b,0xe0,0xac,0x09,0xcb}};

struct Projector::Impl {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain1> swap;
    ComPtr<cap::IDirect3D11CaptureFramePool> pool;
    ComPtr<cap::IGraphicsCaptureSession> session;
    ComPtr<FrameNotify> notify;
    ComPtr<cap::IGraphicsCaptureItem> item;
    EventRegistrationToken closedToken{};
    bool watching=false;
    EventRegistrationToken token{};
    bool subscribed=false, hdr=false;
    HWND output{};
    HWND controller{};
    UINT generation{};
    bool buffered=false,retryArmed=false;
    LONGLONG captureTime=0;
    HWND scaledChild{};
    int width{}, height{};
    UINT frames=0;
    bool sample=false;
    std::wstring pixels=L"Waiting for a sampled frame";
    ULONGLONG start=GetTickCount64();
    double age=-1;
    LARGE_INTEGER freq{};
    ~Impl(){
        if(retryArmed) KillTimer(controller,firstPresentTimer+generation);
        if(watching) item->remove_Closed(closedToken);
        if(subscribed) pool->remove_FrameArrived(token);
        closeWinRT(session); closeWinRT(pool);
        if(scaledChild){swap.Reset();DestroyWindow(scaledChild);}
    }
    bool submit(){
        HRESULT hr=swap->Present(0,DXGI_PRESENT_DO_NOT_WAIT);
        if(hr==DXGI_ERROR_WAS_STILL_DRAWING){
            // A static page may produce no further frame notification.
            if(!retryArmed && !SetTimer(controller,firstPresentTimer+generation,USER_TIMER_MINIMUM,nullptr))
                throw std::runtime_error("Could not schedule a presentation retry");
            retryArmed=true;
            return false;
        }
        check(hr,"Present frame");
        if(retryArmed){KillTimer(controller,firstPresentTimer+generation);retryArmed=false;}
        LARGE_INTEGER submitted{};QueryPerformanceCounter(&submitted);
        age=captureTime>0?1000.0*submitted.QuadPart/freq.QuadPart-captureTime/10000.0:-1;
        buffered=false;++frames;return true;
    }
};

Projector::Projector(HWND output,HWND controller,HMONITOR source,int width,int height,UINT id):state(std::make_shared<Impl>()){
    auto& s=*state;
    s.output=output;s.controller=controller;s.generation=id;QueryPerformanceFrequency(&s.freq);
    auto interop=factory<IGraphicsCaptureItemInterop>(L"Windows.Graphics.Capture.GraphicsCaptureItem");
    auto& item=s.item; check(interop->CreateForMonitor(source,IID_PPV_ARGS(item.GetAddressOf())),"Monitor capture");
    ABI::Windows::Graphics::SizeInt32 size{}; check(item->get_Size(&size),"Monitor pixel dimensions");
    if(size.Width<=0 || size.Height<=0) throw std::runtime_error("Empty virtual display");
    s.width=size.Width;s.height=size.Height;
    auto area=desk::fit({0,0,s.width,s.height},{0,0,width,height});
    if(area.width()!=width || area.height()!=height){
        s.scaledChild=CreateWindowExW(WS_EX_NOACTIVATE,L"STATIC",nullptr,WS_CHILD,
            area.left,area.top,area.width(),area.height(),output,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!s.scaledChild) throw std::runtime_error("Could not create the fitted page surface");
        s.output=s.scaledChild;
    }
    ComPtr<IDXGIFactory2> fac;
    check(CreateDXGIFactory1(IID_PPV_ARGS(fac.GetAddressOf())),"DXGI factory");
    HMONITOR physical=MonitorFromWindow(output,MONITOR_DEFAULTTONEAREST);
    ComPtr<IDXGIAdapter1> selected;
    for(UINT i=0;!selected;i++){
        ComPtr<IDXGIAdapter1> adapter;
        HRESULT hr=fac->EnumAdapters1(i,&adapter); if(hr==DXGI_ERROR_NOT_FOUND) break; check(hr,"EnumAdapters");
        for(UINT j=0;;j++){
            ComPtr<IDXGIOutput> o; hr=adapter->EnumOutputs(j,&o); if(hr==DXGI_ERROR_NOT_FOUND) break; check(hr,"EnumOutputs");
            DXGI_OUTPUT_DESC desc{}; check(o->GetDesc(&desc),"Output description");
            if(desc.Monitor!=physical) continue;
            selected=adapter;
            ComPtr<IDXGIOutput6> o6; DXGI_OUTPUT_DESC1 details{};
            if(SUCCEEDED(o.As(&o6)) && SUCCEEDED(o6->GetDesc1(&details)))
                s.hdr=details.ColorSpace==DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
            break;
        }
    }
    check(D3D11CreateDevice(selected.Get(),selected?D3D_DRIVER_TYPE_UNKNOWN:D3D_DRIVER_TYPE_HARDWARE,nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&s.device,nullptr,&s.context),"D3D11 device");
    ComPtr<ID3D11Multithread> threading;
    if(SUCCEEDED(s.context.As(&threading))) threading->SetMultithreadProtected(TRUE);
    ComPtr<IDXGIDevice1> gpu; check(s.device.As(&gpu),"DXGI device"); check(gpu->SetMaximumFrameLatency(1),"Frame latency");
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width=s.width; desc.Height=s.height;
    desc.Format=s.hdr?DXGI_FORMAT_R16G16B16A16_FLOAT:DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count=1; desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; desc.BufferCount=2;
    desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD; desc.Scaling=DXGI_SCALING_STRETCH; desc.AlphaMode=DXGI_ALPHA_MODE_IGNORE;
    check(fac->CreateSwapChainForHwnd(s.device.Get(),s.output,&desc,nullptr,nullptr,&s.swap),"Display swap chain");
    fac->MakeWindowAssociation(output,DXGI_MWA_NO_ALT_ENTER);
    if(s.hdr){
        ComPtr<IDXGISwapChain3> sc; check(s.swap.As(&sc),"HDR swap chain");
        check(sc->SetColorSpace1(DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709),"scRGB color space");
    }
    ComPtr<IInspectable> inspect; check(CreateDirect3D11DeviceFromDXGIDevice(gpu.Get(),&inspect),"WinRT D3D device");
    ComPtr<dx::Direct3D11::IDirect3DDevice> rtDevice; check(inspect.As(&rtDevice),"WinRT D3D interface");
    auto pools=factory<cap::IDirect3D11CaptureFramePoolStatics2>(L"Windows.Graphics.Capture.Direct3D11CaptureFramePool");
    auto format=s.hdr?dx::DirectXPixelFormat_R16G16B16A16Float:dx::DirectXPixelFormat_B8G8R8A8UIntNormalized;
    check(pools->CreateFreeThreaded(rtDevice.Get(),format,2,size,&s.pool),"Capture frame pool");
    check(s.pool->CreateCaptureSession(item.Get(),&s.session),"Capture session");
    ComPtr<cap::IGraphicsCaptureSession2> cursor;
    if(SUCCEEDED(s.session.As(&cursor))) cursor->put_IsCursorCaptureEnabled(TRUE);
    ComPtr<SessionInterval> interval;
    if(SUCCEEDED(s.session->QueryInterface(intervalId,reinterpret_cast<void**>(interval.GetAddressOf()))))
        interval->put_MinUpdateInterval({0});
    ComPtr<CloseNotify> closed;
    closed.Attach(new CloseNotify(controller,id));
    check(item->add_Closed(closed.Get(),&s.closedToken),"Capture closed notification");s.watching=true;
    s.notify.Attach(new FrameNotify(controller,id));
    check(s.pool->add_FrameArrived(s.notify.Get(),&s.token),"Capture notifications"); s.subscribed=true;
    check(s.session->StartCapture(),"Start capture");
}
Projector::~Projector()=default;
bool Projector::present(){
    auto& s=*state;
    s.notify->pending=false;
    if(s.buffered){
        if(!s.submit()) return false;
        // This callback may also have been the notification for a newer frame.
        PostMessageW(s.controller,frameAvailable,s.generation,0);
        return true;
    }
    ComPtr<cap::IDirect3D11CaptureFrame> newest;
    for(int i=0;i<2;i++){
        ComPtr<cap::IDirect3D11CaptureFrame> frame;
        check(s.pool->TryGetNextFrame(&frame),"Read capture frame");
        if(!frame) break;
        closeWinRT(newest); newest=std::move(frame);
    }
    if(!newest) return false;
    ABI::Windows::Graphics::SizeInt32 size{}; check(newest->get_ContentSize(&size),"Frame size");
    if(size.Width!=s.width || size.Height!=s.height) throw std::runtime_error("Display dimensions changed");
    ComPtr<dx::Direct3D11::IDirect3DSurface> surface; check(newest->get_Surface(&surface),"Frame surface");
    ComPtr<Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess> access;
    check(surface.As(&access),"Texture access");
    ComPtr<ID3D11Texture2D> src,dst;
    check(access->GetInterface(IID_PPV_ARGS(src.GetAddressOf())),"Frame texture");
    check(s.swap->GetBuffer(0,IID_PPV_ARGS(dst.GetAddressOf())),"Output texture");
    D3D11_TEXTURE2D_DESC captured{};src->GetDesc(&captured);
    if(captured.Width<UINT(s.width) || captured.Height<UINT(s.height) ||
       captured.Format!=(s.hdr?DXGI_FORMAT_R16G16B16A16_FLOAT:DXGI_FORMAT_B8G8R8A8_UNORM))
        throw std::runtime_error("The capture texture does not match the output mode");
    D3D11_BOX content{0,0,0,UINT(s.width),UINT(s.height),1};
    s.context->CopySubresourceRegion(dst.Get(),0,0,0,0,src.Get(),0,&content);
    if(s.sample){
        s.sample=false;
        if(s.hdr) s.pixels=L"HDR active. Exact 8-bit SDR sample comparison is unavailable.";
        else {
            D3D11_TEXTURE2D_DESC spec{};dst->GetDesc(&spec);
            spec.Width=3;spec.Height=1;spec.Usage=D3D11_USAGE_STAGING;spec.BindFlags=0;
            spec.CPUAccessFlags=D3D11_CPU_ACCESS_READ;spec.MiscFlags=0;
            ComPtr<ID3D11Texture2D> row;check(s.device->CreateTexture2D(&spec,nullptr,&row),"Create test readback");
            for(UINT i=0;i<3;i++){
                UINT x=(2*i+1)*s.width/6, y=s.height/4;
                D3D11_BOX box{x,y,0,x+1,y+1,1};
                s.context->CopySubresourceRegion(row.Get(),0,i,0,0,dst.Get(),0,&box);
            }
            D3D11_MAPPED_SUBRESOURCE mapped{};
            check(s.context->Map(row.Get(),0,D3D11_MAP_READ,0,&mapped),"Read test color samples");
            auto* bytes=static_cast<BYTE*>(mapped.pData);
            bool exact=true;
            for(int i=0;i<3;i++) for(int channel=0;channel<3;channel++)
                if(bytes[i*4+channel]!=(channel==2-i?255:0)) exact=false;
            s.context->Unmap(row.Get(),0);
            s.pixels=exact?L"All three SDR color samples matched exactly in the output buffer.":L"The output color samples differed from the reference. Check color settings or overlays.";
        }
    }
    fnd::TimeSpan stamp{};
    s.captureTime=SUCCEEDED(newest->get_SystemRelativeTime(&stamp))?stamp.Duration:0;
    closeWinRT(newest);s.buffered=true;
    if(!s.frames) ShowWindow(s.output,SW_SHOWNOACTIVATE);
    return s.submit();
}
std::wstring Projector::stats(){
    const auto& s=*state;
    std::wostringstream out;
    out<<(s.hdr?L"scRGB":L"SDR")<<L", "<<s.frames<<L" frames submitted";
    if(s.age>=0) out<<L", last capture to submit "<<std::fixed<<std::setprecision(1)<<s.age<<L" ms";
    else out<<L", capture-to-submit timing unavailable for this frame";
    return out.str();
}

unsigned Projector::frameCount() const{return state->frames;}
void Projector::samplePattern(){state->sample=true;}
std::wstring Projector::patternResult() const{return state->pixels;}
