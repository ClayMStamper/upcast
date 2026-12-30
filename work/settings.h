// Settings: loading and saving layout.ini, and Start with Windows.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
// Settings > Layouts as saved: scenes added since the file was written ("LayoutsKnown": how many
// scenes it knew; 7 before Desktop) start out shown, and at least one scene that isn't Chrome stays.
int scenesShown(int saved,int known){
    for(int s=std::max(known,1);s<sceneCount;s++)saved|=1<<s;
    saved&=allScenes;
    if(!(saved&~16))saved|=1;
    return saved;
}
void loadPreferences(){
    wchar_t dir[MAX_PATH]{};
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,dir)))return;
    prefs=std::wstring(dir)+L"\\Upcast";
    {   // First run as Upcast: bring settings, blocked words and the voice model over from
        // the old LeetCodePortrait folder (the model is moved, not copied: it's 300 MB).
        std::wstring old=std::wstring(dir)+L"\\LeetCodePortrait";
        // Each item on its own: the folder may already exist without them.
        auto missing=[&](const std::wstring& p){return GetFileAttributesW(p.c_str())==INVALID_FILE_ATTRIBUTES;};
        if(!missing(old)){
            CreateDirectoryW(prefs.c_str(),nullptr);
            for(auto f:{L"\\layout.ini",L"\\voice-blocked.txt"})
                if(missing(prefs+f))CopyFileW((old+f).c_str(),(prefs+f).c_str(),TRUE);
            if(missing(prefs+L"\\tts-models"))MoveFileExW((old+L"\\tts-models").c_str(),(prefs+L"\\tts-models").c_str(),0);
        }
    }
    CreateDirectoryW(prefs.c_str(),nullptr);
    prefs+=L"\\layout.ini";
    auto read=[](LPCWSTR key,int val,int lo,int hi){
        return std::clamp((int)GetPrivateProfileIntW(L"Layout",key,val,prefs.c_str()),lo,hi);
    };
    split=read(L"Problem",45,20,80);
    units=read(L"OutputUnits",80,0,120);
    if(units&&units<35)units=80;
    detail=read(L"Detail",1,0,2);
    ratios[0]=split;
    ratios[2]=read(L"Algro",45,20,80);
    ratios[3]=read(L"CSES",45,20,80);
    ratios[READ]=read(L"Readest",50,20,80);
    ratios[STRUCTY]=read(L"Structy",45,20,80);
    readView=read(L"ReadView",0,0,2);
    effect=read(L"Transition",0,0,2);
    boardMode=read(L"Board",2,0,2);
    pageMode=read(L"Page",2,0,2);
    chromeTabs=read(L"ChromeTabs",0,0,1)!=0;
    shownScenes=scenesShown(read(L"Layouts",allScenes,1,allScenes),read(L"LayoutsKnown",7,1,sceneCount));placeScenes();
    editorZoom=read(L"EditorSpan",0,0,100);
    magnification=read(L"VSCodeZoom",225,100,400);
    trackRow=read(L"FollowRow",1,0,1)!=0;
    editorLeft=read(L"EditorLeft",0,0,70);
    pointerStyle=read(L"Pointer",0,0,2);
    divider=read(L"Divider",1,0,2);
    phoneSafe=read(L"PhoneSafe",1,0,1);
    frameRate=read(L"FrameRate",30,30,60)>=60?60:30;
    viewerHidden=read(L"HideViewer",0,0,1);
    zoomPan=read(L"ZoomPan",1,0,1)!=0;
    wheelZoom=read(L"WheelZoom",1,0,1)!=0;
    musicCard=read(L"NowPlaying",0,0,2);
    {   // the focus timer, and where it was when Upcast closed
        int f=read(L"PomoFocus",45,30,60),b=read(L"PomoBreak",15,10,20);
        pomo.focusMin=f>=60?60:f>=45?45:30;pomo.breakMin=b>=20?20:b>=15?15:10;
        pomo.keepGoing=read(L"PomoKeepGoing",1,0,1);pomoShow=read(L"PomoShow",1,0,1);
        pomoChime=read(L"PomoChime",1,0,1);pomoNotify=read(L"PomoNotify",1,0,1);
        pomoPlace=read(L"PomoSpot",2,0,9);pomoOpacity=read(L"PomoOpacity",95,20,100);pomoX=read(L"PomoX",1000,0,1000);pomoY=read(L"PomoY",120,0,1000);
        pomoSize=read(L"PomoSize",100,pomoSizeMin,pomoSizeMax);pomoTheme=read(L"PomoTheme",0,0,3);
        pomo.phase=read(L"PomoPhase",0,0,2);pomo.paused=read(L"PomoPaused",0,0,1);pomo.sprint=read(L"PomoSprint",1,1,999);
        pomo.left=std::min((long long)read(L"PomoLeftSec",0,0,3600)*1000,pomoLength(pomo,pomo.phase?pomo.phase:1));
        wchar_t ends[32]{};GetPrivateProfileStringW(L"Layout",L"PomoEnds",L"0",ends,32,prefs.c_str());pomo.endsAt=_wtoi64(ends);
        wchar_t focus[32]{};GetPrivateProfileStringW(L"Layout",L"PomoFocusMs",L"0",focus,32,prefs.c_str());
        pomoToday={read(L"PomoDay",0,0,99991231),read(L"PomoDone",0,0,9999),_wtoi64(focus)};
    }
    musicSize=read(L"NowPlayingSize",100,musicSizeMin,musicSizeMax);
    viewersOn=read(L"Viewers",0,0,1)!=0;
    panelTab=read(L"PanelTab",0,0,7);
    uiScale=read(L"UIScale",100,80,200);confirmClose=read(L"ConfirmClose",1,0,1)!=0;
    voiceOn=read(L"VoiceOn",0,0,1)&&voicesInstalled();voiceAll=read(L"VoiceAll",0,0,1);
    voiceVolume=read(L"VoiceVolume",100,0,200);voiceEngine=read(L"VoiceEngine",0,0,2);
    {std::wstring hex(4096,0);hex.resize(GetPrivateProfileStringW(L"Layout",L"VoiceKey",L"",hex.data(),4096,prefs.c_str()));voiceKey=unprotectKey(hex);
     keyStored=hex;keyUnread=voiceKey.empty()&&hex.size()>=2;}
    {wchar_t g[260]{};GetPrivateProfileStringW(L"Layout",L"GameExe",L"",g,260,prefs.c_str());gameExe=g;}
    viewersSize=read(L"ViewersSize",100,viewersSizeMin,viewersSizeMax);
    viewersText=read(L"ViewersText",100,60,200);
    viewersMax=read(L"ViewersMax",14,viewersMaxMin,viewersMaxMax);
    streamText=read(L"StreamText",100,60,200);
    {wchar_t user[64]{};GetPrivateProfileStringW(L"Layout",L"TikTokUser",L"",user,64,prefs.c_str());tiktokUser=user;}
    propsLoad(prefs);
    requestsLoad(prefs);
    for(int i=0;i<sceneCount;i++){
        zoomTop[i]=read((L"ZoomTop"+std::to_wstring(i)).c_str(),100,zoomMin,zoomMax);
        zoomBottom[i]=read((L"ZoomBottom"+std::to_wstring(i)).c_str(),100,zoomMin,zoomMax);
    }
    // Game zoom is remembered per game.
    zoomTop[GAME]=std::clamp((int)GetPrivateProfileIntW(L"GameZoom2",gameExe.c_str(),gameDefaultZoom(gameExe),prefs.c_str()),gameZoomMin,gameZoomMax);
    gameBlur=read(L"GameBlur",1,0,1)!=0;
    zoomTop[DESKTOP]=read(L"DesktopZoom",100,deskZoomMin,deskZoomMax);
    deskBlur=read(L"DesktopBlur",1,0,1)!=0;
    {wchar_t name[64]{};GetPrivateProfileStringW(L"Layout",L"DesktopScreen",L"",name,64,prefs.c_str());deskScreen=name;}
    // The camera (camera.h)
    camOn=read(L"Camera",0,0,1)!=0;camBlur=read(L"CameraBlur",0,0,1)!=0;camBottom=read(L"CameraBottom",0,0,1)!=0;
    camSmooth=read(L"CameraSpeed",30,30,60)>=60;camLowLight=read(L"CameraSteady",1,0,1)==0;
    camHeight=read(L"CameraHeight",30,camHeightMin,camHeightMax);camZoom=read(L"CameraZoom",100,camZoomMin,camZoomMax);
    camX=read(L"CameraX",0,-100,100);camY=read(L"CameraY",0,-100,100);
    camFlipH=read(L"CameraFlipH",0,0,1)!=0;camFlipV=read(L"CameraFlipV",0,0,1)!=0;
    camBright=read(L"CameraBright",100,camTuneMin,camTuneMax);camContrast=read(L"CameraContrast",100,camTuneMin,camTuneMax);camColor=read(L"CameraColor",100,camTuneMin,camTuneMax);
    {wchar_t t[600]{};GetPrivateProfileStringW(L"Layout",L"CameraDevice",L"",t,600,prefs.c_str());camLink=t;
     GetPrivateProfileStringW(L"Layout",L"CameraName",L"",t,600,prefs.c_str());camName=t;}
    startOnListedScene();
}
void savePreferences(){
    if(prefs.empty())return;
    auto put=[](LPCWSTR key,int val){
        WritePrivateProfileStringW(L"Layout",key,std::to_wstring(val).c_str(),prefs.c_str());
    };
    ratios[scene]=split;
    put(L"OutputUnits",units);put(L"Detail",detail);
    put(L"Algro",ratios[2]);put(L"CSES",ratios[3]);put(L"Readest",ratios[READ]);put(L"Structy",ratios[STRUCTY]);put(L"ReadView",readView);put(L"Transition",effect);
    put(L"Board",boardMode);put(L"Page",pageMode);put(L"ChromeTabs",chromeTabs);put(L"Layouts",shownScenes);put(L"LayoutsKnown",sceneCount);put(L"EditorSpan",editorZoom);
    put(L"VSCodeZoom",magnification);put(L"FollowRow",trackRow);
    put(L"EditorLeft",editorLeft);
    put(L"Problem",ratios[0]);put(L"Pointer",pointerStyle);put(L"Divider",divider);put(L"PhoneSafe",phoneSafe);put(L"FrameRate",frameRate);put(L"HideViewer",viewerHidden);
    put(L"ZoomPan",zoomPan);put(L"WheelZoom",wheelZoom);put(L"NowPlaying",musicCard);put(L"NowPlayingSize",musicSize);
    put(L"PomoFocus",pomo.focusMin);put(L"PomoBreak",pomo.breakMin);put(L"PomoKeepGoing",pomo.keepGoing);put(L"PomoShow",pomoShow);
    put(L"PomoChime",pomoChime);put(L"PomoNotify",pomoNotify);put(L"PomoSpot",pomoPlace);put(L"PomoOpacity",pomoOpacity);put(L"PomoX",pomoX);put(L"PomoY",pomoY);put(L"PomoSize",pomoSize);put(L"PomoTheme",pomoTheme);
    put(L"PomoPhase",pomo.phase);put(L"PomoPaused",pomo.paused);put(L"PomoSprint",pomo.sprint);put(L"PomoLeftSec",int(pomo.left/1000));
    WritePrivateProfileStringW(L"Layout",L"PomoEnds",std::to_wstring(pomo.endsAt).c_str(),prefs.c_str());
    put(L"PomoDay",pomoToday.day);put(L"PomoDone",pomoToday.done);
    WritePrivateProfileStringW(L"Layout",L"PomoFocusMs",std::to_wstring(pomoToday.focusMs).c_str(),prefs.c_str());
    WritePrivateProfileStringW(L"Layout",L"GameExe",gameExe.c_str(),prefs.c_str());
    WritePrivateProfileStringW(L"Layout",L"DesktopScreen",deskScreen.c_str(),prefs.c_str());
    put(L"DesktopZoom",zoomTop[DESKTOP]);put(L"DesktopBlur",deskBlur);
    if(!gameExe.empty())WritePrivateProfileStringW(L"GameZoom2",gameExe.c_str(),std::to_wstring(zoomTop[GAME]).c_str(),prefs.c_str());
    put(L"PanelTab",panelTab);put(L"UIScale",uiScale);put(L"ConfirmClose",confirmClose);put(L"GameBlur",gameBlur);put(L"Viewers",viewersOn);put(L"ViewersSize",viewersSize);put(L"ViewersText",viewersText);put(L"ViewersMax",viewersMax);put(L"StreamText",streamText);
    WritePrivateProfileStringW(L"Layout",L"TikTokUser",tiktokUser.c_str(),prefs.c_str());
    propsSave(prefs);
    requestsSave(prefs);
    put(L"Camera",camOn);put(L"CameraBlur",camBlur);put(L"CameraBottom",camBottom);put(L"CameraSpeed",camSmooth?60:30);put(L"CameraSteady",!camLowLight);
    put(L"CameraHeight",camHeight);put(L"CameraZoom",camZoom);put(L"CameraX",camX);put(L"CameraY",camY);put(L"CameraFlipH",camFlipH);put(L"CameraFlipV",camFlipV);
    put(L"CameraBright",camBright);put(L"CameraContrast",camContrast);put(L"CameraColor",camColor);
    WritePrivateProfileStringW(L"Layout",L"CameraDevice",camLink.c_str(),prefs.c_str());WritePrivateProfileStringW(L"Layout",L"CameraName",camName.c_str(),prefs.c_str());
    put(L"VoiceOn",voiceOn);put(L"VoiceAll",voiceAll);put(L"VoiceVolume",voiceVolume);put(L"VoiceEngine",voiceEngine);
    {   // the key is stored encrypted for this Windows user; re-encrypt only when it changes
        static std::wstring lastKey=L"\x01",lastHex;
        if(voiceKey!=lastKey){lastKey=voiceKey;lastHex=protectKey(voiceKey);}
        // Never let a failed read wipe the saved key: only Remove key clears it.
        WritePrivateProfileStringW(L"Layout",L"VoiceKey",keyUnread?keyStored.c_str():lastHex.c_str(),prefs.c_str());
    }
    for(int i=0;i<sceneCount;i++){
        put((L"ZoomTop"+std::to_wstring(i)).c_str(),zoomTop[i]);
        put((L"ZoomBottom"+std::to_wstring(i)).c_str(),zoomBottom[i]);
    }
}
const wchar_t* appVersion=L"8.0";
// Start with Windows: a per-user Run entry pointing at this copy of Upcast.
const wchar_t* runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
bool startsWithWindows(){
    wchar_t v[MAX_PATH*2]{};DWORD n=sizeof(v);
    return RegGetValueW(HKEY_CURRENT_USER,runKey,L"Upcast",RRF_RT_REG_SZ,nullptr,v,&n)==ERROR_SUCCESS;
}
void setStartWithWindows(bool on){
    HKEY k;if(RegOpenKeyExW(HKEY_CURRENT_USER,runKey,0,KEY_SET_VALUE,&k))return;
    if(on){
        wchar_t exe[MAX_PATH];GetModuleFileNameW(nullptr,exe,MAX_PATH);
        std::wstring v=L"\""+std::wstring(exe)+L"\"";
        RegSetValueExW(k,L"Upcast",0,REG_SZ,(const BYTE*)v.c_str(),DWORD((v.size()+1)*2));
    }else RegDeleteValueW(k,L"Upcast");
    RegCloseKey(k);
}
