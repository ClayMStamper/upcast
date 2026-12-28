// ---- Song requests ---------------------------------------------------------------
// Viewers type "!request song name" (or "!sr ...") in chat. live\spotify.mjs searches
// Spotify and keeps the request line, reaching Spotify one of two ways: Premium (the Web API,
// with the streamer's own Spotify app) or Spicetify (the Upcast extension inside the Spotify
// desktop app, no developer app needed); each request goes into the Spotify queue as the song
// before it ends, so anything still waiting can be skipped from the panel.
// This module: its settings, the link to that helper, the panel's view of the line, and the
// toaster on stream when a request is taken (the only thing requests show viewers).
// Portrait.cpp only calls the functions in the "Used by Portrait.cpp" part below.
// Needs NodeHelper (helper.h), protectKey/unprotectKey and clipboardKey (voice.h).
#include <deque>
#include <ntsecapi.h>   // RtlGenRandom, for the Spicetify pairing key
void changed();

bool requestsOn=false;          // take "!request" from chat
bool requestsClean=true;        // skip songs marked explicit
int spotifyMode=0;              // 0 Premium (Web API), 1 Spicetify
std::wstring spicetifyKey;      // pairs the Spicetify extension with this Upcast
std::wstring spotifyClient;     // the streamer's own Spotify app (not a secret: PKCE has none)
std::wstring spotifyRefresh;    // sign-in, kept encrypted for this Windows user in the ini
std::wstring spotifyStored;     // that, as stored (hex), so an unchanged token isn't re-encrypted
std::wstring spotifyState=L"off",spotifyDetail;
bool signingIn=false,installing=false;
std::wstring helperCommand;     // sent once the helper has started (login, install)

struct SongRequest{int id;std::wstring state,title,artist,nick;bool skip;};   // state: now, next, wait
std::vector<SongRequest> songRequests,songIncoming;

std::wstring requestsNote;ULONGLONG requestsNoteAt=0;       // a short note in the panel (also under Test chat)
bool requestsNoteGood=false;                                 // a request taken (mint) rather than a problem
// The toaster at the top of the stream for each accepted request, one at a time.
struct SongToast{std::wstring id,nick,title,artist;int place=0;double start=0;com_ptr<ID2D1Bitmap> face;bool tried=false;std::vector<uint32_t> facePx;};
std::deque<SongToast> songToasts;

NodeHelper spotify{L"spotify.mjs"};

namespace requests_detail{
    constexpr float toasterMs=6200,toasterIn=420,toasterOut=520;
    double exactMs(){return double(nowMs());}
    std::wstring flat(std::wstring t){for(auto& c:t)if(c==L'\t'||c==L'\r'||c==L'\n')c=L' ';return t;}
    void sendConfig(){
        spotify.send(L"config\t"+spotifyClient+L"\t"+spotifyRefresh+L"\t"+(requestsOn?L"1":L"0")+L"\t"+(requestsClean?L"1":L"0")
            +L"\t"+(spotifyMode?L"spicetify":L"premium")+L"\t"+spicetifyKey);
    }
    // A command for the helper: now if it's running, else as soon as it starts.
    void command(const std::wstring& c){if(spotify.running())spotify.send(c);else helperCommand=c;}
    std::wstring newKey(){
        unsigned char b[16]{};RtlGenRandom(b,sizeof(b));
        std::wstring k;wchar_t h[3];for(auto c:b){swprintf(h,3,L"%02x",c);k+=h;}
        return k;
    }
    void note(const std::wstring& t,bool good=false){requestsNote=t;requestsNoteGood=good;requestsNoteAt=nowMs();updatePanel();}
    // "!request song", "!sr song", "!songrequest song": the song, or nothing when it isn't one.
    bool parse(const std::wstring& text,std::wstring& song){
        size_t a=text.find_first_not_of(L" \t");
        if(a==std::wstring::npos||(text[a]!=L'!'&&text[a]!=L'\xff01'))return false;
        size_t e=text.find_first_of(L" \t",a);
        std::wstring word=text.substr(a+1,e==std::wstring::npos?std::wstring::npos:e-a-1);
        for(auto& c:word)c=towlower(c);
        if(word!=L"request"&&word!=L"sr"&&word!=L"songrequest")return false;
        song=e==std::wstring::npos?L"":text.substr(e+1);
        while(!song.empty()&&iswspace(song.back()))song.pop_back();
        size_t s=song.find_first_not_of(L" \t");song=s==std::wstring::npos?L"":song.substr(s);
        if(song.size()>120)song.resize(120);
        return true;
    }
}

// ---- Used by Portrait.cpp -------------------------------------------------------------

void requestsLoad(const std::wstring& ini){
    requestsOn=GetPrivateProfileIntW(L"Layout",L"SongRequests",0,ini.c_str())!=0;
    requestsClean=GetPrivateProfileIntW(L"Layout",L"CleanSongs",1,ini.c_str())!=0;
    wchar_t id[80]{};GetPrivateProfileStringW(L"Layout",L"SpotifyClient",L"",id,80,ini.c_str());spotifyClient=id;
    std::wstring hex(8192,0);hex.resize(GetPrivateProfileStringW(L"Layout",L"SpotifyToken",L"",hex.data(),8192,ini.c_str()));
    spotifyStored=hex;spotifyRefresh=unprotectKey(hex);
    spotifyMode=GetPrivateProfileIntW(L"Layout",L"SpotifyMode",0,ini.c_str())==1;
    wchar_t key[40]{};GetPrivateProfileStringW(L"Layout",L"SpicetifyKey",L"",key,40,ini.c_str());spicetifyKey=key;
    if(spicetifyKey.size()!=32)spicetifyKey=requests_detail::newKey();
}
void requestsSave(const std::wstring& ini){
    WritePrivateProfileStringW(L"Layout",L"SongRequests",requestsOn?L"1":L"0",ini.c_str());
    WritePrivateProfileStringW(L"Layout",L"CleanSongs",requestsClean?L"1":L"0",ini.c_str());
    WritePrivateProfileStringW(L"Layout",L"SpotifyClient",spotifyClient.c_str(),ini.c_str());
    WritePrivateProfileStringW(L"Layout",L"SpotifyMode",spotifyMode?L"1":L"0",ini.c_str());
    WritePrivateProfileStringW(L"Layout",L"SpicetifyKey",spicetifyKey.c_str(),ini.c_str());
    static std::wstring savedFor=L"\x1";
    if(spotifyRefresh!=savedFor){
        savedFor=spotifyRefresh;
        if(spotifyRefresh!=unprotectKey(spotifyStored))spotifyStored=spotifyRefresh.empty()?L"":protectKey(spotifyRefresh);
    }
    WritePrivateProfileStringW(L"Layout",L"SpotifyToken",spotifyStored.c_str(),ini.c_str());
}

// The TikTok chat helper also runs while requests are on.
bool requestsListening(){return requestsOn;}

// Starts or stops the Spotify helper to match the settings, and tells it the settings.
void requestsSync(){
    bool want=spotifyMode?requestsOn||installing:!spotifyClient.empty()&&(requestsOn||signingIn);
    if(spotify.want!=want){spotify.want=want;if(!want)spotify.restart();}
    if(want)requests_detail::sendConfig();
    else{spotifyState=L"off";spotifyDetail.clear();songRequests.clear();}
    updatePanel();
}
void requestsStart(){spotify.start();requestsSync();}

// Every chat line passes through here (crowdTick). True when it was a song request;
// `shown` is then what the viewer's speech bubble says.
bool requestsHear(const LiveEvent& e,std::wstring& shown){
    std::wstring song;
    if(e.kind!=2||!requestsOn||!requests_detail::parse(e.text,song))return false;
    shown=song.empty()?L"":L"\u266A "+song;
    // Only a missing sign-in (or a closed Spotify app) drops it; after a passing error the helper tries.
    bool ready=spotify.running()&&(spotifyState==L"connected"||spotifyState==L"error");
    if(!ready)requests_detail::note(L"Request from @"+e.name+L" missed: Spotify isn't connected");
    else spotify.send(L"request\t"+requests_detail::flat(e.id)+L"\t"+requests_detail::flat(e.name)+L"\t"+requests_detail::flat(song));
    return true;
}

// The panel button: paste the Client ID, then sign in (or sign out).
void requestsConnect(HWND owner){
    using namespace requests_detail;
    if(spotifyClient.empty()){
        std::wstring id=clipboardKey(owner);
        bool hex=id.size()==32;for(wchar_t c:id)hex=hex&&iswxdigit(c);
        if(!hex){note(L"Copy the Client ID from your Spotify app first");return;}
        spotifyClient=id;note(L"Client ID saved");
    }
    if(!spotifyRefresh.empty()){   // connected: sign out
        spotifyRefresh.clear();spotify.send(L"logout");requestsSync();changed();return;
    }
    signingIn=true;requestsSync();
    command(L"login");
    changed();
}
// Spicetify: put the Upcast extension into it (restarts the Spotify app).
void requestsInstallSpicetify(){
    installing=true;requestsSync();
    requests_detail::command(L"spicetify-install");
    requests_detail::note(L"Installing in Spicetify\u2026");
}
void requestsSkip(int id){spotify.send(L"skip\t"+std::to_wstring(id));}
void requestsClear(){spotify.send(L"clear");}

// Called from tick(): lines from the helper.
void requestsTick(){
    using namespace requests_detail;
    bool panelNeeds=false;
    for(auto& f:spotify.take()){
        const std::wstring& k=f[0];
        if(k==L"started"){sendConfig();if(!helperCommand.empty()){spotify.send(helperCommand);helperCommand.clear();}continue;}
        if(k==L"stopped"){if(!spotify.want){songRequests.clear();}panelNeeds=true;continue;}
        if(k==L"status"&&f.size()>=2){
            spotifyState=f[1];spotifyDetail=f.size()>2?f[2]:L"";
            if(spotifyState!=L"signingin"&&signingIn&&spotifyState!=L"signedout"&&spotifyState!=L"noclient"){signingIn=false;requestsSync();}
            else if(signingIn&&spotifyState==L"signedout"&&!spotifyDetail.empty()){signingIn=false;requestsSync();}
            panelNeeds=true;
        }else if(k==L"open"&&f.size()>=2){
            // Only ever Spotify's own sign-in page.
            if(f[1].rfind(L"https://accounts.spotify.com/",0)==0)ShellExecuteW(nullptr,L"open",f[1].c_str(),nullptr,nullptr,SW_SHOWNORMAL);
        }else if(k==L"installed"&&f.size()>=3){
            installing=false;requestsSync();
            note(f[2]);
        }else if(k==L"token"){
            spotifyRefresh=f.size()>=2?f[1]:L"";changed();
        }else if(k==L"added"&&f.size()>=6){
            if(songToasts.size()>=6)songToasts.pop_back();
            songToasts.push_back({f[1],f[2],f[3],f[4],_wtoi(f[5].c_str())});
            int place=_wtoi(f[5].c_str());
            note(L"Song request taken: "+f[3]+L"  \u00B7  "+(place<=1?std::wstring(L"next up"):L"#"+f[5]+L" in line"),true);
            dirty=true;
        }else if(k==L"refused"&&f.size()>=3){
            // Only for the panel: the stream shows a request only once it's taken (the toaster).
            note(L"@"+f[1]+L": "+f[2]);
        }else if(k==L"list")songIncoming.clear();
        else if(k==L"item"&&f.size()>=7)songIncoming.push_back({_wtoi(f[1].c_str()),f[2],f[3],f[4],f[5],f[6]==L"1"});
        else if(k==L"end"){
            songRequests.swap(songIncoming);songIncoming.clear();
            panelNeeds=true;
        }
    }
    ULONGLONG now=nowMs();
    if(!songToasts.empty()){
        double at=exactMs();
        if(!songToasts.front().start)songToasts.front().start=at;
        if(at-songToasts.front().start>=toasterMs)songToasts.pop_front();
        dirty=true;
    }
    if(!requestsNote.empty()&&now-requestsNoteAt>8000){requestsNote.clear();panelNeeds=true;}
    if(panelNeeds)updatePanel();
}

// The panel's status line: text and 0 grey, 1 good, 2 warning.
std::pair<std::wstring,int> requestsStatus(){
    if(!requestsNote.empty())return{requestsNote,requestsNoteGood?1:2};
    if(spotifyMode){
        if(!requestsOn)return{L"Install in Spicetify once, then turn Requests on",0};
        if(spotifyState==L"error")return{L"Spotify: "+spotifyDetail,2};
        if(spotifyState!=L"connected")return{L"Open Spotify (Spicetify, with the Upcast extension)",0};
        size_t waiting=0;for(auto& r:songRequests)waiting+=r.state!=L"now";
        return{L"Connected to the Spotify app"+(waiting?L"  \u00B7  "+std::to_wstring(waiting)+L" in line":L"  \u00B7  !request song name"),1};
    }
    if(spotifyClient.empty())return{L"Copy your Spotify app's Client ID, then Paste Client ID",0};
    if(signingIn||spotifyState==L"signingin")return{L"Finish signing in to Spotify in your browser",0};
    if(spotifyRefresh.empty())return{spotifyDetail.empty()?L"Click Connect Spotify to sign in":spotifyDetail,0};
    if(!requestsOn)return{L"Spotify connected  \u00B7  requests are off",0};
    if(spotifyState==L"error")return{L"Spotify: "+spotifyDetail,2};
    if(spotifyState!=L"connected")return{L"Connecting to Spotify\u2026",0};
    size_t waiting=0;for(auto& r:songRequests)waiting+=r.state!=L"now";
    std::wstring who=spotifyDetail.empty()?L"Connected":L"Connected as "+spotifyDetail;
    return{who+(waiting?L"  \u00B7  "+std::to_wstring(waiting)+L" in line":L"  \u00B7  !request song name"),1};
}
bool spotifyConnected(){return !spotifyRefresh.empty();}


// A character finished building (crowd.h): the toaster's picture, when it's for that viewer.
void requestsLookReady(const std::wstring& id,const std::vector<uint32_t>& px){
    for(auto& t:songToasts)if(t.id==id&&!t.face&&t.facePx.empty())t.facePx=px;
}
// The toaster: a card that slides down from the top of the stream when a request is taken,
// with the viewer's character (their face, in its pixel art), the song, the artist and who
// asked. It holds a few seconds, a thin line counting down, then fades up and away.
com_ptr<IDWriteTextFormat> toasterCap,toasterTitle,toasterLine;float toasterFontFor=0;
com_ptr<ID2D1SolidColorBrush> toasterAccent;
void drawRequestToaster(){
    using namespace requests_detail;
    if(!requestsOn||songToasts.empty())return;
    SongToast& t=songToasts.front();
    double now=exactMs();
    if(!t.start)t.start=now;
    float age=float(now-t.start);
    float in=smooth(age/toasterIn),out=smooth((toasterMs-age)/toasterOut);
    float fade=std::min(in,out);
    if(fade<=0)return;
    float s=W/1080.f*streamText/100.f;
    if(toasterFontFor!=s){
        toasterFontFor=s;toasterCap=toasterTitle=toasterLine=nullptr;
        auto make=[&](com_ptr<IDWriteTextFormat>& f,float size,DWRITE_FONT_WEIGHT weight){
            writing->CreateTextFormat(L"Segoe UI",nullptr,weight,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"en-us",f.put());
            if(!f)return;
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
            com_ptr<IDWriteInlineObject> dots;writing->CreateEllipsisTrimmingSign(f.get(),dots.put());
            f->SetTrimming(&trim,dots.get());
        };
        make(toasterCap,17*s,DWRITE_FONT_WEIGHT_SEMI_BOLD);
        make(toasterTitle,33*s,DWRITE_FONT_WEIGHT_SEMI_BOLD);
        make(toasterLine,23*s,DWRITE_FONT_WEIGHT_NORMAL);
    }
    if(!toasterCap||!toasterTitle||!toasterLine)return;
    // The viewer's face: their character's front-facing idle pose, upper body only.
    if(!t.tried){t.tried=true;requestLook(t.id);}   // built on the character thread
    if(!t.face&&!t.facePx.empty()){
        dc->CreateBitmap(D2D1::SizeU(atlasW,atlasH),t.facePx.data(),atlasW*4,
            D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),t.face.put());
        t.facePx.clear();t.facePx.shrink_to_fit();
    }
    float inset=phoneSafe?roundf(W*phoneInset):0,margin=roundf(28*W/1080.f);
    float cw=std::min(W-2*inset-2*margin,roundf(780*s)),ch=roundf(136*s);
    float x=roundf((W-cw)/2),slide=(1-in)*-26*s+(1-out)*-18*s;
    float y=std::max(phoneSafe?H*.075f:36*s,camTop()+24*s)+slide;   // below the camera, when it's on
      // not rounded: whole-pixel steps judder while it slides
    D2D1_RECT_F card{x,y,x+cw,y+ch};
    float radius=26*s;
    // Everything is drawn opaque into one layer that fades as a whole, so the shadow, card
    // and text never show through each other mid-fade.
    dc->PushLayer(D2D1::LayerParameters1({card.left-20*s,card.top-20*s,card.right+20*s,card.bottom+40*s},nullptr,
        D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,D2D1::IdentityMatrix(),fade,nullptr,D2D1_LAYER_OPTIONS1_NONE),nullptr);
    const float alpha=1;
    // A soft shadow, the card, a faint edge.
    for(int i=1;i<=4;i++){
        ink->SetColor(D2D1::ColorF(0,.07f*alpha));
        dc->FillRoundedRectangle(D2D1::RoundedRect({card.left-i*2*s,card.top-i*1*s+6*s,card.right+i*2*s,card.bottom+i*3*s+6*s},radius+i*2*s,radius+i*2*s),ink.get());
    }
    ink->SetColor(D2D1::ColorF(0x121316,.95f*alpha));dc->FillRoundedRectangle(D2D1::RoundedRect(card,radius,radius),ink.get());
    ink->SetColor(D2D1::ColorF(0xffffff,.08f*alpha));dc->DrawRoundedRectangle(D2D1::RoundedRect(card,radius,radius),ink.get(),1.5f*s);
    // The avatar tile.
    float a=ch-2*roundf(18*s),ax=x+roundf(18*s),ay=y+roundf(18*s);
    D2D1_RECT_F tile{ax,ay,ax+a,ay+a};
    ink->SetColor(D2D1::ColorF(0x1d2026,alpha));dc->FillRoundedRectangle(D2D1::RoundedRect(tile,18*s,18*s),ink.get());
    ink->SetColor(D2D1::ColorF(0x86d9c6,.10f*alpha));dc->FillEllipse(D2D1::Ellipse({ax+a/2,ay+a*.62f},a*.42f,a*.30f),ink.get());
    if(t.face){
        int frame=int(age/400)%2;   // the idle pose breathes
        D2D1_RECT_F from{float(animRects[AIdle].x+frame*cell+14),float(animRects[AIdle].y+2*cell+8),0,0};
        from.right=from.left+36;from.bottom=from.top+36;
        float pad=a*.06f;
        dc->DrawBitmap(t.face.get(),D2D1::RectF(ax+pad,ay+pad,ax+a-pad,ay+a-pad),alpha,D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR,from);
    }else{
        std::wstring initial=t.nick.empty()?L"?":t.nick.substr(0,1);for(auto& c:initial)c=towupper(c);
        toasterTitle->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        ink->SetColor(D2D1::ColorF(0x86d9c6,alpha));dc->DrawText(initial.c_str(),(UINT32)initial.size(),toasterTitle.get(),tile,ink.get());
    }
    // Text: a small mint label (and the place in line), the song, then artist and who asked.
    float tx=ax+a+roundf(22*s),tr=x+cw-roundf(26*s);
    std::wstring cap=L"\u266A   SONG REQUEST",place=t.place<=1?L"Next up":L"#"+std::to_wstring(t.place)+L" in line";
    toasterCap->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    ink->SetColor(D2D1::ColorF(0x86d9c6,alpha));
    dc->DrawText(cap.c_str(),(UINT32)cap.size(),toasterCap.get(),D2D1::RectF(tx,y+18*s,tr,y+44*s),ink.get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    toasterCap->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
    ink->SetColor(D2D1::ColorF(0x8a8a8a,alpha));
    dc->DrawText(place.c_str(),(UINT32)place.size(),toasterCap.get(),D2D1::RectF(tx,y+18*s,tr,y+44*s),ink.get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    toasterTitle->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    ink->SetColor(D2D1::ColorF(0xf0f0f0,alpha));
    dc->DrawText(t.title.c_str(),(UINT32)t.title.size(),toasterTitle.get(),D2D1::RectF(tx,y+44*s,tr,y+86*s),ink.get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    std::wstring by=L"@"+t.nick,line=(t.artist.empty()?L"":t.artist+L"   \u00B7   ")+L"requested by "+by;
    com_ptr<IDWriteTextLayout> layout;
    if(SUCCEEDED(writing->CreateTextLayout(line.c_str(),(UINT32)line.size(),toasterLine.get(),tr-tx,32*s,layout.put()))){
        if(!toasterAccent)dc->CreateSolidColorBrush(D2D1::ColorF(0x86d9c6),toasterAccent.put());
        if(toasterAccent){
            toasterAccent->SetOpacity(alpha);
            layout->SetDrawingEffect(toasterAccent.get(),{UINT32(line.size()-by.size()),UINT32(by.size())});
        }
        ink->SetColor(D2D1::ColorF(0xa6a6a6,alpha));
        dc->DrawTextLayout({tx,y+86*s},layout.get(),ink.get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    // A thin line along the bottom counts down the time on screen.
    float left=std::clamp(1-(age-toasterIn)/float(toasterMs-toasterIn-toasterOut),0.f,1.f);
    float lx=x+radius,lw=(cw-2*radius)*left;
    if(lw>1){ink->SetColor(D2D1::ColorF(0x86d9c6,.45f*alpha));dc->FillRoundedRectangle(D2D1::RoundedRect({lx,card.bottom-5*s,lx+lw,card.bottom-2*s},1.5f*s,1.5f*s),ink.get());}
    dc->PopLayer();
}
