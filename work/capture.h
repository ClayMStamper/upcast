// Capture: Direct3D / Direct2D setup and the Windows Graphics Capture feeds (Chrome or Readest, VS Code).
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
void init(){
    check_hresult(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        nullptr,0,D3D11_SDK_VERSION,gpu.put(),nullptr,ctx.put()));
    auto dx=gpu.as<IDXGIDevice>();
    check_hresult(CreateDirect3D11DeviceFromDXGIDevice(dx.get(),reinterpret_cast<::IInspectable**>(put_abi(device))));
    com_ptr<IDXGIAdapter> adapter;
    check_hresult(dx->GetAdapter(adapter.put()));
    com_ptr<IDXGIFactory2> factory;
    check_hresult(adapter->GetParent(IID_PPV_ARGS(factory.put())));
    DXGI_SWAP_CHAIN_DESC1 d{};
    d.Width=W; d.Height=H; d.BufferCount=2; d.SampleDesc.Count=1;
    d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
    d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; d.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    DXGI_ADAPTER_DESC card{};LARGE_INTEGER driver{};
    adapter->GetDesc(&card);adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice),&driver);
    logLine(L"graphics: %s, driver %u.%u.%u.%u",card.Description,HIWORD(driver.HighPart),LOWORD(driver.HighPart),HIWORD(driver.LowPart),LOWORD(driver.LowPart));
    check_hresult(factory->CreateSwapChainForHwnd(gpu.get(),output,&d,nullptr,nullptr,chain.put()));
    factory->MakeWindowAssociation(output,DXGI_MWA_NO_ALT_ENTER);
    com_ptr<ID2D1Device> paint;
    check_hresult(D2D1CreateDevice(dx.get(),nullptr,paint.put()));
    check_hresult(paint->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,dc.put()));
    dc->SetDpi(96,96);
    // Grayscale text: ClearType's colored edges are for LCD screens and turn into
    // soft, tinted edges once the stream is video-encoded.
    dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    if(FAILED(dc->CreateEffect(CLSID_D2D1Sharpen,sharpener.put())))detail=0;
    check_hresult(dc->CreateSolidColorBrush(D2D1::ColorF(0xffffff),ink.put()));
    com_ptr<IDWriteFactory> dw;
    check_hresult(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(dw.put())));
    check_hresult(dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,26,L"en-us",font.put()));
    font->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    font->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    writing=dw;
    check_hresult(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory2d.put()));
    com_ptr<ID2D1Factory> own;
    dc->GetFactory(own.put());
    check_hresult(own->CreatePathGeometry(arrowShape.put()));
    com_ptr<ID2D1GeometrySink> path;
    check_hresult(arrowShape->Open(path.put()));
    path->BeginFigure({0,0},D2D1_FIGURE_BEGIN_FILLED);
    D2D1_POINT_2F points[]={{1,18},{5.6f,13.5f},{9,21},{12.5f,19.4f},{9,12},{15.3f,12}};
    path->AddLines(points,6);
    path->EndFigure(D2D1_FIGURE_END_CLOSED);
    check_hresult(path->Close());
}
void target(){
    com_ptr<IDXGISurface> surface;
    check_hresult(chain->GetBuffer(0,IID_PPV_ARGS(surface.put())));
    auto options=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET|D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE));
    com_ptr<ID2D1Bitmap1> dest;
    check_hresult(dc->CreateBitmapFromDxgiSurface(surface.get(),&options,dest.put()));
    dc->SetTarget(dest.get());
}
struct Feed {
const wchar_t* name=L"feed";   // for upcast.log
HWND window{};
int capacityX=0,capacityY=0,textureX=0,textureY=0,sw=0,sh=0;
bool live=false;
ULONGLONG opened=0;
unsigned fresh=0;   // new frames taken (perf.txt reports them per second)
unsigned frames=0;  // frames Windows has handed over since this capture started
com_ptr<ID3D11Texture2D> sample, picture;
com_ptr<ID2D1Bitmap1> bitmap;

GraphicsCaptureItem item{nullptr};
GraphicsCaptureSession session{nullptr};
Direct3D11CaptureFramePool pool{nullptr};
HMONITOR screen{};   // a whole monitor (the Desktop scene) instead of a window
void capture(HWND h){window=h;
    flight::Stage at(L"starting a window capture");
    logLine(L"%s capture: starting",name);
    auto interop=get_activation_factory<GraphicsCaptureItem,IGraphicsCaptureItemInterop>();
    check_hresult(interop->CreateForWindow(window,guid_of<GraphicsCaptureItem>(),put_abi(item)));
    start();
}
void captureScreen(HMONITOR m){screen=m;
    flight::Stage at(L"starting a screen capture");
    logLine(L"%s capture: starting",name);
    auto interop=get_activation_factory<GraphicsCaptureItem,IGraphicsCaptureItemInterop>();
    check_hresult(interop->CreateForMonitor(m,guid_of<GraphicsCaptureItem>(),put_abi(item)));
    start();
}
void start(){
    auto size=item.Size(); sw=size.Width; sh=size.Height;
    capacityX=capacity(sw);capacityY=capacity(sh);
    pool=Direct3D11CaptureFramePool::CreateFreeThreaded(device,pixelType,2,{capacityX,capacityY});
    session=pool.CreateCaptureSession(item);
    // Keep pointer pixels out of header detection. Composite a legible pointer after cropping.
    // A whole screen keeps Windows' own pointer in the picture (its real shape: arrow, text beam, hand).
    session.IsCursorCaptureEnabled(screen!=nullptr);
    // Hide the colored "being captured" outline Windows draws around Chrome and VS Code.
    try{session.IsBorderRequired(false);}catch(...){}
    // Windows hands over at most about 60 updates a second unless asked. On a fast screen those
    // don't line up with Upcast's own 60 fps clock and frames go missing. (Windows 11 24H2 and later.)
    try{session.MinUpdateInterval(std::chrono::milliseconds(4));}catch(...){}
    session.StartCapture();
    opened=nowMs();frames=0;
    logLine(L"%s capture: started, %dx%d",name,sw,sh);
}
void unhook(){
    flight::Stage at(L"stopping a capture");
    bool was=session!=nullptr;
    if(was)logLine(L"%s capture: stopping after %u frames",name,frames);
    if(session){try{session.Close();}catch(hresult_error const&){}session=nullptr;}
    if(pool){try{pool.Close();}catch(hresult_error const&){}pool=nullptr;}
    item=nullptr; bitmap=nullptr;picture=nullptr;sample=nullptr;live=false;window=nullptr;screen=nullptr;
    if(was)logLine(L"%s capture: stopped",name);
}
void buffers(){
    bitmap=nullptr;picture=nullptr;sample=nullptr;
    textureX=capacityX;textureY=capacityY;
    D3D11_TEXTURE2D_DESC d{};
    d.Width=textureX;d.Height=textureY;d.SampleDesc.Count=1; d.MipLevels=d.ArraySize=1;
    d.Format=DXGI_FORMAT_B8G8R8A8_UNORM; d.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    check_hresult(gpu->CreateTexture2D(&d,nullptr,picture.put()));
    auto props=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE,D2D1::PixelFormat(d.Format,D2D1_ALPHA_MODE_IGNORE));
    check_hresult(dc->CreateBitmapFromDxgiSurface(picture.as<IDXGISurface>().get(),&props,bitmap.put()));
    d.Height=std::min(d.Height,(UINT)sampleRows); d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0; d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    check_hresult(gpu->CreateTexture2D(&d,nullptr,sample.put()));
}
    bool take(HWND h,bool(*accept)(ID3D11Texture2D*)=nullptr){
        if(window!=h||screen){unhook();if(h)capture(h);}
        if(!h)return false;
        return next(accept);
    }
    bool takeScreen(HMONITOR m){
        if(screen!=m||window){unhook();if(m)captureScreen(m);}
        if(!m)return false;
        return next(nullptr);
    }
    bool next(bool(*accept)(ID3D11Texture2D*)){
        auto frame=pool.TryGetNextFrame();
        if(!frame){
            if(opened&&nowMs()-opened>2500){logLine(L"%s capture: no picture in 2.5 s",name);unhook();}
            return live;
        }
        opened=0;++frames;
        // Consume the newest of the two buffers, even when Chrome runs at 144 Hz.
        if(auto newer=pool.TryGetNextFrame()){frame.Close();frame=std::move(newer);}
        auto sz=frame.ContentSize();
        if(sz.Width>capacityX||sz.Height>capacityY){
            frame.Close();
            capacityX=std::max(capacityX,capacity(sz.Width));
            capacityY=std::max(capacityY,capacity(sz.Height));
            pool.Recreate(device,pixelType,2,{capacityX,capacityY});
            return live;
        }
        if(sz.Width<200||sz.Height<180){frame.Close();dirty|=live;live=false;return false;}
        if(!picture||textureX!=capacityX||textureY!=capacityY)buffers();
        com_ptr<ID3D11Texture2D> tex;
        check_hresult(frame.Surface().as<Access>()->GetInterface(IID_PPV_ARGS(tex.put())));
        sw=sz.Width;sh=sz.Height;
        live=!accept||accept(tex.get());
        if(live){
            D3D11_BOX region{0,0,0,(UINT)sw,(UINT)sh,1};
            ctx->CopySubresourceRegion(picture.get(),0,0,0,0,tex.get(),0,&region);
            dirty=true;++fresh;
        }
        frame.Close();
        return live;
    }
};
Feed web{L"browser"},editor{L"VS Code"};
