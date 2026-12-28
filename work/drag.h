#pragma once
// Dragging the viewer or the panel by hand. Windows' own title bar drag holds the whole app until
// the button is let go, which froze the stream; here each mouse move just places the window, so
// frames keep coming in between.
HWND dragged=nullptr;float dragAtX=0,dragAtY=0;   // the window being dragged; where it was grabbed, as a share of its size
// The window's top left corner that keeps the grabbed spot under the mouse, also when its size
// changes on the way (a screen with other scaling).
POINT dragSpot(POINT mouse,float atX,float atY,int w,int h){return {mouse.x-LONG(roundf(atX*w)),mouse.y-LONG(roundf(atY*h))};}
void dragWindow(HWND w){
    POINT m{};RECT r{};
    if(!GetCursorPos(&m)||!GetWindowRect(w,&r)||r.right<=r.left||r.bottom<=r.top)return;
    SetCapture(w);
    dragged=w;dragAtX=float(m.x-r.left)/(r.right-r.left);dragAtY=float(m.y-r.top)/(r.bottom-r.top);
}
// Call first in a window's procedure. True when the message belonged to the drag.
bool dragMessage(HWND w,UINT m,WPARAM k){
    if(!dragged||dragged!=w)return false;
    if(m==WM_CAPTURECHANGED){dragged=nullptr;return false;}
    if(m==WM_LBUTTONUP||(m==WM_MOUSEMOVE&&!(k&MK_LBUTTON))){dragged=nullptr;ReleaseCapture();return true;}
    if(m!=WM_MOUSEMOVE)return false;
    POINT at{};RECT r{};
    if(GetCursorPos(&at)&&GetWindowRect(w,&r)){
        POINT to=dragSpot(at,dragAtX,dragAtY,r.right-r.left,r.bottom-r.top);
        if(to.x!=r.left||to.y!=r.top)SetWindowPos(w,nullptr,to.x,to.y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    }
    return true;
}
