// Saves one frame of the first visible window whose title contains the given text
// as a 32-bit BMP, using the same capture path as the viewer.
// Usage: grab.exe "<title text>" out.bmp
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#include <windows.h>
#include <d3d11.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>
#include <cmath>
#pragma comment(lib,"windowsapp.lib")
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"user32.lib")
using namespace winrt;
using namespace winrt::Windows::Graphics::Capture;
using namespace winrt::Windows::Graphics::DirectX;
using namespace winrt::Windows::Graphics::DirectX::Direct3D11;
using Access=::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess;
static const wchar_t* want; static HWND found{};
static void saveBmp(const wchar_t* path,const unsigned char* px,int pitch,int w,int h){
    BITMAPFILEHEADER fh{};BITMAPINFOHEADER ih{};
    ih.biSize=sizeof(ih);ih.biWidth=w;ih.biHeight=-h;ih.biPlanes=1;ih.biBitCount=32;
    fh.bfType=0x4D42;fh.bfOffBits=sizeof(fh)+sizeof(ih);fh.bfSize=fh.bfOffBits+w*h*4;
    FILE* out=_wfopen(path,L"wb");
    fwrite(&fh,sizeof(fh),1,out);fwrite(&ih,sizeof(ih),1,out);
    for(int y=0;y<h;y++)fwrite(px+y*pitch,4,w,out);
    fclose(out);
}
static HWND chromeWindow(){
    HWND fg=GetForegroundWindow();wchar_t t[1024]{};
    GetWindowTextW(fg,t,1024);
    if(wcsstr(t,L" - Google Chrome"))return fg;
    found=nullptr;
    EnumWindows([](HWND h,LPARAM)->BOOL{
        wchar_t t[1024]{};GetWindowTextW(h,t,1024);
        if(IsWindowVisible(h)&&!IsIconic(h)&&wcsstr(t,L" - Google Chrome")){found=h;return FALSE;}
        return TRUE;},0);
    return found;
}
// watch <seconds> <dir>: save a frame of Chrome each time the page settles on a new look.
static int watch(int seconds,const wchar_t* dir){
    com_ptr<ID3D11Device> d3d;com_ptr<ID3D11DeviceContext> ctx;
    check_hresult(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,d3d.put(),nullptr,ctx.put()));
    IDirect3DDevice dev{nullptr};
    check_hresult(CreateDirect3D11DeviceFromDXGIDevice(d3d.as<IDXGIDevice>().get(),reinterpret_cast<::IInspectable**>(put_abi(dev))));
    HWND cur{};GraphicsCaptureItem item{nullptr};Direct3D11CaptureFramePool pool{nullptr};GraphicsCaptureSession s{nullptr};
    std::vector<float> last,prev;int saved=0;
    ULONGLONG end=GetTickCount64()+seconds*1000ULL;
    while(GetTickCount64()<end){
        Sleep(700);
        HWND h=chromeWindow();if(!h)continue;
        if(h!=cur){
            if(s){s.Close();pool.Close();}
            cur=h;auto interop=get_activation_factory<GraphicsCaptureItem,IGraphicsCaptureItemInterop>();
            check_hresult(interop->CreateForWindow(cur,guid_of<GraphicsCaptureItem>(),put_abi(item)));
            pool=Direct3D11CaptureFramePool::CreateFreeThreaded(dev,DirectXPixelFormat::B8G8R8A8UIntNormalized,2,{4096,4096});
            s=pool.CreateCaptureSession(item);try{s.IsBorderRequired(false);}catch(...){}
            s.IsCursorCaptureEnabled(false);s.StartCapture();prev.clear();continue;
        }
        Direct3D11CaptureFrame frame{nullptr};
        while(auto f=pool.TryGetNextFrame()){if(frame)frame.Close();frame=f;}
        if(!frame)continue;
        auto sz=frame.ContentSize();
        com_ptr<ID3D11Texture2D> tex;
        check_hresult(frame.Surface().as<Access>()->GetInterface(IID_PPV_ARGS(tex.put())));
        D3D11_TEXTURE2D_DESC d{};tex->GetDesc(&d);
        d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;
        com_ptr<ID3D11Texture2D> st;check_hresult(d3d->CreateTexture2D(&d,nullptr,st.put()));
        ctx->CopyResource(st.get(),tex.get());frame.Close();
        D3D11_MAPPED_SUBRESOURCE m{};check_hresult(ctx->Map(st.get(),0,D3D11_MAP_READ,0,&m));
        auto px=(const unsigned char*)m.pData;int w=sz.Width,hh=sz.Height;
        std::vector<float> sig(64*36);
        for(int j=0;j<36;j++)for(int i=0;i<64;i++){
            auto p=px+(size_t)(j*hh/36+hh/72)*m.RowPitch+(i*w/64+w/128)*4;sig[j*64+i]=p[0]+p[1]+p[2];}
        auto diff=[&](std::vector<float>& a){if(a.size()!=sig.size())return 1e9f;float t=0;for(size_t k=0;k<sig.size();k++)t+=fabsf(a[k]-sig[k]);return t/sig.size();};
        bool stable=diff(prev)<1.5f, fresh=diff(last)>6.f;
        if(stable&&fresh){
            wchar_t path[MAX_PATH];swprintf(path,MAX_PATH,L"%s\\shot%02d.bmp",dir,saved);
            saveBmp(path,px,m.RowPitch,w,hh);
            wchar_t t[1024]{};GetWindowTextW(cur,t,1024);
            wprintf(L"shot%02d %dx%d dpi=%u %s\n",saved,w,hh,GetDpiForWindow(cur),t);fflush(stdout);
            last=sig;saved++;
        }
        prev=sig;ctx->Unmap(st.get(),0);
    }
    return 0;
}
int wmain(int argc,wchar_t**argv){
    if(argc==4&&!wcscmp(argv[1],L"watch")){
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        init_apartment(apartment_type::multi_threaded);
        return watch(_wtoi(argv[2]),argv[3]);
    }
    if(argc<3){wprintf(L"usage: grab \"title text\" out.bmp | grab watch <seconds> <dir>\n");return 2;}
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    init_apartment(apartment_type::multi_threaded);
    want=argv[1];
    EnumWindows([](HWND h,LPARAM)->BOOL{
        wchar_t t[1024]{};GetWindowTextW(h,t,1024);
        // "=Title" matches the whole title; otherwise any title containing the text.
        bool hit=want[0]==L'='?!wcscmp(t,want+1):wcsstr(t,want)!=nullptr;
        if(IsWindowVisible(h)&&!IsIconic(h)&&hit){found=h;return FALSE;}
        return TRUE;},0);
    if(!found){wprintf(L"no window with \"%s\"\n",want);return 1;}
    wchar_t t[1024]{};GetWindowTextW(found,t,1024);wprintf(L"window: %s  dpi=%u\n",t,GetDpiForWindow(found));
    com_ptr<ID3D11Device> d3d;com_ptr<ID3D11DeviceContext> ctx;
    check_hresult(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,d3d.put(),nullptr,ctx.put()));
    IDirect3DDevice dev{nullptr};
    check_hresult(CreateDirect3D11DeviceFromDXGIDevice(d3d.as<IDXGIDevice>().get(),reinterpret_cast<::IInspectable**>(put_abi(dev))));
    GraphicsCaptureItem item{nullptr};
    auto interop=get_activation_factory<GraphicsCaptureItem,IGraphicsCaptureItemInterop>();
    check_hresult(interop->CreateForWindow(found,guid_of<GraphicsCaptureItem>(),put_abi(item)));
    auto pool=Direct3D11CaptureFramePool::CreateFreeThreaded(dev,DirectXPixelFormat::B8G8R8A8UIntNormalized,2,item.Size());
    auto s=pool.CreateCaptureSession(item);
    try{s.IsBorderRequired(false);}catch(...){}
    s.IsCursorCaptureEnabled(false);
    s.StartCapture();
    Direct3D11CaptureFrame frame{nullptr};
    for(int i=0;i<100&&!frame;i++){Sleep(30);frame=pool.TryGetNextFrame();}
    if(!frame){wprintf(L"no frame\n");return 1;}
    Sleep(120);if(auto f2=pool.TryGetNextFrame()){frame.Close();frame=f2;}
    auto sz=frame.ContentSize();
    com_ptr<ID3D11Texture2D> tex;
    check_hresult(frame.Surface().as<Access>()->GetInterface(IID_PPV_ARGS(tex.put())));
    D3D11_TEXTURE2D_DESC d{};tex->GetDesc(&d);
    d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;
    com_ptr<ID3D11Texture2D> st;check_hresult(d3d->CreateTexture2D(&d,nullptr,st.put()));
    ctx->CopyResource(st.get(),tex.get());
    D3D11_MAPPED_SUBRESOURCE m{};check_hresult(ctx->Map(st.get(),0,D3D11_MAP_READ,0,&m));
    int w=sz.Width,h=sz.Height;
    BITMAPFILEHEADER fh{};BITMAPINFOHEADER ih{};
    ih.biSize=sizeof(ih);ih.biWidth=w;ih.biHeight=-h;ih.biPlanes=1;ih.biBitCount=32;
    fh.bfType=0x4D42;fh.bfOffBits=sizeof(fh)+sizeof(ih);fh.bfSize=fh.bfOffBits+w*h*4;
    FILE* out=_wfopen(argv[2],L"wb");
    fwrite(&fh,sizeof(fh),1,out);fwrite(&ih,sizeof(ih),1,out);
    for(int y=0;y<h;y++)fwrite((unsigned char*)m.pData+y*m.RowPitch,4,w,out);
    fclose(out);ctx->Unmap(st.get(),0);
    wprintf(L"saved %dx%d\n",w,h);
    frame.Close();s.Close();pool.Close();return 0;
}

