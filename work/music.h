// Spotify now-playing card.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
// ---- Spotify now-playing card ------------------------------------------------
// Which media session is Spotify. Its id usually contains "spotify", but some launches
// register a generic "Chromium.<hash>" id instead. Then the session whose song matches
// Spotify's window title ("Artist - Song") is Spotify, and that id is remembered so the
// card keeps working while paused (the window then just says "Spotify Premium").
bool isSpotifySession(std::wstring id,const std::wstring& title,const std::vector<std::wstring>& windowTitles,std::wstring& known){
    for(auto& c:id)c=towlower(c);
    if(id.empty())return false;
    if(id.find(L"spotify")!=std::wstring::npos||id==known)return true;
    if(title.empty())return false;
    for(auto& w:windowTitles)if(ends(w,L" - "+title)){known=id;return true;}
    return false;
}
// A remembered player is checked against Spotify's window: if the window shows a song the
// player isn't playing for 3 polls in a row (a second apart; at a song change the two
// update a moment apart), it was the wrong player and is forgotten. No song in the window
// (paused, or Spotify closed) is no evidence either way.
bool keepKnownPlayer(const std::wstring& title,const std::vector<std::wstring>& windowTitles,int& misses){
    bool agrees=windowTitles.empty()||(!title.empty()&&std::any_of(windowTitles.begin(),windowTitles.end(),[&](const std::wstring& w){return ends(w,L" - "+title);}));
    misses=agrees?0:misses+1;
    return misses<3;
}
std::vector<std::wstring> spotifyWindowTitles(){
    std::vector<std::wstring> out;
    EnumWindows([](HWND h,LPARAM p)->BOOL{
        wchar_t t[512]{};
        // Hidden windows count too: closed to the tray, Spotify's window keeps its "Artist - Song" title.
        if(GetWindowTextW(h,t,512)&&wcsstr(t,L" - ")&&exe(h,L"Spotify.exe"))((std::vector<std::wstring>*)p)->push_back(t);
        return TRUE;
    },(LPARAM)&out);
    return out;
}
// Reads the song from Windows' media session list (what the volume flyout shows),
// so no Spotify login or network access. Polled once a second on its own thread.
void startMusicWatcher(){
    std::thread([]{
        init_apartment(apartment_type::multi_threaded);
        using namespace winrt::Windows::Media::Control;
        using namespace winrt::Windows::Storage::Streams;
        GlobalSystemMediaTransportControlsSessionManager manager{nullptr};
        std::wstring lastKey,knownId;int artTries=0,knownMisses=0;
        for(;;){
            if(!musicCard){Sleep(700);continue;}
            NowPlaying next;bool newArt=false;std::vector<uint8_t> art;
            try{
                if(!manager)manager=GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
                GlobalSystemMediaTransportControlsSession pick{nullptr};
                auto sessions=manager.GetSessions();
                for(auto const& session:sessions)
                    if(isSpotifySession(session.SourceAppUserModelId().c_str(),L"",{},knownId)){pick=session;break;}
                std::vector<std::wstring> titles;bool looked=false;
                if(pick&&!knownId.empty()){   // found by the remembered id, not by name: still the right player?
                    std::wstring id=pick.SourceAppUserModelId().c_str();for(auto& c:id)c=towlower(c);
                    if(id==knownId){
                        titles=spotifyWindowTitles();looked=true;
                        if(!keepKnownPlayer(pick.TryGetMediaPropertiesAsync().get().Title().c_str(),titles,knownMisses)){knownId.clear();knownMisses=0;pick=nullptr;}
                    }
                }
                if(!pick){   // not under its own name: match the song in Spotify's window title
                    if(!looked)titles=spotifyWindowTitles();
                    if(!titles.empty())for(auto const& session:sessions){
                        auto props=session.TryGetMediaPropertiesAsync().get();
                        if(isSpotifySession(session.SourceAppUserModelId().c_str(),props.Title().c_str(),titles,knownId)){pick=session;break;}
                    }
                }
                if(pick){
                    next.playing=pick.GetPlaybackInfo().PlaybackStatus()==GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
                    auto props=pick.TryGetMediaPropertiesAsync().get();
                    next.title=props.Title().c_str();next.artist=props.Artist().c_str();
                    auto line=pick.GetTimelineProperties();
                    using secs=std::chrono::duration<double>;
                    next.length=std::chrono::duration_cast<secs>(line.EndTime()-line.StartTime()).count();
                    next.pos=std::chrono::duration_cast<secs>(line.Position()-line.StartTime()).count();
                    if(next.playing){
                        // Spotify reports the position only now and then: add the time since.
                        double age=std::chrono::duration_cast<secs>(winrt::clock::now()-line.LastUpdatedTime()).count();
                        if(age>0&&age<36000)next.pos+=age;
                    }
                    if(next.length>0)next.pos=std::clamp(next.pos,0.0,next.length);
                    next.sampledAt=nowMs();
                    next.active=!next.title.empty();
                    std::wstring key=next.title+L"\n"+next.artist;
                    if(key!=lastKey){lastKey=key;artTries=0;newArt=true;}
                    // Spotify sometimes publishes the cover a moment after the title.
                    if(next.active&&artTries<5){
                        if(auto ref=props.Thumbnail()){
                            auto stream=ref.OpenReadAsync().get();
                            uint32_t size=(uint32_t)std::min<uint64_t>(stream.Size(),8u<<20);
                            if(size){
                                Buffer buffer(size);
                                auto got=stream.ReadAsync(buffer,size,InputStreamOptions::None).get();
                                art.assign(got.data(),got.data()+got.Length());
                                artTries=5;newArt=true;
                            }else artTries++;
                        }else artTries++;
                    }
                }
            }catch(...){manager=nullptr;}
            {
                std::lock_guard<std::mutex> hold(musicLock);
                bool changed=next.active!=music.active||next.playing!=music.playing||next.title!=music.title||next.artist!=music.artist
                    ||fabs(next.length-music.length)>.5||fabs(next.pos-(music.pos+(music.playing?(next.sampledAt-music.sampledAt)/1000.0:0)))>1.5;
                if(!next.active||lastKey!=music.title+L"\n"+music.artist||newArt){
                    if(!art.empty()){music.art=std::move(art);music.artVersion++;}
                    else if(!next.active||(newArt&&artTries==0)){if(!music.art.empty()){music.art.clear();music.artVersion++;}}
                }
                music.active=next.active;music.playing=next.playing;music.title=next.title;music.artist=next.artist;
                music.pos=next.pos;music.length=next.length;music.sampledAt=next.sampledAt;
                if(changed)music.version++;
            }
            Sleep(1000);
        }
    }).detach();
}
com_ptr<IWICImagingFactory> wic;
com_ptr<ID2D1Bitmap> albumArt;
unsigned albumArtVersion=~0u,musicDrawn=~0u;int musicSecond=-1;
bool musicMoving=false;   // a long title is scrolling: redraw every frame
com_ptr<IDWriteTextFormat> songFont,artistFont,timeFont;float musicFontsFor=0;
// Called from tick(): redraw when the song changes or the shown time ticks over.
void musicTick(){
    {   // the Music page shows the song: redraw it when the song changes
        static unsigned seen=~0u;unsigned v;{std::lock_guard<std::mutex> hold(musicLock);v=music.version;}
        if(v!=seen){seen=v;if(panelTab==5)updatePanel();}
    }
    if(!musicCard)return;
    std::lock_guard<std::mutex> hold(musicLock);
    int second=-1;
    if(music.active)second=int(music.pos+(music.playing?(nowMs()-music.sampledAt)/1000.0:0));
    if(musicMoving||music.version!=musicDrawn||second!=musicSecond||music.artVersion!=albumArtVersion)dirty=true;
}
std::wstring clockText(double t){
    int v=std::max(0,int(t));wchar_t out[16];
    swprintf(out,16,L"%d:%02d",v/60,v%60);return out;
}
void loadAlbumArt(const std::vector<uint8_t>& bytes){
    albumArt=nullptr;
    if(bytes.empty())return;
    if(!wic&&FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(wic.put()))))return;
    com_ptr<IWICStream> stream;com_ptr<IWICBitmapDecoder> decoder;com_ptr<IWICBitmapFrameDecode> frame;com_ptr<IWICFormatConverter> convert;
    if(FAILED(wic->CreateStream(stream.put()))||FAILED(stream->InitializeFromMemory((BYTE*)bytes.data(),(DWORD)bytes.size())))return;
    if(FAILED(wic->CreateDecoderFromStream(stream.get(),nullptr,WICDecodeMetadataCacheOnLoad,decoder.put())))return;
    if(FAILED(decoder->GetFrame(0,frame.put()))||FAILED(wic->CreateFormatConverter(convert.put())))return;
    if(FAILED(convert->Initialize(frame.get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeMedianCut)))return;
    dc->CreateBitmapFromWicBitmap(convert.get(),nullptr,albumArt.put());
}
// Drawn last, straight onto the output, so it stays steady through scene fades
// and is never baked into the dimmed status-card background.
void drawNowPlaying(){
    musicBoxOn=false;
    if(!musicCard)return;
    NowPlaying m;
    {
        std::lock_guard<std::mutex> hold(musicLock);
        musicDrawn=music.version;
        if(!music.active){musicSecond=-1;musicMoving=false;return;}
        m.title=music.title;m.artist=music.artist;m.playing=music.playing;m.length=music.length;
        m.pos=music.pos+(music.playing?(nowMs()-music.sampledAt)/1000.0:0);
        if(m.length>0)m.pos=std::min(m.pos,m.length);
        musicSecond=int(m.pos);
        if(music.artVersion!=albumArtVersion){albumArtVersion=music.artVersion;loadAlbumArt(music.art);}
    }
    float s=W/1080.f*musicSize/100.f;
    if(musicFontsFor!=s){
        musicFontsFor=s;
        auto make=[&](com_ptr<IDWriteTextFormat>& f,float size,DWRITE_FONT_WEIGHT weight){
            f=nullptr;
            check_hresult(writing->CreateTextFormat(L"Segoe UI",nullptr,weight,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"en-us",f.put()));
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
            com_ptr<IDWriteInlineObject> dots;writing->CreateEllipsisTrimmingSign(f.get(),dots.put());
            f->SetTrimming(&trim,dots.get());
        };
        make(songFont,30*s,DWRITE_FONT_WEIGHT_SEMI_BOLD);
        make(artistFont,24*s,DWRITE_FONT_WEIGHT_NORMAL);
        make(timeFont,19*s,DWRITE_FONT_WEIGHT_SEMI_BOLD);
    }
    float inset=phoneSafe?roundf(W*phoneInset):0;
    float margin=roundf(28*W/1080.f);
    float cw=std::min(roundf(520*s),W-2*inset-2*margin),ch=roundf(156*s);
    float x=musicCard==1?inset+margin:W-inset-margin-cw,y=H-camLow()-ch-roundf((camLow()?24:44)*W/1080.f);   // above the camera, when that's at the bottom
    auto fill=[&](D2D1_RECT_F r,float radius,UINT32 c,float a){
        ink->SetColor(D2D1::ColorF(c,a));dc->FillRoundedRectangle(D2D1::RoundedRect(r,radius,radius),ink.get());
    };
    auto text=[&](const std::wstring& t,IDWriteTextFormat* f,D2D1_RECT_F r,UINT32 c,DWRITE_TEXT_ALIGNMENT align){
        f->SetTextAlignment(align);ink->SetColor(D2D1::ColorF(c));
        dc->DrawText(t.c_str(),(UINT32)t.size(),f,r,ink.get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    };
    D2D1_RECT_F card{x,y,x+cw,y+ch};
    musicBox=card;musicBoxOn=true;
    fill(card,22*s,0x121316,.92f);
    ink->SetColor(D2D1::ColorF(0xffffff,.07f));
    dc->DrawRoundedRectangle(D2D1::RoundedRect(card,22*s,22*s),ink.get(),1.5f*s);
    // Album art with rounded corners (or a placeholder note).
    float a=roundf(92*s),ax=x+roundf(16*s),ay=y+roundf(16*s);
    D2D1_RECT_F artRect{ax,ay,ax+a,ay+a};
    if(albumArt){
        auto size=albumArt->GetSize();
        com_ptr<ID2D1BitmapBrush> brush;
        if(SUCCEEDED(dc->CreateBitmapBrush(albumArt.get(),brush.put()))){
            float k=std::max(a/size.width,a/size.height);
            brush->SetInterpolationMode(D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            brush->SetTransform(D2D1::Matrix3x2F::Scale(k,k)*D2D1::Matrix3x2F::Translation(ax+(a-size.width*k)/2,ay+(a-size.height*k)/2));
            dc->FillRoundedRectangle(D2D1::RoundedRect(artRect,12*s,12*s),brush.get());
        }
    }else{
        fill(artRect,12*s,0x2a2b30,1);
        text(L"\u266A",songFont.get(),artRect,0x8c8c94,DWRITE_TEXT_ALIGNMENT_CENTER);
    }
    // Title, artist and a small playing / paused mark.
    float tx=ax+a+roundf(18*s),right=x+cw-roundf(16*s);
    // Text too long for the card scrolls: hold 4 s at the start, glide left until the
    // end has passed, with a second copy following so it loops back without a jump.
    static std::wstring shownKey;static ULONGLONG shownSince=0;
    ULONGLONG now=nowMs();
    if(shownKey!=m.title+L"\n"+m.artist){shownKey=m.title+L"\n"+m.artist;shownSince=now;}
    musicMoving=false;
    auto marquee=[&](const std::wstring& t,IDWriteTextFormat* f,D2D1_RECT_F r,UINT32 c){
        com_ptr<IDWriteTextLayout> layout;
        if(FAILED(writing->CreateTextLayout(t.c_str(),(UINT32)t.size(),f,100000.f,r.bottom-r.top,layout.put())))return;
        layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        DWRITE_TEXT_METRICS tm{};layout->GetMetrics(&tm);
        float width=tm.widthIncludingTrailingWhitespace,room=r.right-r.left;
        ink->SetColor(D2D1::ColorF(c));
        if(width<=room){dc->DrawTextLayout({r.left,r.top},layout.get(),ink.get());return;}
        float gap=roundf(56*s),travel=width+gap,speed=42*s;                 // px per second
        float hold=4000,glide=travel/speed*1000,cycle=hold+glide;
        float phase=fmodf(float(now-shownSince),cycle);
        float shift=phase<hold?0:roundf((phase-hold)/1000*speed);
        musicMoving=true;
        dc->PushAxisAlignedClip(r,D2D1_ANTIALIAS_MODE_ALIASED);
        dc->DrawTextLayout({r.left-shift,r.top},layout.get(),ink.get());
        if(shift>0)dc->DrawTextLayout({r.left-shift+travel,r.top},layout.get(),ink.get());
        // Soft edges: fade the scrolling text into the card instead of a hard cut.
        float fade=roundf(16*s);
        auto edge=[&](float x0,float x1){
            D2D1_GRADIENT_STOP stops[2]{{0,D2D1::ColorF(0x121316,.92f)},{1,D2D1::ColorF(0x121316,0)}};
            com_ptr<ID2D1GradientStopCollection> list;com_ptr<ID2D1LinearGradientBrush> brush;
            if(FAILED(dc->CreateGradientStopCollection(stops,2,list.put())))return;
            if(FAILED(dc->CreateLinearGradientBrush({{x0,0},{x1,0}},list.get(),brush.put())))return;
            dc->FillRectangle(D2D1::RectF(std::min(x0,x1),r.top,std::max(x0,x1),r.bottom),brush.get());
        };
        if(shift>0)edge(r.left,r.left+fade);
        edge(r.right,r.right-fade);
        dc->PopAxisAlignedClip();
    };
    marquee(m.title,songFont.get(),{tx,y+roundf(20*s),right-roundf(34*s),y+roundf(60*s)},0xf5f5f7);
    marquee(m.artist,artistFont.get(),{tx,y+roundf(58*s),right-roundf(10*s),y+roundf(92*s)},0x9a9aa2);
    float mx=right-roundf(22*s),base=y+roundf(48*s);
    if(m.playing){
        float bars[3]={13,22,16};
        for(int i=0;i<3;i++)fill({mx+i*8*s,base-bars[i]*s,mx+i*8*s+4.5f*s,base},2*s,0x1db954,1);
    }else{
        fill({mx,base-20*s,mx+6*s,base},2*s,0x8c8c94,1);fill({mx+11*s,base-20*s,mx+17*s,base},2*s,0x8c8c94,1);
    }
    // Progress: elapsed, bar, remaining.
    float py=y+roundf(122*s);
    text(clockText(m.pos),timeFont.get(),{x+roundf(16*s),py-12*s,x+roundf(80*s),py+14*s},0xa6a6ae,DWRITE_TEXT_ALIGNMENT_LEADING);
    text(L"-"+clockText(std::max(0.0,m.length-m.pos)),timeFont.get(),{right-roundf(70*s),py-12*s,right,py+14*s},0xa6a6ae,DWRITE_TEXT_ALIGNMENT_TRAILING);
    float bl=x+roundf(88*s),br=right-roundf(80*s);
    fill({bl,py-2.5f*s,br,py+2.5f*s},2.5f*s,0x3b3c42,1);
    if(m.length>0){
        float f=float(std::clamp(m.pos/m.length,0.0,1.0));
        if(f>0)fill({bl,py-2.5f*s,bl+(br-bl)*f,py+2.5f*s},2.5f*s,0xe8e8ea,1);
    }
}
