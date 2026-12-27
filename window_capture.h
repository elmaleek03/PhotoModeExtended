#pragma once
#include <future>
#include <filesystem>
namespace photoCapture {
struct Result {
    const char* message;
    HRESULT code=S_OK;
    int width=0,height=0;
};
bool encode(const std::filesystem::path&,BYTE*,int,int,int);
Result run(HWND,std::filesystem::path) noexcept;
}
#ifdef CAPTURE_IMPLEMENTATION
#include <gdiplus.h>
#include <d3d11.h>
#include <dwmapi.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <future>
#pragma comment(lib,"windowsapp.lib")
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dwmapi.lib")

namespace photoCapture {
using namespace winrt::Windows::Graphics::Capture;
using namespace winrt::Windows::Graphics::DirectX;
using namespace winrt::Windows::Graphics::DirectX::Direct3D11;
using winrt::check_hresult;
using winrt::com_ptr;

inline bool blank(const BYTE* pixels,UINT pitch,int width,int height) {
    // Ignore alpha and row padding. Borders must not make a white client look valid.
    for(int y=0;y<height;y++) {
        auto row=pixels+size_t(y)*pitch;
        for(int x=0;x<width;x++) {
            auto p=row+4*x;
            if(p[0]!=pixels[0]||p[1]!=pixels[1]||p[2]!=pixels[2]) return false;
        }
    }
    return true;
}
bool encode(const std::filesystem::path& file,BYTE* data,int pitch,int w,int h) {
    if(blank(data,pitch,w,h)) return false;
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok) return false;
    bool saved=false;
    {
        Gdiplus::Bitmap image(w,h,pitch,PixelFormat32bppRGB,data);
        const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        saved=image.Save(file.c_str(),&png)==Gdiplus::Ok;
    }
    Gdiplus::GdiplusShutdown(token);
    return saved;
}
inline Result readWindow(HWND window,const std::filesystem::path& path) {
    if(!GraphicsCaptureSession::IsSupported()) return {"Windows capture unsupported",E_NOTIMPL};
    auto item=winrt::get_activation_factory<GraphicsCaptureItem,IGraphicsCaptureItemInterop>();
    GraphicsCaptureItem target{nullptr};
    check_hresult(item->CreateForWindow(window,winrt::guid_of<GraphicsCaptureItem>(),winrt::put_abi(target)));
    com_ptr<ID3D11Device> gpu;
    com_ptr<ID3D11DeviceContext> ctx;
    check_hresult(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        nullptr,0,D3D11_SDK_VERSION,gpu.put(),nullptr,ctx.put()));
    winrt::com_ptr<IInspectable> wrapped;
    check_hresult(CreateDirect3D11DeviceFromDXGIDevice(gpu.as<IDXGIDevice>().get(),wrapped.put()));
    auto pool=Direct3D11CaptureFramePool::CreateFreeThreaded(wrapped.as<IDirect3DDevice>(),
        DirectXPixelFormat::B8G8R8A8UIntNormalized,2,target.Size());
    auto session=pool.CreateCaptureSession(target);
    if(session.try_as<IGraphicsCaptureSession2>()) session.IsCursorCaptureEnabled(false);
    session.StartCapture();
    const auto deadline=GetTickCount64()+3000;
    bool sawBlank=false;
    while(GetTickCount64()<deadline) {
        if(window!=GetForegroundWindow()||IsIconic(window)) return {"Capture cancelled: focus changed",E_ABORT};
        auto frame=pool.TryGetNextFrame();
        if(!frame) {Sleep(8);continue;}
        auto access=frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        com_ptr<ID3D11Texture2D> source;
        check_hresult(access->GetInterface(__uuidof(ID3D11Texture2D),source.put_void()));
        D3D11_TEXTURE2D_DESC desc{};source->GetDesc(&desc);
        RECT client{},bounds{};POINT origin{};
        if(!GetClientRect(window,&client)||!ClientToScreen(window,&origin)||client.right<=0||client.bottom<=0)
            return {"Game window unavailable",E_FAIL};
        auto size=frame.ContentSize();
        int w=size.Width,h=size.Height,x=0,y=0;
        if(w<=0||h<=0||UINT(w)>desc.Width||UINT(h)>desc.Height) continue;
        if(SUCCEEDED(DwmGetWindowAttribute(window,DWMWA_EXTENDED_FRAME_BOUNDS,&bounds,sizeof bounds)) &&
           bounds.right-bounds.left==w && bounds.bottom-bounds.top==h) {
            x=origin.x-bounds.left;y=origin.y-bounds.top;
            if(x<0||y<0||x+client.right>w||y+client.bottom>h) continue;
            w=client.right;h=client.bottom;
        }
        desc.Width=w;desc.Height=h;desc.Usage=D3D11_USAGE_STAGING;
        desc.BindFlags=0;desc.MiscFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        com_ptr<ID3D11Texture2D> staging;
        check_hresult(gpu->CreateTexture2D(&desc,nullptr,staging.put()));
        D3D11_BOX region{UINT(x),UINT(y),0,UINT(x+w),UINT(y+h),1};
        ctx->CopySubresourceRegion(staging.get(),0,0,0,0,source.get(),0,&region);
        D3D11_MAPPED_SUBRESOURCE map{};
        check_hresult(ctx->Map(staging.get(),0,D3D11_MAP_READ,0,&map));
        auto data=static_cast<BYTE*>(map.pData);
        if(blank(data,map.RowPitch,w,h)) {
            ctx->Unmap(staging.get(),0);sawBlank=true;Sleep(20);continue;
        }
        bool ok=encode(path,data,int(map.RowPitch),w,h);
        ctx->Unmap(staging.get(),0);
        if(!ok) return {"Could not save PNG",E_FAIL};
        return {"PNG saved",S_OK,w,h};
    }
    return {sawBlank?"Blank frames rejected":"No game frame received",HRESULT_FROM_WIN32(ERROR_TIMEOUT)};
}
Result run(HWND window,std::filesystem::path path) noexcept {
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);
        struct Apartment { ~Apartment(){winrt::uninit_apartment();} } apartment;
        return readWindow(window,path);
    } catch(const winrt::hresult_error& e) {return {"Windows capture failed",e.code()};}
      catch(...) {return {"Capture failed",E_FAIL};}
}
}
#endif
