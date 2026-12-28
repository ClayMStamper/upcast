// Game capture: picking a game window and how it is framed.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
// ---- Game capture ------------------------------------------------------------------
// A game window picked in the panel (or with Ctrl+Alt+G while playing) is captured and
// center-cropped to portrait. Shooters zoom in on the crosshair; strategy games less.
// Zoom is a percentage of the full-height center slice, so it is the same framing at any
// game resolution; a 4K game keeps enough pixels for a sharp 1080x1920 crop.
Feed game{L"game"};
HWND gameWindow{};
std::wstring gameTitle;
std::wstring exeName(HWND h){
    DWORD pid{};GetWindowThreadProcessId(h,&pid);
    HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!p)return {};
    wchar_t path[1024]{};DWORD len=1024;
    std::wstring name;
    if(QueryFullProcessImageNameW(p,0,path,&len)){auto slash=wcsrchr(path,L'\\');name=slash?slash+1:path;}
    CloseHandle(p);return name;
}
struct GameProfile{const wchar_t* exe;const wchar_t* name;int zoom;};
const GameProfile gameProfiles[]={
    {L"VALORANT-Win64-Shipping.exe",L"VALORANT",155},
    {L"cs2.exe",L"Counter-Strike 2",150},
    {L"r5apex.exe",L"Apex Legends",145},{L"r5apex_dx12.exe",L"Apex Legends",145},
    {L"Overwatch.exe",L"Overwatch 2",145},
    {L"cod.exe",L"Call of Duty",145},
    {L"RainbowSix.exe",L"Rainbow Six Siege",145},{L"RainbowSix_Vulkan.exe",L"Rainbow Six Siege",145},
    {L"Marvel-Win64-Shipping.exe",L"Marvel Rivals",140},
    {L"FortniteClient-Win64-Shipping.exe",L"Fortnite",135},
    {L"RocketLeague.exe",L"Rocket League",130},
    {L"javaw.exe",L"Minecraft",125},{L"Minecraft.Windows.exe",L"Minecraft",125},
    {L"RobloxPlayerBeta.exe",L"Roblox",125},
    {L"League of Legends.exe",L"League of Legends",110},
    {L"dota2.exe",L"Dota 2",110},
};
const GameProfile* gameProfile(const std::wstring& exe){
    for(auto& p:gameProfiles)if(!_wcsicmp(p.exe,exe.c_str()))return &p;
    return nullptr;
}
int gameDefaultZoom(const std::wstring& exe){auto p=gameProfile(exe);return p?p->zoom:130;}
std::wstring gameLabel(){
    if(gameExe.empty())return L"";
    if(auto p=gameProfile(gameExe))return p->name;
    if(!gameTitle.empty())return gameTitle.substr(0,28);
    return gameExe.substr(0,gameExe.size()>4?gameExe.size()-4:gameExe.size());
}
// Windows that could be a game: real top-level windows, not this app, the browser,
// the editor, the desktop or TikTok LIVE Studio.
bool gameCandidate(HWND h){
    if(!h||!IsWindowVisible(h)||GetAncestor(h,GA_ROOT)!=h)return false;
    if(GetWindowLongW(h,GWL_EXSTYLE)&WS_EX_TOOLWINDOW)return false;
    DWORD pid{};GetWindowThreadProcessId(h,&pid);
    if(pid==GetCurrentProcessId())return false;
    RECT r{};GetWindowRect(h,&r);
    if(!IsIconic(h)&&(r.right-r.left<480||r.bottom-r.top<270))return false;
    auto t=caption(h);
    if(t.empty()||t.find(L"TikTok LIVE Studio")!=std::wstring::npos)return false;
    auto e=exeName(h);
    for(auto bad:{L"chrome.exe",L"msedge.exe",L"Code.exe",L"Code - Insiders.exe",L"explorer.exe",L"ApplicationFrameHost.exe",
                  L"TextInputHost.exe",L"SystemSettings.exe",L"ShellExperienceHost.exe",L"StartMenuExperienceHost.exe",L"SearchHost.exe",L"Upcast.exe",L"LeetCodePortrait.exe"})
        if(!_wcsicmp(e.c_str(),bad))return false;
    return !e.empty();
}
void setGame(HWND h){
    gameWindow=h;gameTitle=caption(h);
    auto e=exeName(h);
    if(e!=gameExe){
        gameExe=e;
        zoomTop[GAME]=std::clamp((int)GetPrivateProfileIntW(L"GameZoom2",gameExe.c_str(),gameDefaultZoom(gameExe),prefs.c_str()),gameZoomMin,gameZoomMax);
    }
    game.unhook();dirty=true;
}
// After a restart (or when the game restarts) find its window again by program name.
HWND findGame(){
    if(gameExe.empty())return nullptr;
    struct Q{HWND best;long area;} q{nullptr,0};
    EnumWindows([](HWND h,LPARAM p)->BOOL{
        auto& q=*reinterpret_cast<Q*>(p);
        if(!gameCandidate(h)||_wcsicmp(exeName(h).c_str(),gameExe.c_str()))return TRUE;
        RECT r{};GetWindowRect(h,&r);long a=(r.right-r.left)*(r.bottom-r.top);
        if(a>q.area){q.area=a;q.best=h;}
        return TRUE;
    },(LPARAM)&q);
    return q.best;
}
void pickGame(HWND owner){
    std::vector<HWND> windows;
    EnumWindows([](HWND h,LPARAM p)->BOOL{
        if(gameCandidate(h))reinterpret_cast<std::vector<HWND>*>(p)->push_back(h);
        return TRUE;
    },(LPARAM)&windows);
    // Full-screen windows first: those are most likely the game.
    auto fills=[](HWND h){
        RECT r{};GetWindowRect(h,&r);MONITORINFO mi{sizeof(mi)};
        GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi);
        return r.left<=mi.rcMonitor.left&&r.top<=mi.rcMonitor.top&&r.right>=mi.rcMonitor.right&&r.bottom>=mi.rcMonitor.bottom;
    };
    std::stable_sort(windows.begin(),windows.end(),[&](HWND a,HWND b){return fills(a)&&!fills(b);});
    HMENU menu=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING|MF_DISABLED,0,windows.empty()?L"Start your game, then try again":L"Select the game window");
    for(size_t i=0;i<windows.size()&&i<30;i++){
        auto t=caption(windows[i]);if(t.size()>48)t=t.substr(0,47)+L"…";
        auto e=exeName(windows[i]);
        std::wstring line=t+L"   ·   "+e+(IsIconic(windows[i])?L"  (minimized)":fills(windows[i])?L"  (full screen)":L"");
        AppendMenuW(menu,MF_STRING|(windows[i]==gameWindow?MF_CHECKED:0),100+i,line.c_str());
    }
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING|MF_DISABLED,0,L"Tip: in the game, press Ctrl+Alt+G to pick it");
    if(!gameExe.empty())AppendMenuW(menu,MF_STRING,1,L"Forget this game");
    POINT cur{};GetCursorPos(&cur);
    ModalTicker keepStreaming;
    int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,cur.x,cur.y,0,owner,nullptr);
    DestroyMenu(menu);
    if(choice>=100)setGame(windows[choice-100]);
    else if(choice==1){gameWindow=nullptr;gameExe.clear();gameTitle.clear();game.unhook();zoomTop[GAME]=gameDefaultZoom(L"");}
    dirty=true;updatePanel();
}
