// Control panel input: what is under the mouse, clicks, keys, dragging, and opening the panel.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
int hit(float x,float y){
    if(closeAsk){
        auto c=closeCard();
        if(y>=c.y+closeH-52&&y<=c.y+closeH-20){
            if(x>=c.x+20&&x<=c.x+150)return 91;
            if(x>=c.x+162&&x<=c.x+292)return 90;
        }
        return x>=c.x&&x<=c.x+closeW&&y>=c.y&&y<=c.y+closeH?-2:-1;   // -2: on the card, does nothing
    }
    if(y<headerH)return hitHeader(x,y);
    if(overToast(x,y))return 92;   // the note covers what's under it
    if(x>panelBase)return -1;
    return hitPage(x,y);
}
void moveSplit(float x){
    split=std::clamp((int)round((x-uiL-4)*100/(uiW-8)),20,80);
    focusCode=false;changed();
}
// Putting the panel away minimizes it, so it stays in Upcast's taskbar previews and can be
// found again. Only an active panel hands focus on; otherwise focus stays where it is.
void putPanelAway(){ShowWindow(controls,GetForegroundWindow()==controls?SW_MINIMIZE:SW_SHOWMINNOACTIVE);}
LRESULT CALLBACK panelProc(HWND w,UINT m,WPARAM k,LPARAM l){
    static bool wasMinimized=false;
    if(dragMessage(w,m,k))return 0;
    float x=GET_X_LPARAM(l)/ui,y=GET_Y_LPARAM(l)/ui;
    int id=hit(x,y);
    switch(m){
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps{};BeginPaint(w,&ps);
        try{renderPanel(w);}catch(...){pen=nullptr;panel=nullptr;}
        EndPaint(w,&ps);
        return 0;
    }
    case WM_CLOSE:askClose(true);return 0;
    case WM_SIZE:   // back from the taskbar: the page may have changed height while it was down
        if(k==SIZE_MINIMIZED)wasMinimized=true;
        else if(wasMinimized){wasMinimized=false;resizeTools();updatePanel();}
        return 0;
    case WM_MOUSEWHEEL:
        if(coding(scene)&&(GET_KEYSTATE_WPARAM(k)&MK_CONTROL))SendMessageW(output,m,k,l);
        return 0;
    case WM_KEYDOWN:
        if(closeAsk){if(k==VK_ESCAPE)askClose(false);return 0;}
        if(coding(scene)&&(k=='L'||k==VK_OEM_4||k==VK_OEM_6||k==VK_HOME||
            (GetKeyState(VK_CONTROL)<0&&(k=='0'||k==VK_ADD||k==VK_SUBTRACT||k==VK_OEM_PLUS||k==VK_OEM_MINUS))))
            SendMessageW(output,m,k,l);
        else if((k>='1'&&k<='6')||(k=='0'&&GetKeyState(VK_CONTROL)>=0)||k=='A'||k=='V'||k=='H'||k=='D'||k=='G'||k=='K'||k=='N'||k=='C'||k=='T')SendMessageW(output,m,k,l);
        else if(k==VK_TAB){   // Tab and Shift+Tab step through the pages, Settings last
            int order[]={0,7,1,4,2,5,6,3},i=0;while(order[i]!=panelTab)i++;
            panelTab=order[(i+(GetKeyState(VK_SHIFT)<0?7:1))%8];resizeTools();changed();
        }
        else if(k==VK_DELETE&&panelTab==4&&viewersPage==1&&propSel)propRemove(propSel);
        else if(k==VK_ESCAPE||k=='S')putPanelAway();
        else if(k==VK_LEFT||k==VK_UP||k==VK_DOWN||k==VK_RIGHT){
            focusCode=false;split=std::clamp(split+(k==VK_LEFT||k==VK_UP?-1:1),20,80);changed();
        }else if(k=='F'||k=='R'||k=='M'||k=='P'||k==VK_SPACE)SendMessageW(output,m,k,l);
        return 0;
    case WM_MOUSELEAVE:hover=-1;updatePanel();return 0;
    case WM_MOUSEMOVE:{
        if(draggingPreview){
            if(pomoHeld)pomoDrag((x-previewX)*W/previewW,(y-previewTop())*H/previewH);
            else if(propHeld)propDrag((x-previewX)*W/previewW,(y-previewTop())*H/previewH);
            else dragViewer((x-previewX)*W/previewW,(y-previewTop())*H/previewH);
            SetCursor(LoadCursor(nullptr,IDC_SIZEALL));return 0;
        }
        if(monitorOpen&&id<0&&!closeAsk){
            float top=float(previewTop());
            if(x>=previewX&&x<previewX+previewW&&y>=top&&y<top+previewH&&(overViewer((x-previewX)*W/previewW,(y-top)*H/previewH)||pomoOver((x-previewX)*W/previewW,(y-top)*H/previewH)||propOver((x-previewX)*W/previewW,(y-top)*H/previewH))){
                SetCursor(LoadCursor(nullptr,IDC_HAND));return 0;
            }
        }
        if(dragZoom){dragMagnifier(x);changed();return 0;}
        if(dragVolume){dragVoiceVolume(x);return 0;}
        if(dragCrowd){dragViewersMax(x);return 0;}
        if(propHeld){propDrag((x-propMapX)*W/propMapW,(y-propMapY)*H/propMapH);SetCursor(LoadCursor(nullptr,IDC_SIZEALL));return 0;}
        if(camDragId>=0){camSlide(camDragId,x);return 0;}
        if(fieldDrag){SendMessageW(fieldDrag->e,EM_SETSEL,fieldAnchor,fieldIndex(*fieldDrag,x));return 0;}
        if(sliding){moveSplit(x);return 0;}
        TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,w,0};TrackMouseEvent(&t);
        if(hover!=id){hover=id;updatePanel();}
        SetCursor(LoadCursor(nullptr,(id==1||id==28||id==68||id==116||camSlider(id).value)?IDC_SIZEWE:(id==49||id==78)?IDC_IBEAM:id>=0?IDC_HAND:IDC_ARROW));
        return 0;
    }
    case WM_CHAR:return 0;
    case WM_TIMER:
        if(k==8){if(focusedField()){caretOn=!caretOn;updatePanel();}else KillTimer(w,8);}
        if(k==9){KillTimer(w,9);updatePanel();}   // the "not read" note has expired
        if(k==12){KillTimer(w,12);updatePanel();}  // the panel toast has expired
        return 0;
    case WM_COMMAND:
        if((LOWORD(k)==900||LOWORD(k)==901)&&(HIWORD(k)==EN_SETFOCUS||HIWORD(k)==EN_KILLFOCUS)){
            if(LOWORD(k)==901&&HIWORD(k)==EN_KILLFOCUS)commitUser();
            if(HIWORD(k)==EN_SETFOCUS){caretOn=true;SetTimer(w,8,530,nullptr);}
            updatePanel();
        }
        return 0;
    case WM_LBUTTONDBLCLK:
        if(id==49||id==78){   // double-click selects a word
            TextField& f=id==49?userField:chatField;focusField(f);
            std::wstring t=editText(f.e);DWORD i=fieldIndex(f,x),a=i,b=i;
            auto word=[](wchar_t c){return iswalnum(c)||c==L'_'||c==L'.'||c==L'[' ||c==L']';};
            while(a>0&&word(t[a-1]))a--;
            while(b<t.size()&&word(t[b]))b++;
            SendMessageW(f.e,EM_SETSEL,a,b);return 0;
        }
        [[fallthrough]];
    case WM_LBUTTONDOWN:
        if(id==49||id==78){   // click places the caret; drag selects; Shift+click extends
            TextField& f=id==49?userField:chatField;
            bool extend=GetFocus()==f.e&&(GET_KEYSTATE_WPARAM(k)&MK_SHIFT);
            focusField(f);
            DWORD i=fieldIndex(f,x),a=0,b=0;SendMessageW(f.e,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
            fieldAnchor=extend?a:i;
            SendMessageW(f.e,EM_SETSEL,fieldAnchor,i);
            fieldDrag=&f;SetCapture(w);return 0;
        }
        if(id==80){sendTestChat();focusField(chatField);return 0;}
        if(id==77){newTestChatter();updatePanel();return 0;}
        if(focusedField())SetFocus(w);
        // With the viewer hidden the panel is all there is, so its X closes Upcast (after asking).
        if(closeAsk){
            if(id==90)DestroyWindow(output);   // closes the panel too
            else if(id==91||id==-1)askClose(false);   // Cancel, or a click outside the card
            return 0;
        }
        if(id==92){toastUntil=0;updatePanel();return 0;}
        if(id==0){askClose(true);return 0;}   // the X closes Upcast (after asking); right-click the viewer to just hide the panel
        if(id<0&&monitorOpen){
            float top=float(previewTop());
            if(x>=previewX&&x<previewX+previewW&&y>=top&&y<top+previewH&&
               (pomoGrab((x-previewX)*W/previewW,(y-top)*H/previewH)||grabViewer((x-previewX)*W/previewW,(y-top)*H/previewH)||propGrab((x-previewX)*W/previewW,(y-top)*H/previewH))){draggingPreview=true;SetCapture(w);return 0;}
        }
        if(id<0){if(y<headerH)dragWindow(w);return 0;}
        if(id==39){zoomPan=!zoomPan;changed();return 0;}
        if(id==41){wheelZoom=!wheelZoom;changed();return 0;}
        if(id==42){musicCard=(musicCard+1)%3;dirty=true;changed();return 0;}
        if(id==43||id==44){musicSize=std::clamp(musicSize+(id==43?-10:10),musicSizeMin,musicSizeMax);dirty=true;changed();return 0;}
        if(id==40){SendMessageW(output,WM_KEYDOWN,'5',0);return 0;}
        if(id==92){selectScene(READ,false);changed();return 0;}
        if(id==117){selectScene(STRUCTY,false);changed();return 0;}
        if(id==180){selectScene(DESKTOP,false);changed();return 0;}
        if(id==181){showScene(DESKTOP);return 0;}
        if(id==182){pickScreen(w);changed();return 0;}
        if(id==183){deskBlur=!deskBlur;changed();return 0;}
        if(id==184||id==185){zoomTop[DESKTOP]=std::clamp(zoomTop[DESKTOP]+(id==184?-10:10),deskZoomMin,deskZoomMax);changed();return 0;}
        if((id>=96&&id<=101)||id==118){showScene(id==118?STRUCTY:id-96);return 0;}
        if(id>=93&&id<=95){readView=id-93;dirty=true;changed();return 0;}
        if(id==54){pickGame(w);changed();return 0;}
        if(id==55||id==56){zoomTop[GAME]=std::clamp(zoomTop[GAME]+(id==55?-5:5),gameZoomMin,gameZoomMax);changed();return 0;}
        if(id==57){zoomTop[GAME]=gameDefaultZoom(gameExe);changed();return 0;}
        if(id==62||id==63){streamText=std::clamp(streamText+(id==62?-10:10),60,200);changed();return 0;}
        if(id==52||id==53){viewersText=std::clamp(viewersText+(id==52?-10:10),60,200);changed();return 0;}
        if(camSlider(id).value){camDragId=id;SetCapture(w);camSlide(id,x);updatePanel();return 0;}
        if(camClick(id,w))return 0;
        if(int t=tabOfId(id);t>=0){if(panelTab!=t){panelTab=t;resizeTools();}changed();return 0;}
        if(id>=121&&id<=123){detail=id-121;dirty=true;changed();return 0;}
        if(id>=125&&id<=127){musicCard=id-125;dirty=true;changed();return 0;}
        if(id>=128&&id<=130){effect=id-128;changed();return 0;}
        if(id==131){focusCode=true;changed();return 0;}
        // Timer page (pomodoro.h)
        if(id==133){pomoTogglePressed();return 0;}
        if(id==134){pomoSkipPressed();return 0;}
        if(id==170||id==171){pomoAddPressed(id==170?-5:5);return 0;}
        if(id==135){pomoResetPressed();return 0;}
        if(id>=136&&id<=141){bool focus=id<=138;pomoSetLength(pomo,focus,(focus?pomoFocusChoices:pomoBreakChoices)[(id-136)%3],wallMs());changed();return 0;}
        if(id==142){pomo.keepGoing=!pomo.keepGoing;changed();return 0;}
        if(id==143){pomoShow=!pomoShow;changed();return 0;}
        if(id>=160&&id<=168){pomoPlace=id-160;changed();return 0;}
        if(id==157||id==158){pomoOpacity=std::clamp(pomoOpacity+(id==157?-5:5),20,100);changed();return 0;}
        if(id==148||id==149){pomoSize=std::clamp(pomoSize+(id==148?-10:10),pomoSizeMin,pomoSizeMax);changed();return 0;}
        if(id==150){pomoChime=!pomoChime;changed();return 0;}
        if(id==151){pomoNotify=!pomoNotify;changed();return 0;}
        if(id==152){pomoTest();return 0;}
        if(id>=153&&id<=156){pomoTheme=id-153;changed();return 0;}
        if(id==88||id==89){
            int next=std::clamp(uiScale+(id==88?-10:10),80,200);
            if(next!=uiScale){uiScale=next;resizeTools();changed();}
            return 0;
        }
        if(id==82){setStartWithWindows(!startsWithWindows());updatePanel();return 0;}
        if(id==83){confirmClose=!confirmClose;changed();return 0;}
        if(id==84){phoneSafe=!phoneSafe;dirty=true;changed();return 0;}
        if(id==114||id==115){frameRate=id==115?60:30;dirty=true;changed();return 0;}
        if(id==85||id==86||id==87){
            std::wstring folder=prefs.substr(0,prefs.find_last_of(L'\\'));
            std::wstring target=id==85?folder:id==86?folder+L"\\voice.log":exeFolder()+L"\\Quick-start.txt";
            if(GetFileAttributesW(target.c_str())==INVALID_FILE_ATTRIBUTES){MessageBeep(MB_ICONWARNING);return 0;}
            ShellExecuteW(w,nullptr,target.c_str(),nullptr,nullptr,SW_SHOWNORMAL);return 0;
        }
        if(id==65){setVoiceOn(!voiceOn);return 0;}
        if(id==66){if(!voiceOn)setVoiceOn(true);testVoice();return 0;}
        if(id==67||id==79){voiceAll=id==79;changed();return 0;}
        if(id==68){dragVolume=true;SetCapture(w);dragVoiceVolume(x);return 0;}
        if(propClick(id,x,y,w))return 0;
        if(id==116){dragCrowd=true;SetCapture(w);dragViewersMax(x);return 0;}
        if(id==70||id==74||id==75){voiceEngine=id==70?0:id==74?1:2;changed();return 0;}
        if(id==71){
            if(!voiceKey.empty()){setVoiceKey(L"");return 0;}
            std::wstring key=clipboardKey(w);
            if(key.empty()){elevenState=L"clip";MessageBeep(MB_ICONWARNING);updatePanel();return 0;}
            setVoiceKey(key);return 0;
        }
        if(id==76){refreshVoices();return 0;}
        if(id==72){voiceSkip();return 0;}
        if(id==73){voiceClear();return 0;}
        if(id==45){viewersOn=!viewersOn;restartLive();changed();return 0;}
        if(id==102){requestsOn=!requestsOn;requestsSync();if(!viewersOn&&!voiceOn)restartLive();changed();return 0;}
        if(id==104){requestsClean=!requestsClean;requestsSync();changed();return 0;}
        if(id==106||id==107){spotifyMode=id-106;requestsSync();changed();return 0;}
        if(id==103){requestsConnect(w);return 0;}
        if(id==108){if(!installing)requestsInstallSpicetify();changed();return 0;}
        if(id==105){requestsClear();return 0;}
        if(id>=110&&id<=113){if(id-110<(int)songRequests.size())requestsSkip(songRequests[id-110].id);return 0;}
        if(id==46||id==47){viewersSize=std::clamp(viewersSize+(id==46?-10:10),viewersSizeMin,viewersSizeMax);changed();return 0;}
        if(id==48){if(!viewersOn){viewersOn=true;restartLive();}dropTestViewer();changed();return 0;}
        if(id>=58&&id<=61){
            if(!viewersOn){viewersOn=true;restartLive();}
            if(id==58)testGift();else if(id==59)testLikes();else if(id==60)testFollow();else testCommand();
            changed();return 0;
        }
        if(id>=35&&id<=38){
            int& z=id<=36?zoomTop[scene]:zoomBottom[scene];
            z=std::clamp(z+((id==35||id==37)?-zoomStep:zoomStep),zoomMin,zoomMax);
            changed();return 0;
        }
        if(id>=29){
            if(id==33)setViewerHidden(!viewerHidden);
            else if(id==34)SendMessageW(output,WM_KEYDOWN,VK_SPACE,0);
            else if(id==32)SendMessageW(output,WM_KEYDOWN,'Q',0);
            else SendMessageW(output,WM_KEYDOWN,'7'+id-29,0);
            return 0;
        }
        if(id==25){trackRow=!trackRow;changed();return 0;}
        if(id==26||id==27){setZoom(magnification+(id==26?-25:25));changed();return 0;}
        if(id==28){dragZoom=true;SetCapture(w);dragMagnifier(x);changed();return 0;}
        if(id>=13){
            if(id<=16)selectScene(id-13,false);
            if(id==17)automatic=!automatic;
            if(id==18)effect=(effect+1)%3;
            if(id==19)pickEditor(w);
            if(id==20||id==21){
                int& value=id==20?editorZoom:editorLeft;
                int low=id==20?30:0,high=id==20?100:70,step=5;
                HMENU pop=CreatePopupMenu();
                AppendMenuW(pop,MF_STRING,1,L"Decrease");AppendMenuW(pop,MF_STRING,2,L"Increase");
                AppendMenuW(pop,MF_SEPARATOR,0,nullptr);
                if(id==20)AppendMenuW(pop,MF_STRING|(value==0?MF_CHECKED:0),500,L"Auto width");for(int q=low;q<=high;q+=step){
                    auto text=std::to_wstring(q)+L"%";
                    AppendMenuW(pop,MF_STRING|(q==value?MF_CHECKED:0),500+q,text.c_str());
                }
                POINT p;GetCursorPos(&p);
                ModalTicker keepStreaming;
                int cmd=TrackPopupMenu(pop,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,w,nullptr);
                DestroyMenu(pop);
                if(cmd)value=cmd>2?cmd-500:std::clamp(value+(cmd==1?-step:step),low,high);
            }
            if(id>=22)framing()=id-22;
            changed();return 0;
        }

        if(id==1){sliding=true;SetCapture(w);moveSplit(x);return 0;}
        if(id<=4){split=id==2?35:id==3?45:50;focusCode=false;}
        else if(id<=7)pointerStyle=id-5;
        else if(id<=10)divider=id-8;
        else if(id==11){if(scene==GAME)gameBlur=!gameBlur;else if(framed(scene))framing()=0;else focusCode=!focusCode;}
        // Reset this layout (the pointer and divider are on the Stream page, so they stay)
        else {split=45;pan=codePan=0;focusCode=false;if(framed(scene))framing()=2;zoomTop[scene]=zoomBottom[scene]=100;if(scene==GAME){zoomTop[GAME]=gameDefaultZoom(gameExe);gameBlur=true;}if(scene==DESKTOP)deskBlur=true;if(coding(scene)){editorLeft=0;editorZoom=0;vs.side=0;trackRow=true;setZoom(225);}}
        changed();return 0;
    case WM_LBUTTONUP:
        if(draggingPreview){draggingPreview=false;pomoRelease();propRelease();releaseViewer();ReleaseCapture();return 0;}
        if(propHeld){propRelease();ReleaseCapture();return 0;}
        if(fieldDrag){fieldDrag=nullptr;ReleaseCapture();return 0;}
        if(camDragId>=0){camDragId=-1;ReleaseCapture();updatePanel();return 0;}
        if(sliding||dragZoom||dragVolume||dragCrowd){sliding=false;dragZoom=false;dragVolume=false;dragCrowd=false;ReleaseCapture();}return 0;
    case WM_CAPTURECHANGED:if(draggingPreview){draggingPreview=false;pomoRelease();releaseViewer();}propRelease();sliding=false;dragZoom=false;dragVolume=false;dragCrowd=false;camDragId=-1;fieldDrag=nullptr;return 0;
    }
    return DefWindowProcW(w,m,k,l);
}
void openPanel(){
    if(controls&&IsIconic(controls))ShowWindow(controls,SW_SHOWNOACTIVATE);
    RECT r{};GetWindowRect(output,&r);
    if(viewerHidden)r=shownRect;
    HMONITOR mon=MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(mon,&mi);RECT a=mi.rcWork;
    measurePanel();   // the page it opens on decides its height
    ui=std::min({GetDpiForWindow(output)/96.f*uiScale/100,(a.bottom-a.top-10)/float(panelH),(a.right-a.left-10)/float(panelW)});
    int width=int(ceil(panelW*ui)),height=int(ceil(panelH*ui));
    int x=(a.right-r.right>width+12)?r.right+12:r.left-width-12;
    x=std::clamp(x,(int)a.left,int(a.right-width));
    int y=std::clamp(int(r.top),(int)a.top,int(a.bottom-height));
    if(!controls){
        makeFonts();
        WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
        wc.hIcon=LoadIconW(wc.hInstance,MAKEINTRESOURCEW(1));wc.lpszClassName=L"LCLayoutControls";
        wc.lpfnWndProc=panelProc;wc.style=CS_DROPSHADOW|CS_DBLCLKS;RegisterClassW(&wc);
        // Its own top-level window, so a capture of the viewer never includes it, and an app window,
        // so the taskbar lists it beside the viewer.
        controls=CreateWindowExW(WS_EX_APPWINDOW,wc.lpszClassName,L"Upcast controls",WS_POPUP|WS_MINIMIZEBOX|WS_SYSMENU,
            x,y,width,height,nullptr,nullptr,wc.hInstance,nullptr);
        int corners=2;DwmSetWindowAttribute(controls,33,&corners,sizeof(corners));
    }
    pen=nullptr;panel=nullptr;
    SetWindowPos(controls,HWND_TOP,x,y,width,height,SWP_SHOWWINDOW|SWP_NOACTIVATE);
    refreshMonitor();
    updatePanel();
}
