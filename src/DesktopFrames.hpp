#pragma once
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

namespace Record {
// Open only for an active recording. The adapter must own the selected
// display (often the integrated GPU, even when NVENC is encoding).
class DesktopFrames {
    struct Libraries {
        HMODULE dxgi=LoadLibraryExW(L"dxgi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        HMODULE d3d=LoadLibraryExW(L"d3d11.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        ~Libraries(){if(d3d)FreeLibrary(d3d);if(dxgi)FreeLibrary(dxgi);}
    } libs;
    template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
    Ptr<ID3D11Device> device;
    Ptr<ID3D11DeviceContext> context;
    Ptr<IDXGIOutputDuplication> output;
    Ptr<ID3D11Texture2D> staging;
    D3D11_BOX box{};
    bool valid=false;
public:
    bool pointer=false;
    bool open(int x,int y,int w,int h){
        RECT area{x,y,x+w,y+h};
        auto monitor=MonitorFromRect(&area,MONITOR_DEFAULTTONULL);
        if(!monitor||!libs.dxgi||!libs.d3d)return false;
        auto factoryFn=(decltype(&CreateDXGIFactory1))GetProcAddress(libs.dxgi,"CreateDXGIFactory1");
        auto deviceFn=(decltype(&D3D11CreateDevice))GetProcAddress(libs.d3d,"D3D11CreateDevice");
        Ptr<IDXGIFactory1> factory;
        if(!factoryFn||!deviceFn||FAILED(factoryFn(IID_PPV_ARGS(&factory))))return false;
        for(UINT i=0;;++i){
            Ptr<IDXGIAdapter1> adapter;
            if(FAILED(factory->EnumAdapters1(i,&adapter)))return false;
            for(UINT j=0;;++j){
                Ptr<IDXGIOutput> screen;
                if(FAILED(adapter->EnumOutputs(j,&screen)))break;
                DXGI_OUTPUT_DESC desc{};
                if(FAILED(screen->GetDesc(&desc))||desc.Monitor!=monitor)continue;
                auto r=desc.DesktopCoordinates;
                if(desc.Rotation!=DXGI_MODE_ROTATION_IDENTITY||x<r.left||y<r.top||
                   area.right>r.right||area.bottom>r.bottom)return false;
                box={UINT(x-r.left),UINT(y-r.top),0,UINT(area.right-r.left),UINT(area.bottom-r.top),1};
                Ptr<IDXGIOutput1> native;
                if(FAILED(screen.As(&native))||FAILED(deviceFn(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,
                   D3D11_CREATE_DEVICE_SINGLETHREADED,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context))||
                   FAILED(native->DuplicateOutput(device.Get(),&output)))return false;
                D3D11_TEXTURE2D_DESC texture{};
                texture.Width=w;texture.Height=h;texture.MipLevels=texture.ArraySize=texture.SampleDesc.Count=1;
                texture.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
                texture.Usage=D3D11_USAGE_STAGING;texture.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
                return SUCCEEDED(device->CreateTexture2D(&texture,nullptr,&staging));
            }
        }
    }
    // The destination retains the preceding frame on an idle desktop.
    bool read(void* pixels,bool& changed){
        DXGI_OUTDUPL_FRAME_INFO info{};
        Ptr<IDXGIResource> resource;
        HRESULT hr=output->AcquireNextFrame(valid?0:50,&info,&resource);
        if(hr==DXGI_ERROR_WAIT_TIMEOUT){changed=false;return valid;}
        if(FAILED(hr))return false;
        if(info.LastMouseUpdateTime.QuadPart)pointer=info.PointerPosition.Visible;
        if(!valid||info.LastPresentTime.QuadPart){
            Ptr<ID3D11Texture2D> image;
            if(FAILED(resource.As(&image))){output->ReleaseFrame();return false;}
            context->CopySubresourceRegion(staging.Get(),0,0,0,0,image.Get(),0,&box);
        }
        if(FAILED(output->ReleaseFrame()))return false;
        D3D11_MAPPED_SUBRESOURCE map{};
        if(FAILED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map)))return false;
        size_t stride=(box.right-box.left)*4;
        for(UINT y=0;y<box.bottom-box.top;y++)
            memcpy(static_cast<BYTE*>(pixels)+y*stride,static_cast<BYTE*>(map.pData)+size_t(y)*map.RowPitch,stride);
        context->Unmap(staging.Get(),0);
        valid=changed=true;
        return true;
    }
};
}
