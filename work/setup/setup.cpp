// Upcast setup: one file that installs (or, run as "Uninstall Upcast.exe /uninstall", removes)
// Upcast for the current Windows user. No admin rights needed.
//
// The files ride along at the end of this program (see build-setup.ps1):
//   [setup program][core.zip][voices.zip][trailer]
// core:   Upcast, icon, avatars, quick start, Node.js, the TikTok chat helper
// voices: the text to speech helper and its voice engine (optional)
// The zips are unpacked with Windows' own tar.exe (Windows 10 1803 and later).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <tlhelp32.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <filesystem>
#include <algorithm>
#include <cmath>
#pragma comment(lib,"d2d1.lib")
#pragma comment(lib,"dwrite.lib")
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"advapi32.lib")
#pragma comment(lib,"user32.lib")
namespace fs=std::filesystem;

const wchar_t* version=L"8.0";
struct Trailer{char magic[16];unsigned long long coreOff,coreLen,voiceOff,voiceLen,coreSize,voiceSize;};   // sizes: unpacked
const char magicText[16]="UPCAST-PAYLOAD2";

// ---- State ---------------------------------------------------------------------------------
enum Page{Choose,Working,Done,Failed};
Page page=Choose;
bool uninstalling=false;
bool optVoices=true,optDesktop=true,optOpen=true,optWipe=false;
bool updating=false,running=false,hasPayload=false;
Trailer trailer{};
std::wstring selfPath,installDir,settingsDir,startLink,desktopLink;
std::mutex lock;std::wstring stepText,errorText;
std::atomic<float> stepFrom{0},stepTo{0};std::atomic<ULONGLONG> stepAt{0};std::atomic<float> stepSecs{1};
float shownProgress=0;
HWND win=nullptr;float ui=1;int hover=-1,pressed=-1;
ID2D1Factory* d2d=nullptr;IDWriteFactory* dw=nullptr;ID2D1HwndRenderTarget* rt=nullptr;ID2D1SolidColorBrush* pen=nullptr;
IDWriteTextFormat *fNormal=nullptr,*fTiny=nullptr,*fCaps=nullptr,*fHeading=nullptr;
const float W=420;
float pageH(){
    if(page==Choose)return uninstalling?266:382;
    if(page==Working)return 250;
    if(page==Done)return uninstalling?200:(optVoices?266:232);
    return 270;
}

// ---- Small helpers --------------------------------------------------------------------------
std::wstring knownFolder(REFKNOWNFOLDERID id){
    PWSTR p=nullptr;std::wstring r;
    if(SUCCEEDED(SHGetKnownFolderPath(id,0,nullptr,&p)))r=p;
    CoTaskMemFree(p);return r;
}
bool exists(const std::wstring& p){return GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES;}
void setStep(const std::wstring& t,float from,float to,float secs){
    {std::lock_guard<std::mutex> h(lock);stepText=t;}
    stepFrom=from;stepTo=to;stepSecs=secs;stepAt=GetTickCount64();
    InvalidateRect(win,nullptr,FALSE);
}
bool fail(const std::wstring& t){std::lock_guard<std::mutex> h(lock);errorText=t;return false;}
std::wstring lastError(){
    wchar_t* m=nullptr;DWORD e=GetLastError();
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER|FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,nullptr,e,0,(LPWSTR)&m,0,nullptr);
    std::wstring s=m?m:L"error "+std::to_wstring(e);LocalFree(m);
    while(!s.empty()&&(s.back()==L'\n'||s.back()==L'\r'||s.back()==L'.'))s.pop_back();
    return s;
}
bool isUnder(const std::wstring& path,const std::wstring& dir){
    return path.size()>dir.size()&&_wcsnicmp(path.c_str(),dir.c_str(),dir.size())==0&&(path[dir.size()]==L'\\'||path[dir.size()]==L'/');
}
std::vector<DWORD> upcastProcesses(){
    std::vector<DWORD> r;
    HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(s==INVALID_HANDLE_VALUE)return r;
    PROCESSENTRY32W e{sizeof(e)};
    for(BOOL ok=Process32FirstW(s,&e);ok;ok=Process32NextW(s,&e)){
        if(_wcsicmp(e.szExeFile,L"Upcast.exe"))continue;
        // Only the copy in the folder being installed to (a copy elsewhere is left alone).
        if(HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,e.th32ProcessID)){
            wchar_t path[MAX_PATH*2];DWORD n=MAX_PATH*2;
            if(QueryFullProcessImageNameW(p,0,path,&n)&&isUnder(path,installDir))r.push_back(e.th32ProcessID);
            CloseHandle(p);
        }
    }
    CloseHandle(s);return r;
}
// Node helpers started by Upcast: their program or a loaded module lives in the install folder.
std::vector<DWORD> helperProcesses(){
    std::vector<DWORD> r;
    HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(s==INVALID_HANDLE_VALUE)return r;
    PROCESSENTRY32W e{sizeof(e)};
    for(BOOL ok=Process32FirstW(s,&e);ok;ok=Process32NextW(s,&e)){
        if(_wcsicmp(e.szExeFile,L"node.exe"))continue;
        HANDLE m=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,e.th32ProcessID);
        if(m==INVALID_HANDLE_VALUE)continue;
        MODULEENTRY32W me{sizeof(me)};
        for(BOOL k=Module32FirstW(m,&me);k;k=Module32NextW(m,&me))
            if(isUnder(me.szExePath,installDir)){r.push_back(e.th32ProcessID);break;}
        CloseHandle(m);
    }
    CloseHandle(s);return r;
}
BOOL CALLBACK askToSave(HWND h,LPARAM pid){
    DWORD p=0;GetWindowThreadProcessId(h,&p);wchar_t t[32]{};GetWindowTextW(h,t,32);
    if(p==(DWORD)pid&&wcscmp(t,L"Upcast")==0)SendMessageTimeoutW(h,WM_TIMER,2,0,SMTO_ABORTIFHUNG,1500,nullptr);   // Upcast saves its settings on timer 2
    return TRUE;
}
void endProcess(DWORD pid){
    if(HANDLE p=OpenProcess(PROCESS_TERMINATE|SYNCHRONIZE,FALSE,pid)){TerminateProcess(p,0);WaitForSingleObject(p,5000);CloseHandle(p);}
}
void closeUpcast(){
    for(DWORD pid:upcastProcesses()){EnumWindows(askToSave,(LPARAM)pid);endProcess(pid);}
    for(int i=0;i<20;i++){
        auto h=helperProcesses();if(h.empty())break;
        if(i>=4)for(DWORD pid:h)endProcess(pid);   // they normally quit on their own once Upcast is gone
        Sleep(250);
    }
}
bool removeTree(const std::wstring& dir){
    for(int i=0;i<20;i++){
        std::error_code ec;fs::remove_all(dir,ec);
        if(!exists(dir))return true;
        Sleep(400);
    }
    return false;
}
// Copies one payload part to a temporary zip and unpacks it into the install folder.
bool unpack(unsigned long long off,unsigned long long len,const wchar_t* name){
    wchar_t tmp[MAX_PATH];GetTempPathW(MAX_PATH,tmp);
    std::wstring zip=std::wstring(tmp)+L"upcast-setup-"+std::to_wstring(GetCurrentProcessId())+L"-"+name+L".zip";
    HANDLE in=CreateFileW(selfPath.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(in==INVALID_HANDLE_VALUE)return fail(L"Couldn't read the setup file: "+lastError());
    HANDLE out=CreateFileW(zip.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_TEMPORARY,nullptr);
    if(out==INVALID_HANDLE_VALUE){CloseHandle(in);return fail(L"Couldn't write a temporary file: "+lastError());}
    LARGE_INTEGER at;at.QuadPart=(LONGLONG)off;SetFilePointerEx(in,at,nullptr,FILE_BEGIN);
    std::vector<char> buf(4<<20);bool ok=true;
    for(unsigned long long left=len;left&&ok;){
        DWORD want=(DWORD)std::min<unsigned long long>(left,buf.size()),got=0,put=0;
        ok=ReadFile(in,buf.data(),want,&got,nullptr)&&got==want&&WriteFile(out,buf.data(),got,&put,nullptr)&&put==got;
        left-=got;
    }
    CloseHandle(in);CloseHandle(out);
    if(!ok){DeleteFileW(zip.c_str());return fail(L"Couldn't copy the files out of setup. Is the disk full?");}
    wchar_t sys[MAX_PATH];GetSystemDirectoryW(sys,MAX_PATH);
    std::wstring tar=std::wstring(sys)+L"\\tar.exe";
    if(!exists(tar)){DeleteFileW(zip.c_str());return fail(L"This version of Windows is missing tar.exe. Upcast needs Windows 10 (version 1803 or later) or Windows 11.");}
    std::wstring cmd=L"\""+tar+L"\" -xf \""+zip+L"\" -C \""+installDir+L"\"";
    STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
    if(!CreateProcessW(tar.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){
        DeleteFileW(zip.c_str());return fail(L"Couldn't unpack the files: "+lastError());
    }
    WaitForSingleObject(pi.hProcess,INFINITE);DWORD code=1;GetExitCodeProcess(pi.hProcess,&code);
    CloseHandle(pi.hProcess);CloseHandle(pi.hThread);DeleteFileW(zip.c_str());
    if(code)return fail(L"Unpacking the files failed (tar exit code "+std::to_wstring(code)+L"). Is the disk full?");
    return true;
}
bool makeLink(const std::wstring& link){
    IShellLinkW* sl=nullptr;bool ok=false;
    if(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&sl)))){
        sl->SetPath((installDir+L"\\Upcast.exe").c_str());
        sl->SetWorkingDirectory(installDir.c_str());
        sl->SetIconLocation((installDir+L"\\upcast.ico").c_str(),0);
        sl->SetDescription(L"Portrait layouts for TikTok LIVE");
        IPersistFile* pf=nullptr;
        if(SUCCEEDED(sl->QueryInterface(IID_PPV_ARGS(&pf)))){ok=SUCCEEDED(pf->Save(link.c_str(),TRUE));pf->Release();}
        sl->Release();
    }
    return ok;
}
std::wstring uninstallKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Upcast";
void registerApp(unsigned long long kb){
    HKEY k;
    if(RegCreateKeyExW(HKEY_CURRENT_USER,uninstallKey.c_str(),0,nullptr,0,KEY_SET_VALUE,nullptr,&k,nullptr))return;
    auto str=[&](const wchar_t* n,const std::wstring& v){RegSetValueExW(k,n,0,REG_SZ,(const BYTE*)v.c_str(),DWORD((v.size()+1)*2));};
    auto num=[&](const wchar_t* n,DWORD v){RegSetValueExW(k,n,0,REG_DWORD,(const BYTE*)&v,4);};
    str(L"DisplayName",L"Upcast");str(L"DisplayVersion",version);str(L"Publisher",L"Upcast");
    str(L"DisplayIcon",installDir+L"\\upcast.ico");str(L"InstallLocation",installDir);
    str(L"UninstallString",L"\""+installDir+L"\\Uninstall Upcast.exe\" /uninstall");
    num(L"NoModify",1);num(L"NoRepair",1);num(L"EstimatedSize",(DWORD)kb);
    RegCloseKey(k);
}

// ---- The work (on its own thread) -------------------------------------------------------------
bool install(){
    setStep(L"Closing Upcast…",0,.06f,2);
    closeUpcast();
    setStep(L"Preparing the folder…",.06f,.1f,2);
    CreateDirectoryW(fs::path(installDir).parent_path().c_str(),nullptr);
    CreateDirectoryW(installDir.c_str(),nullptr);
    // The helpers are replaced as a whole, so voices left out now don't linger from before.
    if(exists(installDir+L"\\live")&&!removeTree(installDir+L"\\live"))
        return fail(L"Some Upcast files are still in use. Close Upcast and try again.");
    DeleteFileW((installDir+L"\\Uninstall.cmd").c_str());   // from the hand-made install
    float split=optVoices?.48f:.85f;
    setStep(L"Copying Upcast…",.1f,split,optVoices?14.f:10.f);
    if(!unpack(trailer.coreOff,trailer.coreLen,L"core"))return false;
    if(optVoices){
        setStep(L"Copying the voices…",split,.88f,18);
        if(!unpack(trailer.voiceOff,trailer.voiceLen,L"voices"))return false;
    }
    setStep(L"Adding shortcuts…",.88f,1,2);
    // The uninstaller is this program without the files at the end.
    {
        HANDLE in=CreateFileW(selfPath.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        HANDLE out=CreateFileW((installDir+L"\\Uninstall Upcast.exe").c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,0,nullptr);
        if(in!=INVALID_HANDLE_VALUE&&out!=INVALID_HANDLE_VALUE){
            std::vector<char> b((size_t)trailer.coreOff);DWORD got=0,put=0;
            if(ReadFile(in,b.data(),(DWORD)b.size(),&got,nullptr))WriteFile(out,b.data(),got,&put,nullptr);
        }
        if(in!=INVALID_HANDLE_VALUE)CloseHandle(in);
        if(out!=INVALID_HANDLE_VALUE)CloseHandle(out);
    }
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(!makeLink(startLink)){CoUninitialize();return fail(L"Couldn't add the Start menu shortcut.");}
    if(optDesktop)makeLink(desktopLink);else DeleteFileW(desktopLink.c_str());
    CoUninitialize();
    std::error_code ec;unsigned long long bytes=0;
    for(auto& f:fs::recursive_directory_iterator(installDir,ec))if(f.is_regular_file(ec))bytes+=f.file_size(ec);
    registerApp(bytes/1024);
    SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
    return true;
}
bool uninstall(){
    setStep(L"Closing Upcast…",0,.3f,2);
    closeUpcast();
    setStep(L"Removing shortcuts…",.3f,.5f,1);
    DeleteFileW(startLink.c_str());DeleteFileW(desktopLink.c_str());
    RegDeleteKeyW(HKEY_CURRENT_USER,uninstallKey.c_str());
    if(optWipe){
        setStep(L"Deleting your settings…",.5f,.7f,2);
        removeTree(settingsDir);
    }
    setStep(L"Removing Upcast…",.7f,1,4);
    // Everything but this running uninstaller; that goes a moment after it closes.
    std::error_code ec;
    for(auto& e:fs::directory_iterator(installDir,ec)){
        if(_wcsicmp(e.path().filename().c_str(),L"Uninstall Upcast.exe")==0)continue;
        fs::remove_all(e.path(),ec);
    }
    return true;
}
void finishUninstall(){
    std::wstring cmd=L"cmd.exe /c timeout /t 2 /nobreak >nul & rmdir /s /q \""+installDir+L"\"";
    STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
    wchar_t sys[MAX_PATH];GetSystemDirectoryW(sys,MAX_PATH);
    if(CreateProcessW(nullptr,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,sys,&si,&pi)){CloseHandle(pi.hProcess);CloseHandle(pi.hThread);}
}
void start(){
    page=Working;shownProgress=0;
    SetWindowPos(win,nullptr,0,0,(int)ceil(W*ui),(int)ceil(pageH()*ui),SWP_NOMOVE|SWP_NOZORDER);
    std::thread([]{
        bool ok=uninstalling?uninstall():install();
        PostMessageW(win,WM_APP+1,ok,0);
    }).detach();
}

// ---- Drawing ---------------------------------------------------------------------------------
constexpr int mint=0x86d9c6,text=0xe9e9e9,muted=0x858585,surface=0x151515,raised=0x1b1b1b,edge=0x272727,edgeOn=0x383838,rule=0x1f1f1f;
void color(int c,float a=1){pen->SetColor(D2D1::ColorF((UINT32)c,a));}
void box(float x,float y,float w,float h,float r,int c){color(c);rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x,y,x+w,y+h),r,r),pen);}
void outline(float x,float y,float w,float h,float r,int c){color(c);rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x+.5f,y+.5f,x+w-.5f,y+h-.5f),r,r),pen);}
void label(const std::wstring& t,float x,float y,float w,float h,int c,IDWriteTextFormat* f,int align=0,bool wrap=false){
    f->SetTextAlignment(align==0?DWRITE_TEXT_ALIGNMENT_LEADING:align==1?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_TRAILING);
    f->SetWordWrapping(wrap?DWRITE_WORD_WRAPPING_WRAP:DWRITE_WORD_WRAPPING_NO_WRAP);
    f->SetParagraphAlignment(wrap?DWRITE_PARAGRAPH_ALIGNMENT_NEAR:DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    color(c);rt->DrawText(t.c_str(),(UINT32)t.size(),f,D2D1::RectF(x,y,x+w,y+h),pen);
}
// The Upcast logo: the icon's 32x32 sprite, scaled by whole pixels so it stays crisp.
#include "logo32.h"
ID2D1Bitmap* logoBitmap=nullptr;
float logo(float x,float y,float size){
    if(!logoBitmap)rt->CreateBitmap(D2D1::SizeU(32,32),logo32,32*4,
        D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&logoBitmap);
    float scale=std::max(1.f,roundf(size*ui/32));     // device pixels per sprite pixel
    float s=32*scale/ui;
    float px=roundf(x*ui)/ui,py=roundf(y*ui)/ui;
    if(logoBitmap)rt->DrawBitmap(logoBitmap,D2D1::RectF(px,py,px+s,py+s),1,D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
    return s;
}
struct Hit{int id;float x,y,w,h;};std::vector<Hit> hits;
void button(int id,float x,float y,float w,const wchar_t* caption,int kind){   // kind 0 plain, 1 mint, 2 red
    hits.push_back({id,x,y,w,34});
    bool over=hover==id;
    int fill=kind==1?(over?0x1f4a43:0x173a35):kind==2?(over?0x4a1d22:0x351619):(over?raised:surface);
    int line=kind==1?(over?0x3f8c7e:0x2a6158):kind==2?(over?0x9c3a44:0x6b2a31):(over?edgeOn:edge);
    int ink=kind==1?(over?0xffffff:mint):kind==2?(over?0xffffff:0xff9a9a):(over?0xd6d6d6:0xa6a6a6);
    box(x,y,w,34,8,fill);outline(x,y,w,34,8,line);label(caption,x,y,w,34,ink,fNormal,1);
}
void toggle(int id,float y,const wchar_t* name,const std::wstring& note,bool on){
    hits.push_back({id,20,y,380,46});
    box(20,y,380,46,8,hover==id?raised:surface);outline(20,y,380,46,8,edge);
    label(name,34,y+5,300,20,on?0xffffff:0xd0d0d0,fNormal);
    label(note,34,y+24,300,17,muted,fTiny);
    float tx=400-14-30,ty=y+15;
    box(tx,ty,30,16,8,on?mint:0x333333);
    color(on?0x0f2f2a:0x9a9a9a);rt->FillEllipse(D2D1::Ellipse({on?tx+22:tx+8,ty+8},5.5f,5.5f),pen);
}
void section(std::wstring t,float y){for(auto& c:t)c=towupper(c);label(t,20,y,380,18,0x6c6c6c,fCaps);}
void header(const std::wstring& title,const std::wstring& sub){
    logo(24,24,44);
    label(title,82,24,280,26,0xffffff,fHeading);
    label(sub,82,50,300,18,muted,fTiny);
    if(page!=Working){
        hits.push_back({1,376,14,30,30});
        if(hover==1)box(376,14,30,30,7,raised);
        color(hover==1?0xffffff:0x9a9a9a);
        rt->DrawLine({385,23},{397,35},pen,1.4f);rt->DrawLine({397,23},{385,35},pen,1.4f);
    }
    box(0,88,W,1,0,rule);
}
std::wstring mb(unsigned long long bytes){return std::to_wstring((bytes+(1<<19))>>20)+L" MB";}
void paint(){
    if(!rt){
        RECT r;GetClientRect(win,&r);
        d2d->CreateHwndRenderTarget(D2D1::RenderTargetProperties(),D2D1::HwndRenderTargetProperties(win,D2D1::SizeU(r.right,r.bottom)),&rt);
        rt->SetDpi(96*ui,96*ui);rt->CreateSolidColorBrush(D2D1::ColorF(0xffffff),&pen);
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    }
    hits.clear();
    rt->BeginDraw();rt->Clear(D2D1::ColorF(0x101010));
    float h=pageH();
    if(page==Choose&&!uninstalling){
        header(updating?L"Update Upcast":L"Install Upcast",std::wstring(L"Portrait layouts for TikTok LIVE  ·  version ")+version);
        section(L"Installs to",106);
        box(20,128,380,34,8,0x121212);outline(20,128,380,34,8,edge);
        {   // long paths keep their end in view
            std::wstring p=installDir;if(p.size()>52)p=L"…"+p.substr(p.size()-51);
            label(p,32,128,356,34,0xb0b0b0,fTiny);
        }
        toggle(2,176,L"Voices",L"Chat read aloud in character voices  ·  "+mb(trailer.voiceSize)+L" more",optVoices);
        toggle(3,230,L"Desktop shortcut",L"Upcast is always added to the Start menu",optDesktop);
        if(running)label(L"Upcast is open: setup will close it. If you're live, end the stream first.",20,284,380,30,0xffc681,fTiny,1);
        else if(updating)label(L"Your layouts, settings and voice key are kept.",20,284,380,30,muted,fTiny,1);
        else label(L"Needs nothing else: Node.js comes included.",20,284,380,30,muted,fTiny,1);
        button(4,20,h-54,184,L"Cancel",0);
        button(5,216,h-54,184,updating?L"Update":L"Install",1);
    }else if(page==Choose){
        header(L"Uninstall Upcast",std::wstring(L"Version ")+version);
        toggle(8,106,L"Also delete my settings",L"Layouts, voice key, word list and the downloaded voice model",optWipe);
        if(running)label(L"Upcast is open: it will be closed. If you're live, end the stream first.",20,164,380,30,0xffc681,fTiny,1);
        else label(optWipe?L"Everything Upcast saved on this PC goes too.":L"Settings stay, so a later install picks up where you left off.",20,164,380,30,muted,fTiny,1);
        button(4,20,h-54,184,L"Cancel",0);
        button(9,216,h-54,184,L"Uninstall",2);
    }else if(page==Working){
        header(uninstalling?L"Uninstalling Upcast…":updating?L"Updating Upcast…":L"Installing Upcast…",L"This takes a minute");
        std::wstring t;{std::lock_guard<std::mutex> g(lock);t=stepText;}
        label(t,20,118,380,24,text,fNormal);
        box(20,156,380,6,3,0x262626);
        box(20,156,std::max(6.f,380*shownProgress),6,3,mint);
        label(std::to_wstring(int(shownProgress*100+.5f))+L"%",20,170,380,20,muted,fTiny,2);
    }else if(page==Done){
        if(uninstalling){
            header(L"Upcast was removed",optWipe?L"Its settings were deleted too":L"Your settings were kept");
            label(L"Thanks for streaming with Upcast.",20,106,380,30,muted,fNormal);
            button(7,216,h-54,184,L"Close",1);
        }else{
            header(updating?L"Upcast is updated":L"Upcast is installed",L"Find it in the Start menu"+std::wstring(optDesktop?L" and on your desktop":L""));
            toggle(6,106,L"Open Upcast now",L"Then add its window to TikTok LIVE Studio",optOpen);
            if(optVoices)label(L"The first voice takes a moment: the free voice model downloads once.",20,164,380,24,muted,fTiny,1);
            button(7,216,h-54,184,L"Finish",1);
        }
    }else{
        header(uninstalling?L"Couldn't uninstall Upcast":L"Couldn't install Upcast",L"Nothing you did wrong");
        std::wstring t;{std::lock_guard<std::mutex> g(lock);t=errorText;}
        label(t,20,106,380,90,0xffc681,fNormal,0,true);
        button(7,216,h-54,184,L"Close",0);
    }
    if(rt->EndDraw()==D2DERR_RECREATE_TARGET){if(logoBitmap)logoBitmap->Release();logoBitmap=nullptr;pen->Release();rt->Release();pen=nullptr;rt=nullptr;}
}

// ---- Window ----------------------------------------------------------------------------------
int hitAt(float x,float y){for(auto& h:hits)if(x>=h.x&&x<=h.x+h.w&&y>=h.y&&y<=h.y+h.h)return h.id;return -1;}
void resizeForDpi(){
    ui=GetDpiForWindow(win)/96.f;
    if(rt){if(logoBitmap)logoBitmap->Release();logoBitmap=nullptr;pen->Release();rt->Release();pen=nullptr;rt=nullptr;}
    SetWindowPos(win,nullptr,0,0,(int)ceil(W*ui),(int)ceil(pageH()*ui),SWP_NOMOVE|SWP_NOZORDER);
}
void act(int id){
    if(id==1||id==4){if(page!=Working)DestroyWindow(win);return;}
    if(id==2)optVoices=!optVoices;
    if(id==3)optDesktop=!optDesktop;
    if(id==6)optOpen=!optOpen;
    if(id==8)optWipe=!optWipe;
    if(id==5||id==9){start();return;}
    if(id==7){
        if(page==Done&&!uninstalling&&optOpen){
            STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};std::wstring exe=installDir+L"\\Upcast.exe";
            if(CreateProcessW(exe.c_str(),nullptr,nullptr,nullptr,FALSE,0,nullptr,installDir.c_str(),&si,&pi)){CloseHandle(pi.hProcess);CloseHandle(pi.hThread);}
        }
        if(page==Done&&uninstalling)finishUninstall();
        DestroyWindow(win);return;
    }
    InvalidateRect(win,nullptr,FALSE);
}
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM k,LPARAM l){
    float x=GET_X_LPARAM(l)/ui,y=GET_Y_LPARAM(l)/ui;
    switch(m){
    case WM_PAINT:{PAINTSTRUCT ps;BeginPaint(w,&ps);paint();EndPaint(w,&ps);return 0;}
    case WM_SIZE:if(rt){rt->Resize(D2D1::SizeU(LOWORD(l),HIWORD(l)));}InvalidateRect(w,nullptr,FALSE);return 0;
    case WM_DPICHANGED:{RECT* r=(RECT*)l;SetWindowPos(w,nullptr,r->left,r->top,0,0,SWP_NOSIZE|SWP_NOZORDER);resizeForDpi();return 0;}
    case WM_MOUSEMOVE:{
        TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,w,0};TrackMouseEvent(&t);
        int id=hitAt(x,y);if(id!=hover){hover=id;InvalidateRect(w,nullptr,FALSE);}
        SetCursor(LoadCursor(nullptr,id>=0?IDC_HAND:IDC_ARROW));return 0;
    }
    case WM_SETCURSOR:if(LOWORD(l)==HTCLIENT)return TRUE;break;
    case WM_MOUSELEAVE:hover=-1;InvalidateRect(w,nullptr,FALSE);return 0;
    case WM_LBUTTONDOWN:{
        int id=hitAt(x,y);
        if(id<0){ReleaseCapture();SendMessageW(w,WM_NCLBUTTONDOWN,HTCAPTION,0);return 0;}
        pressed=id;SetCapture(w);return 0;
    }
    case WM_LBUTTONUP:{
        int id=hitAt(x,y);ReleaseCapture();
        if(id>=0&&id==pressed){pressed=-1;act(id);}
        pressed=-1;return 0;
    }
    case WM_KEYDOWN:
        if(k==VK_ESCAPE&&page!=Working&&page!=Done)DestroyWindow(w);
        if(k==VK_RETURN){
            if(page==Choose)act(uninstalling?9:5);
            else if(page==Done||page==Failed)act(7);
        }
        return 0;
    case WM_TIMER:{
        if(page!=Working)return 0;
        float secs=std::max(.1f,stepSecs.load()),t=(GetTickCount64()-stepAt.load())/1000.f;
        float target=stepFrom+(stepTo-stepFrom)*std::min(.94f,1-expf(-t/secs*1.6f));
        shownProgress+=(std::max(shownProgress,target)-shownProgress)*.25f;
        InvalidateRect(w,nullptr,FALSE);return 0;
    }
    case WM_APP+1:
        page=k?Done:Failed;shownProgress=1;
        SetWindowPos(w,nullptr,0,0,(int)ceil(W*ui),(int)ceil(pageH()*ui),SWP_NOMOVE|SWP_NOZORDER);
        InvalidateRect(w,nullptr,FALSE);SetForegroundWindow(w);return 0;
    case WM_CLOSE:if(page==Working)return 0;break;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,m,k,l);
}
void font(IDWriteTextFormat*& f,float size,DWRITE_FONT_WEIGHT weight){
    dw->CreateTextFormat(L"Segoe UI",nullptr,weight,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"en-us",&f);
}
bool readTrailer(){
    HANDLE f=CreateFileW(selfPath.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    LARGE_INTEGER size{},at{};GetFileSizeEx(f,&size);
    bool ok=false;
    if(size.QuadPart>(LONGLONG)sizeof(Trailer)){
        at.QuadPart=size.QuadPart-sizeof(Trailer);SetFilePointerEx(f,at,nullptr,FILE_BEGIN);
        DWORD got=0;
        ok=ReadFile(f,&trailer,sizeof(trailer),&got,nullptr)&&got==sizeof(trailer)&&memcmp(trailer.magic,magicText,16)==0&&
           trailer.coreOff+trailer.coreLen<=(unsigned long long)size.QuadPart&&trailer.voiceOff+trailer.voiceLen<=(unsigned long long)size.QuadPart;
    }
    CloseHandle(f);return ok;
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR args,int){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    wchar_t self[MAX_PATH];GetModuleFileNameW(nullptr,self,MAX_PATH);selfPath=self;
    uninstalling=wcsstr(args,L"/uninstall")!=nullptr;
    hasPayload=readTrailer();
    std::wstring local=knownFolder(FOLDERID_LocalAppData);
    installDir=local+L"\\Programs\\Upcast";settingsDir=local+L"\\Upcast";
    startLink=knownFolder(FOLDERID_Programs)+L"\\Upcast.lnk";
    desktopLink=knownFolder(FOLDERID_Desktop)+L"\\Upcast.lnk";
    if(const wchar_t* t=wcsstr(args,L"/test=")){   // for trying setup without touching the real install
        std::wstring root=t+6;if(!root.empty()&&root[0]==L'"')root=root.substr(1,root.find(L'"',1)-1);
        installDir=root+L"\\Programs\\Upcast";settingsDir=root+L"\\Upcast";
        startLink=root+L"\\Start menu Upcast.lnk";desktopLink=root+L"\\Desktop Upcast.lnk";
        uninstallKey=L"Software\\UpcastSetupTest";
        CreateDirectoryW(root.c_str(),nullptr);
    }
    updating=exists(installDir+L"\\Upcast.exe");
    running=!upcastProcesses().empty();
    if(updating){optVoices=exists(installDir+L"\\live\\tts.mjs");optDesktop=exists(desktopLink);}
    if(!uninstalling&&!hasPayload){
        MessageBoxW(nullptr,L"This copy of Upcast setup is incomplete. Download it again.",L"Upcast setup",MB_ICONERROR);
        return 1;
    }
    if(uninstalling&&!updating&&!exists(startLink)){
        MessageBoxW(nullptr,L"Upcast isn't installed.",L"Upcast",MB_ICONINFORMATION);return 0;
    }
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&d2d);
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)&dw);
    font(fNormal,13,DWRITE_FONT_WEIGHT_NORMAL);font(fTiny,11.4f,DWRITE_FONT_WEIGHT_NORMAL);
    font(fCaps,10.6f,DWRITE_FONT_WEIGHT_SEMI_BOLD);font(fHeading,19,DWRITE_FONT_WEIGHT_SEMI_BOLD);
    WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.lpszClassName=L"UpcastSetup";
    wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.style=CS_DROPSHADOW;
    RegisterClassW(&wc);
    win=CreateWindowExW(WS_EX_APPWINDOW,L"UpcastSetup",uninstalling?L"Uninstall Upcast":L"Upcast setup",WS_POPUP|WS_MINIMIZEBOX|WS_SYSMENU,
                        0,0,100,100,nullptr,nullptr,inst,nullptr);
    DWORD round=2;DwmSetWindowAttribute(win,33,&round,sizeof(round));          // rounded corners (Windows 11)
    COLORREF border=RGB(0x2a,0x2a,0x2a);DwmSetWindowAttribute(win,34,&border,sizeof(border));
    BOOL dark=TRUE;DwmSetWindowAttribute(win,20,&dark,sizeof(dark));
    ui=GetDpiForWindow(win)/96.f;
    {   // centered on the screen with the mouse
        POINT p;GetCursorPos(&p);MONITORINFO mi{sizeof(mi)};GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
        HMONITOR mon=MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST);UINT dx=96,dy=96;
        using GetDpi=HRESULT(WINAPI*)(HMONITOR,int,UINT*,UINT*);
        if(auto f=(GetDpi)GetProcAddress(LoadLibraryW(L"shcore.dll"),"GetDpiForMonitor"))f(mon,0,&dx,&dy);
        ui=dx/96.f;
        int w=(int)ceil(W*ui),h=(int)ceil(pageH()*ui);
        SetWindowPos(win,nullptr,(mi.rcWork.left+mi.rcWork.right-w)/2,(mi.rcWork.top+mi.rcWork.bottom-h)/2-int(40*ui),w,h,SWP_NOZORDER);
    }
    ShowWindow(win,SW_SHOW);SetForegroundWindow(win);
    SetTimer(win,1,30,nullptr);
    MSG msg;while(GetMessageW(&msg,nullptr,0,0)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return 0;
}
