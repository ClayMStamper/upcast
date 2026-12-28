// Focus timer (Pomodoro): sprints of 30, 45 or 60 minutes with 10, 15 or 20 minute breaks.
// A card on stream shows the time left; a ten-second countdown sound and a Windows notification mark each end.
// The timer runs on the wall clock, so it survives a restart of Upcast. The rules (pomo*) are
// plain functions on a Pomo, tested in zoomcheck.cpp; drawing, sound and the notification follow.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
#include <mmsystem.h>
#pragma comment(lib,"winmm.lib")
void changed();void openPanel();

constexpr int pomoFocusChoices[3]={30,45,60},pomoBreakChoices[3]={10,15,20};
constexpr int pomoSizeMin=60,pomoSizeMax=180;
struct Pomo{
    int focusMin=45,breakMin=15;
    int phase=0;           // 0 not started, 1 sprint, 2 break
    bool paused=false;
    long long endsAt=0;    // wall clock (ms since 1970) when the running phase ends
    long long left=0;      // ms left while paused
    int sprint=1;          // the sprint number viewers see
    bool keepGoing=true;   // after a break the next sprint starts by itself; else it waits, ready
};
Pomo pomo;
int pomoPlace=2;           // 0-8: row*3+column (top, middle, bottom × left, center, right); 9: where it was dragged
int pomoX=1000,pomoY=120;  // dragged: 0-1000 across the room the card can move in
int pomoSize=100;
int pomoOpacity=95;        // the card's background, in percent (the text stays solid)
int pomoTheme=0;           // the card's colors: 0 dark, 1 red, 2 teal, 3 blue
bool pomoShow=true,pomoChime=true,pomoNotify=true;

long long wallMs(){
    FILETIME f;GetSystemTimeAsFileTime(&f);
    ULARGE_INTEGER u;u.LowPart=f.dwLowDateTime;u.HighPart=f.dwHighDateTime;
    return (long long)(u.QuadPart/10000)-11644473600000LL;
}
long long pomoLength(const Pomo& p,int phase){return (phase==2?p.breakMin:p.focusMin)*60000LL;}
long long pomoLeft(const Pomo& p,long long now){
    if(!p.phase)return pomoLength(p,1);
    if(p.paused)return p.left;
    return std::max(0LL,p.endsAt-now);
}
// How much of the phase is left, 1 at the start down to 0.
float pomoShare(const Pomo& p,long long now){return std::clamp(float(pomoLeft(p,now))/float(pomoLength(p,p.phase?p.phase:1)),0.f,1.f);}
// A sprint waiting to be started after a break (Keep going off).
bool pomoReady(const Pomo& p){return p.phase==1&&p.paused&&p.left==pomoLength(p,1);}
void pomoStart(Pomo& p,long long now){p.phase=1;p.paused=false;p.endsAt=now+pomoLength(p,1);}
void pomoPause(Pomo& p,long long now){if(p.phase&&!p.paused){p.left=std::max(0LL,p.endsAt-now);p.paused=true;}}
void pomoResume(Pomo& p,long long now){if(p.phase&&p.paused){p.endsAt=now+p.left;p.paused=false;}}
void pomoReset(Pomo& p){p.phase=0;p.paused=false;p.sprint=1;p.left=0;p.endsAt=0;}
// The one button: start, pause or resume.
void pomoToggle(Pomo& p,long long now){if(!p.phase)pomoStart(p,now);else if(p.paused)pomoResume(p,now);else pomoPause(p,now);}
// Take a break now, or end the break and start the next sprint (no sound: you asked for it).
void pomoSkip(Pomo& p,long long now){
    if(p.phase==2){p.sprint++;p.phase=1;}else p.phase=2;
    p.paused=false;p.endsAt=now+pomoLength(p,p.phase);
}
// A new length applies to the phase that's running too, keeping the time already spent.
void pomoSetLength(Pomo& p,bool focus,int minutes,long long now){
    long long before=pomoLength(p,focus?1:2);
    (focus?p.focusMin:p.breakMin)=minutes;
    if(p.phase!=(focus?1:2))return;
    long long diff=pomoLength(p,p.phase)-before;
    if(p.paused)p.left=std::max(0LL,p.left+diff);else p.endsAt+=diff;
}
// Moves on when a phase ends. Returns what ended: 1 a sprint, 2 a break, 0 nothing.
int pomoAdvance(Pomo& p,long long now){
    if(!p.phase||p.paused||now<p.endsAt)return 0;
    if(p.phase==1){p.phase=2;p.endsAt=now+pomoLength(p,2);return 1;}
    p.sprint++;p.phase=1;
    if(p.keepGoing)p.endsAt=now+pomoLength(p,1);
    else{p.paused=true;p.left=pomoLength(p,1);}
    return 2;
}
// An end missed by more than a minute (Upcast closed, or the PC asleep) gets no sound or
// notification: the timer waits, ready for the next sprint, and keeps the count. Returns 1 if a
// sprint ran out (it counts as done), 2 if a break did, 0 if nothing was missed. Hours later
// (the next session), it starts over instead.
int pomoCatchUp(Pomo& p,long long now){
    if(!p.phase||p.paused||now-p.endsAt<=60000)return 0;
    int missed=p.phase;
    if(now-p.endsAt>3*3600000LL){pomoReset(p);return missed;}
    p.sprint++;p.phase=1;p.paused=true;p.left=pomoLength(p,1);
    return missed;
}
// Five minutes more or less for what's running (not for a sprint still waiting to start).
void pomoAddTime(Pomo& p,long long ms,long long now){
    if(!p.phase||pomoReady(p))return;
    if(p.paused)p.left=std::max(0LL,p.left+ms);else p.endsAt=std::max(now,p.endsAt+ms);
}
// Whether stopping a sprint now counts it as done: at least half of it was spent.
bool pomoMostlyDone(const Pomo& p,long long now){return p.phase==1&&!pomoReady(p)&&pomoLeft(p,now)*2<=pomoLength(p,1);}
// The day for "today" turns at 4 in the morning, so a late session counts as one day.
int pomoDayOf(long long wall){
    long long ft=(wall+11644473600000LL-4*3600000LL)*10000;FILETIME u{DWORD(ft),DWORD(ft>>32)},l;SYSTEMTIME t;
    FileTimeToLocalFileTime(&u,&l);FileTimeToSystemTime(&l,&t);
    return t.wYear*10000+t.wMonth*100+t.wDay;
}
struct PomoDay{int day=0,done=0;long long focusMs=0;};
PomoDay pomoToday;
void pomoCount(PomoDay& d,int day,long long focusMs,bool done){
    if(d.day!=day)d=PomoDay{day,0,0};
    d.focusMs+=std::max(0LL,focusMs);if(done)d.done++;
}
std::wstring pomoTodayText(const PomoDay& d,int day){
    if(d.day!=day||(!d.done&&d.focusMs<60000))return L"Nothing yet today";
    long long m=d.focusMs/60000;
    std::wstring t=std::to_wstring(d.done)+(d.done==1?L" sprint":L" sprints")+L"  ·  ";
    return t+(m>=60?std::to_wstring(m/60)+L" h "+std::to_wstring(m%60)+L" min":std::to_wstring(m)+L" min")+L" focused today";
}
std::wstring pomoClock(long long ms){
    long long s=(ms+999)/1000;wchar_t out[16];
    swprintf(out,16,L"%lld:%02lld",s/60,s%60);return out;
}
// What viewers read on the card.
std::wstring pomoLabel(const Pomo& p){
    if(pomoReady(p))return L"Up next  ·  Sprint "+std::to_wstring(p.sprint);
    if(p.paused)return L"Paused";
    if(p.phase==2)return L"Break";
    return L"Focus  ·  Sprint "+std::to_wstring(p.sprint);
}
// The state in the card's pill and the tray tooltip.
std::wstring pomoState(const Pomo& p){return pomoReady(p)?L"Up next":p.paused?L"Paused":p.phase==2?L"Break":L"Focus";}
int pomoColor(const Pomo& p){return p.paused?0x9a9aa2:p.phase==2?0x8fb8ff:0x86d9c6;}

// ---- The countdown: the ten-second timer sound (work\sounds\ten-sec-timer.wav, built into
// Upcast), started with ten seconds left so its last beat lands as the time runs out. It plays
// on its own channel, so it never cuts off a voice line, and stops when the timer is paused.
constexpr int pomoCountMs=10000;
struct PomoWav{const BYTE* pcm=nullptr;DWORD bytes=0;WAVEFORMATEX fmt{};};
PomoWav pomoWavParse(const BYTE* d,DWORD n){
    PomoWav w;
    if(!d||n<12||memcmp(d,"RIFF",4)||memcmp(d+8,"WAVE",4))return w;
    for(DWORD at=12;at+8<=n;){
        DWORD size;memcpy(&size,d+at+4,4);
        size=std::min(size,n-at-8);
        if(!memcmp(d+at,"fmt ",4)&&size>=16)memcpy(&w.fmt,d+at+8,16);
        else if(!memcmp(d+at,"data",4)){w.pcm=d+at+8;w.bytes=size;}
        at+=8+size+(size&1);
    }
    if(w.fmt.wFormatTag!=WAVE_FORMAT_PCM||!w.fmt.nBlockAlign||!w.fmt.nSamplesPerSec)w=PomoWav{};
    w.fmt.cbSize=0;
    return w;
}
PomoWav pomoCountdownWav(){
    static PomoWav w=[]{
        HRSRC r=FindResourceW(nullptr,MAKEINTRESOURCEW(3),RT_RCDATA);
        if(!r)return PomoWav{};
        return pomoWavParse((const BYTE*)LockResource(LoadResource(nullptr,r)),SizeofResource(nullptr,r));
    }();
    return w;
}
std::atomic<int> pomoSoundGen{0};   // a new play or a stop ends the one before
void pomoSoundStop(){pomoSoundGen++;}
void pomoPlayCountdown(int fromMs){
    int gen=++pomoSoundGen;
    std::thread([gen,fromMs]{
        auto w=pomoCountdownWav();if(!w.pcm)return;
        DWORD skip=DWORD(std::max(0,fromMs)*(long long)w.fmt.nSamplesPerSec/1000)*w.fmt.nBlockAlign;
        if(skip>=w.bytes)return;
        std::vector<BYTE> pcm(w.pcm+skip,w.pcm+w.bytes);
        HWAVEOUT h{};
        if(waveOutOpen(&h,WAVE_MAPPER,&w.fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)return;
        WAVEHDR hd{};hd.lpData=(LPSTR)pcm.data();hd.dwBufferLength=DWORD(pcm.size());
        if(waveOutPrepareHeader(h,&hd,sizeof hd)==MMSYSERR_NOERROR){
            if(waveOutWrite(h,&hd,sizeof hd)==MMSYSERR_NOERROR)
                while(!(hd.dwFlags&WHDR_DONE)&&pomoSoundGen==gen)Sleep(20);
            waveOutReset(h);waveOutUnprepareHeader(h,&hd,sizeof hd);
        }
        waveOutClose(h);
    }).detach();
}
long long pomoCountFor=0;     // the end the countdown is playing toward (0: none)
long long pomoTestToast=0;    // when "Try it" shows its notification

// ---- The Windows notification: a tray icon that's there while the timer is on, so the
// notification has somewhere to come from. Clicking either opens the panel on Timer.
constexpr UINT WM_POMOICON=WM_APP+41;
bool pomoIconOn=false;
NOTIFYICONDATAW pomoIconData(){
    NOTIFYICONDATAW n{};n.cbSize=sizeof n;n.hWnd=output;n.uID=7;return n;
}
void pomoIconAdd(){
    if(pomoIconOn||!output)return;
    auto n=pomoIconData();
    n.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;n.uCallbackMessage=WM_POMOICON;
    n.hIcon=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(2),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);
    wcscpy_s(n.szTip,L"Upcast focus timer");
    pomoIconOn=Shell_NotifyIconW(NIM_ADD,&n)!=FALSE;
}
void pomoIconRemove(){
    if(!pomoIconOn)return;
    auto n=pomoIconData();Shell_NotifyIconW(NIM_DELETE,&n);pomoIconOn=false;
}
// The tooltip on the tray tomato: what's running and the time left.
void pomoTipUpdate(long long now){
    if(!pomoIconOn)return;
    auto n=pomoIconData();n.uFlags=NIF_TIP;
    std::wstring tip=pomo.phase?pomoState(pomo)+L"  ·  "+pomoClock(pomoLeft(pomo,now))+L" left":L"Focus timer";
    wcsncpy_s(n.szTip,(L"Upcast  ·  "+tip).c_str(),_TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY,&n);
}
// Explorer restarted (the taskbar came back): put the tomato back.
void pomoTaskbarBack(){pomoIconOn=false;if(pomo.phase)pomoIconAdd();}
void pomoToast(const std::wstring& title,const std::wstring& body){
    pomoIconAdd();
    if(!pomoIconOn)return;
    auto n=pomoIconData();
    n.uFlags=NIF_INFO;
    wcsncpy_s(n.szInfoTitle,title.c_str(),_TRUNCATE);wcsncpy_s(n.szInfo,body.c_str(),_TRUNCATE);
    n.dwInfoFlags=NIIF_USER|NIIF_LARGE_ICON|NIIF_NOSOUND;   // the countdown is the sound
    n.hBalloonIcon=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(2),IMAGE_ICON,GetSystemMetrics(SM_CXICON)*2,GetSystemMetrics(SM_CYICON)*2,LR_SHARED);
    Shell_NotifyIconW(NIM_MODIFY,&n);
}
// What the streamer is told when a phase ends (on their own PC, not on stream).
std::pair<std::wstring,std::wstring> pomoMessage(const Pomo& p,int ended){
    if(ended==1)return {L"Break time",L"Sprint "+std::to_wstring(p.sprint)+L" done. Take "+std::to_wstring(p.breakMin)+L" minutes."};
    if(pomoReady(p))return {L"Break's over",L"Sprint "+std::to_wstring(p.sprint)+L" is ready. Press Start (Ctrl+Alt+F) when you are."};
    return {L"Back to it",L"Sprint "+std::to_wstring(p.sprint)+L" started: "+std::to_wstring(p.focusMin)+L" minutes."};
}
void pomoTest(){   // the panel's "Try it": the countdown, then the notification, as at the end of a sprint
    if(pomoChime){pomoPlayCountdown(0);pomoTestToast=wallMs()+pomoCountMs;}
    else if(pomoNotify)pomoToast(L"Break time",L"This is how the end of a sprint sounds and looks.");
}

// Called from tick(): moves the timer on, redraws once a second, and marks each end.
void pomoTipUpdate(long long now);
void pomoTick(){
    long long now=wallMs();
    {   // time spent in a running sprint counts toward today (a gap over a few seconds was the PC asleep)
        static long long last=0;
        if(last&&pomo.phase==1&&!pomo.paused)pomoCount(pomoToday,pomoDayOf(now),std::clamp(now-last,0LL,5000LL),false);
        last=now;
    }
    if(int missed=pomoCatchUp(pomo,now)){
        if(missed==1)pomoCount(pomoToday,pomoDayOf(now),0,true);
        pomoSoundStop();pomoCountFor=0;changed();
    }
    if(int ended=pomoAdvance(pomo,now)){
        if(ended==1)pomoCount(pomoToday,pomoDayOf(now),0,true);
        bool counted=pomoCountFor!=0;pomoCountFor=0;   // its ring-out plays on
        if(pomoChime&&!counted)pomoPlayCountdown(pomoCountMs-1000);   // missed the start (Upcast was closed): the last beats
        if(pomoNotify){auto [t,b]=pomoMessage(pomo,ended);pomoToast(t,b);}
        changed();
    }
    {   // the countdown over the last ten seconds; paused, reset or changed, it stops (and picks up again on resume)
        bool running=pomo.phase&&!pomo.paused;
        long long left=running?pomoLeft(pomo,now):0;
        if(pomoCountFor&&(!running||!pomoChime||pomo.endsAt!=pomoCountFor)){pomoSoundStop();pomoCountFor=0;}
        if(running&&pomoChime&&!pomoCountFor&&left>0&&left<=pomoCountMs){pomoCountFor=pomo.endsAt;pomoPlayCountdown(int(pomoCountMs-left));}
    }
    if(pomoTestToast&&now>=pomoTestToast){
        pomoTestToast=0;
        if(pomoNotify)pomoToast(L"Break time",L"This is how the end of a sprint sounds and looks.");
    }
    static long long shown=-1;
    long long second=pomo.phase?(pomoLeft(pomo,now)+999)/1000:-1;
    if(second!=shown){
        shown=second;
        if(pomoShow&&(pomo.phase||second==-1))dirty=true;
        if(pomo.phase||second==-1)updatePanel();   // the Timer tab shows the time from every page
        pomoTipUpdate(now);
    }
}
void pomoTogglePressed(){
    pomoToggle(pomo,wallMs());
    if(pomo.phase)pomoIconAdd();
    changed();
}
void pomoSkipPressed(){
    long long now=wallMs();
    if(pomoMostlyDone(pomo,now))pomoCount(pomoToday,pomoDayOf(now),0,true);
    pomoSkip(pomo,now);pomoIconAdd();changed();
}
void pomoAddPressed(int minutes){pomoAddTime(pomo,minutes*60000LL,wallMs());changed();}
void pomoResetPressed(){pomoReset(pomo);pomoSoundStop();pomoTestToast=0;pomoIconRemove();changed();}

// ---- On stream: the card.
D2D1_RECT_F pomoBox{};bool pomoBoxOn=false;
bool pomoHeld=false;float pomoGrabX=0,pomoGrabY=0;
com_ptr<IDWriteTextFormat> pomoTitleFont,pomoPillFont,pomoTimeFont,pomoSmallFont;float pomoFontsFor=0;
float pomoScale(){return W/1080.f*pomoSize/100.f;}
D2D1_SIZE_F pomoCardSize(){float s=pomoScale();return {roundf(380*s),roundf(258*s)};}
// Where the card sits: one of nine spots close to the edges (a top or bottom spot stays clear of the camera, a bottom spot stays above the
// now-playing card when they'd overlap), or wherever it was dragged.
D2D1_POINT_2F pomoSpot(){
    auto c=pomoCardSize();
    float roomX=std::max(0.f,W-c.width),roomY=std::max(0.f,H-c.height);
    if(pomoPlace==9)return {roundf(roomX*pomoX/1000.f),roundf(roomY*pomoY/1000.f)};
    float m=roundf(24*W/1080.f);
    int col=pomoPlace%3,row=pomoPlace/3;
    float x=col==0?m:col==1?roundf(roomX/2):roomX-m;
    float y=row==0?m+camTop():row==1?roundf(roomY/2):roomY-m-camLow();
    if(row==2&&musicCard&&musicBoxOn&&x<musicBox.right&&x+c.width>musicBox.left)
        y=std::min(y,musicBox.top-roundf(20*W/1080.f)-c.height);
    return {std::clamp(x,0.f,roomX),std::clamp(y,0.f,roomY)};
}
// The card's colors. Dark uses the state's color for its accents; the colored ones are all white on color.
struct PomoTheme{UINT32 fill;float fillA,edgeA;bool white;};
PomoTheme pomoThemeNow(){
    switch(pomoTheme){
    case 1:return {0xba4949,.97f,.14f,true};   // tomato red
    case 2:return {0x38858a,.97f,.14f,true};   // teal
    case 3:return {0x397097,.97f,.14f,true};   // blue
    default:return {0x1c1d21,.94f,.08f,false};
    }
}
// The card: "Pomodoro" and the state, a thin rule, the time large in the middle, the sprint
// under it, and a line along the bottom that shortens as the time runs down.
void drawPomodoro(){
    pomoBoxOn=false;
    if(!pomoShow||!pomo.phase)return;
    long long now=wallMs();
    float s=pomoScale();
    if(pomoFontsFor!=s){
        pomoFontsFor=s;
        auto make=[&](com_ptr<IDWriteTextFormat>& f,float size,DWRITE_FONT_WEIGHT weight){
            f=nullptr;
            check_hresult(writing->CreateTextFormat(L"Segoe UI",nullptr,weight,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"en-us",f.put()));
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        };
        make(pomoTitleFont,25*s,DWRITE_FONT_WEIGHT_SEMI_BOLD);
        make(pomoPillFont,18*s,DWRITE_FONT_WEIGHT_SEMI_BOLD);
        make(pomoTimeFont,96*s,DWRITE_FONT_WEIGHT_SEMI_BOLD);
        make(pomoSmallFont,19*s,DWRITE_FONT_WEIGHT_NORMAL);
    }
    auto c=pomoCardSize();auto at=pomoSpot();
    D2D1_RECT_F card{at.x,at.y,at.x+c.width,at.y+c.height};
    pomoBox=card;pomoBoxOn=true;
    float r=26*s,pad=roundf(26*s);
    auto th=pomoThemeNow();
    ink->SetColor(D2D1::ColorF(th.fill,pomoOpacity/100.f));dc->FillRoundedRectangle(D2D1::RoundedRect(card,r,r),ink.get());
    ink->SetColor(D2D1::ColorF(0xffffff,pomoHeld?.3f:th.edgeA));dc->DrawRoundedRectangle(D2D1::RoundedRect(card,r,r),ink.get(),1.5f*s);
    auto text=[&](const std::wstring& t,IDWriteTextFormat* f,D2D1_RECT_F box,UINT32 col,DWRITE_TEXT_ALIGNMENT align,float alpha=1){
        f->SetTextAlignment(align);ink->SetColor(D2D1::ColorF(col,alpha));
        dc->DrawText(t.c_str(),(UINT32)t.size(),f,box,ink.get(),D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    };
    int color=th.white?0xffffff:pomoColor(pomo);
    // Header: the name with a tomato, and the state as a small pill on the right.
    float hy=card.top+roundf(20*s),hh=roundf(38*s);
    text(L"Pomodoro \U0001F345",pomoTitleFont.get(),{card.left+pad,hy,card.right-pad,hy+hh},0xf2f2f4,DWRITE_TEXT_ALIGNMENT_LEADING);
    {
        std::wstring st=pomoState(pomo);
        com_ptr<IDWriteTextLayout> l;float tw=60*s;
        if(SUCCEEDED(writing->CreateTextLayout(st.c_str(),(UINT32)st.size(),pomoPillFont.get(),1000,hh,l.put()))){DWRITE_TEXT_METRICS m{};l->GetMetrics(&m);tw=m.width;}
        float pw=roundf(tw+28*s),ph=roundf(30*s),px=card.right-pad-pw,py=hy+(hh-ph)/2;
        ink->SetColor(D2D1::ColorF(color,th.white?(pomo.paused?.12f:.22f):.16f));dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(px,py,px+pw,py+ph),ph/2,ph/2),ink.get());
        text(st,pomoPillFont.get(),{px,py,px+pw,py+ph},color,DWRITE_TEXT_ALIGNMENT_CENTER,th.white&&pomo.paused?.75f:1);
    }
    float ry=hy+hh+roundf(14*s);
    ink->SetColor(D2D1::ColorF(0xffffff,th.white?.2f:.08f));dc->FillRectangle(D2D1::RectF(card.left+pad,ry,card.right-pad,ry+std::max(1.f,1.2f*s)),ink.get());
    // The time, large, then which sprint this is.
    text(pomoClock(pomoLeft(pomo,now)),pomoTimeFont.get(),{card.left,ry+roundf(4*s),card.right,ry+roundf(116*s)},0xffffff,DWRITE_TEXT_ALIGNMENT_CENTER);
    text(pomo.phase==2?L"After sprint "+std::to_wstring(pomo.sprint):L"Sprint "+std::to_wstring(pomo.sprint),
         pomoSmallFont.get(),{card.left,ry+roundf(122*s),card.right,ry+roundf(148*s)},th.white?0xffffff:0x8e8e96,DWRITE_TEXT_ALIGNMENT_CENTER,th.white?.78f:1);
    // The line along the bottom: what's left of this sprint or break.
    float by=card.bottom-roundf(26*s),bh=roundf(5*s),bl=card.left+pad,br=card.right-pad;
    ink->SetColor(D2D1::ColorF(0xffffff,th.white?.25f:.09f));dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bl,by,br,by+bh),bh/2,bh/2),ink.get());
    float share=pomoShare(pomo,now);
    if(share>0){ink->SetColor(D2D1::ColorF((UINT32)color,th.white&&pomo.paused?.6f:1));dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bl,by,bl+std::max(bh,(br-bl)*share),by+bh),bh/2,bh/2),ink.get());}
}
// Dragging the card in the viewer (or its preview in the panel). x and y are in stream pixels.
bool pomoGrab(float x,float y){
    if(!pomoBoxOn||x<pomoBox.left||x>pomoBox.right||y<pomoBox.top||y>pomoBox.bottom)return false;
    pomoHeld=true;pomoGrabX=x-pomoBox.left;pomoGrabY=y-pomoBox.top;dirty=true;return true;
}
bool pomoOver(float x,float y){return pomoBoxOn&&x>=pomoBox.left&&x<=pomoBox.right&&y>=pomoBox.top&&y<=pomoBox.bottom;}
void pomoDrag(float x,float y){
    if(!pomoHeld)return;
    auto c=pomoCardSize();
    float roomX=std::max(1.f,W-c.width),roomY=std::max(1.f,H-c.height);
    pomoPlace=9;
    pomoX=std::clamp(int(lroundf((x-pomoGrabX)/roomX*1000)),0,1000);
    pomoY=std::clamp(int(lroundf((y-pomoGrabY)/roomY*1000)),0,1000);
    dirty=true;
}
void pomoRelease(){if(pomoHeld){pomoHeld=false;changed();}}

// Right-click on the tray tomato: the timer's buttons, without opening the panel.
void pomoTrayMenu(){
    HMENU m=CreatePopupMenu();
    bool start=!pomo.phase||pomoReady(pomo);
    AppendMenuW(m,MF_STRING,1,start?L"Start sprint":pomo.paused?L"Resume":L"Pause");
    AppendMenuW(m,MF_STRING,2,pomo.phase==2?L"End break":L"Take a break");
    AppendMenuW(m,MF_STRING|(pomo.phase&&!pomoReady(pomo)?0:MF_GRAYED),3,L"5 minutes more");
    AppendMenuW(m,MF_STRING,4,L"Reset");
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,5,L"Open the timer");
    POINT at;GetCursorPos(&at);
    SetForegroundWindow(output);   // so the menu closes when clicking elsewhere
    ModalTicker keepStreaming;
    int pick=TrackPopupMenu(m,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,at.x,at.y,0,output,nullptr);
    DestroyMenu(m);
    if(pick==1)pomoTogglePressed();
    else if(pick==2)pomoSkipPressed();
    else if(pick==3)pomoAddPressed(5);
    else if(pick==4)pomoResetPressed();
    else if(pick==5){panelTab=6;openPanel();SetForegroundWindow(controls);changed();}
}
