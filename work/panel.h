// Control panel basics: sizes, fonts, redraws and changes that resize it.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
void changed();void applyVoiceVolume();
// Sliders: where they are is set by the page layout (panel-ui.h), and used for dragging.
float crowdSlideX=150,crowdSlideLen=126,volSlideX=150,volSlideLen=126;   // Max characters (Viewers), Volume (Voice)
int crowdSlideValue(float x){return std::clamp(viewersMaxMin+int(roundf((x-crowdSlideX)*(viewersMaxMax-viewersMaxMin)/crowdSlideLen)),viewersMaxMin,viewersMaxMax);}
void trimCrowd(int room);
void dragViewersMax(float x){
    int v=crowdSlideValue(x);
    if(v!=viewersMax){viewersMax=v;trimCrowd(0);changed();}
}
void dragVoiceVolume(float x){
    int v=std::clamp(5*int(roundf((x-volSlideX)*40/volSlideLen)),0,200);
    if(abs(v-100)<=5)v=100;                           // easy to land back on 100%
    if(v!=voiceVolume){voiceVolume=v;applyVoiceVolume();changed();}
}
float ui=1;
bool sliding=false;
int hover=-1;
com_ptr<ID2D1HwndRenderTarget> panel;
com_ptr<ID2D1SolidColorBrush> pen;
com_ptr<IDWriteTextFormat> normal,tabFont,heading,big,tinyLabel,caps,icons;
void updatePanel(){if(controls)InvalidateRect(controls,nullptr,FALSE);}
// A short note at the bottom of the control panel, on any page. ms 0 stays until replaced.
std::wstring toastText;ULONGLONG toastUntil=0;bool toastWarn=false;
void panelToast(const std::wstring& text,ULONGLONG ms,bool warn){
    toastText=text;toastWarn=warn;toastUntil=ms?nowMs()+ms:~0ull;
    if(controls){KillTimer(controls,12);if(ms)SetTimer(controls,12,UINT(ms)+30,nullptr);}
    updatePanel();
}
bool toastShowing(){return !toastText.empty()&&nowMs()<toastUntil;}
// The note sits at the top of the page, just under the tabs; a click on it closes it.
constexpr float toastTop=104,toastH=40;
bool overToast(float x,float y){return toastShowing()&&x>=20&&x<=panelBase-20&&y>=toastTop&&y<=toastTop+toastH;}
int previewTop(){return (panelH-previewH)/2+6;}
// "Close Upcast?" is a card inside the panel (in the app's own look), not a Windows message box.
bool closeAsk=false;
constexpr float closeW=312,closeH=176;
void askClose(bool ask);
D2D1_POINT_2F closeCard(){return {roundf((panelW-closeW)/2),roundf((panelH-closeH)/2)};}
void refreshMonitor(){
    if(!monitorOpen||!controls){
        if(monitorThumb){DwmUnregisterThumbnail(monitorThumb);monitorThumb=nullptr;}
        return;
    }
    if(!monitorThumb&&FAILED(DwmRegisterThumbnail(controls,output,&monitorThumb)))return;
    DWM_THUMBNAIL_PROPERTIES p{};
    p.dwFlags=DWM_TNP_VISIBLE|DWM_TNP_RECTDESTINATION|DWM_TNP_SOURCECLIENTAREAONLY;
    int top=previewTop();
    p.rcDestination={lround(previewX*ui),lround(top*ui),lround((previewX+previewW)*ui),lround((top+previewH)*ui)};
    p.fVisible=!closeAsk;p.fSourceClientAreaOnly=TRUE;   // the preview steps aside for the close card
    DwmUpdateThumbnailProperties(monitorThumb,&p);
}
void changed(){
    dirty=true;updatePanel();
    KillTimer(output,2); SetTimer(output,2,350,nullptr);
}
// Settings > Layouts: show or hide one scene button. At least one scene stays.
void showScene(int s){
    int next=shownScenes^(1<<s);
    if(!(next&~16))return;
    shownScenes=next;placeScenes();
    if(!listed(scene))selectScene(firstListed(),automatic);
    resizeTools();changed();
}
void makeFont(com_ptr<IDWriteTextFormat>& out,float size,DWRITE_FONT_WEIGHT weight,const wchar_t* family=L"Segoe UI"){
    check_hresult(writing->CreateTextFormat(family,nullptr,weight,DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,size,L"en-us",out.put()));
    out->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
}
void makeFonts(){
    if(normal||!writing)return;
    makeFont(normal,13,DWRITE_FONT_WEIGHT_NORMAL);
    makeFont(tabFont,12,DWRITE_FONT_WEIGHT_NORMAL);      // the seven tabs
    makeFont(caps,10.6f,DWRITE_FONT_WEIGHT_SEMI_BOLD);   // section headings, in capitals
    makeFont(heading,16,DWRITE_FONT_WEIGHT_SEMI_BOLD);
    makeFont(big,29,DWRITE_FONT_WEIGHT_BOLD);
    makeFont(tinyLabel,11.4f,DWRITE_FONT_WEIGHT_NORMAL);
    makeFont(icons,16,DWRITE_FONT_WEIGHT_NORMAL,L"Segoe MDL2 Assets");   // the Settings gear
}
float pageHeight();   // panel-ui.h: how tall the current page is
// Song requests on the Stream page: up to four of the line, then "+N more".
int requestRows(){return requestsOn?std::max(1,int(std::min<size_t>(songRequests.size(),4))):0;}
bool requestsMore(){return requestsOn&&songRequests.size()>4;}
// Layout page: scenes down to Reset (its own rows, under the header). The other pages measure themselves.
void measurePanel(){
    makeFonts();
    panelH=int(ceil(pageHeight()));
    if(monitorOpen)panelH=std::max(panelH,previewH+96);
    panelW=monitorOpen?previewX+previewW+20:panelBase;
}
void resizeTools(){
    measurePanel();
    if(controls&&GetCapture()==controls)ReleaseCapture();
    dragZoom=false;sliding=false;
    if(!controls||IsIconic(controls))return;   // a minimized panel is resized when it comes back
    RECT r{};GetWindowRect(controls,&r);
    MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromWindow(controls,MONITOR_DEFAULTTONEAREST),&mi);
    auto a=mi.rcWork;
    ui=std::min({GetDpiForWindow(controls)/96.f*uiScale/100,(a.bottom-a.top-10)/float(panelH),(a.right-a.left-10)/float(panelW)});
    int w=(int)ceil(panelW*ui),h=(int)ceil(panelH*ui);
    panel=nullptr;pen=nullptr;
    SetWindowPos(controls,nullptr,std::clamp(int(r.left),int(a.left),int(a.right-w)),
                 std::clamp(int(r.top),int(a.top),int(a.bottom-h)),w,h,SWP_NOZORDER|SWP_NOACTIVATE);
    refreshMonitor();
}
bool draggingPreview=false;
