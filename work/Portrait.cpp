// Upcast: composes a 9:16 portrait stream (coding, papers, games) for TikTok LIVE Studio.
// The app is one build unit made of modules, each a header included here in order:
//   app.h          shared state        settings.h   layout.ini       sources.h   which window is which
//   capture.h      screen capture      game.h       game windows     detect.h    page layout detection
//   desktop.h      a whole screen      camera.h     your webcam
//   drag.h         moving the windows
//   compose.h      drawing scenes      music.h      Spotify card     helper.h    Node.js helper processes
//   tiktok.h       TikTok chat         crowd.h      viewers          voice.h     text to speech
//   picks.h        avatars viewers choose in chat
//   requests.h     song requests       perf.h       timing probe     frame.h     frame loop
//   flightlog.h    upcast.log: what happened before a crash or freeze
//   panel*.h       the control panel
// This file: the viewer window, global keys, the mouse-wheel hook and startup.
#include "app.h"
#include "flightlog.h"
#include "drag.h"
#include "pomodoro.h"
#include "camera.h"
#include "settings.h"
#include "sources.h"
#include "capture.h"
#include "game.h"
#include "detect.h"
#include "compose.h"
#include "desktop.h"
#include "music.h"
#include "helper.h"
#include "tiktok.h"
#include "picks.h"
#include "crowd.h"
#include "props-art.h"
#include "props.h"
#include "voice.h"
#include "requests.h"
#include "perf.h"
#include "frame.h"
#include "panel.h"
#include "panel-fields.h"
#include "panel-ui.h"
#include "panel-draw.h"
#include "panel-input.h"

// Ask Windows once for borderless capture. Runs on a worker thread because
// the UI thread is single-threaded and must not block on an async call.
void requestBorderless(){
    std::thread([]{
        try{
            init_apartment(apartment_type::multi_threaded);
            auto op=GraphicsCaptureAccess::RequestAccessAsync(GraphicsCaptureAccessKind::Borderless);
            if(op.wait_for(std::chrono::seconds(3))!=winrt::Windows::Foundation::AsyncStatus::Completed)op.Cancel();
        }catch(...){}
    }).join();
}
// Rebuild every GPU object after a driver reset, device removal or failed present,
// instead of closing the window (which would drop the source out of TikTok LIVE Studio).
ULONGLONG recoverAt=0;
void resetGraphics(){
    flight::Stage at(L"rebuilding graphics");
    logLine(L"rebuilding graphics");
    web.unhook();editor.unhook();game.unhook();desk.unhook();gameShrink=nullptr;gameSoften=nullptr;vs.scan=nullptr;vs.rows=0;
    webTitle.clear();remembered=nullptr;invalidSince=0;
    if(dc)dc->SetTarget(nullptr);
    previous=nullptr;canvas=nullptr;lastGood=nullptr;mix=nullptr;haveLastGood=false;shown=-2;startTime=0;
    sharpener=nullptr;ink=nullptr;font=nullptr;arrowShape=nullptr;
    albumArt=nullptr;albumArtVersion=~0u;musicDrawn=~0u;
    for(auto& w:crowd)w.picture=nullptr;
    camPicture=nullptr;camTint=nullptr;camSoft=nullptr;camVersion=0;
    heartShape=nullptr;crownArt[0]=crownArt[1]=nullptr;breakShrink=breakSoften=nullptr;
    dc=nullptr;chain=nullptr;device=nullptr;
    if(ctx){ctx->ClearState();ctx->Flush();}
    ctx=nullptr;gpu=nullptr;factory2d=nullptr;
    panel=nullptr;pen=nullptr;
    init();target();dirty=true;updatePanel();
}
void askClose(bool ask){
    if(ask&&!confirmClose){DestroyWindow(output);return;}   // Settings: Ask before closing is off
    if(closeAsk==ask)return;
    closeAsk=ask;
    if(ask){
        if(!controls||!IsWindowVisible(controls)||IsIconic(controls))openPanel();
        SetForegroundWindow(controls);SetFocus(controls);
    }
    refreshMonitor();updatePanel();
}
// Shift+scroll zoom. A low-level mouse hook on its own thread (so stream rendering
// never delays the system mouse) swallows Shift+wheel over a streamed window and
// asks the viewer to zoom whatever is under the pointer.
HWND hookTarget(POINT p){
    HWND w=GetAncestor(WindowFromPoint(p),GA_ROOT);
    if(!w||!output||scene==GAME)return nullptr;   // never touch the wheel in a game
    if(scene==DESKTOP)return desk.live&&w!=controls?output:nullptr;   // anywhere but the panel
    if(w==chrome&&web.live)return w;
    if(coding(scene)&&w==pinnedEditor&&editor.live)return w;
    return nullptr;
}
LRESULT CALLBACK wheelHook(int code,WPARAM m,LPARAM l){
    if(code==HC_ACTION&&m==WM_MOUSEWHEEL&&wheelZoom&&sceneShowing&&!paused
       &&GetAsyncKeyState(VK_SHIFT)<0&&GetAsyncKeyState(VK_CONTROL)>=0&&GetAsyncKeyState(VK_MENU)>=0){
        auto* info=(MSLLHOOKSTRUCT*)l;
        if(HWND w=hookTarget(info->pt)){
            short delta=short(HIWORD(info->mouseData));
            PostMessageW(output,WM_WHEELZOOM,(WPARAM)delta,(LPARAM)w);
            return 1;
        }
    }
    return CallNextHookEx(nullptr,code,m,l);
}
void startWheelHook(){
    std::thread([]{
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        HHOOK hook=SetWindowsHookExW(WH_MOUSE_LL,wheelHook,GetModuleHandleW(nullptr),0);
        if(!hook)return;
        MSG msg;
        while(GetMessageW(&msg,nullptr,0,0)>0){}
        UnhookWindowsHookEx(hook);
    }).detach();
}
void wheelZoomAt(int delta,HWND w){
    int step=(delta>0?1:-1)*zoomStep;
    if(scene==DESKTOP){zoomTop[DESKTOP]=std::clamp(zoomTop[DESKTOP]+step,deskZoomMin,deskZoomMax);changed();return;}
    if(coding(scene)&&w==pinnedEditor){setZoom(magnification+step);changed();return;}
    if(w!=chrome)return;
    bool lower=false;
    if(!framed(scene)){
        POINT m=sourcePointer(chrome,web.sw,web.sh);
        if(m.x<0)return;
        if(scene==LC||(scene==ALGRO&&sitePanes))lower=scene==ALGRO&&algroWhole?!algroColumn:m.x>=b.right-1;
        if(focusCode)lower=true;
    }
    int& z=lower?zoomBottom[scene]:zoomTop[scene];
    z=std::clamp(z+step,zoomMin,zoomMax);
    changed();
}
void parkViewer(){
    int right=GetSystemMetrics(SM_XVIRTUALSCREEN)+GetSystemMetrics(SM_CXVIRTUALSCREEN);
    SetWindowPos(output,nullptr,right+64,GetSystemMetrics(SM_YVIRTUALSCREEN),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
}
void setViewerHidden(bool hide){
    if(hide){
        if(!viewerHidden)GetWindowRect(output,&shownRect);
        viewerHidden=true;parkViewer();
    }else if(viewerHidden){
        viewerHidden=false;
        MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromRect(&shownRect,MONITOR_DEFAULTTONEAREST),&mi);
        auto a=mi.rcWork;
        int x=std::clamp(int(shownRect.left),int(a.left),std::max(int(a.left),int(a.right-W)));
        int y=std::clamp(int(shownRect.top),int(a.top),std::max(int(a.top),int(a.bottom-H)));
        SetWindowPos(output,HWND_TOP,x,y,0,0,SWP_NOSIZE|SWP_NOACTIVATE);
    }
    monitorOpen=viewerHidden;
    resizeTools();openPanel();changed();
}
void togglePanel(){
    if(controls&&IsWindowVisible(controls)&&GetForegroundWindow()==output&&
        !IsIconic(controls)&&WindowFromPoint([](){RECT r{};GetWindowRect(controls,&r);return POINT{r.left+35,r.top+35};}())==controls)
        putPanelAway();
    else {openPanel();SetForegroundWindow(controls);}
}

LRESULT CALLBACK proc(HWND w,UINT m,WPARAM k,LPARAM l){
    try{
        if(dragMessage(w,m,k))return 0;
        if(static UINT taskbarBack=RegisterWindowMessageW(L"TaskbarCreated");m==taskbarBack&&taskbarBack){pomoTaskbarBack();return 0;}
        switch(m){
        case WM_MOUSEWHEEL:
            if(coding(scene)&&(GET_KEYSTATE_WPARAM(k)&MK_CONTROL)){
                setZoom(magnification+(GET_WHEEL_DELTA_WPARAM(k)>0?10:-10));changed();
            }
            return 0;
        case WM_RBUTTONUP:togglePanel();return 0;
        case WM_LBUTTONDOWN:{
            // A character under the mouse is picked up; anywhere else drags the window.
            RECT c{};GetClientRect(w,&c);
            float fx=GET_X_LPARAM(l)*float(W)/std::max(1L,c.right),fy=GET_Y_LPARAM(l)*float(H)/std::max(1L,c.bottom);
            if(pomoGrab(fx,fy)||grabViewer(fx,fy)||propGrab(fx,fy)){SetCapture(w);return 0;}   // the timer card and platforms move where they're dropped
            dragWindow(w);return 0;
        }
        case WM_MOUSEMOVE:{
            RECT c{};GetClientRect(w,&c);
            float fx=GET_X_LPARAM(l)*float(W)/std::max(1L,c.right),fy=GET_Y_LPARAM(l)*float(H)/std::max(1L,c.bottom);
            if(pomoHeld){pomoDrag(fx,fy);SetCursor(LoadCursor(nullptr,IDC_SIZEALL));}
            else if(heldViewer>=0){dragViewer(fx,fy);SetCursor(LoadCursor(nullptr,IDC_SIZEALL));}
            else if(propHeld){propDrag(fx,fy);SetCursor(LoadCursor(nullptr,IDC_SIZEALL));}
            else if(overViewer(fx,fy)||pomoOver(fx,fy)||propOver(fx,fy))SetCursor(LoadCursor(nullptr,IDC_HAND));
            break;
        }
        case WM_LBUTTONUP:if(pomoHeld){pomoRelease();ReleaseCapture();}if(heldViewer>=0){releaseViewer();ReleaseCapture();}if(propHeld){propRelease();ReleaseCapture();}return 0;
        case WM_CAPTURECHANGED:pomoRelease();propRelease();if(heldViewer>=0)releaseViewer();return 0;
        case WM_POMOICON:   // the timer's tray icon or its notification was clicked: open the panel on Timer
            if(LOWORD(l)==WM_LBUTTONUP||LOWORD(l)==NIN_BALLOONUSERCLICK){panelTab=6;openPanel();SetForegroundWindow(controls);changed();}
            else if(LOWORD(l)==WM_RBUTTONUP)pomoTrayMenu();
            return 0;
        case WM_KEYDOWN:
            if(k=='T'&&!(l&(1<<30))){if(!voiceOn)setVoiceOn(true);testVoice();return 0;}
            if((k=='D'||k=='G'||k=='K'||k=='N'||k=='C')&&!(l&(1<<30))){
                if(!viewersOn){viewersOn=true;restartLive();}
                if(k=='D')dropTestViewer();else if(k=='G')testGift();else if(k=='K')testLikes();else if(k=='N')testFollow();else testCommand();
                changed();return 0;
            }
            if(coding(scene)){
                bool ctrl=GetKeyState(VK_CONTROL)<0;
                if(k==VK_OEM_6||(ctrl&&(k==VK_OEM_PLUS||k==VK_ADD))){setZoom(magnification+25);changed();return 0;}
                if(k==VK_OEM_4||(ctrl&&(k==VK_OEM_MINUS||k==VK_SUBTRACT))){setZoom(magnification-25);changed();return 0;}
                if(k=='0'&&ctrl){setZoom(100);vs.side=codePan=0;changed();return 0;}
                if(k=='L'&&!(l&(1<<30))){trackRow=!trackRow;changed();return 0;}
                if(k==VK_HOME){vs.side=codePan=0;changed();return 0;}
                if(k==VK_LEFT||k==VK_RIGHT){
                    vs.side=std::clamp(vs.side+(k==VK_LEFT?-1:1)*std::max(30,2*vs.line),0,vs.maxSide);
                    changed();return 0;
                }
                if(k==VK_PRIOR||k==VK_NEXT){
                    trackRow=false;
                    codePan=std::clamp(codePan+(k==VK_PRIOR?-1:1)*std::max(48,3*vs.line),0,vs.maxDown);
                    changed();return 0;
                }
            }
            switch(k){
            case '7':case '8':case '9':
                if(!(l&(1<<30)))resizeOutput(k=='7'?0:k=='8'?80:120);
                break;
            case 'Q':if(sharpener&&!(l&(1<<30)))detail=(detail+1)%3;break;
            case '1':case '2':case '3':case '4':if(listed(int(k-'1'))){selectScene(int(k-'1'),false);changed();}return 0;
            case '6':if(listed(READ)){selectScene(READ,false);changed();}return 0;
            case '0':if(listed(STRUCTY)){selectScene(STRUCTY,false);changed();}return 0;
            case '5':
                // Toggle the Chrome scene for other tabs; it works through Auto.
                if(!(l&(1<<30))&&listed(WEB)){chromeTabs=!chromeTabs;automatic=true;if(!chromeTabs&&scene==WEB)selectScene(LC,true);resizeTools();changed();}
                return 0;
            case 'A':automatic=true;changed();return 0;
            case 'V':if(coding(scene)&&!(l&(1<<30)))pickEditor(w);return 0;
            case VK_ESCAPE:if(!(l&(1<<30)))askClose(true);return 0;
            case 'S':if(!(l&(1<<30)))togglePanel();return 0;
            case 'M':if(!(l&(1<<30)))pointerStyle=(pointerStyle+1)%3;break;
            case 'P':if(!(l&(1<<30)))phoneSafe=!phoneSafe;break;
            case 'H':if(!(l&(1<<30)))setViewerHidden(!viewerHidden);return 0;
            case VK_SPACE: if(!(l&(1<<30)))paused=!paused;break;
            case 'F':if(!(l&(1<<30)))focusCode=!focusCode;break;
            case 'R':split=45;pan=codePan=vs.side=0;focusCode=false;break;
            case VK_UP:focusCode=false;split=std::max(20,split-1);break;
            case VK_DOWN:focusCode=false;split=std::min(80,split+1);break;
            case VK_PRIOR:codePan=std::max(0,codePan-72);break;
            case VK_NEXT:codePan=std::min(std::max(web.sh,editor.sh),codePan+72);break;
            case VK_OEM_PLUS:case VK_ADD:scale(1);break;
            case VK_OEM_MINUS:case VK_SUBTRACT:scale(-1);break;
            }
            changed();return 0;
        case WM_ENDSESSION:if(k)closeFlight(L"Windows is shutting down or signing out");return 0;
        case WM_POWERBROADCAST:if(k==PBT_APMSUSPEND)logLine(L"PC going to sleep");if(k==PBT_APMRESUMEAUTOMATIC)logLine(L"PC woke up");break;
        case WM_TIMER:
            if(k==1)flight::tickAt=nowMs();
            if(k==11){retryKey();return 0;}
            if(k==2){KillTimer(w,2);savePreferences();}
            else if(IsIconic(w))pomoTick();   // minimized: nothing to draw, but the focus timer keeps time
            else{
                if(recoverAt){
                    if(nowMs()<recoverAt)return 0;
                    recoverAt=0;resetGraphics();
                }
                double started=perfTickStart();
                {flight::Stage at(L"frame");tick();}
                perfTickEnd(started);
                unsigned took=unsigned(perf_detail::perfClock()-started);
                flight::ticks++;if(took>flight::slowest)flight::slowest=took;
            }
            return 0;
        case WM_PERFDUMP:perfDump();return 0;
        // A minimized window sends a black frame to Studio, so refuse to minimize.
        case WM_SYSCOMMAND:
            if((k&0xFFF0)==SC_MINIMIZE)return 0;
            break;
        case WM_CLOSE:askClose(true);return 0;
        // Ctrl+Alt+P works from any app: instantly cover the stream with "Be right back".
        case WM_WHEELZOOM:wheelZoomAt(short(k),(HWND)l);return 0;
        case WM_HOTKEY:
            if(k==1){paused=!paused;changed();}
            if(k==2)setViewerHidden(!viewerHidden);
            if(k==4)setVoiceOn(!voiceOn);
            if(k==5)voiceSkip();
            if(k==7)camToggle();       // Ctrl+Alt+C: camera on or off
            if(k==8)camToggleFull();   // Ctrl+Alt+V: full camera
            if(k==9)camToggleBlur();   // Ctrl+Alt+B: blur it
            if(k==6)pomoTogglePressed();   // Ctrl+Alt+F: start, pause or resume the focus timer
            if(k==3){
                HWND fg=GetForegroundWindow();
                if(gameCandidate(fg)){setGame(fg);selectScene(GAME,automatic);changed();}
                else MessageBeep(MB_ICONWARNING);
            }
            return 0;
        // Clicking the hidden viewer on the taskbar (or Alt+Tab) brings up the panel and its preview.
        // Not when the panel itself passes focus here by being minimized, or it would pop straight back.
        case WM_ACTIVATE:if(viewerHidden&&LOWORD(k)!=WA_INACTIVE&&(HWND)l!=controls)openPanel();break;
        case WM_DISPLAYCHANGE:logLine(L"screens changed, now %ux%u",LOWORD(l),HIWORD(l));if(viewerHidden)parkViewer();break;
        case WM_DESTROY:pomoIconRemove();savePreferences();monitorOpen=false;refreshMonitor();if(controls)DestroyWindow(controls);PostQuitMessage(0);return 0;
        }
    }catch(hresult_error const& e){
        logFailure(L"drawing or window handling",e.code(),gpu?gpu->GetDeviceRemovedReason():S_OK);
        // Keep the window (and Studio's source) alive. Studio keeps showing the
        // last presented frame while the GPU objects are rebuilt.
        recoverAt=nowMs()+1000;
        return 0;
    }catch(...){
        logFailure(L"unexpected exception",E_FAIL,gpu?gpu->GetDeviceRemovedReason():S_OK);
        recoverAt=nowMs()+1000;
        return 0;
    }
    return DefWindowProcW(w,m,k,l);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int){
    try{
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        init_apartment(apartment_type::single_threaded);
        if(HWND old=FindWindowW(L"LCStreamPortraitV1",title)){
            ShowWindow(old,SW_RESTORE);SetForegroundWindow(old);return 0;
        }
        requestBorderless();
        loadPreferences();
        if(!prefs.empty())startFlight(prefs.substr(0,prefs.find_last_of(L'\\')));
        chrome=findBrowser(-1);
        if(chrome)selectScene(kind(chrome),true);
        WNDCLASSW wc{};
        wc.hIcon=LoadIconW(h,MAKEINTRESOURCEW(1));
        wc.lpszClassName=L"LCStreamPortraitV1";wc.hInstance=h;wc.lpfnWndProc=proc;
        wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);
        RegisterClassW(&wc);
        MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(chrome,MONITOR_DEFAULTTONEAREST),&mi);
        RECT a=mi.rcWork, c{};GetWindowRect(chrome,&c);
        int u=outputUnits(units,a);
        W=u*9;H=u*16;
        int x=c.left-a.left>a.right-c.right?a.left+16:a.right-W-16;
        output=CreateWindowExW(WS_EX_APPWINDOW,wc.lpszClassName,title,WS_POPUP|WS_MINIMIZEBOX|WS_SYSMENU,
            std::max(int(a.left),x),std::max(a.top,(a.top+a.bottom-H)/2),W,H,nullptr,nullptr,h,nullptr);
        check_bool(output!=nullptr);
        SendMessageW(output,WM_SETICON,ICON_SMALL,(LPARAM)LoadImageW(h,MAKEINTRESOURCEW(1),IMAGE_ICON,
            GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));
        int square=1;DwmSetWindowAttribute(output,33,&square,sizeof(square));
        init();target();
        ShowWindow(output,SW_SHOWNOACTIVATE);
        RegisterHotKey(output,1,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'P');
        RegisterHotKey(output,2,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'H');
        RegisterHotKey(output,3,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'G');   // capture the game in front
        RegisterHotKey(output,4,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'T');   // text to speech on/off
        RegisterHotKey(output,5,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'S');   // skip the line being read
        RegisterHotKey(output,7,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'C');   // camera on/off
        RegisterHotKey(output,8,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'V');   // full camera
        RegisterHotKey(output,9,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'B');   // blur the camera
        RegisterHotKey(output,6,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'F');   // focus timer: start, pause, resume
        if(pomo.phase)pomoIconAdd();   // a timer carried over from before the restart
        startWheelHook();
        startMusicWatcher();
        tiktokStart();
        if(!prefs.empty())loadPicks(prefs.substr(0,prefs.find_last_of(L'\\')));
        loadVoiceBlocked();
        startVoiceWatcher();
        requestsStart();
        if(viewerHidden){viewerHidden=false;setViewerHidden(true);}
        else openPanel();
        // Schedule 30 samples per second against one clock. Skip missed deadlines
        // instead of presenting a backlog after a GPU stall or modal window.
        HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
        if(!timer)timer=CreateWaitableTimerW(nullptr,FALSE,nullptr);
        LARGE_INTEGER hz{},start{};
        QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&start);
        auto arm=[&](){
            LARGE_INTEGER now{},due{};QueryPerformanceCounter(&now);
            auto elapsed=now.QuadPart-start.QuadPart;
            // The chosen frame rate (30 or 60); 60 while a viewer character is being dragged, so
            // it tracks the hand, and while the layout glides open or closed for the camera.
            long long rate=frameRate>=60||heldViewer>=0||pomoHeld||camMoving()?60:30;
            auto next=(elapsed*rate/hz.QuadPart+1)*hz.QuadPart/rate;
            due.QuadPart=-std::max(1LL,(next-elapsed)*10000000/hz.QuadPart);
            if(timer&&!SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE)){CloseHandle(timer);timer=nullptr;}
            if(!timer)SetTimer(output,1,UINT(1000/rate),nullptr);
        };
        arm();
        flight::stage=L"between frames";
        MSG msg{};
        while(msg.message!=WM_QUIT){
            DWORD result=MsgWaitForMultipleObjectsEx(timer?1:0,&timer,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            if(result==WAIT_FAILED)break;
            if(timer&&result==WAIT_OBJECT_0){
                SendMessageW(output,WM_TIMER,1,0);
                arm();
            }
            while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT)break;
                TranslateMessage(&msg);DispatchMessageW(&msg);
                // A fast mouse can fill the queue quicker than it empties (dragging a slider):
                // a frame that's due goes first, so the stream never waits for the panel.
                if(timer&&WaitForSingleObject(timer,0)==WAIT_OBJECT_0){SendMessageW(output,WM_TIMER,1,0);arm();}
            }
        }
        if(timer)CloseHandle(timer);
        web.unhook();editor.unhook();closeFlight(L"normally");return 0;
    }catch(hresult_error const& e){
        logLine(L"ERROR  could not start: 0x%08X %s",unsigned(e.code()),e.message().c_str());
        MessageBoxW(nullptr,e.message().c_str(),title,MB_OK|MB_ICONERROR);return 2;
    }
}





