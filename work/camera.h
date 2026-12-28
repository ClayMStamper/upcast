// Camera: your webcam across the top or bottom of every layout, with the scene in the space that's left.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
// The camera runs on its own thread (Media Foundation), so a slow or unplugged camera never holds
// up the stream. Space opens for it only once it has a picture, and closes again if it stops.
#pragma once
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <strmif.h>
#include <atomic>
#include <memory>
#pragma comment(lib,"mfplat.lib")
#pragma comment(lib,"mf.lib")
#pragma comment(lib,"mfreadwrite.lib")
#pragma comment(lib,"mfuuid.lib")
#pragma comment(lib,"strmiids.lib")
float smooth(float t);void changed();
constexpr float camSlideMs=560.f;   // turning it on or off: the layout glides to make room, or to take it back
constexpr int camHeightMin=15,camHeightMax=50,camZoomMin=100,camZoomMax=300,camTuneMin=50,camTuneMax=150;
bool camOn=false;
bool camFull=false;                     // full camera: it grows over the whole frame (not kept after closing Upcast)
bool camBlur=false;                     // blurred, for a private moment
std::wstring camLink,camName;          // the picked camera (its device path, its name); empty: the first one
bool camBottom=false;                  // where it goes: across the top, or the bottom
bool camSmooth=false;                  // quality: false, sharp (1080p at 30); true, smooth (60 frames a second)
bool camLowLight=false;                // brighter in a dim room: the camera may slow down for longer exposures
bool camMore=false;                    // the panel: more options are open
int camHeight=30;                      // percent of the frame's height
int camZoom=100,camX=0,camY=0;         // the crop: zoom percent, and where it sits (-100..100, as viewers see it)
bool camFlipH=false,camFlipV=false;
int camBright=100,camContrast=100,camColor=100;

// ---- Rules (no devices, no drawing: zoomcheck tests these) ----
struct CamMode{int w,h;float fps;bool packed;};   // packed: compressed (MJPEG)
// The camera's mode closest to what was asked: the picture size first, then widescreen, then the
// speed (never above what was asked if there's a choice), then uncompressed. -1 with no modes.
int camPickMode(const std::vector<CamMode>& modes,int lines,int fps){
    int best=-1;float bestScore=0;
    for(size_t i=0;i<modes.size();i++){
        auto& m=modes[i];if(m.w<=0||m.h<=0||m.fps<=0)continue;
        float score=-fabsf(float(m.h-lines))*(m.h<lines?120.f:100.f);           // a little bigger beats a little smaller
        score-=fabsf(float(m.w)/m.h-16/9.f)*8000;
        score-=fabsf(std::min(m.fps,float(fps))-fps)*50+std::max(0.f,m.fps-fps-1)*5;
        if(m.packed)score-=1;
        if(best<0||score>bestScore){best=int(i);bestScore=score;}
    }
    return best;
}
// The most lines this camera can do at this speed (0: none), for the hint when the two don't go together.
int camLinesAt(const std::vector<CamMode>& modes,int fps){
    int best=0;for(auto& m:modes)if(m.fps>=fps-1&&fabsf(float(m.w)/m.h-16/9.f)<.03f)best=std::max(best,m.h);
    return best;
}
// What to ask the camera for: sharp is 1080 lines at 30; smooth is 60 with the most lines it has at that speed.
struct CamWish{int lines,fps;};
CamWish camWish(bool smoothly,const std::vector<CamMode>& modes){
    if(!smoothly)return {1080,30};
    int at=camLinesAt(modes,60);
    return {at?std::min(at,1080):720,60};
}
// The part of the camera's picture that fills a box: cropped to its shape, zoomed, moved.
// x and y are directions as viewers see them, so a flipped picture still moves the way the arrow points.
D2D1_RECT_F camCrop(float sw,float sh,float bw,float bh,int zoom,int x,int y,bool flipH,bool flipV){
    if(bw<=0||bh<=0||sw<=0||sh<=0)return {0,0,sw,sh};
    float k=std::max(bw/sw,bh/sh)*std::clamp(zoom,camZoomMin,camZoomMax)/100.f,w=std::min(sw,bw/k),h=std::min(sh,bh/k);
    float ax=std::clamp(flipH?-x:x,-100,100)/200.f+.5f,ay=std::clamp(flipV?-y:y,-100,100)/200.f+.5f;
    float l=(sw-w)*ax,t=(sh-h)*ay;
    return {l,t,l+w,t+h};
}
// Brightness, contrast and color as one matrix (100% each leaves the picture as it is).
D2D1_MATRIX_5X4_F camMatrix(int bright,int contrast,int color){
    float c=contrast/100.f,s=color/100.f,add=.5f-.5f*c+(bright-100)/200.f;
    const float r=.2126f*(1-s),g=.7152f*(1-s),b=.0722f*(1-s);
    return D2D1::Matrix5x4F(c*(r+s),c*r,c*r,0, c*g,c*(g+s),c*g,0, c*b,c*b,c*(b+s),0, 0,0,0,1, add,add,add,0);
}
// The camera's share of the frame in pixels, with the line under it; open runs 0 to 1 as it slides in.
int camBandFor(int frameH,float percent,float open){return int(roundf(frameH*std::clamp(percent,float(camHeightMin),float(camHeightMax))/100.f*open));}
// The same with full camera growing it over the rest of the frame (grow runs 0 to 1).
int camTallFor(int frameH,int band,float grow){return band+int(roundf((frameH-band)*grow));}

// ---- The camera thread ----
struct CamSession{
    std::atomic<bool> quit{false},done{false};
    std::wstring link;int lines=1080,fps=30;bool steady=true;     // what was asked (set before it starts)
    std::shared_ptr<CamSession> before;                            // the one this replaces: it has to let go of the camera first
    std::mutex lock;                                               // guards everything below
    std::vector<uint8_t> px;int w=0,h=0;unsigned version=0;ULONGLONG at=0;
    float rate=0;std::vector<CamMode> modes;std::wstring name,problem;
};
struct CamDevice{std::wstring name,link;};
std::vector<CamDevice> camDevices(std::vector<com_ptr<IMFActivate>>* open=nullptr){
    std::vector<CamDevice> list;
    com_ptr<IMFAttributes> a;IMFActivate** found=nullptr;UINT32 n=0;
    if(FAILED(MFCreateAttributes(a.put(),1))||FAILED(a->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID))
       ||FAILED(MFEnumDeviceSources(a.get(),&found,&n)))return list;
    for(UINT32 i=0;i<n;i++){
        com_ptr<IMFActivate> d;d.attach(found[i]);
        auto text=[&](const GUID& key){wchar_t* s=nullptr;UINT32 len=0;std::wstring t;if(SUCCEEDED(d->GetAllocatedString(key,&s,&len))){t=s;CoTaskMemFree(s);}return t;};
        list.push_back({text(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME),text(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK)});
        if(open)open->push_back(d);
    }
    CoTaskMemFree(found);
    return list;
}
std::wstring camProblem(HRESULT hr){
    if(hr==E_ACCESSDENIED)return L"Blocked  ·  allow cameras in Windows privacy settings";
    if(hr==MF_E_HW_MFT_FAILED_START_STREAMING||hr==MF_E_VIDEO_RECORDING_DEVICE_PREEMPTED||hr==HRESULT_FROM_WIN32(ERROR_BUSY)||hr==HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION))
        return L"In use by another app  ·  close it there";
    if(hr==MF_E_VIDEO_RECORDING_DEVICE_INVALIDATED||hr==HRESULT_FROM_WIN32(ERROR_DEVICE_NOT_CONNECTED))return L"Unplugged  ·  waiting for it";
    return L"Couldn't start  ·  trying again";
}
// Opens the camera and reads pictures until told to stop. Throws when it can't, or when it's unplugged.
void camRun(CamSession& s){
    std::vector<com_ptr<IMFActivate>> open;
    auto list=camDevices(&open);
    size_t pick=list.size();
    for(size_t i=0;i<list.size();i++)if(list[i].link==s.link)pick=i;
    if(pick==list.size()){
        if(!s.link.empty())throw_hresult(HRESULT_FROM_WIN32(ERROR_DEVICE_NOT_CONNECTED));
        if(list.empty()){std::lock_guard<std::mutex> hold(s.lock);s.problem=L"No camera found";return;}
        pick=0;
    }
    com_ptr<IMFMediaSource> source;
    check_hresult(open[pick]->ActivateObject(IID_PPV_ARGS(source.put())));
    // Each cleanup holds its own reference: things below are gone by the time these run.
    struct Close{com_ptr<IMFActivate> a;com_ptr<IMFMediaSource> s;~Close(){s->Shutdown();a->ShutdownObject();}} close{open[pick],source};
    // The mode: size, speed and format the camera itself runs at.
    com_ptr<IMFPresentationDescriptor> pd;check_hresult(source->CreatePresentationDescriptor(pd.put()));
    DWORD streams=0;pd->GetStreamDescriptorCount(&streams);
    com_ptr<IMFMediaTypeHandler> handler;
    for(DWORD i=0;i<streams&&!handler;i++){
        BOOL on=FALSE;com_ptr<IMFStreamDescriptor> sd;com_ptr<IMFMediaTypeHandler> h;GUID major{};
        if(SUCCEEDED(pd->GetStreamDescriptorByIndex(i,&on,sd.put()))&&SUCCEEDED(sd->GetMediaTypeHandler(h.put()))&&SUCCEEDED(h->GetMajorType(&major))&&major==MFMediaType_Video)handler=h;
    }
    if(!handler)throw_hresult(MF_E_INVALIDMEDIATYPE);
    std::vector<CamMode> modes;std::vector<com_ptr<IMFMediaType>> types;
    DWORD count=0;handler->GetMediaTypeCount(&count);
    for(DWORD i=0;i<count;i++){
        com_ptr<IMFMediaType> t;GUID sub{};UINT32 w=0,h=0,num=0,den=0;
        if(FAILED(handler->GetMediaTypeByIndex(i,t.put()))||FAILED(t->GetGUID(MF_MT_SUBTYPE,&sub)))continue;
        MFGetAttributeSize(t.get(),MF_MT_FRAME_SIZE,&w,&h);MFGetAttributeRatio(t.get(),MF_MT_FRAME_RATE,&num,&den);
        bool packed=sub==MFVideoFormat_MJPG;
        if(!packed&&sub!=MFVideoFormat_NV12&&sub!=MFVideoFormat_YUY2&&sub!=MFVideoFormat_RGB24&&sub!=MFVideoFormat_RGB32&&sub!=MFVideoFormat_I420)continue;
        modes.push_back({int(w),int(h),den?float(num)/den:0.f,packed});types.push_back(t);
    }
    int m=camPickMode(modes,s.lines,s.fps);
    if(m>=0)check_hresult(handler->SetCurrentMediaType(types[m].get()));
    // Property 19 (auto exposure priority): 1 lets the camera slow down for longer exposures, 0 holds its speed.
    struct Exposure{com_ptr<IAMCameraControl> c;long was=0;~Exposure(){if(c)c->Set(19,was,CameraControl_Flags_Manual);}};
    std::unique_ptr<Exposure> exposure;
    if(auto control=source.try_as<IAMCameraControl>()){
        long was=0,flags=0;
        if(SUCCEEDED(control->Get(19,&was,&flags))&&SUCCEEDED(control->Set(19,s.steady?0:1,CameraControl_Flags_Manual))){exposure.reset(new Exposure{control});exposure->was=was;}
    }
    com_ptr<IMFAttributes> opts;check_hresult(MFCreateAttributes(opts.put(),2));
    opts->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING,TRUE);
    opts->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS,TRUE);
    com_ptr<IMFSourceReader> reader;check_hresult(MFCreateSourceReaderFromMediaSource(source.get(),opts.get(),reader.put()));
    auto putBack=std::move(exposure);   // runs first when this ends, while the camera is still open
    const DWORD video=(DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM;
    com_ptr<IMFMediaType> want;check_hresult(MFCreateMediaType(want.put()));
    want->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video);want->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32);
    check_hresult(reader->SetCurrentMediaType(video,nullptr,want.get()));
    UINT32 w=0,h=0;long stride=0;
    auto shape=[&]{
        com_ptr<IMFMediaType> t;check_hresult(reader->GetCurrentMediaType(video,t.put()));
        check_hresult(MFGetAttributeSize(t.get(),MF_MT_FRAME_SIZE,&w,&h));
        UINT32 v=0;stride=SUCCEEDED(t->GetUINT32(MF_MT_DEFAULT_STRIDE,&v))?long(INT32(v)):long(w*4);
    };
    shape();
    {std::lock_guard<std::mutex> hold(s.lock);s.name=list[pick].name;s.modes=modes;}
    std::vector<uint8_t> next;
    ULONGLONG since=nowMs();int frames=0;bool started=false;
    while(!s.quit){
        DWORD flags=0;com_ptr<IMFSample> sample;
        check_hresult(reader->ReadSample(video,0,nullptr,&flags,nullptr,sample.put()));
        if(flags&(MF_SOURCE_READERF_ERROR|MF_SOURCE_READERF_ENDOFSTREAM))throw_hresult(MF_E_VIDEO_RECORDING_DEVICE_INVALIDATED);
        if(flags&MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)shape();
        if(!sample)continue;
        com_ptr<IMFMediaBuffer> buf;check_hresult(sample->ConvertToContiguousBuffer(buf.put()));
        next.resize(size_t(w)*h*4);
        auto rows=[&](const BYTE* top,long pitch){for(UINT32 y=0;y<h;y++)memcpy(next.data()+size_t(y)*w*4,top+ptrdiff_t(y)*pitch,size_t(w)*4);};
        if(auto flat=buf.try_as<IMF2DBuffer>()){
            BYTE* top=nullptr;LONG pitch=0;check_hresult(flat->Lock2D(&top,&pitch));rows(top,pitch);flat->Unlock2D();
        }else{
            BYTE* p=nullptr;DWORD len=0;check_hresult(buf->Lock(&p,nullptr,&len));
            if(len>=size_t(w)*h*4)rows(stride<0?p+size_t(h-1)*size_t(-stride):p,stride);
            buf->Unlock();
        }
        ULONGLONG now=nowMs();
        if(!started){started=true;since=now;}else ++frames;   // timed from the first picture
        std::lock_guard<std::mutex> hold(s.lock);
        s.px.swap(next);s.w=int(w);s.h=int(h);s.at=now;++s.version;s.problem.clear();
        if(now-since>=2000){s.rate=frames*1000.f/(now-since);since=now;frames=0;}
    }
}
void camThread(std::shared_ptr<CamSession> s){
    try{init_apartment(apartment_type::multi_threaded);}catch(...){}
    if(s->before){for(int i=0;i<300&&!s->before->done;i++)Sleep(10);s->before=nullptr;}
    if(SUCCEEDED(MFStartup(MF_VERSION,MFSTARTUP_LITE))){
        while(!s->quit){
            std::wstring why;
            try{camRun(*s);}catch(hresult_error const& e){why=camProblem(e.code());}catch(...){why=camProblem(E_FAIL);}
            if(!why.empty()){std::lock_guard<std::mutex> hold(s->lock);s->problem=why;s->rate=0;}
            for(int i=0;i<150&&!s->quit;i++)Sleep(10);   // then try again: plugged back in, or let go by the other app
        }
        MFShutdown();
    }
    s->done=true;
}

// ---- On the stream ----
std::shared_ptr<CamSession> cam,camLast;     // the one running, and the one before it
com_ptr<ID2D1Bitmap1> camPicture;com_ptr<ID2D1Effect> camTint;
unsigned camVersion=0;int camW=0,camH=0;ULONGLONG camFrameAt=0,camStepAt=0;
float camSide=0;                             // 0 at the top, 1 at the bottom; in between while it moves across
float camOpen=0,camAlpha=1;                  // how far it has slid in; faded out behind Be right back
float camGrow=0,camHaze=0,camTall=0;         // how far it has grown to full, how blurred it is, its height in percent (eased)
com_ptr<ID2D1Effect> camSoft;
float camRate=0;std::wstring camState;std::vector<CamMode> camModes;
int camLine(){return divider==0?0:divider==1?std::max(4,W/120):std::max(2,W/240);}
bool camMoving(){return (camOpen>0&&camSide>0&&camSide<1)||(camOpen>0&&camOpen<1)||(camGrow>0&&camGrow<1)||(camOpen>0&&fabsf(camTall-camHeight)>.01f);}
// The room the scene leaves for the camera right now. Full camera grows over the scene
// instead of squeezing it, so nothing below it changes shape.
int camBand(){return camBandFor(H,camTall,smooth(camOpen));}
// That room split between the top and the bottom of the frame (it's shared while the camera moves across).
int camTop(){return int(roundf(camBand()*(1-smooth(camSide))));}
int camLow(){return camBand()-camTop();}
void camStop(){if(!cam)return;cam->quit=true;camLast=cam;cam=nullptr;}
void camTick(){
    ULONGLONG now=nowMs();
    float dt=camStepAt?std::min(100.f,float(now-camStepAt)):0;camStepAt=now;
    // On Be right back the camera itself is off, not just hidden.
    bool want=camOn&&!paused;
    auto wish=camWish(camSmooth,camModes);
    if(cam&&(!want||cam->link!=camLink||cam->lines!=wish.lines||cam->fps!=wish.fps||cam->steady==camLowLight))camStop();
    if(want&&!cam){
        cam=std::make_shared<CamSession>();
        cam->link=camLink;cam->lines=wish.lines;cam->fps=wish.fps;cam->steady=!camLowLight;cam->before=camLast;camLast=nullptr;
        camVersion=0;camFrameAt=now;
        std::thread(camThread,cam).detach();
    }
    std::wstring state=camOn?L"Starting…":L"Off";float rate=0;
    if(cam){
        std::lock_guard<std::mutex> hold(cam->lock);
        if(cam->version!=camVersion&&!cam->px.empty()){
            auto size=D2D1::SizeU(cam->w,cam->h);
            if(!camPicture||camW!=cam->w||camH!=cam->h){
                camPicture=nullptr;
                check_hresult(dc->CreateBitmap(size,nullptr,0,D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96),camPicture.put()));
                camW=cam->w;camH=cam->h;
            }
            check_hresult(camPicture->CopyFromMemory(nullptr,cam->px.data(),cam->w*4));
            camVersion=cam->version;camFrameAt=cam->at;dirty=true;
        }
        if(!cam->name.empty()&&cam->name!=camName){camName=cam->name;updatePanel();}
        if(cam->modes.size()!=camModes.size()){camModes=cam->modes;updatePanel();}
        if(!cam->problem.empty())state=cam->problem;
        else if(camVersion){state.clear();rate=cam->rate;}
    }else if(paused&&camOn)state=L"Off during Be right back";
    // A picture opens the space; it stays through short gaps (changing quality), and closes after five seconds without one.
    bool showing=camOn&&camPicture&&(paused||now-camFrameAt<5000);
    float open=std::clamp(camOpen+(showing?dt:-dt)/camSlideMs,0.f,1.f);
    float grow=std::clamp(camGrow+(camFull&&showing?dt:-dt)/camSlideMs,0.f,1.f);
    float haze=std::clamp(camHaze+(camBlur?dt:-dt)/200.f,0.f,1.f);
    if(!camPicture)haze=camBlur?1.f:0.f;          // turned on while blurred: never a sharp first moment
    float tall=camOpen<=0?float(camHeight):camTall+(camHeight-camTall)*(1-expf(-dt/90.f));
    if(fabsf(tall-camHeight)<.02f)tall=float(camHeight);
    if(grow!=camGrow||haze!=camHaze||tall!=camTall){camGrow=grow;camHaze=haze;camTall=tall;dirty=true;}
    float alpha=std::clamp(camAlpha+(paused?-dt:dt)/320.f,0.f,1.f);
    if(paused&&alpha<=0)camPicture=nullptr;     // unseen: the space closes, and opens again once the camera is running
    float side=camOpen<=0?(camBottom?1.f:0.f):std::clamp(camSide+(camBottom?dt:-dt)/camSlideMs,0.f,1.f);
    if(side!=camSide){camSide=side;dirty=true;}
    if(open!=camOpen||alpha!=camAlpha){camOpen=open;camAlpha=alpha;dirty=true;}
    if(!camOn&&camOpen<=0)camPicture=nullptr;
    if(state!=camState||roundf(rate)!=roundf(camRate)){camState=state;camRate=rate;updatePanel();}
}
void drawCamera(){
    int band=camTallFor(H,camBand(),smooth(camGrow));
    if(band<=0||!camPicture||camAlpha<=0)return;
    int line=int(roundf(camLine()*(1-smooth(camGrow)))),full=std::max(band,camBandFor(H,camTall,1));
    // While the space opens, the picture trails it: it slides in at a third of the layout's speed,
    // fades up, and settles from slightly enlarged. Closing plays the same thing backwards.
    float e=smooth(camOpen),show=camAlpha*smooth(std::min(1.f,camOpen*1.4f));
    // At the bottom it's the same, mirrored: it comes up from below, with its line on top.
    float side=smooth(camSide),y0=roundf((H-band)*side),bw=float(W),bh=float(std::max(1,full-line)),grow=1+.07f*(1-e);
    float top=(band-full)*.34f*(1-side)+(H-full-(band-full)*.34f)*side+line*side;
    D2D1_RECT_F room{0,y0,bw,y0+band};
    auto c=camCrop(float(camW),float(camH),bw,bh,camZoom,camX,camY,camFlipH,camFlipV);
    if(show<1)dc->PushLayer(D2D1::LayerParameters1(room,nullptr,D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,D2D1::IdentityMatrix(),show,nullptr,D2D1_LAYER_OPTIONS1_NONE),nullptr);
    D2D1_MATRIX_3X2_F saved;dc->GetTransform(&saved);
    dc->PushAxisAlignedClip(room,D2D1_ANTIALIAS_MODE_ALIASED);
    float kx=grow*bw/(c.right-c.left),ky=grow*bh/(c.bottom-c.top);
    dc->SetTransform(D2D1::Matrix3x2F::Translation(-(c.left+c.right)/2,-(c.top+c.bottom)/2)*D2D1::Matrix3x2F::Scale(camFlipH?-kx:kx,camFlipV?-ky:ky)
        *D2D1::Matrix3x2F::Translation(bw/2,top+bh/2)*saved);
    bool tint=camBright!=100||camContrast!=100||camColor!=100;
    if(tint&&!camTint)dc->CreateEffect(CLSID_D2D1ColorMatrix,camTint.put());
    if(camHaze>0&&!camSoft)dc->CreateEffect(CLSID_D2D1GaussianBlur,camSoft.put());
    ID2D1Effect* last=nullptr;
    if(tint&&camTint){
        camTint->SetInput(0,camPicture.get());last=camTint.get();
        camTint->SetValue(D2D1_COLORMATRIX_PROP_COLOR_MATRIX,camMatrix(camBright,camContrast,camColor));
        camTint->SetValue(D2D1_COLORMATRIX_PROP_CLAMP_OUTPUT,TRUE);
    }
    if(camHaze>0&&camSoft){   // strong enough that nothing on a screen or paper behind you can be read
        if(last)camSoft->SetInputEffect(0,last);else camSoft->SetInput(0,camPicture.get());
        camSoft->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION,std::max(.1f,(c.right-c.left)/28.f*camHaze));
        camSoft->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE,D2D1_BORDER_MODE_HARD);
        camSoft->SetValue(D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION,D2D1_GAUSSIANBLUR_OPTIMIZATION_SPEED);
        last=camSoft.get();
    }
    if(last){
        dc->DrawImage(last,D2D1::Point2F(c.left,c.top),c,D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC);
        if(camTint)camTint->SetInput(0,nullptr);
        if(camSoft)camSoft->SetInput(0,nullptr);
    }else dc->DrawBitmap(camPicture.get(),c,1.f,D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC,c);
    dc->SetTransform(saved);
    if(line){   // the line rides on the layout's edge
        ink->SetColor(D2D1::ColorF(divider==1?0x101113:0x5ef5e8));
        float at=side<.5f?y0+band-line:y0;
        dc->FillRectangle(D2D1::RectF(0,at,bw,at+line),ink.get());
    }
    dc->PopAxisAlignedClip();
    if(show<1)dc->PopLayer();
}

// ---- Panel ----
bool camLive(){return camState.empty()&&camVersion&&cam;}
std::wstring camStatus(){
    if(!camLive())return camState.empty()?L"Off":camState;
    return L"Live  ·  "+std::to_wstring(camW)+L" × "+std::to_wstring(camH)+(camRate>0?L"  ·  "+std::to_wstring(int(roundf(camRate)))+L" fps":L"");
}
std::pair<std::wstring,bool> camQualityHint(){   // the hint, and whether it's a warning
    if(!camSmooth)return {L"Most detail",false};
    if(!camModes.empty()&&!camLinesAt(camModes,60))return {L"This camera can't do 60 fps",true};
    return {L"Smoother motion",false};
}
void pickCamera(HWND owner){
    std::vector<CamDevice> list;
    std::thread([&]{try{init_apartment(apartment_type::multi_threaded);}catch(...){}if(SUCCEEDED(MFStartup(MF_VERSION,MFSTARTUP_LITE))){list=camDevices();MFShutdown();}}).join();
    HMENU menu=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING|MF_DISABLED,0,list.empty()?L"No camera found":L"Use this camera");
    for(size_t i=0;i<list.size()&&i<20;i++){
        bool now=camLink.empty()?list[i].name==camName:list[i].link==camLink;
        AppendMenuW(menu,MF_STRING|(now?MF_CHECKED:0),100+i,list[i].name.c_str());
    }
    POINT cur{};GetCursorPos(&cur);
    ModalTicker keepStreaming;
    int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,cur.x,cur.y,0,owner,nullptr);
    DestroyMenu(menu);
    if(choice>=100&&choice-100<int(list.size())){camLink=list[choice-100].link;camName=list[choice-100].name;camModes.clear();}
}
void camResetLook(){camZoom=100;camX=camY=0;camFlipH=camFlipV=false;camBright=camContrast=camColor=100;}
// Full camera and blur from their hotkeys (Ctrl+Alt+V, Ctrl+Alt+B). Full turns the camera on if it's off.
void camToggleFull(){camFull=!(camFull&&camOn);if(camFull)camOn=true;changed();}
void camToggleBlur(){camBlur=!camBlur;changed();}
void camToggle(){camOn=!camOn;if(!camOn)camFull=false;changed();}
// The sliders (ids 199, 200, 208-210): what each one sets, its range and its usual value.
struct CamSlider{int* value;int lo,hi,usual;};
CamSlider camSlider(int id){
    switch(id){
    case 199:return {&camHeight,camHeightMin,camHeightMax,30};
    case 200:return {&camZoom,camZoomMin,camZoomMax,100};
    case 208:return {&camBright,camTuneMin,camTuneMax,100};
    case 209:return {&camContrast,camTuneMin,camTuneMax,100};
    case 210:return {&camColor,camTuneMin,camTuneMax,100};
    }
    return {nullptr,0,0,0};
}
int camDragId=-1;float camSlideX=150,camSlideLen=126;   // the one being dragged; where they all are (set by the page)
void camSlide(int id,float x){
    auto s=camSlider(id);if(!s.value)return;
    float at=std::clamp((x-camSlideX)/camSlideLen,0.f,1.f);
    int v=s.lo+int(roundf(at*(s.hi-s.lo)));
    if(fabsf((v-s.usual)*camSlideLen/(s.hi-s.lo))<=4)v=s.usual;   // easy to land back on the usual value
    if(v!=*s.value){*s.value=v;changed();}
}
// Clicks on the camera's buttons and switches (ids 191-218). False when the id isn't one of them.
bool camClick(int id,HWND owner){
    switch(id){
    case 191:camToggle();return true;
    case 192:pickCamera(owner);break;
    case 193:case 194:camSmooth=id==194;break;
    case 195:case 196:camBottom=id==196;break;
    case 197:camLowLight=!camLowLight;break;
    case 198:camMore=!camMore;resizeTools();break;
    case 201:case 202:camX=std::clamp(camX+(id==201?-10:10),-100,100);break;
    case 203:case 204:camY=std::clamp(camY+(id==203?-10:10),-100,100);break;
    case 205:camX=camY=0;break;
    case 206:camFlipH=!camFlipH;break;
    case 207:camFlipV=!camFlipV;break;
    case 211:camResetLook();break;
    case 217:camToggleFull();return true;
    case 218:camToggleBlur();return true;
    default:return false;
    }
    changed();return true;
}
