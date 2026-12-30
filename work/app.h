// Shared state: system headers, the scenes, settings values and the graphics objects every part uses.
// Part of Upcast; included first by Portrait.cpp (one build unit).
#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <psapi.h>
#pragma comment(lib,"advapi32.lib")
#include <dwmapi.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d2d1_1.h>
#include <d2d1effects_2.h>
#pragma comment(lib,"dxguid.lib")
#include <dwrite.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#include <wincodec.h>
#include <mutex>
#include <set>
#pragma comment(lib,"windowscodecs.lib")
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <algorithm>
#include <string>
#include <vector>
#include <unordered_map>
#include <cmath>
#include <thread>
#include <chrono>
#include <windowsx.h>
#include <shlobj.h>
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"windowsapp.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"d2d1.lib")
#pragma comment(lib,"dwrite.lib")

using namespace winrt;
using namespace winrt::Windows::Graphics::Capture;
using namespace winrt::Windows::Graphics::DirectX;
using namespace winrt::Windows::Graphics::DirectX::Direct3D11;
using Access = ::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess;
constexpr auto pixelType = DirectXPixelFormat::B8G8R8A8UIntNormalized;
constexpr auto title = L"Upcast";
HWND output{}, chrome{};
// Menus and message boxes run their own message loop, which starves the frame
// clock. A plain timer keeps frames flowing to Studio while one is open.
// Milliseconds, from the performance counter. GetTickCount64 only moves every ~16 ms: at 60
// frames a second that makes motion and fades step unevenly. Everything in Upcast uses this.
inline ULONGLONG nowMs(){
    static LARGE_INTEGER hz{};if(!hz.QuadPart)QueryPerformanceFrequency(&hz);
    LARGE_INTEGER c{};QueryPerformanceCounter(&c);return ULONGLONG(c.QuadPart/hz.QuadPart*1000+c.QuadPart%hz.QuadPart*1000/hz.QuadPart);
}
// Frames the stream draws a second: 30 or 60 (Settings > Stream; match TikTok LIVE Studio).
int frameRate=30;
struct ModalTicker{ModalTicker(){if(output)SetTimer(output,3,1000/frameRate,nullptr);}~ModalTicker(){if(output)KillTimer(output,3);}};
int W=720,H=1280, split=45, pan=0, codePan=0;
int units=80,detail=1;
com_ptr<ID2D1Effect> sharpener;
void refreshMonitor();
bool paused=false, focusCode=false;
HWND controls{};
int pointerStyle=0, divider=1;
enum Scene { LC, GAME, ALGRO, CSES, WEB, READ, STRUCTY, DESKTOP };   // GAME: a picked game window; WEB: any other Chrome tab (opt-in); READ: Readest + VS Code; STRUCTY: a Structy problem; DESKTOP: a whole screen
constexpr int sceneCount=8;
bool coding(int s){return s==CSES||s==READ;}   // scenes with a connected VS Code window at the bottom
// Extra in-app zoom (percent) for the top and bottom sections, per scene.
int zoomTop[sceneCount]={100,100,100,100,100,100,100,100},zoomBottom[sceneCount]={100,100,100,100,100,100,100,100};
constexpr int zoomMin=100,zoomMax=300,zoomStep=10;
bool zoomPan=true;
bool wheelZoom=true;
// Spotify "now playing" card: 0 off, 1 bottom left, 2 bottom right.
int musicCard=0;
int musicSize=100;   // card scale in percent
// Viewers who chat drop in as pixel characters (crowd.h).
bool viewersOn=false;
int viewersSize=100;
int viewersText=100;   // name tags and speech bubbles, percent
int streamText=100;    // Be right back screen and status cards, percent
constexpr int viewersSizeMin=60,viewersSizeMax=180;
int viewersMax=14;   // most characters on screen at once (Stream page slider, applies live)
constexpr int viewersMaxMin=6,viewersMaxMax=30;
std::wstring tiktokUser;
int panelTab=0;   // control panel page: 0 Layout, 1 Stream, 2 Voice, 3 Settings, 4 Viewers, 5 Music, 6 Timer, 7 Camera
bool voiceOn=false,voiceAll=false;   // text to speech; voiceAll reads every chat line, not just .messages
std::wstring voiceNote;ULONGLONG voiceNoteAt=0;   // a short "why that wasn't read" under the test chat
int voiceVolume=100,voiceEngine=0;  // engine: 0 free voices, 1 ElevenLabs, 2 ElevenLabs for gifts
extern std::wstring voiceKey;
void retryKey();std::wstring keyStored;bool keyUnread=false;   // a saved key that could not be decrypted yet: kept, retried
std::wstring protectKey(const std::wstring& key);
void propsLoad(const std::wstring& ini);void propsSave(const std::wstring& ini);   // props.h
void requestsLoad(const std::wstring& ini);void requestsSave(const std::wstring& ini);   // requests.h
std::wstring unprotectKey(const std::wstring& hex);
std::wstring gameExe;   // the picked game's program file, e.g. VALORANT-Win64-Shipping.exe
// Game zoom: 100% shows the whole game across the frame; higher crops the sides and grows
// the picture taller, until it fills the portrait frame at about 316%.
constexpr int gameZoomMin=100,gameZoomMax=320;
bool gameBlur=true;   // blurred copy of the game above and below the picture
// Desktop: a whole screen across the frame (desktop.h). Zoom works like the game's (100% shows all of it,
// about 316% fills the frame); zoomed in, the view follows the mouse.
constexpr int deskZoomMin=100,deskZoomMax=320;
bool deskBlur=true;          // blurred copy of the screen above and below the picture
std::wstring deskScreen;     // the monitor shown, by device name (\\.\DISPLAY2); empty: the main one
int gameDefaultZoom(const std::wstring& exe);
D2D1_RECT_F musicBox{};bool musicBoxOn=false;   // the Spotify card this frame (viewers stand on it)
constexpr int musicSizeMin=60,musicSizeMax=180;
struct NowPlaying{
    bool active=false,playing=false;
    std::wstring title,artist;
    double pos=0,length=0;ULONGLONG sampledAt=0;
    std::vector<uint8_t> art;unsigned artVersion=0;unsigned version=0;
};
std::mutex musicLock;NowPlaying music;  // Shift+scroll over a streamed window zooms the stream
constexpr UINT WM_WHEELZOOM=WM_APP+5;   // a zoomed section slides sideways when the mouse nears its edge
int readView=0;   // Readest + VS Code: 0 fit the page, 1 fill the width from the top, 2 follow the mouse
int scene=LC, effect=0, ratios[sceneCount]={45,50,45,45,50,50,45,50}, boardMode=2, pageMode=2, editorZoom=0;
int editorLeft=0;
int magnification=225;
// TikTok's phone app fills tall screens (about 9:19.5) with the 9:16 video and cuts
// roughly 9% off each side. Phone-safe mode lays the scene out inside that visible area.
int phoneSafe=1;
// Hidden viewer: the window stays open and full size (Studio keeps capturing it),
// parked just past the right edge of the desktop. The panel shows a live preview.
bool viewerHidden=false;RECT shownRect{};
// True while the selected scene's page is on stream (not a Standby/waiting card).
bool sceneShowing=false;
void updatePanel();
void panelToast(const std::wstring& text,ULONGLONG ms,bool warn=false);   // a short note in the control panel (panel.h)
void setShowing(bool v){if(v!=sceneShowing){sceneShowing=v;updatePanel();}}
// Stream preview placement inside the panel (panel units).
constexpr int panelBase=388;   // the panel's width; everything on it is placed from this
constexpr int previewX=panelBase+16,previewW=360,previewH=640;
int previewTop();
constexpr float phoneInset=.09f;
D2D1_MATRIX_3X2_F baseXf=D2D1::Matrix3x2F::Identity();
bool trackRow=true,dragZoom=false,dragVolume=false,dragCrowd=false;
void resizeTools();
bool automatic=true;
// Show other Chrome tabs as the Chrome scene (private pages always stay hidden).
bool chromeTabs=false;
// Which scenes the Layout page offers (Settings > Layouts), one bit per Scene. A hidden scene never streams.
int shownScenes=255;
constexpr int allScenes=(1<<sceneCount)-1;
bool listed(int s){return s>=0&&s<sceneCount&&(shownScenes>>s&1);}
const int tileOrder[]={0,1,2,3,5,6,7};   // LeetCode, Game, Algro, CSES, Readest, Structy, Desktop: the scene buttons; Chrome has its own row
std::vector<int> tiles(){std::vector<int> t;for(int s:tileOrder)if(listed(s))t.push_back(s);return t;}
int firstListed(){auto t=tiles();return t.empty()?0:t[0];}
int chromeRow=78;   // how far the rows under the scene buttons move down (two rows of buttons = 0)
void placeScenes(){int rows=int(tiles().size()+1)/2;chromeRow=39*(rows-2)+(listed(4)?39:0);}
// Start on a scene that's shown: Upcast starts on LeetCode, which Settings > Layouts may hide.
void startOnListedScene(){if(!listed(scene)){scene=firstListed();split=ratios[scene];}}
// Games and Chrome are framed as one picture, not split.
bool framed(int s){return s==GAME||s==WEB;}
// One picture, no problem/code split: games, Chrome and the desktop.
bool whole(int s){return framed(s)||s==DESKTOP;}
int& framing(){return scene==WEB?pageMode:boardMode;}
const wchar_t *names[]={L"LeetCode",L"Game",L"Algro",L"CSES + VS Code",L"Chrome",L"Readest + VS Code",L"Structy",L"Desktop"};
POINT mouse={-1,-1};
com_ptr<ID2D1PathGeometry> arrowShape;
com_ptr<ID2D1Factory> factory2d;
com_ptr<IDWriteFactory> writing;
std::wstring prefs;
int uiScale=100;bool confirmClose=true;   // Settings page: panel size on top of Windows scaling; ask before closing
void openPanel();
bool voicesInstalled();
void setViewerHidden(bool hide);
void updatePanel();

com_ptr<ID3D11Device> gpu;
com_ptr<ID3D11DeviceContext> ctx;
com_ptr<IDXGISwapChain1> chain;
com_ptr<ID2D1DeviceContext> dc;
com_ptr<ID2D1SolidColorBrush> ink;
com_ptr<IDWriteTextFormat> font;
IDirect3DDevice device{nullptr};
std::wstring status;
bool dirty=true;
int camBand(),camTop(),camLow();bool camMoving();void camToggle();void camToggleFull();void camToggleBlur();   // camera.h: the room your camera takes (all of it; at the top; at the bottom), and whether that's changing

ULONGLONG invalidSince=0;
constexpr int sampleRows=1100;   // rows of the Chrome frame read back for layout detection
int capacity(int n){return ((n+255)/256)*256;}
struct Bounds {int left, end, right, edge, y;};
Bounds b{};
