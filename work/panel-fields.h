// Control panel text fields (test chat, TikTok username) and the viewers status line.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
// Test chat (Voice page): type what a viewer would, Enter sends it through the same path
// as real TikTok chat, from a test viewer.
// Text fields: a hidden Windows text box does the editing (typing, selection, Ctrl+A, copy/paste,
// undo); the panel draws the text, selection and caret itself, in the panel's own font.
struct TextField{HWND e=nullptr;WNDPROC old=nullptr;float x,y,w,textX;float scroll=0;};
TextField chatField{nullptr,nullptr,20,471,230,30},userField{nullptr,nullptr,20,386,312,46};
#define chatEdit chatField.e
#define userEdit userField.e
bool caretOn=true;TextField* fieldDrag=nullptr;DWORD fieldAnchor=0;
std::wstring chatLast,chatAsId,chatAsName;
void newTestChatter(){chatAsName=testName();chatAsId=L"~test~"+chatAsName;}
std::wstring editText(HWND e){
    if(!e)return L"";
    int n=GetWindowTextLengthW(e);std::wstring t(size_t(n)+1,L'\0');
    GetWindowTextW(e,t.data(),n+1);t.resize(size_t(n));return t;
}
TextField* focusedField(){HWND f=GetFocus();return f&&f==chatEdit?&chatField:f&&f==userEdit?&userField:nullptr;}
// Common keys: Ctrl+A selects all; no beeps for Enter, Tab, Esc, Ctrl+A, Ctrl+Backspace.
bool editCommonKey(HWND h,UINT m,WPARAM k){
    if(m==WM_KEYDOWN&&k=='A'&&GetKeyState(VK_CONTROL)<0){SendMessageW(h,EM_SETSEL,0,-1);caretOn=true;updatePanel();return true;}
    return m==WM_CHAR&&(k==L'\r'||k==L'\t'||k==0x1b||k==1||k==0x7f);
}
LRESULT editAfter(HWND h,WNDPROC old,UINT m,WPARAM k,LPARAM l){
    LRESULT r=CallWindowProcW(old,h,m,k,l);
    if(m==WM_KEYDOWN||m==WM_CHAR||m==WM_PASTE||m==WM_CUT||m==WM_CLEAR||m==WM_UNDO||m==EM_SETSEL||m==WM_SETTEXT){caretOn=true;updatePanel();}
    return r;
}
void sendTestChat(){
    std::wstring t=editText(chatEdit);
    for(auto& c:t)if(c==L'\r'||c==L'\n'||c==L'\t')c=L' ';
    while(!t.empty()&&iswspace(t.back()))t.pop_back();
    while(!t.empty()&&iswspace(t[0]))t.erase(0,1);
    if(t.empty())return;
    if(chatAsId.empty())newTestChatter();
    {std::lock_guard<std::mutex> hold(liveLock);liveQueue.push_back({2,chatAsId,chatAsName,t});}
    chatLast=t;SetWindowTextW(chatEdit,L"");dirty=true;updatePanel();
}
LRESULT CALLBACK chatEditProc(HWND h,UINT m,WPARAM k,LPARAM l){
    if(m==WM_KEYDOWN){
        if(k==VK_RETURN){sendTestChat();return 0;}
        if(k==VK_ESCAPE){SetFocus(controls);return 0;}
        if(k==VK_UP&&!chatLast.empty()){
            SetWindowTextW(h,chatLast.c_str());SendMessageW(h,EM_SETSEL,chatLast.size(),chatLast.size());return 0;
        }
    }
    if(editCommonKey(h,m,k))return 0;
    return editAfter(h,chatField.old,m,k,l);
}
// The username is saved when you leave the box (Enter, Tab, or clicking elsewhere); Esc undoes.
void commitUser(){
    std::wstring clean=cleanHandle(editText(userEdit));
    if(clean!=tiktokUser){
        bool other=otherStreamer(clean,tiktokUser);
        {std::lock_guard<std::mutex> hold(liveLock);tiktokUser=clean;}
        restartLive();
        if(other){liveForget();crowdForget();voiceForget();}   // the last streamer's characters, effects and chat go
        changed();
    }
    if(editText(userEdit)!=clean)SetWindowTextW(userEdit,clean.c_str());
}
LRESULT CALLBACK userEditProc(HWND h,UINT m,WPARAM k,LPARAM l){
    if(m==WM_KEYDOWN){
        if(k==VK_RETURN||k==VK_TAB){SetFocus(controls);return 0;}
        if(k==VK_ESCAPE){SetWindowTextW(h,tiktokUser.c_str());SetFocus(controls);return 0;}
    }
    if(editCommonKey(h,m,k))return 0;
    return editAfter(h,userField.old,m,k,l);
}
void makeFields(){
    if(chatEdit||!controls)return;
    for(auto* f:{&chatField,&userField}){
        // Kept outside the visible area: it only holds the text and the selection.
        f->e=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,-4000,-4000,600,24,controls,
                             (HMENU)(INT_PTR)(f==&chatField?900:901),GetModuleHandleW(nullptr),nullptr);
        SendMessageW(f->e,EM_SETLIMITTEXT,f==&chatField?200:60,0);
        f->old=(WNDPROC)SetWindowLongPtrW(f->e,GWLP_WNDPROC,(LONG_PTR)(f==&chatField?chatEditProc:userEditProc));
    }
    SetWindowTextW(userEdit,tiktokUser.c_str());
}
// The text's layout in the panel font: one line, centered in the 32-high field.
com_ptr<IDWriteTextLayout> fieldLayout(const std::wstring& t){
    com_ptr<IDWriteTextLayout> l;
    if(FAILED(writing->CreateTextLayout(t.c_str(),(UINT32)t.size(),normal.get(),100000,32,l.put())))return nullptr;
    l->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);l->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    l->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    return l;
}
// Character index under panel x (for clicks and drags in a field).
DWORD fieldIndex(TextField& f,float px){
    std::wstring t=editText(f.e);
    auto l=fieldLayout(t);if(!l)return DWORD(t.size());
    BOOL trailing=FALSE,inside=FALSE;DWRITE_HIT_TEST_METRICS m{};
    l->HitTestPoint(px-f.textX+f.scroll,16,&trailing,&inside,&m);
    return std::min<DWORD>(DWORD(t.size()),m.textPosition+(trailing?m.length:0));
}
void focusField(TextField& f){
    makeFields();
    if(GetFocus()!=f.e)SetFocus(f.e);
    caretOn=true;SetTimer(controls,8,530,nullptr);updatePanel();
}
std::pair<std::wstring,bool> liveText(){
    std::wstring state,detail;
    {std::lock_guard<std::mutex> hold(liveLock);state=liveState;detail=liveDetail;}
    std::wstring count;   // the account's own status (the character count is on the Viewers page)
    if(tiktokUser.empty())return{L"Type your TikTok username to connect",false};
    if(!viewersOn&&!voiceOn&&!requestsOn)return{L"Not connected  ·  turn on characters, voices or requests",false};
    if(state==L"live")return{L"Connected to @"+tiktokUser+L" LIVE"+count,true};
    if(state==L"offline")return{L"Waiting for @"+tiktokUser+L" to go LIVE"+count,false};
    if(state==L"connecting")return{L"Connecting to @"+tiktokUser+L"…"+count,false};
    if(state==L"error")return{L"Can't connect: "+detail.substr(0,40)+count,false};
    return{L"Starting…"+count,false};
}
