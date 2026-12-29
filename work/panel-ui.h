// Control panel pages built from one layout: the same code draws a page and finds what's under
// the mouse, so a control can't be drawn in one place and clicked in another. Rows stack from the
// top; each page is as tall as what it holds.
// Pages: Stream, Viewers, Voice, Music and Settings (Layout keeps its own code in panel-draw.h).
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
// The header: title row (Upcast, status, Settings, close), then the tabs, then a line at 96.
constexpr float headerH=96,pageTop=110;
constexpr float uiL=20,uiR=panelBase-20,uiW=uiR-uiL,uiHalf=(uiW-10)/2,uiCol2=uiL+uiHalf+10,ctlH=34,rowGap=10;
constexpr float gearX=uiR-58,exitX=uiR-22;   // the title row's two buttons, 32 wide
namespace hue{
    constexpr int mint=0x86d9c6,text=0xe9e9e9,muted=0x858585,warn=0xffc681,bright=0xffffff,
        surface=0x151515,raised=0x1b1b1b,chosen=0x242424,rule=0x1f1f1f,edge=0x272727,edgeOn=0x383838,track=0x121212;
}
// The tabs, in order, with their click ids. Settings is the gear in the title row.
constexpr int tabOrder[]={0,7,1,4,2,5,6},tabCount=7;
constexpr int tabIds[]={50,51,64,81,119,120,132,190};   // by panelTab: Layout, Stream, Voice, Settings, Viewers, Music, Timer, Camera
// The Timer tab shows the time left while the timer runs, so it can be seen from every page.
std::wstring tabName(int t){
    if(t==6)return pomo.phase?pomoClock(pomoLeft(pomo,wallMs())):L"Timer";
    return t==0?L"Layout":t==1?L"Stream":t==2?L"Voice":t==3?L"Settings":t==4?L"Viewers":t==7?L"Camera":L"Music";
}
int tabOfId(int id){for(int t=0;t<8;t++)if(tabIds[t]==id)return t;return -1;}

void uiColor(int c){pen->SetColor(D2D1::ColorF((UINT32)c));}
void uiBox(float x,float y,float w,float h,float r,int c){uiColor(c);panel->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x,y,x+w,y+h),r,r),pen.get());}
void uiEdge(float x,float y,float w,float h,float r,int c){uiColor(c);panel->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x+.5f,y+.5f,x+w-.5f,y+h-.5f),r,r),pen.get());}
void uiText(const std::wstring& t,float x,float y,float w,float h,int c,IDWriteTextFormat* f,int align=0){
    if(!f)return;
    f->SetTextAlignment(align==0?DWRITE_TEXT_ALIGNMENT_LEADING:align==1?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_TRAILING);
    uiColor(c);panel->DrawText(t.c_str(),(UINT32)t.size(),f,D2D1::RectF(x,y,x+w,y+h),pen.get());
}
// Small wrapped text: returns its height (and draws it when asked).
float uiWrap(const std::wstring& t,float x,float y,float w,int c,bool draw){
    if(!tinyLabel||!writing)return 18;
    com_ptr<IDWriteTextLayout> l;
    if(FAILED(writing->CreateTextLayout(t.c_str(),(UINT32)t.size(),tinyLabel.get(),w,600,l.put())))return 18;
    l->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);l->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    l->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);l->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM,17,13);
    DWRITE_TEXT_METRICS m{};l->GetMetrics(&m);
    if(draw){uiColor(c);panel->DrawTextLayout({x,y},l.get(),pen.get());}
    return m.height;
}
// Three kinds of control, so each looks like what it does:
//   button — an action (outlined, centered text); tone 1 shows it on in amber (Be right back)
//   choice — pick one of a few (one grouped track, the chosen part raised, like the tabs)
//   toggle — on/off (name on the left, a switch on the right)
void drawButton(int id,float x,float y,float w,float h,const std::wstring& cap,bool on,int tone=0){
    bool over=hover==id;
    uiBox(x,y,w,h,7,on?(tone?0x2b2214:hue::chosen):over?hue::raised:hue::surface);
    uiEdge(x,y,w,h,7,on?(tone?0x6a4a22:hue::edgeOn):over?hue::edgeOn:hue::edge);
    uiText(cap,x,y,w,h,on?(tone?hue::warn:hue::bright):over?0xd6d6d6:0xa6a6a6,normal.get(),1);
}
void drawToggle(int id,float x,float y,float w,float h,const std::wstring& name,bool on,const std::wstring& sub=L""){
    bool over=hover==id;
    uiBox(x,y,w,h,7,over?hue::raised:hue::surface);
    uiEdge(x,y,w,h,7,over?hue::edgeOn:hue::edge);
    int c=on?hue::bright:over?0xd6d6d6:0xa6a6a6;
    if(sub.empty())uiText(name,x+13,y,w-60,h,c,normal.get());
    else{uiText(name,x+14,y+5,w-60,18,c,normal.get());uiText(sub,x+14,y+23,w-60,15,hue::muted,tinyLabel.get());}
    float tx=x+w-12-30,ty=y+h/2-8;
    uiBox(tx,ty,30,16,8,on?hue::mint:0x333333);
    uiColor(on?0x0f2f2a:0x9a9a9a);panel->FillEllipse(D2D1::Ellipse({on?tx+22:tx+8,ty+8},5.5f,5.5f),pen.get());
}
using Options=std::vector<std::pair<int,std::wstring>>;
void drawChoice(const Options& opts,int picked,float x,float y,float w,float h){
    uiBox(x,y,w,h,8,hue::track);uiEdge(x,y,w,h,8,hue::edge);
    float part=w/opts.size(),px=x;
    for(auto& [id,cap]:opts){
        if(id==picked)uiBox(px+3,y+3,part-6,h-6,6,0x2a2a2a);
        else if(hover==id)uiBox(px+3,y+3,part-6,h-6,6,hue::raised);
        uiText(cap,px,y,part,h,id==picked?hue::bright:hover==id?0xc8c8c8:0x8c8c8c,normal.get(),1);
        px+=part;
    }
}
// A text field (see TextField), drawn by the panel over a hidden Windows text box.
void drawField(TextField& f,int id,float y,float h,const std::wstring& hint,const std::wstring& prefix){
    makeFields();
    bool focused=GetFocus()==f.e;
    uiBox(f.x,y,f.w,h,7,focused?hue::track:hue::surface);
    uiEdge(f.x,y,f.w,h,7,focused?0x4a4a4a:hover==id?hue::edgeOn:hue::edge);
    if(!prefix.empty())uiText(prefix,f.x+12,y,16,h,hue::muted,normal.get());
    std::wstring t=editText(f.e);
    float left=f.textX,right=f.x+f.w-10,room=right-left,ty=y+(h-32)/2;
    if(t.empty()&&!focused){f.scroll=0;uiText(hint,left,y,room,h,0x5a5a5a,normal.get());return;}
    auto l=fieldLayout(t);if(!l)return;
    DWORD a=0,b=0;SendMessageW(f.e,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
    float cx=0,cy=0;DWRITE_HIT_TEST_METRICS m{};
    l->HitTestTextPosition(std::min<DWORD>(b,DWORD(t.size())),FALSE,&cx,&cy,&m);
    DWRITE_TEXT_METRICS tm{};l->GetMetrics(&tm);
    // Scroll so the caret stays in view, and no empty space is left at the end.
    if(cx-f.scroll>room-2)f.scroll=cx-room+2;
    if(cx-f.scroll<0)f.scroll=cx;
    f.scroll=std::clamp(f.scroll,0.f,std::max(0.f,tm.widthIncludingTrailingWhitespace-room+2));
    panel->PushAxisAlignedClip(D2D1::RectF(left-2,y+2,right+2,y+h-2),D2D1_ANTIALIAS_MODE_ALIASED);
    if(a!=b&&focused){
        UINT32 n=0;l->HitTestTextRange(a,b-a,0,0,nullptr,0,&n);
        std::vector<DWRITE_HIT_TEST_METRICS> rs(n);
        if(n&&SUCCEEDED(l->HitTestTextRange(a,b-a,0,0,rs.data(),n,&n)))
            for(auto& r:rs)uiBox(left-f.scroll+r.left,ty+7,r.width,18,0,0x24534b);
    }
    uiColor(hue::text);panel->DrawTextLayout({left-f.scroll,ty},l.get(),pen.get());
    if(focused&&a==b&&caretOn)uiBox(left-f.scroll+cx,ty+8,1.5f,16,0,hue::mint);
    panel->PopAxisAlignedClip();
}

struct Ui{
    enum Mode{Draw,Hit,List} mode=Draw;
    float hx=-1,hy=-1;int found=-1;                       // Hit: the point, and the control under it
    std::vector<std::pair<int,D2D1_RECT_F>> list;          // List: every control and where it is (tests)
    float y=pageTop;bool first=true;float rowH=ctlH;   // rowH: the tallest control in this row
    bool draw()const{return mode==Draw;}
    void put(int id,float x,float yy,float w,float h){
        if(mode==Hit&&hx>=x&&hx<=x+w&&hy>=yy&&hy<=yy+h)found=id;
        if(mode==List)list.push_back({id,D2D1::RectF(x,yy,x+w,yy+h)});
    }
    void next(float h=0){y+=std::max(h,rowH)+rowGap;rowH=ctlH;}
    void gap(float h){y+=h;}
    // A section: a line above (but for the first), its name in small capitals, a hint on the right.
    void section(const std::wstring& title,const std::wstring& hint=L"",int hintColor=hue::muted){
        if(!first){y+=8;if(draw())uiBox(uiL,y,uiW,1,0,hue::rule);y+=22;}
        first=false;
        if(draw()){
            std::wstring t=title;for(auto& c:t)c=towupper(c);
            uiText(t,uiL,y,uiW,20,0x767676,caps.get());
            if(!hint.empty())uiText(hint,uiL+110,y,uiW-110,20,hintColor,tinyLabel.get(),2);
        }
        y+=30;
    }
    // The name of a row, on the left (with an optional smaller line under it).
    void name(const std::wstring& t,const std::wstring& sub=L"",float w=170){
        if(!draw())return;
        if(sub.empty())uiText(t,uiL,y,w,ctlH,hue::text,normal.get());
        else{uiText(t,uiL,y+1,w,18,hue::text,normal.get());uiText(sub,uiL,y+19,w,15,hue::muted,tinyLabel.get());}
    }
    void button(int id,float x,float w,const std::wstring& cap,bool on=false,int tone=0){
        put(id,x,y,w,ctlH);if(draw())drawButton(id,x,y,w,ctlH,cap,on,tone);
    }
    // A smaller, quieter button for rare things (account, names). danger: red text on hover.
    void quiet(int id,float x,float w,const std::wstring& cap,bool danger=false,float h=28){
        put(id,x,y,w,h);
        if(!draw())return;
        bool over=hover==id;
        uiBox(x,y,w,h,6,over?hue::raised:hue::surface);uiEdge(x,y,w,h,6,over?hue::edgeOn:hue::edge);
        uiText(cap,x,y,w,h,over?(danger?0xff9a9a:0xd6d6d6):0x9a9a9a,tinyLabel.get(),1);
    }
    void toggle(int id,float x,float w,const std::wstring& nm,bool on,const std::wstring& sub=L""){
        float h=sub.empty()?ctlH:44;rowH=std::max(rowH,h);   // a second line gets a taller switch
        put(id,x,y,w,h);if(draw())drawToggle(id,x,y,w,h,nm,on,sub);
    }
    void choice(const Options& opts,int picked,float x,float w){
        float part=w/opts.size();
        for(size_t i=0;i<opts.size();i++)put(opts[i].first,x+part*i,y,part,ctlH);
        if(draw())drawChoice(opts,picked,x,y,w,ctlH);
    }
    void field(TextField& f,int id,float x,float w,const std::wstring& hint,const std::wstring& prefix=L""){
        f.x=x;f.w=w;f.y=y;f.textX=x+(prefix.empty()?12:28);
        put(id,x,y,w,ctlH);if(draw())drawField(f,id,y,ctlH,hint,prefix);
    }
    // name  [−] value [+]
    void stepper(int minus,const std::wstring& nm,int value,const std::wstring& sub=L"",int usual=100){
        name(nm,sub,200);
        button(minus,uiR-108,34,L"−");button(minus+1,uiR-34,34,L"+");
        if(draw())uiText(std::to_wstring(value)+L"%",uiR-74,y,40,ctlH,value!=usual?hue::mint:hue::text,tinyLabel.get(),1);
        next();
    }
    // name  ───●─── value   (frac and mark are 0-1; x0 and len are kept for dragging)
    void slider(int id,const std::wstring& nm,float frac,float mark,bool markOn,const std::wstring& value,bool changedValue,bool active,float& x0,float& len){
        x0=uiL+130;len=uiW-130-56;
        name(nm);put(id,x0-12,y,len+24,ctlH);
        if(draw()){
            float cy=y+ctlH/2,pos=x0+len*std::clamp(frac,0.f,1.f);
            uiBox(x0,cy-3,len,6,3,0x2e2e2e);
            if(pos>x0)uiBox(x0,cy-3,pos-x0,6,3,hue::mint);
            uiBox(x0+len*mark-1,cy-9,2,18,1,markOn?0x2a6f63:0x3a3a3a);
            uiColor(0x101010);panel->FillEllipse(D2D1::Ellipse({pos,cy},11,11),pen.get());
            uiColor(hover==id||active?hue::mint:hue::text);panel->FillEllipse(D2D1::Ellipse({pos,cy},8,8),pen.get());
            uiText(value,uiR-48,y,48,ctlH,changedValue?hue::mint:hue::text,tinyLabel.get(),2);
        }
        next();
    }
    // A centered status line, and a left-aligned note that wraps.
    void line(const std::wstring& t,int c=hue::muted){if(draw())uiText(t,uiL,y,uiW,22,c,tinyLabel.get(),1);y+=28;}
    void note(const std::wstring& t,int c=hue::muted){y+=uiWrap(t,uiL,y,uiW,c,draw())+10;}
};
// Two or three equal buttons across a row.
float colX(int i,int n){return uiL+i*((uiW-8*(n-1))/n+8);}
float colW(int n){return (uiW-8*(n-1))/n;}
std::wstring shortened(std::wstring t,size_t n){if(t.size()>n)t=t.substr(0,n-1)+L"\u2026";return t;}

// ---- Stream: your TikTok account, what's on air, and the output picture ----------------------
void pageStream(Ui& u){
    u.section(L"TikTok account",L"Where chat and gifts come from");
    u.field(userField,49,uiL,uiW,L"your TikTok username",L"@");u.next();
    {auto [t,good]=liveText();u.line(t,good?hue::mint:hue::muted);}

    u.section(L"Live controls",L"Ctrl+Alt+P  ·  Ctrl+Alt+H");
    u.button(34,uiL,uiHalf,paused?L"Back live":L"Be right back",paused,1);
    u.button(33,uiCol2,uiHalf,viewerHidden?L"Show viewer":L"Hide viewer",viewerHidden);
    u.next();
    u.note(paused?L"Viewers see the Be right back screen. Press Back live to return.":
           viewerHidden?L"The viewer is off your screen but still streaming. The panel shows a preview.":
           L"Hide viewer takes Upcast off your screen. It keeps streaming.");

    u.section(L"Output",std::to_wstring(W)+L" × "+std::to_wstring(H),W<720?hue::warn:hue::muted);
    u.choice({{29,L"Fit screen"},{30,L"720p"},{31,L"1080p"}},units==0?29:units==80?30:units==120?31:-1,uiL,uiW);u.next();
    u.name(L"Frame rate",L"Match TikTok LIVE Studio",145);
    u.choice({{114,L"30 fps"},{115,L"60 fps"}},frameRate>=60?115:114,uiL+150,uiW-150);u.next();
    if(sharpener){
        u.name(L"Sharpening");
        u.choice({{121,L"Natural"},{122,L"Crisp"},{123,L"Sharp"}},121+detail,uiL+110,uiW-110);u.next();
    }
    u.toggle(84,uiL,uiW,L"Phone-safe margins",phoneSafe!=0,L"Keeps text clear of TikTok's buttons");u.next();
    u.stepper(62,L"On-screen text",streamText,L"Be right back and status text");

    u.section(L"Look",L"How the stream looks");
    u.name(L"Transition",L"Between scenes",115);u.choice({{128,L"Fade"},{129,L"Glide"},{130,L"Cut"}},128+effect,uiL+120,uiW-120);u.next();
    u.name(L"Mouse pointer");u.choice({{5,L"Ring"},{6,L"Arrow"},{7,L"Hidden"}},5+pointerStyle,uiL+120,uiW-120);u.next();
    u.name(L"Divider",L"Problem and code",115);u.choice({{8,L"None"},{9,L"Dark"},{10,L"Cyan"}},8+divider,uiL+120,uiW-120);u.next();
}

// ---- Viewers: chatters as characters, and test viewers to try things with. Its second half,
// Platforms, puts things on the stream for them to play on (props.h). ----------------------------
int viewersPage=0;   // 0 Characters, 1 Platforms
PropPictures propsPanel;
float propMapX=uiL,propMapY=0,propMapW=120,propMapH=214;   // the small stage on the Platforms page, for dragging
// A picture centered in a box, each art pixel a whole number of screen pixels.
void drawPropArt(const PropArt& a,float x,float y,float w,float h){
    float n=std::max(1.f,floorf(std::min(w*ui/a.w,h*ui/a.h)))/ui,pw=a.w*n,ph=a.h*n;
    float l=roundf((x+(w-pw)/2)*ui)/ui,t=roundf((y+(h-ph)/2)*ui)/ui;
    if(auto pic=propPicture(propsPanel,panel.get(),a))panel->DrawBitmap(pic,D2D1::RectF(l,t,l+pw,t+ph),1.f,D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
}
void pagePlatforms(Ui& u){
    bool full=props.size()>=propsMost;
    u.toggle(232,uiL,uiW,L"Show platforms",propsOn,!viewersOn?L"They show once characters are on":props.empty()?L"Click a piece below to add it":std::to_wstring(props.size())+(props.size()==1?L" piece on stream":L" pieces on stream"));u.next();

    u.section(L"Add a piece",full?L"That's the most, "+std::to_wstring(propsMost):L"Characters use them on their own",full?hue::warn:hue::muted);
    for(int row=0;row<2;row++){
        for(int i=0;i<4;i++){
            int kind=row*4+i,id=240+kind;float x=colX(i,4),w=colW(4),h=66;
            u.put(id,x,u.y,w,h);
            if(!u.draw())continue;
            bool over=hover==id&&!full;
            uiBox(x,u.y,w,h,8,over?hue::raised:hue::surface);uiEdge(x,u.y,w,h,8,over?hue::edgeOn:hue::edge);
            drawPropArt(propArt(kind,propWidens(kind)?3:0,0),x+5,u.y+4,w-10,39);
            uiText(propNames[kind],x,u.y+44,w,16,full?0x5a5a5a:over?hue::bright:0xa6a6a6,tinyLabel.get(),1);
        }
        u.next(66);
    }

    u.section(L"Place them",L"Drag here, or on the viewer");
    propMapY=u.y;propMapW=roundf(propMapH*W/float(H));
    u.put(260,propMapX,u.y,propMapW,propMapH);
    if(u.draw()){   // the stage in small: the camera and Spotify card as plain areas, the pieces as they look
        float m=propMapH/H;ULONGLONG now=nowMs();
        uiBox(propMapX,u.y,propMapW,propMapH,8,0x0b0b0b);
        panel->PushAxisAlignedClip(D2D1::RectF(propMapX+1,u.y+1,propMapX+propMapW-1,u.y+propMapH-1),D2D1_ANTIALIAS_MODE_ALIASED);
        auto area=[&](float l,float t,float r,float b,const wchar_t* nm){
            uiBox(propMapX+l*m,u.y+t*m,(r-l)*m,(b-t)*m,0,0x191919);if((b-t)*m>16)uiText(nm,propMapX+l*m,u.y+t*m,(r-l)*m,(b-t)*m,0x5a5a5a,tinyLabel.get(),1);
        };
        if(camTop()>0)area(0,0,float(W),float(camTop()),L"Camera");
        if(camLow()>0)area(0,float(H-camLow()),float(W),float(H),L"Camera");
        if(musicBoxOn)area(musicBox.left,musicBox.top,musicBox.right,musicBox.bottom,L"");
        float fy=u.y+propsFloor()*m;uiBox(propMapX,fy,propMapW,1,0,0x2e2e2e);
        for(int pass=0;pass<2;pass++)for(auto& p:props){
            if(propFloats(p.kind)!=(pass==0))continue;
            auto b=propBox(p,now,true);auto& a=propArt(p.kind,p.size,0);
            auto r=D2D1::RectF(propMapX+b.left*m,u.y+b.top*m,propMapX+b.right*m,u.y+b.bottom*m);
            if(auto pic=propPicture(propsPanel,panel.get(),a))panel->DrawBitmap(pic,r,propsShown()?1.f:.45f,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            if(p.id==propSel){uiColor(hue::mint);panel->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left-3,r.top-3,r.right+3,r.bottom+3),3,3),pen.get(),1.2f);}
        }
        panel->PopAxisAlignedClip();
        uiEdge(propMapX,u.y,propMapW,propMapH,8,hover==260||propHeld?hue::edgeOn:hue::edge);
    }
    {   // beside it: the chosen piece, then what applies to all of them
        float keep=u.y,x=propMapX+propMapW+16,w=uiR-x,half=(w-8)/2;
        Prop* p=propById(propSel);
        if(p){
            if(u.draw())uiText(propNames[p->kind],x,u.y-4,w,24,hue::text,normal.get());
            u.y+=26;
            if(propWidens(p->kind)){u.choice({{250,L"Small"},{251,L"Medium"},{252,L"Large"}},250+p->size,x,w);u.y+=ctlH+8;}
            u.button(253,x,w,L"Remove");
        }else if(u.draw())uiWrap(props.empty()?L"Nothing placed yet. Add a piece above, or start from a ready-made scene.":
            L"Click a piece to resize or remove it. Bricks, grass, clouds and the dance floor float; the rest stand on whatever is under them.",x,u.y,w,hue::muted,true);
        u.y=keep+propMapH-2*ctlH-8;
        u.button(254,x,half,L"Undo");u.button(255,x+half+8,half,L"Clear all");u.y+=ctlH+8;
        u.button(48,x,w,L"Drop a test viewer");
        u.y=keep;
    }
    u.next(propMapH);

    u.section(L"Ready-made",L"Replaces what's there  ·  Undo brings it back");
    u.button(256,colX(0,2),colW(2),L"Park");u.button(257,colX(1,2),colW(2),L"Playground");u.next();
}
bool propClick(int id,float x,float y,HWND w){
    if(id==230||id==231){if(viewersPage!=id-230){viewersPage=id-230;resizeTools();}changed();return true;}
    if(id==232){propsOn=!propsOn;changed();return true;}
    if(id>=240&&id<240+propKinds){propAdd(id-240);return true;}
    if(id>=250&&id<=252){propResize(id-250);return true;}
    if(id==253){propRemove(propSel);return true;}
    if(id==254){propsUndo();return true;}
    if(id==255){propsClear();return true;}
    if(id==256||id==257){propsScene(id-256);return true;}
    if(id==260){if(propGrab((x-propMapX)*W/propMapW,(y-propMapY)*H/propMapH,true))SetCapture(w);updatePanel();return true;}
    return false;
}
void pageViewers(Ui& u){
    u.choice({{230,L"Characters"},{231,L"Platforms"}},230+viewersPage,uiL,uiW);u.next();u.gap(6);
    if(viewersPage==1){pagePlatforms(u);return;}
    u.section(L"Characters",L"Chatters drop in as characters");
    std::wstring on=crowdShown?std::to_wstring(crowdShown)+L" on screen  ·  drag them with the mouse":L"Drag them around with the mouse";
    u.toggle(45,uiL,uiW,L"Show characters",viewersOn,viewersOn?on:L"Off");u.next();
    u.stepper(46,L"Character size",viewersSize);
    u.stepper(52,L"Name and chat text",viewersText);
    u.slider(116,L"Max characters",(viewersMax-viewersMaxMin)/float(viewersMaxMax-viewersMaxMin),
             (14-viewersMaxMin)/float(viewersMaxMax-viewersMaxMin),viewersMax>=14,std::to_wstring(viewersMax),viewersMax!=14,dragCrowd,crowdSlideX,crowdSlideLen);
    u.note(L"Quiet viewers leave after 15 minutes, gifters after 30. When it's full, the quietest one leaves.");

    u.section(L"Try it",L"Test viewers show on stream",hue::warn);
    u.button(48,colX(0,2),colW(2),L"Drop a viewer");u.button(58,colX(1,2),colW(2),L"Send a gift");u.next();
    u.button(59,colX(0,3),colW(3),L"Likes");u.button(60,colX(1,3),colW(3),L"Follow");u.button(61,colX(2,3),colW(3),L"!moves");u.next();
    u.gap(4);
    u.name(L"Test chat",L"as "+(chatAsName.empty()?std::wstring(L"a test viewer"):chatAsName),200);
    u.y+=3;u.quiet(77,uiR-96,96,L"New name");u.y-=3;
    u.next();
    u.field(chatField,78,uiL,uiW-84,L"Type a chat message…");
    u.put(80,uiR-76,u.y,76,ctlH);
    if(u.draw()){   // Send: the one accent button on the page
        bool over=hover==80;float y=u.y;
        uiBox(uiR-76,y,76,ctlH,7,over?0x1f4a43:0x173a35);uiEdge(uiR-76,y,76,ctlH,7,over?0x3f8c7e:0x2a6158);
        uiText(L"Send",uiR-76,y,76,ctlH,over?hue::bright:hue::mint,normal.get(),1);
    }
    u.next();
    if(!requestsNote.empty()&&nowMs()-requestsNoteAt<8000)u.line(requestsNote,requestsNoteGood?hue::mint:hue::warn);
    else u.note(L"Goes through like real chat: characters, voices and !request. Keys: D drop, G gift, K likes, N follow, C moves.");
}

// ---- Voice: what's read, who reads it, the queue, and the ElevenLabs account ------------------
std::wstring engineNote(){
    if(voiceEngine==0)return L"Free voices are made on this PC, offline.";
    if(voiceEngine==1)return L"ElevenLabs reads everything. Free voices step in if it can't.";
    return L"ElevenLabs reads gifts. Free voices read chat.";
}
std::pair<std::wstring,int> voiceStatusLine(){
    size_t queued=voiceWaiting.size()+voiceSent.size()+voiceReady.size();
    std::wstring more=queued?L"   ·   "+std::to_wstring(queued)+L" waiting":L"";
    if(!voiceOn)return{L"Off   ·   nothing is read aloud",hue::muted};
    if(voiceState==L"error")return{L"Voice problem: "+voiceDetail.substr(0,40),hue::warn};
    if(voiceState==L"loading"||voiceState==L"off")return{L"Loading voices…",hue::muted};
    if(localWanted()&&localState==L"error")return{L"Free voices couldn't load: "+localDetail.substr(0,30),hue::warn};
    if(localWanted()&&localState!=L"ready")return{L"Loading free voices…",hue::muted};
    if(!localFilesProblem.empty()&&localState!=L"ready")return{localFilesNote(voiceEngine,localFilesProblem,false),hue::warn};
    if(!voiceNote.empty()&&nowMs()-voiceNoteAt<8000)return{voiceNote,hue::warn};
    if(!voicePlayingPath.empty())return{L"Speaking"+more,hue::mint};
    if(tiktokUser.empty())return{L"Ready   ·   add your TikTok username (Stream)",hue::muted};
    return{L"Ready"+more,hue::mint};
}
std::pair<std::wstring,int> elevenLine(){
    auto thousands=[](long long v){std::wstring s=std::to_wstring(v);for(int i=int(s.size())-3;i>0;i-=3)s.insert(i,L",");return s;};
    if(elevenState==L"clip")return{L"Copy your API key first, then click Paste",hue::warn};
    if(voiceKey.empty())return{L"No key   ·   free voices only",hue::muted};
    if(elevenState==L"checking")return{L"Checking key…",hue::muted};
    if(elevenState==L"badkey")return{L"Key rejected   ·   using free voices",hue::warn};
    if(elevenState==L"nocredits")return{L"Out of credits   ·   using free voices",hue::warn};
    if(elevenState==L"error")return{L"ElevenLabs not reachable   ·   using free voices",hue::warn};
    if(elevenState==L"ok"&&elevenLimit>0){
        if(!elevenUsable())return{L"Monthly limit reached   ·   using free voices",hue::warn};
        std::wstring line=thousands(elevenUsed)+L" / "+thousands(elevenLimit)+L" characters this month";
        if(elevenVoiceCount>=0)line=std::to_wstring(elevenVoiceCount)+L" voices"+(elevenAdded>0?L" ("+std::to_wstring(elevenAdded)+L" yours)":L"")+
            L"   ·   "+thousands(elevenUsed)+L" / "+thousands(elevenLimit)+L" this month";
        return{line,hue::mint};
    }
    return{L"Key saved",hue::muted};
}
void pageVoice(Ui& u){
    if(!voicesInstalled()){
        u.section(L"Voices");
        if(u.draw()){
            uiBox(uiL,u.y,uiW,104,10,hue::surface);uiEdge(uiL,u.y,uiW,104,10,hue::edge);
            uiText(L"Voices aren't installed",uiL+16,u.y+14,280,26,hue::text,normal.get());
            uiWrap(L"Chat read aloud in character voices was left out. Run Upcast setup again and tick Voices.",uiL+16,u.y+44,280,hue::muted,true);
        }
        u.gap(104+10);return;
    }
    u.section(L"Read aloud",L"Ctrl+Alt+T turns it on or off");
    u.toggle(65,uiL,uiHalf,L"Read aloud",voiceOn);u.button(66,uiCol2,uiHalf,L"Test voice");u.next();
    u.name(L"Read");u.choice({{67,L"Only .messages"},{79,L"All chat"}},voiceAll?79:67,uiL+80,uiW-80);u.next();
    u.note(voiceAll?L"Every chat message is read. Gifts are always read.":
           L"Messages that start with a dot are read, like .hi. Viewers can add .whisper, .yell or .sing, or a mood like .[scared] hi. Gifts are always read.");
    u.slider(68,L"Volume",voiceVolume/200.f,.5f,voiceVolume>=100,std::to_wstring(voiceVolume)+L"%",voiceVolume!=100,dragVolume,volSlideX,volSlideLen);

    u.section(L"Voices",L"Who reads chat");
    u.choice({{70,L"Free"},{74,L"ElevenLabs"},{75,L"Mix"}},voiceEngine==0?70:voiceEngine==1?74:75,uiL,uiW);u.next();
    if(voiceEngine!=0&&voiceKey.empty())u.note(engineNote()+L" Add your ElevenLabs key below first.",hue::warn);
    else u.note(engineNote());

    u.section(L"Queue",L"Ctrl+Alt+S skips from any app");
    {auto [t,c]=voiceStatusLine();u.line(t,c);}
    u.button(72,uiL,uiHalf,L"Skip line");u.button(73,uiCol2,uiHalf,L"Clear queue");u.next();

    u.section(L"ElevenLabs account",L"Premium character voices");
    {auto [t,c]=elevenLine();u.line(t,c);}
    if(voiceKey.empty()){
        u.button(71,uiL,uiW,L"Paste API key from clipboard");u.next();
        u.note(L"Copy your API key on elevenlabs.io, then paste it here. It's stored encrypted and only sent to ElevenLabs.");
    }else{
        u.quiet(76,uiL,uiHalf,elevenRefreshing?L"Refreshing…":L"Refresh voices");
        u.quiet(71,uiCol2,uiHalf,L"Remove key",true);u.next(28);
    }
}

// ---- Music: the now-playing card, and song requests -------------------------------------------
void pageMusic(Ui& u){
    u.section(L"Now playing card",L"Your Spotify song, on stream");
    u.name(L"Show at bottom");u.choice({{125,L"Off"},{126,L"Left"},{127,L"Right"}},125+musicCard,uiL+130,uiW-130);u.next();
    u.stepper(43,L"Card size",musicSize);
    {
        std::wstring t;bool good=false;
        {std::lock_guard<std::mutex> hold(musicLock);
         if(music.active&&!music.title.empty()){t=(music.playing?L"Playing   ":L"Paused   ")+shortened(music.title,28)+(music.artist.empty()?L"":L"   ·   "+shortened(music.artist,18));good=music.playing;}
         else t=L"Spotify isn't playing anything";}
        u.line(t,good?hue::mint:hue::muted);
    }

    u.section(L"Song requests",L"Viewers type !request song name");
    u.toggle(102,uiL,uiHalf,L"Requests",requestsOn);u.toggle(104,uiCol2,uiHalf,L"Clean only",requestsClean);u.next();
    u.name(L"Queue with");u.choice({{106,L"Premium"},{107,L"Spicetify"}},106+spotifyMode,uiL+110,uiW-110);u.next();
    if(spotifyMode==0)u.button(103,uiL,uiHalf,spotifyClient.empty()?L"Paste Client ID":spotifyRefresh.empty()?L"Connect Spotify":L"Disconnect");
    else u.button(108,uiL,uiHalf,installing?L"Installing\u2026":L"Install in Spicetify",installing);
    u.button(105,uiCol2,uiHalf,L"Clear list");u.next();
    {auto [t,tone]=requestsStatus();u.line(t,tone==2?hue::warn:tone==1?hue::mint:hue::muted);}
    if(!requestsOn)return;
    if(songRequests.empty()){u.line(L"No requests yet",0x6c6c6c);return;}
    for(size_t i=0;i<songRequests.size()&&i<4;i++){
        auto& q=songRequests[i];
        std::wstring t=(q.skip?L"Skipping   ":q.state==L"now"?L"\u25B6   ":q.state==L"next"?L"Next   ":std::to_wstring(i+(songRequests[0].state==L"now"?0:1))+L".   ")+q.title+L"   \u00B7   @"+q.nick;
        if(u.draw()){
            uiBox(uiL,u.y,uiW-42,ctlH,7,hue::surface);
            uiText(shortened(t,42),uiL+12,u.y,uiW-58,ctlH,q.skip?0x6c6c6c:q.state==L"now"?hue::mint:q.state==L"next"?hue::text:0xa6a6a6,tinyLabel.get());
        }
        u.button(110+int(i),uiR-34,34,L"\u00D7");
        u.y+=ctlH+6;
    }
    if(requestsMore())u.line(L"+ "+std::to_wstring(songRequests.size()-4)+L" more");
}

// ---- Settings: which scenes show, the panel itself, startup, files and shortcuts --------------
void pageSettings(Ui& u){
    u.section(L"Layouts",L"Scenes shown on the Layout page");
    {
        const wchar_t* chip[]={L"LeetCode",L"Game",L"Algro",L"CSES",L"Chrome",L"Readest",L"Structy",L"Desktop"};
        for(int s=0;s<sceneCount;s++){   // four to a row
            float x=colX(s%4,4),w=colW(4),y=u.y+(ctlH+rowGap)*(s/4);
            u.put(layoutChip(s),x,y,w,ctlH);
            if(u.draw())drawButton(layoutChip(s),x,y,w,ctlH,chip[s],listed(s));
        }
        u.y+=(ctlH+rowGap)*((sceneCount+3)/4);
    }
    u.section(L"Appearance");
    {
        float wanted=controls?GetDpiForWindow(controls)/96.f*uiScale/100:1;
        bool capped=controls&&ui<wanted-.01f;
        u.stepper(88,L"Panel size",uiScale,capped?L"Capped so the panel fits your screen":L"On top of Windows scaling");
    }
    u.section(L"Startup");
    u.toggle(82,uiL,uiW,L"Start with Windows",startsWithWindows());u.next();
    u.toggle(83,uiL,uiW,L"Ask before closing",confirmClose);u.next();
    u.section(L"Open",L"Your files and the guide");
    u.button(85,colX(0,3),colW(3),L"Settings");u.button(86,colX(1,3),colW(3),L"Voice log");u.button(87,colX(2,3),colW(3),L"Quick start");u.next();
    u.section(L"Shortcuts",L"Work in any app");
    const wchar_t* keys[][2]={{L"Ctrl+Alt+P",L"Be right back"},{L"Ctrl+Alt+H",L"Hide or show the viewer"},
        {L"Ctrl+Alt+G",L"Capture the game in front"},{L"Ctrl+Alt+T",L"Voices on or off"},{L"Ctrl+Alt+S",L"Skip the line being read"},
        {L"Ctrl+Alt+F",L"Start or pause the focus timer"},{L"Ctrl+Alt+C / V / B",L"Camera: on or off, full, blur"}};
    for(auto& k:keys){   // each key combination as a small keycap, its action beside it
        if(u.draw()){
            uiBox(uiL,u.y,112,26,6,hue::surface);uiEdge(uiL,u.y,112,26,6,hue::edge);
            uiText(k[0],uiL,u.y,112,26,0xd6d6d6,tinyLabel.get(),1);
            uiText(k[1],uiL+126,u.y,uiW-126,26,0xa6a6a6,tinyLabel.get());
        }
        u.y+=31;
    }
    u.gap(6);
    if(u.draw())uiText(std::wstring(L"Upcast ")+appVersion,uiL,u.y,uiW,20,0x5a5a5a,tinyLabel.get(),1);
    u.y+=20;
}

// ---- Layout: the scene, its own settings, the split and zoom ----------------------------------
// The split slider runs from uiL+4 to uiR-4 (moveSplit matches it).
void pageLayout(Ui& u){
    u.section(L"Scene",automatic?L"Auto follows the selected Chrome tab":L"Locked  ·  A turns Auto back on",automatic?hue::mint:hue::muted);
    {   // only the scenes kept in Settings > Layouts, three to a row (four when there are seven or more)
        const wchar_t* cap[]={L"1   LeetCode",L"2   Game",L"3   Algro",L"4   CSES",L"5   Chrome",L"6   Readest",L"0   Structy",L"Desktop"};
        // Seven or more go four to a row, by name only (the keys still work; Settings lists them).
        const wchar_t* shortCap[]={L"LeetCode",L"Game",L"Algro",L"CSES",L"Chrome",L"Readest",L"Structy",L"Desktop"};
        auto t=tiles();
        int n=int(t.size()),per=n>6?4:3,rows=(n+per-1)/per,i=0;   // rows as even as they can be: 4 is 2 + 2, 5 is 3 + 2, 7 is 4 + 3
        for(int r=0;r<rows;r++){
            int inRow=n/rows+(r<n%rows?1:0);
            for(int c=0;c<inRow;c++,i++){
                float x=colX(c,inRow),w=colW(inRow);
                u.put(sceneButton(t[i]),x,u.y,w,ctlH);
                if(u.draw())drawButton(sceneButton(t[i]),x,u.y,w,ctlH,per==4?shortCap[t[i]]:cap[t[i]],scene==t[i]);
            }
            u.next();
        }
        if(listed(WEB)){u.button(40,uiL,uiW,chromeTabs?L"5   Chrome   ·   other tabs go on stream":L"5   Chrome   ·   off  (other tabs show Standby)",scene==WEB||chromeTabs);u.next();}
    }
    u.toggle(17,uiL,uiHalf,L"Auto",automatic);u.toggle(191,uiCol2,uiHalf,L"Camera",camOn);u.next();   // the rest is on the Camera page

    if(coding(scene)){
        bool connected=editor.live&&editor.window==pinnedEditor&&allowedEditor();
        u.section(L"VS Code",connected?L"Connected":allowedEditor()?L"Ready  ·  open your editor":L"Pick your VS Code window",connected?hue::mint:hue::muted);
        u.button(19,colX(0,3),colW(3),connected?L"Connected":L"Select VS Code",connected);
        u.button(20,colX(1,3),colW(3),editorZoom?L"Width  "+std::to_wstring(editorZoom)+L"%":L"Width  ·  Auto");
        u.button(21,colX(2,3),colW(3),editorLeft?L"Crop  "+std::to_wstring(editorLeft)+L"%":L"Crop  ·  Auto");
        u.next();
        u.toggle(25,uiL,uiHalf,L"Follow line",trackRow);
        u.button(26,uiCol2,34,L"−");u.button(27,uiR-34,34,L"+");
        if(u.draw())uiText(L"Zoom  "+std::to_wstring(magnification)+L"%",uiCol2+34,u.y,uiHalf-68,ctlH,magnification!=100?hue::mint:hue::text,tinyLabel.get(),1);
        u.next();
    }else if(scene==ALGRO){
        u.section(L"Algro",!sceneShowing?L"Open a problem to find its panes":sitePanes?L"Panels found automatically":L"Looking for the panels",sceneShowing&&sitePanes?hue::mint:hue::muted);
        u.note(L"Shows the problem and your code in any Algro layout or theme. A maximized panel gets the whole stream.");
    }else if(scene==GAME){
        bool have=!gameExe.empty(),capturing=sceneShowing&&game.live;
        u.section(L"Game",capturing?L"Capturing  ·  "+std::to_wstring(game.sw)+L" × "+std::to_wstring(game.sh):have?L"Shows up when the game is open":L"Or press Ctrl+Alt+G while playing",capturing?hue::mint:hue::muted);
        u.button(54,uiL,uiW,have?gameLabel()+L"   ·   change game":L"Select game…");u.next();
        u.toggle(11,uiL,uiW,L"Blurred fill",gameBlur,L"Fills the space around the game");u.next();
        int z=zoomTop[GAME];
        u.section(L"Game zoom",L"Centered on the crosshair");
        u.button(55,uiL,34,L"−");u.button(56,uiL+uiHalf-34,34,L"+");
        if(u.draw())uiText(std::to_wstring(z)+L"%",uiL+34,u.y,uiHalf-68,ctlH,z!=100?hue::mint:hue::text,normal.get(),1);
        bool preset=z==gameDefaultZoom(gameExe);
        u.button(57,uiCol2,uiHalf,preset?L"Game preset":L"Back to preset",preset);u.next();
        int shown=int(roundf(gameShownWidth()));
        u.note((z<=gameZoomMin?std::wstring(L"Shows the whole game."):z>=316?L"Fills the frame and shows "+std::to_wstring(shown)+L"% of the width.":L"Shows "+std::to_wstring(shown)+L"% of the game's width.")+
               (gameProfile(gameExe)?L" Preset tuned for "+gameLabel()+L".":L" Shooters zoom in more, strategy games less."));
    }else if(scene==DESKTOP){
        bool capturing=sceneShowing&&desk.live;
        u.section(L"Desktop",capturing?L"Capturing  ·  "+std::to_wstring(desk.sw)+L" × "+std::to_wstring(desk.sh):L"Shows your whole screen",capturing?hue::mint:hue::muted);
        if(screens().size()>1){u.button(182,uiL,uiW,deskScreenLabel()+L"   ·   change");u.next();}
        u.toggle(183,uiL,uiW,L"Blurred fill",deskBlur,L"Fills the space above and below");u.next();
        int z=zoomTop[DESKTOP];
        u.section(L"Desktop zoom",L"Zoomed in, the view follows your mouse");
        u.button(184,uiL,34,L"−");u.button(185,uiL+uiHalf-34,34,L"+");
        if(u.draw())uiText(std::to_wstring(z)+L"%",uiL+34,u.y,uiHalf-68,ctlH,z!=100?hue::mint:hue::text,normal.get(),1);
        u.toggle(41,uiCol2,uiHalf,L"Shift+scroll",wheelZoom);u.next();
        u.note(z<=deskZoomMin?std::wstring(L"Shows the whole screen."):L"Shows "+std::to_wstring(deskShownWidth(z))+L"% of the screen's width.");
        u.note(L"Upcast's own windows are covered on stream.");
    }else if(scene==WEB){
        int mode=framing();
        u.section(L"Chrome tab",L"Email, passwords and settings stay hidden");
        u.name(L"Framing");u.choice({{22,L"Fit page"},{23,L"Center"},{24,L"Follow"}},22+mode,uiL+100,uiW-100);u.next();
        u.note(mode==0?L"Keeps the whole page visible.":mode==1?L"Fills the portrait with the center of the page.":L"The crop follows your mouse.");
        u.toggle(41,uiL,uiHalf,L"Shift+scroll",wheelZoom);
        if(u.draw())uiText(L"Zoom  "+std::to_wstring(zoomTop[scene])+L"%",uiCol2,u.y,uiHalf,ctlH,zoomTop[scene]>100?hue::mint:hue::muted,normal.get(),1);
        u.next();
    }
    if(!whole(scene)){
        int visible=focusCode?0:split;
        u.section(scene==READ?L"Reading and code":L"Problem and code",focusCode?L"Code only":L"Drag, or pick a split");
        if(u.draw()){
            uiText(std::to_wstring(visible)+L"%",uiL-1,u.y-4,150,38,hue::mint,big.get());
            uiText(std::to_wstring(100-visible)+L"%",uiR-150,u.y-4,151,38,0xb8a8ff,big.get(),2);
        }
        u.gap(38);
        u.put(1,uiL,u.y,uiW,24);
        if(u.draw()){
            float knob=uiL+4+(uiW-8)*visible/100.f,cy=u.y+12;
            uiBox(uiL+4,cy-3,uiW-8,6,3,0xb8a8ff);
            if(visible)uiBox(24,cy-3,knob-24,6,3,hue::mint);
            auto dot=[&](float r,int c){uiColor(c);panel->FillEllipse(D2D1::Ellipse({knob,cy},r,r),pen.get());};
            dot(11,0x171a20);dot(hover==1||sliding?9:8,0xffffff);dot(4,0x20776b);
        }
        u.gap(24+rowGap);
        u.choice({{2,L"35 / 65"},{3,L"45 / 55"},{4,L"50 / 50"},{131,L"Code only"}},
                 focusCode?131:split==35?2:split==45?3:split==50?4:-1,uiL,uiW);u.next();

        u.section(L"Zoom",L"Enlarges part of the stream");
        u.toggle(41,uiL,uiHalf,L"Shift+scroll",wheelZoom);u.toggle(39,uiCol2,uiHalf,L"Pan",zoomPan);u.next();
        u.stepper(35,coding(scene)?L"Top section":L"Top section",zoomTop[scene],coding(scene)?L"The bottom follows VS Code's zoom":L"");
        if(scene==READ){u.name(L"Paper view");u.choice({{93,L"Fit"},{94,L"Width"},{95,L"Follow"}},93+readView,uiL+110,uiW-110);u.next();}
        else if(!coding(scene))u.stepper(37,L"Bottom section",zoomBottom[scene]);
    }
    u.quiet(12,uiL,uiW,L"Reset this layout");u.next(28);
}
// ---- Timer: the focus timer (pomodoro.h) ---------------------------------------------------------
void pageTimer(Ui& u){
    long long now=wallMs();
    u.section(L"Focus timer",L"Ctrl+Alt+F starts or pauses");
    {   // the clock, and a thin bar of what's left
        int c=pomo.phase?pomoColor(pomo):hue::muted;
        std::wstring label=pomo.phase?pomoLabel(pomo):L"Ready for sprint 1";
        if(u.draw()){
            uiText(label,uiL,u.y-8,uiW,20,c,tinyLabel.get(),1);
            uiText(pomoClock(pomoLeft(pomo,now)),uiL,u.y+8,uiW,44,pomo.phase?hue::text:0x9a9a9a,big.get(),1);
            uiBox(uiL+70,u.y+58,uiW-140,4,2,0x262626);
            if(pomo.phase)uiBox(uiL+70,u.y+58,(uiW-140)*pomoShare(pomo,now),4,2,c);
        }
        if(pomo.phase&&!pomoReady(pomo)){   // five minutes less or more, either side of the clock
            float keep=u.y;u.y+=10;
            u.quiet(170,uiL,58,L"−5 min",false,30);u.quiet(171,uiR-58,58,L"+5 min",false,30);
            u.y=keep;
        }
        u.gap(70);
    }
    {
        bool start=!pomo.phase||pomoReady(pomo);
        std::wstring main=start?L"Start sprint":pomo.paused?L"Resume":L"Pause";
        u.button(133,colX(0,3),colW(3),main,false,start?1:0);
        u.button(134,colX(1,3),colW(3),pomo.phase==2?L"End break":L"Take a break");
        u.button(135,colX(2,3),colW(3),L"Reset");
        u.next();
        if(u.draw())uiText(pomoTodayText(pomoToday,pomoDayOf(wallMs())),uiL,u.y-6,uiW,18,hue::muted,tinyLabel.get(),1);
        u.gap(14);
    }

    u.section(L"Lengths",L"Changes apply right away");
    u.name(L"Sprint");u.choice({{136,L"30 min"},{137,L"45 min"},{138,L"1 hour"}},pomo.focusMin==30?136:pomo.focusMin==45?137:138,uiL+90,uiW-90);u.next();
    u.name(L"Break");u.choice({{139,L"10 min"},{140,L"15 min"},{141,L"20 min"}},pomo.breakMin==10?139:pomo.breakMin==15?140:141,uiL+90,uiW-90);u.next();
    u.toggle(142,uiL,uiW,L"Keep going",pomo.keepGoing,pomo.keepGoing?L"The next sprint starts after each break":L"After a break, the next sprint waits for Start");u.next();

    u.section(L"On stream",L"Or drag it in the viewer");
    u.toggle(143,uiL,uiW,L"Show the timer",pomoShow);u.next();
    u.name(L"Colors");u.choice({{153,L"Dark"},{154,L"Red"},{155,L"Teal"},{156,L"Blue"}},153+pomoTheme,uiL+90,uiW-90);u.next();
    {   // nine spots as a small grid, laid out like the stream itself
        u.name(L"Position",L"Nine spots, or drag it",170);
        const float gap=6,cw=(150-2*gap)/3,ch=22,gx=uiR-150,gy=u.y;
        for(int i=0;i<9;i++){
            float x=gx+(i%3)*(cw+gap),y=gy+(i/3)*(ch+gap);int id=160+i;
            u.put(id,x,y,cw,ch);
            if(!u.draw())continue;
            bool on=pomoPlace==i,over=hover==id;
            uiBox(x,y,cw,ch,5,on?0x1d3a34:over?hue::raised:hue::surface);uiEdge(x,y,cw,ch,5,on?0x2f6f63:over?hue::edgeOn:hue::edge);
            uiBox(x+cw/2-7,y+ch/2-3,14,6,3,on?hue::mint:over?0x5a5a5a:0x3a3a3a);   // the card, in its spot
        }
        u.next(3*ch+2*gap);
    }
    {   // size and opacity side by side: name  [−] value [+]
        auto mini=[&](int minus,float x,const wchar_t* nm,int value,int usual){
            if(u.draw())uiText(nm,x,u.y,60,ctlH,hue::text,normal.get());
            u.button(minus,x+uiHalf-96,28,L"−");u.button(minus+1,x+uiHalf-28,28,L"+");
            if(u.draw())uiText(std::to_wstring(value)+L"%",x+uiHalf-68,u.y,40,ctlH,value!=usual?hue::mint:hue::text,tinyLabel.get(),1);
        };
        mini(148,uiL,L"Size",pomoSize,100);mini(157,uiCol2,L"Opacity",pomoOpacity,95);u.next();
    }

    u.section(L"When time's up",L"On your PC");
    u.toggle(150,uiL,uiHalf,L"Countdown",pomoChime);u.toggle(151,uiCol2,uiHalf,L"Notification",pomoNotify);u.next();
    u.quiet(152,uiL,uiW,L"Try the countdown and notification");u.next(28);
}
// ---- Camera: your webcam at the top or bottom of every layout (camera.h) ----------------------------
void pageCamera(Ui& u){
    auto slide=[&](int id,const wchar_t* nm,const std::wstring& value){
        auto s=camSlider(id);float span=float(s.hi-s.lo);
        u.slider(id,nm,(*s.value-s.lo)/span,(s.usual-s.lo)/span,*s.value>=s.usual,value,*s.value!=s.usual,camDragId==id,camSlideX,camSlideLen);
    };
    auto percent=[](int v){return std::to_wstring(v)+L"%";};
    u.section(L"Camera",camStatus(),camLive()?hue::mint:camOn&&!paused&&camState!=L"Starting…"?hue::warn:hue::muted);
    u.toggle(191,uiL,uiW,L"Show camera",camOn,L"On every layout  ·  Ctrl+Alt+C");u.next();
    u.button(192,uiL,uiW,(camName.empty()?std::wstring(L"First camera found"):shortened(camName,30))+L"   ·   change");u.next();

    u.section(L"On stream",L"Where it goes and how big");
    u.name(L"Place");u.choice({{195,L"Top"},{196,L"Bottom"}},camBottom?196:195,uiL+118,uiW-118);u.next();
    slide(199,L"Size",percent(camHeight));
    u.toggle(217,uiL,uiHalf,L"Full screen",camFull&&camOn,L"Ctrl+Alt+V");u.toggle(218,uiCol2,uiHalf,L"Blur",camBlur,L"Ctrl+Alt+B");u.next();

    {auto [hint,warn]=camQualityHint();u.section(L"Picture",hint,warn?hue::warn:hue::muted);}
    u.name(L"Quality");u.choice({{193,L"Sharp"},{194,L"Smooth"}},camSmooth?194:193,uiL+118,uiW-118);u.next();
    slide(200,L"Zoom",percent(camZoom));
    slide(208,L"Brightness",percent(camBright));
    u.toggle(206,uiL,uiHalf,L"Mirror",camFlipH);u.toggle(197,uiCol2,uiHalf,L"Low light",camLowLight);u.next();

    u.quiet(198,uiL,uiW,camMore?L"Fewer options":L"More options");u.next(28);
    if(!camMore)return;
    slide(209,L"Contrast",percent(camContrast));
    slide(210,L"Color",percent(camColor));
    u.name(L"Move picture",L"Once zoomed in",90);
    {const wchar_t* cap[]={L"\u2190",L"\u2192",L"\u2191",L"\u2193"};for(int i=0;i<4;i++)u.button(201+i,uiL+106+i*36.f,30,cap[i]);}
    u.button(205,uiR-56,56,L"Center");u.next();
    u.toggle(207,uiL,uiHalf,L"Upside down",camFlipV);u.button(211,uiCol2,uiHalf,L"Reset picture");u.next();
}
void runPage(Ui& u){
    if(panelTab==0)pageLayout(u);
    else if(panelTab==1)pageStream(u);
    else if(panelTab==2)pageVoice(u);
    else if(panelTab==3)pageSettings(u);
    else if(panelTab==4)pageViewers(u);
    else if(panelTab==5)pageMusic(u);
    else if(panelTab==6)pageTimer(u);
    else if(panelTab==7)pageCamera(u);
}
float pageHeight(){Ui u;u.mode=Ui::Hit;runPage(u);return u.y+20;}
int hitPage(float x,float y){Ui u;u.mode=Ui::Hit;u.hx=x;u.hy=y;runPage(u);return u.found;}

// The header on every page: title, status, Settings and close; then the tabs.
// The tabs across the header: each as wide as its name plus the same padding, so the gaps between
// the names are even (equal boxes left short names floating and long ones crowded).
void tabSpans(float* xs,float* ws){
    float tw[tabCount],sum=0;
    for(int i=0;i<tabCount;i++){
        tw[i]=uiW/float(tabCount);
        auto name=tabName(tabOrder[i]);com_ptr<IDWriteTextLayout> l;
        if(tabFont&&writing&&SUCCEEDED(writing->CreateTextLayout(name.c_str(),(UINT32)name.size(),tabFont.get(),400,34,l.put()))){
            DWRITE_TEXT_METRICS m{};l->GetMetrics(&m);tw[i]=m.width;
        }
        sum+=tw[i];
    }
    float pad=std::max(0.f,(uiW-sum)/tabCount),x=uiL;
    for(int i=0;i<tabCount;i++){xs[i]=x;ws[i]=tw[i]+pad;x+=ws[i];}
    ws[tabCount-1]=uiR-xs[tabCount-1];
}
void drawHeader(){
    uiText(L"Upcast",uiL,10,90,34,hue::text,heading.get());
    {   // the one state worth seeing from any page
        std::wstring chip;int c=hue::mint;
        std::wstring state;{std::lock_guard<std::mutex> hold(liveLock);state=liveState;}
        if(paused){chip=L"BRB";c=hue::warn;}
        else if(viewerHidden){chip=L"HIDDEN";c=hue::warn;}
        else if(state==L"live"&&(viewersOn||voiceOn||requestsOn))chip=L"LIVE";
        if(!chip.empty()){
            // measured, so the dot and the word sit in the middle with even room on both sides
            float tw=chip.size()*7.5f;com_ptr<IDWriteTextLayout> l;
            if(caps&&writing&&SUCCEEDED(writing->CreateTextLayout(chip.c_str(),(UINT32)chip.size(),caps.get(),200,20,l.put()))){
                DWRITE_TEXT_METRICS m{};l->GetMetrics(&m);tw=m.width;
            }
            const float pad=9,dot=6,gap=5,x=92;
            float w=roundf(pad+dot+gap+tw+pad);
            uiBox(x,18,w,20,10,c==hue::mint?0x16302b:0x2b2214);
            uiColor(c);panel->FillEllipse(D2D1::Ellipse({x+pad+dot/2,28},dot/2,dot/2),pen.get());
            uiText(chip,x+pad+dot+gap,18,tw+2,20,c,caps.get());
        }
    }
    bool gearOn=panelTab==3;
    if(gearOn||hover==81)uiBox(gearX,11,32,32,7,gearOn?hue::chosen:hue::raised);
    uiText(L"\uE713",gearX,11,32,32,gearOn?hue::bright:hover==81?0xd6d6d6:hue::muted,icons.get(),1);
    if(hover==0)uiBox(exitX,11,32,32,7,hue::raised);
    uiColor(hue::muted);panel->DrawLine({exitX+11,22},{exitX+21,32},pen.get(),1.5f);panel->DrawLine({exitX+11,32},{exitX+21,22},pen.get(),1.5f);
    uiBox(uiL,52,uiW,34,8,hue::surface);uiEdge(uiL,52,uiW,34,8,hue::edge);
    float xs[tabCount],ws[tabCount];tabSpans(xs,ws);
    for(int i=0;i<tabCount;i++){
        int t=tabOrder[i];float x0=xs[i],part=ws[i];bool on=panelTab==t;
        if(on)uiBox(x0+2,55,part-4,28,6,hue::chosen);
        else if(hover==tabIds[t])uiBox(x0+2,55,part-4,28,6,hue::raised);
        uiText(tabName(t),x0,52,part,34,on?hue::text:hue::muted,tabFont.get(),1);
    }
    uiBox(0,headerH,panelBase,1,0,hue::rule);
}
int hitHeader(float x,float y){
    if(y>=8&&y<=46){
        if(x>=exitX-2&&x<=exitX+36)return 0;
        if(x>=gearX-2&&x<exitX-2)return 81;
        return -1;
    }
    if(y>=52&&y<=86&&x>=uiL&&x<=uiR){
        float xs[tabCount],ws[tabCount];tabSpans(xs,ws);
        for(int i=0;i<tabCount;i++)if(x<xs[i]+ws[i]||i==tabCount-1)return tabIds[tabOrder[i]];
    }
    return -1;
}
