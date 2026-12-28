// Source windows: which window is which (Chrome tabs, Readest papers, VS Code), and choosing a scene.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
std::wstring caption(HWND h){
    wchar_t name[2048]{};GetWindowTextW(h,name,2048);return name;
}
bool exe(HWND h,const wchar_t* expected){
    DWORD pid{};GetWindowThreadProcessId(h,&pid);
    HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!p)return false;
    wchar_t path[1024]{};DWORD len=1024;
    bool ok=QueryFullProcessImageNameW(p,0,path,&len)&&!_wcsicmp(wcsrchr(path,L'\\')?wcsrchr(path,L'\\')+1:path,expected);
    CloseHandle(p);return ok;
}
bool ends(const std::wstring& s,std::wstring tail){
    return s.size()>=tail.size()&&s.compare(s.size()-tail.size(),tail.size(),tail)==0;
}
// Algro's own pages: everything it titles "… · algro" that isn't a problem.
bool algroPage(const std::wstring& t){
    for(auto start:{L"Profile",L"Interview ",L"Story bank",L"Live interviews"})if(t.find(start)==0)return true;
    for(auto page:{L"Leaderboard",L"Flashcards",L"Problem of the day",L"New grad essentials",L"System design roadmap",L"Design practice",L"Amazon OA practice",L"Topic not found"})
        if(t==std::wstring(page)+L" · algro")return true;
    return ends(t,L" · Design practice · algro");
}
int classify(std::wstring t){
    auto n=t.rfind(L" - Google Chrome");
    if(n==std::wstring::npos||!ends(t,L" - Google Chrome"))return -1;
    t.resize(n);
    if(ends(t,L" - LeetCode")&&t!=L"Blind 75 - LeetCode")return LC;
    if(ends(t,L" · algro")&&t.size()>8&&!algroPage(t))return ALGRO;
    if(t.find(L"CSES - ")==0&&t!=L"CSES - Login"&&t!=L"CSES - Account"&&t!=L"CSES - Register")return CSES;
    if(ends(t,L" | Structy")&&t.size()>10)return STRUCTY;   // a problem: "sum numbers recursive | Structy"
    return -1;
}
// Pages that never go on stream through the Chrome scene.
bool privatePage(const std::wstring& title){
    auto t=title.substr(0,title.rfind(L" - Google Chrome"));
    for(auto bad:{L"Gmail",L"Inbox",L"Outlook",L"Mail",L"Password",L"Passkey",L"Bank",L"Wallet",L"Login",L"Log in",L"Sign in",L"Account",L"LIVE Center"})
        if(t.find(bad)!=std::wstring::npos)return true;
    for(auto exact:{L"New Tab",L"Settings",L"History",L"Downloads",L"Extensions",L"Bookmarks",L"Untitled"})
        if(t==exact)return true;
    if(ends(t,L" · algro"))return true;   // Algro's own pages (profile, interviews, leaderboard and so on)
    if(t.find(L"CSES - ")==0)return true;  // CSES login/account pages
    return false;
}
// Readest windows, by program (its title is just "Readest" or the book). Cached per process.
bool readerWindow(HWND h){
    DWORD pid{};GetWindowThreadProcessId(h,&pid);
    static std::unordered_map<DWORD,bool> seen;
    if(auto it=seen.find(pid);it!=seen.end())return it->second;
    if(seen.size()>256)seen.clear();
    return seen[pid]=exe(h,L"readest.exe");
}
int kind(HWND h){
    auto t=caption(h);
    int k=classify(t);
    // A book or paper window ("Readest - <title>"), never the library window ("Readest").
    if(k<0&&t.rfind(L"Readest - ",0)==0&&readerWindow(h))k=READ;
    if(k<0&&chromeTabs&&ends(t,L" - Google Chrome")&&!privatePage(t))k=WEB;
    return listed(k)?k:-1;
}
bool browser(HWND w){return w&&IsWindowVisible(w)&&!IsIconic(w)&&(exe(w,L"chrome.exe")||readerWindow(w));}
HWND findBrowser(int wanted){
    struct Query {int wanted;HWND found;} query{wanted,nullptr};
    EnumWindows([](HWND w,LPARAM p)->BOOL{
        if(!IsWindowVisible(w)||IsIconic(w))return TRUE;
        auto q=reinterpret_cast<Query*>(p);
        int k=kind(w);
        if(k>=0&&(k==q->wanted||q->wanted<0)&&browser(w)){q->found=w;return FALSE;}
        return TRUE;
    },(LPARAM)&query);
    return query.found;
}
HWND pinnedEditor{};
unsigned editorBinding=0;
std::wstring fileKey;
std::wstring editorKey(HWND w){
    auto t=caption(w);
    if(!ends(t,L"Visual Studio Code")&&!ends(t,L"Visual Studio Code - Insiders"))return {};
    if(t.find(L"● ")==0)t.erase(0,2);
    return t;
}
bool allowedEditor(){
    return pinnedEditor&&!fileKey.empty()&&IsWindowVisible(pinnedEditor)&&!IsIconic(pinnedEditor)
        &&editorKey(pinnedEditor)==fileKey&&(exe(pinnedEditor,L"Code.exe")||exe(pinnedEditor,L"Code - Insiders.exe"));
}
void pickEditor(HWND owner){
    std::vector<HWND> windows;
    EnumWindows([](HWND h,LPARAM p)->BOOL{
        if(IsWindowVisible(h)&&!IsIconic(h)&&!editorKey(h).empty()&&(exe(h,L"Code.exe")||exe(h,L"Code - Insiders.exe")))
            reinterpret_cast<std::vector<HWND>*>(p)->push_back(h);
        return TRUE;
    },(LPARAM)&windows);
    HMENU menu=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING|MF_DISABLED,0,windows.empty()?L"Open a VS Code file, then try again":L"Select a dedicated VS Code window");
    std::vector<std::wstring> keys;
    for(size_t i=0;i<windows.size();i++){
        keys.push_back(editorKey(windows[i]));
        AppendMenuW(menu,MF_STRING|(windows[i]==pinnedEditor&&keys.back()==fileKey?MF_CHECKED:0),100+i,keys.back().c_str());
    }
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING,1,L"Disconnect editor");
    POINT cur{};GetCursorPos(&cur);
    ModalTicker keepStreaming;
    int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,cur.x,cur.y,0,owner,nullptr);
    DestroyMenu(menu);
    if(choice>=100){++editorBinding;codePan=0;pinnedEditor=windows[choice-100];fileKey=keys[choice-100];}
    else if(choice==1){pinnedEditor=nullptr;fileKey.clear();}
    dirty=true;updatePanel();
}
int layoutChip(int s){return s==STRUCTY?118:s==DESKTOP?181:96+s;}   // Settings > Layouts buttons
int sceneButton(int s){const int id[]={13,14,15,16,40,92,117,180};return id[s];}
const wchar_t* sceneCaption(int s){
    const wchar_t* c[]={L"1    LeetCode",L"2    Game",L"3    Algro",L"4    CSES + VS Code",L"5    Chrome",L"6    Readest + VS Code",L"0    Structy",L"Desktop"};
    return c[s];
}
void selectScene(int next,bool follow){
    automatic=follow;
    if(next>=0&&next<sceneCount&&!listed(next))next=firstListed();
    if(next>=0&&next<sceneCount&&next!=scene){
        logLine(L"scene: %s",names[next]);
        ratios[scene]=split;scene=next;split=ratios[scene];pan=codePan=0;focusCode=false;resizeTools();
    }
    dirty=true;updatePanel();
}
