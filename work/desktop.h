// Desktop scene: a whole screen on stream.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
// The screen goes across the frame like a game: at 100% all of it shows, with a blurred copy
// filling the space above and below; zoomed in, a part of it shows, bigger, and the view
// follows the mouse. It moves only once the mouse nears the view's edge, and then eases,
// so viewers aren't swung around by every small movement.
// The pointer is Windows' own, in the picture, so it looks and moves exactly as on your screen.
// Upcast's own windows (the viewer and the panel) are covered on stream: a capture of the
// screen that shows the stream would show itself again and again inside itself.
Feed desk{L"screen"};
float deskAimX=-1,deskAimY=-1,deskCamX=-1,deskCamY=-1;   // the view's center in screen pixels: where it's headed, where it is
float deskMouseX=-1,deskMouseY=-1;                        // the mouse in screen pixels, -1 when it's on another screen
ULONGLONG deskCamAt=0;

// ---- Layout (no drawing: zoomcheck tests these) ----
struct DeskView{float w,h;};   // the part of the screen on stream, in screen pixels
DeskView deskView(float sw,float sh,int zoom,int frameW,int frameH){
    float z=std::clamp(zoom,deskZoomMin,deskZoomMax)/100.f;
    float w=sw/z;
    return {w,std::min(sh,w*frameH/frameW)};
}
// The view's center along one side: unchanged while the mouse is in the middle of the view,
// moved just enough to keep it a fifth of the view from the edge, and never past the screen.
float deskFollow(float center,float mouse,float span,float full){
    if(span>=full-.5f)return full/2;
    float margin=span*.2f,low=center-span/2+margin,high=center+span/2-margin;
    if(mouse>=0){if(mouse<low)center-=low-mouse;else if(mouse>high)center+=mouse-high;}
    return std::clamp(center,span/2,full-span/2);
}
// How far the view eases toward where it's headed in dt milliseconds (a time constant of 110 ms).
float deskEase(float dt){return 1.f-expf(-std::max(0.f,dt)/110.f);}
// Percent of the screen's width on stream at this zoom.
int deskShownWidth(int zoom){return int(roundf(100.f*deskZoomMin/std::clamp(zoom,deskZoomMin,deskZoomMax)));}

// ---- Screens ----
struct Screen{HMONITOR handle;std::wstring name;RECT rect;bool main;};
std::vector<Screen> screens(){
    std::vector<Screen> list;
    EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR m,HDC,LPRECT,LPARAM p)->BOOL{
        MONITORINFOEXW mi{};mi.cbSize=sizeof(mi);
        if(GetMonitorInfoW(m,&mi))reinterpret_cast<std::vector<Screen>*>(p)->push_back({m,mi.szDevice,mi.rcMonitor,(mi.dwFlags&MONITORINFOF_PRIMARY)!=0});
        return TRUE;
    },(LPARAM)&list);
    return list;
}
// The screen picked in the panel; the main one when none was picked or it's unplugged.
Screen deskScreenNow(){
    auto list=screens();
    for(auto& s:list)if(!deskScreen.empty()&&s.name==deskScreen)return s;
    for(auto& s:list)if(s.main)return s;
    return list.empty()?Screen{nullptr,L"",{},true}:list[0];
}
std::wstring screenLabel(const Screen& s,int number){
    return L"Screen "+std::to_wstring(number)+L"  ·  "+std::to_wstring(s.rect.right-s.rect.left)+L" × "+std::to_wstring(s.rect.bottom-s.rect.top)+(s.main?L"  ·  main":L"");
}
std::wstring deskScreenLabel(){
    auto list=screens();auto now=deskScreenNow();
    for(size_t i=0;i<list.size();i++)if(list[i].handle==now.handle)return screenLabel(list[i],int(i+1));
    return L"Screen";
}
void pickScreen(HWND owner){
    auto list=screens();
    HMENU menu=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING|MF_DISABLED,0,L"Show this screen");
    auto now=deskScreenNow();
    for(size_t i=0;i<list.size()&&i<16;i++)
        AppendMenuW(menu,MF_STRING|(list[i].handle==now.handle?MF_CHECKED:0),100+i,screenLabel(list[i],int(i+1)).c_str());
    POINT cur{};GetCursorPos(&cur);
    ModalTicker keepStreaming;
    int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,cur.x,cur.y,0,owner,nullptr);
    DestroyMenu(menu);
    if(choice>=100&&choice-100<(int)list.size()){deskScreen=list[choice-100].main?L"":list[choice-100].name;desk.unhook();deskCamX=-1;}
    dirty=true;updatePanel();
}

// ---- Each frame ----
// Takes the newest picture of the screen and moves the view. False with no picture yet;
// status is set when viewers should see a line about it.
bool deskTake(std::wstring& status){
    auto s=deskScreenNow();
    if(!s.handle){status=L"Desktop  ·  No screen";return false;}
    bool ready=false;
    try{ready=desk.takeScreen(s.handle);}
    catch(hresult_error const&){desk.unhook();status=L"Reconnecting";return false;}
    if(!ready)return false;
    float sw=float(desk.sw),sh=float(desk.sh);
    float mw=float(std::max(1L,s.rect.right-s.rect.left)),mh=float(std::max(1L,s.rect.bottom-s.rect.top));
    // The mouse, in the capture's pixels (the same as the screen's, unless it's scaled).
    float mx=-1,my=-1;
    CURSORINFO ci{sizeof(ci)};
    if(GetCursorInfo(&ci)&&(ci.flags&CURSOR_SHOWING)&&PtInRect(&s.rect,ci.ptScreenPos)){
        mx=(ci.ptScreenPos.x-s.rect.left)*sw/mw;my=(ci.ptScreenPos.y-s.rect.top)*sh/mh;
    }
    if(mx!=deskMouseX||my!=deskMouseY){deskMouseX=mx;deskMouseY=my;dirty=true;}
    // The frame's width as compose() will see it (phone-safe mode narrows it).
    int fw=phoneSafe?W-2*int(roundf(W*phoneInset)):W;
    auto v=deskView(sw,sh,zoomTop[DESKTOP],fw,H-camBand());   // below the camera, when it's on
    ULONGLONG now=nowMs();
    if(deskCamX<0){   // a fresh start: centered on the mouse, no easing in
        deskAimX=deskCamX=deskFollow(mx>=0?mx:sw/2,mx,v.w,sw);
        deskAimY=deskCamY=deskFollow(my>=0?my:sh/2,my,v.h,sh);
        deskCamAt=now;dirty=true;
    }
    deskAimX=deskFollow(deskAimX,mx,v.w,sw);deskAimY=deskFollow(deskAimY,my,v.h,sh);
    float k=deskEase(float(now-deskCamAt));deskCamAt=now;
    float x=deskCamX+(deskAimX-deskCamX)*k,y=deskCamY+(deskAimY-deskCamY)*k;
    if(fabsf(deskAimX-x)<.3f)x=deskAimX;
    if(fabsf(deskAimY-y)<.3f)y=deskAimY;
    if(x!=deskCamX||y!=deskCamY){deskCamX=x;deskCamY=y;dirty=true;}
    return true;
}

// A window of this app, in the frame's coordinates (empty when hidden or off this screen).
D2D1_RECT_F deskCover(HWND h,const RECT& screen,float sw,float sh,float x,float y,float k,float top){
    D2D1_RECT_F none{0,0,0,0};
    if(!h||!IsWindowVisible(h)||IsIconic(h))return none;
    RECT r{};
    if(FAILED(DwmGetWindowAttribute(h,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof(r)))&&!GetWindowRect(h,&r))return none;
    RECT on{};if(!IntersectRect(&on,&r,&screen))return none;
    float ax=sw/float(screen.right-screen.left),ay=sh/float(screen.bottom-screen.top);
    return {((on.left-screen.left)*ax-x)*k,top+((on.top-screen.top)*ay-y)*k,((on.right-screen.left)*ax-x)*k,top+((on.bottom-screen.top)*ay-y)*k};
}
void composeDesktop(){
    if(!desk.live||!desk.bitmap)return;
    float sw=float(desk.sw),sh=float(desk.sh);
    auto v=deskView(sw,sh,zoomTop[DESKTOP],W,H);
    float cx=deskCamX<0?sw/2:deskCamX,cy=deskCamY<0?sh/2:deskCamY;
    float x=std::clamp(cx-v.w/2,0.f,sw-v.w),y=std::clamp(cy-v.h/2,0.f,sh-v.h);
    float shownH=roundf(W*v.h/v.w),top=roundf((H-shownH)/2),k=W/v.w;
    if(shownH<H-1&&deskBlur)blurFill(desk);
    dc->DrawBitmap(desk.bitmap.get(),D2D1::RectF(0,top,float(W),top+shownH),1.f,D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC,D2D1::RectF(x,y,x+v.w,y+v.h));
    // Cover the viewer and the panel, so the stream doesn't show itself inside itself.
    auto s=deskScreenNow();
    dc->PushAxisAlignedClip(D2D1::RectF(0,top,float(W),top+shownH),D2D1_ANTIALIAS_MODE_ALIASED);
    for(HWND h:{output,controls}){
        auto r=deskCover(h,s.rect,sw,sh,x,y,k,top);
        if(r.right-r.left<1||r.bottom-r.top<1)continue;
        float rad=std::min(16.f*W/1080.f,std::min(r.right-r.left,r.bottom-r.top)/4);
        ink->SetColor(D2D1::ColorF(0x161618));
        dc->FillRoundedRectangle(D2D1::RoundedRect(r,rad,rad),ink.get());
        ink->SetColor(D2D1::ColorF(0x2a2a2e));
        dc->DrawRoundedRectangle(D2D1::RoundedRect(r,rad,rad),ink.get(),std::max(1.f,W/540.f));
    }
    dc->PopAxisAlignedClip();
    // The pointer is Windows' own, captured with the screen: no drawn one on top.
}
