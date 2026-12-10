#include "probe.hpp"
#include <d3d11_1.h>
#include <dxgi1_3.h>
#include <wrl/client.h>
#include <stdexcept>
using Microsoft::WRL::ComPtr;
struct Probe::Data {
    HWND window{};
    HANDLE wait{};
    ComPtr<ID3D11Device1> device;
    ComPtr<ID3D11DeviceContext1> dc;
    ComPtr<IDXGISwapChain2> swap;
    ComPtr<ID3D11RenderTargetView> target;
    unsigned n=0;int w{},h{};
    ~Data(){target.Reset();swap.Reset();if(wait)CloseHandle(wait);if(window)DestroyWindow(window);}
};
namespace {
void verify(HRESULT hr){if(FAILED(hr))throw std::runtime_error("Could not present the animated test pattern");}
}
Probe::Probe(HINSTANCE app,desk::Rect r):data(std::make_unique<Data>()){
    auto& s=*data;s.w=r.width();s.h=r.height();
    s.window=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOPMOST|WS_EX_TOOLWINDOW,L"EdgeMonitorOutput",L"EdgeMonitor video test",
        WS_POPUP,r.left,r.top,s.w,s.h,nullptr,nullptr,app,nullptr);
    if(!s.window) throw std::runtime_error("Could not create the video test window");
    ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> dc;
    verify(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&dc));
    D3D11_FEATURE_DATA_D3D11_OPTIONS options{};
    verify(device->CheckFeatureSupport(D3D11_FEATURE_D3D11_OPTIONS,&options,sizeof(options)));
    if(!options.ClearView) throw std::runtime_error("The graphics adapter cannot draw the reference color pattern");
    verify(device.As(&s.device));verify(dc.As(&s.dc));
    ComPtr<IDXGIDevice> dx;verify(device.As(&dx));ComPtr<IDXGIAdapter> adapter;verify(dx->GetAdapter(&adapter));
    ComPtr<IDXGIFactory2> fac;verify(adapter->GetParent(IID_PPV_ARGS(fac.GetAddressOf())));
    DXGI_SWAP_CHAIN_DESC1 desc{};desc.Width=s.w;desc.Height=s.h;desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.BufferCount=2;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.SampleDesc.Count=1;desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.Flags=DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    ComPtr<IDXGISwapChain1> chain;verify(fac->CreateSwapChainForHwnd(device.Get(),s.window,&desc,nullptr,nullptr,&chain));
    verify(chain.As(&s.swap));verify(s.swap->SetMaximumFrameLatency(1));s.wait=s.swap->GetFrameLatencyWaitableObject();
    if(!s.wait) throw std::runtime_error("No frame pacing event is available for the video test");
    ComPtr<ID3D11Texture2D> texture;verify(chain->GetBuffer(0,IID_PPV_ARGS(texture.GetAddressOf())));
    verify(device->CreateRenderTargetView(texture.Get(),nullptr,&s.target));
    SetWindowPos(s.window,HWND_TOPMOST,r.left,r.top,s.w,s.h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
}
Probe::~Probe()=default;
HANDLE Probe::event() const{return data->wait;}
void Probe::draw(){
    auto& s=*data;
    const float red[]={1,0,0,1},green[]={0,1,0,1},blue[]={0,0,1,1},white[]={1,1,1,1};
    const RECT middle{s.w/3,0,2*s.w/3,s.h},right{2*s.w/3,0,s.w,s.h};
    int x=(s.n++*11)%s.w;
    const RECT moving{x,s.h/2,std::min(x+std::max(2,s.w/30),s.w),3*s.h/4};
    s.dc->ClearRenderTargetView(s.target.Get(),red);
    s.dc->ClearView(s.target.Get(),green,&middle,1);s.dc->ClearView(s.target.Get(),blue,&right,1);
    s.dc->ClearView(s.target.Get(),white,&moving,1);
    verify(s.swap->Present(1,0));
}
