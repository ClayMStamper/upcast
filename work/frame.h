// The frame loop: painting, fades, the per-frame tick and the output size.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
com_ptr<ID2D1Bitmap1> mix;
constexpr float fadeMs=480.f;
void paint(std::wstring msg=L""){
    ULONGLONG now=nowMs();
    int next=msg.empty()?scene:-1;
    // A change of card text (Standby -> Be right back) also fades.
    if(next!=shown||(next==-1&&msg!=status&&shown!=-2)){
        // Fade between scenes and also into/out of the Standby and Be-right-back cards.
        if(canvas&&effect!=2&&shown!=-2){
            std::swap(canvas,previous);startTime=now;
        }else{previous=nullptr;startTime=0;}
        shown=next;dirty=true;
    }
    if(!dirty&&msg==status&&!startTime)return;
    if(msg!=status)updatePanel();
    dirty=false;status=msg;
    double painting=perfPaintStart();
    buffer(canvas);
    com_ptr<ID2D1Image> view;dc->GetTarget(view.put());
    dc->SetTarget(canvas.get());dc->BeginDraw();
    dc->Clear(D2D1::ColorF(0x0d0d0d));
    if(msg==breakText)drawBreak();
    else if(!msg.empty()){
        // A quiet dark status screen, styled like Be right back (in the space the camera leaves).
        block(0x0d0d0d,0,float(H));
        int band=camBand();
        note(msg,camTop(),int((H-band)*.84f),phoneSafe?roundf(W*phoneInset):0);
    }else{
        // Lay the scene out in a narrower frame, shifted right, so every layout rule
        // (splits, crops, zoom, pointer) works unchanged inside the phone-visible area.
        // The camera works the same way: a shorter frame, shifted down when it's at the top.
        int band=camBand();
        int fullW=W,inset=phoneSafe?int(roundf(W*phoneInset)):0;
        struct Restore{int& w;int full;int& h;int tall;~Restore(){w=full;h=tall;baseXf=D2D1::Matrix3x2F::Identity();dc->SetTransform(baseXf);}} restore{W,fullW,H,H};
        if(inset||band){
            W=fullW-2*inset;H-=band;
            baseXf=D2D1::Matrix3x2F::Translation(float(inset),float(camTop()));
            dc->SetTransform(baseXf);
        }
        compose();
    }
    check_hresult(dc->EndDraw());
    float t=startTime?float(now-startTime)/fadeMs:1.f;
    if(t>=1){startTime=0;previous=nullptr;}
    ID2D1Bitmap1* finalImage=canvas.get();
    if(startTime&&previous){
        // Blend into an offscreen frame first so the sharpen pass treats every
        // frame of the fade exactly like a normal frame (no sharpness "pop" at the end).
        buffer(mix);
        dc->SetTarget(mix.get());dc->BeginDraw();
        dc->Clear(D2D1::ColorF(0x0d0d0d));
        float e=smooth(t);
        auto layer=[](ID2D1Bitmap1* pic,float offset,float opacity){
            if(opacity<=0.003f)return;
            dc->DrawBitmap(pic,D2D1::RectF(offset,0,offset+W,(float)H),opacity,D2D1_INTERPOLATION_MODE_LINEAR);
        };
        if(effect==1){
            // Glide: a short drift with a crossfade, no hard edge.
            float drift=W*.06f;
            layer(previous.get(),roundf(-drift*e),1-e);
            layer(canvas.get(),roundf(drift*(1-e)),e);
        }else{
            // Fade: the old scene fades out while the new one fades in, with a
            // gentle dip through the dark background at the midpoint.
            layer(previous.get(),0,1-e);
            layer(canvas.get(),0,e);
        }
        check_hresult(dc->EndDraw());
        finalImage=mix.get();
    }
    dc->SetTarget(view.get());dc->BeginDraw();
    dc->Clear(D2D1::ColorF(0x0d0d0d));
    if(detail&&sharpener){
        sharpener->SetInput(0,finalImage);
        sharpener->SetValue(D2D1_SHARPEN_PROP_SHARPNESS,detail==1?.28f:.52f);
        sharpener->SetValue(D2D1_SHARPEN_PROP_THRESHOLD,.035f);
        dc->DrawImage(sharpener.get());
        sharpener->SetInput(0,nullptr);
    }else dc->DrawBitmap(finalImage,D2D1::RectF(0,0,float(W),float(H)),1.f,D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
    drawCamera();   // over the scene, so it stays put while scenes fade into each other
    drawNowPlaying();
    drawPomodoro();
    drawProps();
    drawCrowd();
    drawRequestToaster();
    check_hresult(dc->EndDraw());
    {flight::Stage at(L"presenting the frame");check_hresult(chain->Present(1,0));}
    perfPaintEnd(painting);
}
void halt(){
    web.unhook();editor.unhook();webTitle.clear();remembered=nullptr;invalidSince=0;
}
void tick(){
    ULONGLONG now=nowMs();
    musicTick();
    camTick();
    pomoTick();
    tiktokTick();
    crowdTick();
    propsTick();
    voiceTick();
    requestsTick();
    static bool wasPaused=false;
    if(paused!=wasPaused){wasPaused=paused;logLine(paused?L"break screen on":L"break screen off");}
    if(paused){
        halt();game.unhook();desk.unhook();
        if(!breakSince)breakSince=now;
        static ULONGLONG second=~0ull;
        if((now-breakSince)/1000!=second){second=(now-breakSince)/1000;dirty=true;}   // the "away" clock
        paint(breakText);return;
    }
    breakSince=0;
    HWND fg=GetForegroundWindow();
    if(scene!=DESKTOP&&desk.screen){desk.unhook();deskCamX=-1;}
    // Game: follow it when it is the active window; going back to a streamed Chrome tab leaves it.
    static ULONGLONG gameSearch=0;
    if((!gameWindow||!IsWindow(gameWindow))&&!gameExe.empty()&&now>=gameSearch){gameWindow=findGame();gameSearch=now+1000;if(gameWindow)gameTitle=caption(gameWindow);}
    if(automatic&&gameWindow&&fg==gameWindow&&scene!=GAME)selectScene(GAME,true);
    if(scene==GAME){
        bool backToChrome=automatic&&fg!=gameWindow&&kind(fg)>=0&&browser(fg);
        if(!backToChrome){
            if(web.window||editor.window)halt();
            if(!gameWindow||!IsWindow(gameWindow)){game.unhook();setShowing(false);paint(gameExe.empty()?L"Game  ·  Starting soon":L"Game  ·  Starting "+gameLabel());return;}
            if(IsIconic(gameWindow)){setShowing(false);paint(L"Game  ·  Back in a moment");return;}
            static ULONGLONG since=0;
            bool ready=false;
            try{ready=game.take(gameWindow);}
            catch(hresult_error const&){game.unhook();paint(L"Reconnecting");return;}
            if(!ready){
                // No picture yet: games in exclusive full screen can't be captured.
                if(!since)since=now;
                if(now-since>1500){setShowing(false);paint(L"Game  ·  Loading");}
                return;
            }
            since=0;setShowing(true);paint();return;
        }
        chrome=fg;
    }
    // Desktop: the whole screen until another scene is picked (with Auto on, until a streamed Chrome tab is in front).
    if(scene==DESKTOP){
        bool backToChrome=automatic&&kind(fg)>=0&&browser(fg);
        if(!backToChrome){
            if(web.window||editor.window)halt();
            if(game.window)game.unhook();
            static ULONGLONG since=0;
            std::wstring status;
            if(!deskTake(status)){
                if(!status.empty()){setShowing(false);paint(status);return;}
                if(!since)since=now;
                if(now-since>1500){setShowing(false);paint(L"Desktop  ·  Loading");}
                return;
            }
            since=0;setShowing(true);paint();return;
        }
        chrome=fg;
    }
    if(game.window)game.unhook();
    // Auto follows any streamable window; Readest + VS Code follows whichever paper you click into.
    if(fg!=chrome&&(automatic||scene==READ)){int fk=kind(fg);if((automatic?fk>=0:fk==READ)&&browser(fg))chrome=fg;}
    if(!chrome||!IsWindowVisible(chrome)||IsIconic(chrome)||(!automatic&&kind(chrome)!=scene)){
        chrome=findBrowser(automatic?-1:scene);
    }
    int current=chrome?kind(chrome):-1;
    if(automatic&&current>=0&&current!=scene)selectScene(current,true);
    if(current!=scene||!chrome){
        halt();setShowing(false);paint(automatic?L"Standby":waitingText(scene));return;
    }
    auto t=caption(chrome);
    if(chrome!=remembered||t!=webTitle){
        // Same window, new tab or problem: keep the capture session (restarting it
        // flickers the feed) and only drop frames during the short settle time below.
        bool sameWindow=chrome==remembered&&web.window==chrome;
        if(!sameWindow)halt();
        if(!browser(chrome)){halt();chrome=nullptr;setShowing(false);paint(L"Standby");return;}
        remembered=chrome;webTitle=t;changedAt=now;dirty=true;
    }
    // Give Chrome time to replace the previous tab surface before starting a fresh session.
    if(now-changedAt<130)return;
    // A capture that keeps failing is retried less and less often (0.5 s up to 8 s), not 7 times a second.
    static ULONGLONG retryAt=0;static unsigned failures=0;
    if(now<retryAt)return;
    bool ready=false;
    try{flight::Stage at(L"reading the browser");ready=web.take(chrome,framed(scene)?nullptr:detectLayout);}
    catch(hresult_error const& e){
        web.unhook();editor.unhook();changedAt=now;paint(L"Reconnecting");
        retryAt=now+std::min(8000u,500u<<std::min(failures++,4u));
        logFailure(L"browser capture",e.code(),gpu->GetDeviceRemovedReason());
        return;
    }
    // Windows drops new frames while earlier ones wait to be read, so when no more arrive the frame
    // that was refused can be an old one. A new capture hands over the page as it is now. Only while
    // frames have stopped, spaced out up to 16 s apart.
    static ULONGLONG lostAt=0,againAt=0,againGap=0;static unsigned agains=0,seen=0;
    if(!ready){
        if(!invalidSince){invalidSince=now;lostAt=0;againGap=2000;againAt=now+againGap;seen=web.frames;}
        if(now-invalidSince>500){
            if(!lostAt){lostAt=now;agains=0;logLine(L"Loading: %s page can't be read (%dx%d, %u frames from this capture)",names[scene],web.sw,web.sh,web.frames);}
            if(editor.window)editor.unhook();
            setShowing(true);paint(L"Loading");
        }
        if(now>=againAt){
            if(web.frames==seen){web.unhook();agains++;againGap=std::min<ULONGLONG>(againGap*2,16000);}
            seen=web.frames;againAt=now+againGap;
        }
        return;
    }
    if(lostAt&&invalidSince)logLine(L"page back after %llu ms and %u new captures",now-lostAt,agains);
    lostAt=0;failures=0;invalidSince=0;setShowing(true);
    bool bound=coding(scene)&&allowedEditor();
    static bool lastBinding=false;
    if(bound!=lastBinding){lastBinding=bound;updatePanel();dirty=true;}
    if(coding(scene)&&bound){
        static ULONGLONG retry=0;
        if(now>=retry){
            try{editor.take(pinnedEditor);}
            catch(hresult_error const&){editor.unhook();retry=now+850;updatePanel();dirty=true;}
        }
    }else if(editor.window){editor.unhook();dirty=true;}
    static bool wasLive=false;
    if(editor.live!=wasLive){wasLive=editor.live;updatePanel();dirty=true;}
    if(caption(chrome)!=webTitle||kind(chrome)!=scene){halt();setShowing(false);paint(L"Standby");return;}
    static POINT prior{-1,-1};POINT p{};
    if(GetCursorPos(&p)&&(p.x!=prior.x||p.y!=prior.y)){prior=p;dirty=true;}
    paint();
}


int outputUnits(int requested,RECT a){
    return requested?std::clamp(requested,35,120):
        std::clamp(std::min(int(a.bottom-a.top-32)/16,int(a.right-a.left-32)/9),35,120);
}
void resizeOutput(int requested){
    RECT rect{};GetWindowRect(output,&rect);
    MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(output,MONITOR_DEFAULTTONEAREST),&mi);
    auto a=mi.rcWork;
    units=requested;
    int u=outputUnits(units,a);
    if(W==u*9)return;
    W=u*9;H=u*16;
    if(viewerHidden){
        rect=shownRect;
        GetMonitorInfoW(MonitorFromRect(&rect,MONITOR_DEFAULTTONEAREST),&mi);a=mi.rcWork;
        int x=std::max(a.left,std::min(rect.left,a.right-W)),y=std::max(a.top,std::min(rect.top,a.bottom-H));
        shownRect={x,y,x+W,y+H};
        SetWindowPos(output,nullptr,0,0,W,H,SWP_NOZORDER|SWP_NOMOVE|SWP_NOACTIVATE);
    }else SetWindowPos(output,nullptr,std::max(a.left,std::min(rect.left,a.right-W)),
        std::max(a.top,std::min(rect.top,a.bottom-H)),W,H,SWP_NOZORDER);
    dc->SetTarget(nullptr);previous=nullptr;canvas=nullptr;lastGood=nullptr;mix=nullptr;haveLastGood=false;shown=-2;startTime=0;structyHeld.bitmap=nullptr;structyHeld.live=false;
    check_hresult(chain->ResizeBuffers(0,W,H,DXGI_FORMAT_UNKNOWN,0));
    target();dirty=true;refreshMonitor();
}
void scale(int dir){resizeOutput(std::clamp(W/9+dir*5,35,120));}
// A separate top-level window keeps controls out of a window-only capture.
int panelW=panelBase,panelH=748;
constexpr int musicRow=39;   // height of the Spotify row at the bottom  // height of the Chrome tabs row
constexpr int viewersRow=106; // viewers On/Off, username + test drop, status line
constexpr int zoomRow=166;   // height of the Zoom row (split scenes only)
HTHUMBNAIL monitorThumb{};
bool monitorOpen=false;
void setZoom(int percent){
    magnification=std::clamp(percent,100,400);
    dirty=true;updatePanel();
}
void dragMagnifier(float x){
    setZoom(100+5*int(round((x-66)*60/220.f)));
}
