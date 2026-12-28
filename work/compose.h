// Composing a frame: panes, the editor view, the pointer, status cards and each scene's layout.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
POINT sourcePointer(HWND chrome,int sw,int sh){
    POINT none{-1,-1};
    CURSORINFO ci{sizeof(ci)};
    if(!GetCursorInfo(&ci)||!(ci.flags&CURSOR_SHOWING))return none;
    POINT p=ci.ptScreenPos;
    if(GetAncestor(WindowFromPoint(p),GA_ROOT)!=chrome)return none;
    RECT full{},visible{};
    if(!GetWindowRect(chrome,&full))return none;
    auto score=[=](RECT a){return abs(a.right-a.left-sw)+abs(a.bottom-a.top-sh);};
    if(SUCCEEDED(DwmGetWindowAttribute(chrome,DWMWA_EXTENDED_FRAME_BOUNDS,&visible,sizeof(visible)))
        &&score(visible)<score(full))full=visible;
    if(!PtInRect(&full,p))return none;
    return {MulDiv(p.x-full.left,sw,full.right-full.left),MulDiv(p.y-full.top,sh,full.bottom-full.top)};
}
void drawPointer(float x,float y,float top,float bottom){
    float scale=std::max(0.8f,W/645.0f);
    dc->PushAxisAlignedClip(D2D1::RectF(0,top,(float)W,bottom),D2D1_ANTIALIAS_MODE_ALIASED);
    dc->SetTransform(D2D1::Matrix3x2F::Scale(scale,scale)*D2D1::Matrix3x2F::Translation(x,y)*baseXf);
    if(pointerStyle==0){
        auto circle=D2D1::Ellipse({0,0},14,14);
        ink->SetColor(D2D1::ColorF(0x38e4e2,.13f));dc->FillEllipse(circle,ink.get());
        ink->SetColor(D2D1::ColorF(0x071618,.60f));dc->DrawEllipse(circle,ink.get(),3.5f);
        ink->SetColor(D2D1::ColorF(0x5ef5e8,.96f));dc->DrawEllipse(circle,ink.get(),1.9f);
    }
    ink->SetColor(D2D1::ColorF(0x0a0e13));dc->DrawGeometry(arrowShape.get(),ink.get(),2.8f);
    ink->SetColor(D2D1::ColorF(0xffffff));dc->FillGeometry(arrowShape.get(),ink.get());
    dc->SetTransform(baseXf);
    dc->PopAxisAlignedClip();
}
com_ptr<ID2D1Bitmap1> previous,canvas,lastGood;
bool haveLastGood=false;
int shown=-2; // -2: nothing shown yet, -1: a status card
ULONGLONG startTime=0;
std::wstring webTitle;
HWND remembered{};
ULONGLONG changedAt=0;
void buffer(com_ptr<ID2D1Bitmap1>& out){
    if(out)return;
    auto props=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
    check_hresult(dc->CreateBitmap(D2D1::SizeU(W,H),nullptr,0,props,out.put()));
}
void block(int color,float y,float end){
    ink->SetColor(D2D1::ColorF((UINT32)color));
    dc->FillRectangle(D2D1::RectF(0,y,(float)W,end),ink.get());
}
// What viewers see while the locked scene's page isn't up yet.
std::wstring waitingText(int s){
    switch(s){
    case LC:return L"LeetCode  ·  Opening a problem";
    case ALGRO:return L"Algro  ·  Opening a problem";
    case CSES:return L"CSES  ·  Opening a problem";
    case WEB:return L"Chrome  ·  Opening a page";
    case READ:return L"Readest  ·  Opening a paper";
    case STRUCTY:return L"Structy  ·  Opening a problem";
    default:return std::wstring(names[s])+L"  ·  Standby";
    }
}
// Status screens ("LeetCode · Opening a problem"), in the same quiet style as Be right back:
// a small grey label with a mint dot, then the state in light text below it.
com_ptr<IDWriteTextFormat> noteMain,noteCap;float noteFontFor=0;
void note(std::wstring msg,int y,int height,float inset=0){
    float t=W/1080.f*streamText/100.f;
    if(noteFontFor!=t){
        noteFontFor=t;noteMain=noteCap=nullptr;
        writing->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_LIGHT,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,46*t,L"en-us",noteMain.put());
        writing->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,19*t,L"en-us",noteCap.put());
        for(auto* f:{noteMain.get(),noteCap.get()})if(f){f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);}
        if(noteCap)noteCap->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    }
    if(!noteMain||!noteCap)return;
    auto trim=[](std::wstring v){size_t a=v.find_first_not_of(L' '),e=v.find_last_not_of(L' ');return a==std::wstring::npos?std::wstring():v.substr(a,e-a+1);};
    std::wstring cap,main=msg;
    if(auto dot=msg.rfind(L"·");dot!=std::wstring::npos){cap=trim(msg.substr(0,dot));main=trim(msg.substr(dot+1));}
    for(auto& c:cap)c=towupper(c);
    float cy=y+height/2.f,left=inset+24*t,right=W-inset-24*t;
    if(!cap.empty()){
        float capY=cy-50*t;
        com_ptr<IDWriteTextLayout> m;float wide=0;
        if(SUCCEEDED(writing->CreateTextLayout(cap.c_str(),(UINT32)cap.size(),noteCap.get(),4000,40*t,m.put()))){DWRITE_TEXT_METRICS tm{};m->GetMetrics(&tm);wide=tm.width;}
        ink->SetColor(D2D1::ColorF(0x86d9c6,.8f));
        dc->FillEllipse(D2D1::Ellipse({(left+right)/2-wide/2-14*t,capY},4.5f*t,4.5f*t),ink.get());
        ink->SetColor(D2D1::ColorF(0x7a7a7a));
        dc->DrawText(cap.c_str(),(UINT32)cap.size(),noteCap.get(),D2D1::RectF(left,capY-20*t,right,capY+20*t),ink.get());
    }
    ink->SetColor(D2D1::ColorF(0xe6e6e6));
    float top=cap.empty()?cy-60*t:cy-24*t;
    dc->DrawText(main.c_str(),(UINT32)main.size(),noteMain.get(),D2D1::RectF(left,top,right,top+120*t),ink.get());
}
// Mode 0 fits width from the top. Mode 1 contains the board. Mode 2 covers the frame.
void pane(Feed& f,int l,int right,int top,int bottom,int dy,int height,int offset=0,int mode=0,int zoom=100,int zone=-1){
    if(!f.live||!f.bitmap||height<=0)return;
    l=std::clamp(l,0,f.sw-1);right=std::clamp(right,l+1,f.sw);
    top=std::clamp(top,0,f.sh-1);bottom=std::clamp(bottom,top+1,f.sh);
    float k=float(W)/(right-l),ky=float(height)/(bottom-top);
    if(mode==1)k=std::min(k,ky);
    if(mode==2)k=std::max(k,ky);
    if(zoom>100)k*=zoom/100.f;
    float take=std::min(height/k,float(bottom-top)),width=std::min(W/k,float(right-l));
    float x=l+(right-l-width)*.5f;
    float y=mode?top+(bottom-top-take)*.5f:std::min(float(top+offset),bottom-take);
    float dx=(W-width*k)*.5f,dest=dy+(mode?(height-take*k)*.5f:0);
    POINT m=pointerStyle!=2||mode==2||(mode==0&&zoom>100)?sourcePointer(f.window,f.sw,f.sh):POINT{-1,-1};
    if(mode==0&&zone>=0&&zone<2){
        // A zoomed section shows part of each line. Pan sideways only when the mouse
        // reaches the outer 12% of what is on stream (edge scrolling), so small hand
        // movements while scrolling or reading keep the view still. Starts at the left.
        static float hx[2]{},goal[2]{};
        static ULONGLONG lastStep[2]{};
        float& h=hx[zone];
        float range=std::max(1.f,right-l-width);
        if(zoom<=100||!zoomPan)h=goal[zone]=0;
        else{
            float& t=goal[zone];
            if(m.x>=l&&m.x<right&&m.y>=top&&m.y<bottom){
                float shown=l+range*t,edge=width*.12f;
                if(m.x<shown+edge)t=std::clamp((m.x-edge-l)/range,0.f,1.f);
                else if(m.x>shown+width-edge)t=std::clamp((m.x+edge-width-l)/range,0.f,1.f);
            }
            ULONGLONG now=nowMs();
            float dt=lastStep[zone]?std::min(100.f,float(now-lastStep[zone])):33.f;lastStep[zone]=now;
            h+=(t-h)*(1-expf(-dt/140.f));
            if(fabsf(t-h)>.0005f)dirty=true;
        }
        x=l+(right-l-width)*h;
    }
    if(mode==2){
        // Follow: ease the crop toward the mouse instead of snapping, and hold the
        // last position when the mouse leaves the board (no jump back to center).
        static float fx=.5f,fy=.5f;
        static ULONGLONG lastStep=0;
        float tx=fx,ty=fy;
        if(m.x>=l&&m.x<right&&m.y>=top&&m.y<bottom){
            tx=float(m.x-l)/(right-l);ty=float(m.y-top)/(bottom-top);
        }
        ULONGLONG now=nowMs();
        float dt=lastStep?std::min(100.f,float(now-lastStep)):33.f;lastStep=now;
        float a=1-expf(-dt/110.f);
        fx+=(tx-fx)*a;fy+=(ty-fy)*a;
        if(fabsf(tx-fx)>.0005f||fabsf(ty-fy)>.0005f)dirty=true;
        x=l+(right-l-width)*fx;
        y=top+(bottom-top-take)*fy;
    }
    // Snap the origin to a whole source pixel to keep static glyphs steady during pans.
    x=std::clamp(roundf(x),float(l),std::max(float(l),right-width));
    y=std::clamp(roundf(y),float(top),std::max(float(top),bottom-take));
    dx=roundf(dx);dest=roundf(dest);
    dc->PushAxisAlignedClip(D2D1::RectF(0,float(dy),float(W),float(dy+height)),D2D1_ANTIALIAS_MODE_ALIASED);
    dc->DrawBitmap(f.bitmap.get(),D2D1::RectF(dx,dest,dx+width*k,dest+take*k),1.f,
            k==1.f?D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR:D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC,
            D2D1::RectF(x,y,x+width,y+take));
    dc->PopAxisAlignedClip();
    if(pointerStyle!=2&&m.x>=x&&m.x<x+width&&m.y>=y&&m.y<y+take)
        drawPointer(dx+(m.x-x)*k,dest+(m.y-y)*k,dest,dest+take*k);
}
// Measure a highlighted code row from a few vertical strips of the captured surface.
// No editor extension, file reads, keyboard hook, or change to the VS Code settings.
struct LineMark { int y=-1,height=0,color=-1; };
struct EditorView {
    // Geometry is calibrated only at an explicit bind. Popups and selections
    // may affect row detection but must never change the captured field of view.
    int framingRow=0,line=0,rowColor=-1,active=-1,side=0,maxSide=0,maxDown=0;
    unsigned binding=0;
    HWND last{};
    ULONGLONG nextScan=0;
    com_ptr<ID3D11Texture2D> scan;
    int rows=0;
    static constexpr int probes=17;
    static LineMark detect(const unsigned char* bytes,int pitch,int h){
        if(h<180)return {};
        auto pixel=[&](int x,int y){
            const auto* p=bytes+y*pitch+x*4;
            return int(p[0])|(int(p[1])<<8)|(int(p[2])<<16);
        };
        auto modal=[&](int y,int& votes){
            int candidate=-1,n=0;
            for(int x=2;x<probes;x++){
                int c=pixel(x,y);
                if(n==0)candidate=c;
                n+=c==candidate?1:-1;
            }
            votes=0;
            for(int x=2;x<probes;x++)votes+=pixel(x,y)==candidate;
            return candidate;
        };
        // The editor background is the most frequent solid fill away from the toolbar.
        int bg=-1,weight=0,votes=0;
        for(int y=h/4;y<h*9/10;y+=3){
            int c=modal(y,votes);
            if(votes<8)continue;
            if(!weight)bg=c;
            weight+=bg==c?1:-1;
        }
        if(bg<0)return {};
        int start=0,last=-1,tint=-1,count=0;
        LineMark best{};
        auto evaluate=[&](){
            int len=last-start+1;
            if(len<14||len>86||start<2.52*len||start<50||last>h-28||count<len*.63f)return;
            // Either the gutter or the outer part of the code pane must still have the base fill.
            int matching=0;
            for(int y=start;y<=last;y++)if(pixel(0,y)==bg||pixel(1,y)==bg)matching++;
            if(matching<len/3)return;
            int adjacent=0;
            for(int y:{start-3,last+3})if(y>=0&&y<h&&modal(y,votes)==bg)++adjacent;
            if(!adjacent)return;
            if(best.height==0||count>best.height)best={start,len,tint};
        };
        for(int y=44;y<h-25;y++){
            int c=modal(y,votes);
            if(c==bg||votes<8)continue;
            if(c!=tint||y>last+6){
                evaluate();start=y;tint=c;count=0;
            }
            count++;last=y;
        }
        evaluate();return best;
    }
    void observe(LineMark mark,int fallback){
        if(!framingRow)framingRow=mark.height?mark.height:fallback;
        if(!mark.height)return;
        if(!line){line=mark.height;rowColor=mark.color;}
        if(abs(mark.height-line)>2||mark.color!=rowColor)return;
        active=mark.y;
    }
    void measure(Feed& f){
        auto now=nowMs();
        if(f.window!=last||binding!=editorBinding){
            binding=editorBinding;framingRow=line=0;active=rowColor=-1;side=codePan=0;last=f.window;nextScan=0;
        }
        if((framingRow&&!trackRow)||now<nextScan||f.sh<180||f.sw<240)return;
        nextScan=now+85;
        if(!scan||rows<f.sh){
            scan=nullptr;rows=capacity(f.sh);
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width=probes;desc.Height=rows;desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
            desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.Usage=D3D11_USAGE_STAGING;
            desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
            check_hresult(gpu->CreateTexture2D(&desc,nullptr,scan.put()));
        }
        for(UINT i=0;i<probes;i++){
            UINT x=i<2?UINT(f.sw*(i?0.105:0.075)):UINT(f.sw*(.21+.044*(i-2)));
            D3D11_BOX box{x,0,0,x+1,(UINT)f.sh,1};
            ctx->CopySubresourceRegion(scan.get(),0,i,0,0,f.picture.get(),0,&box);
        }
        D3D11_MAPPED_SUBRESOURCE m{};
        check_hresult(ctx->Map(scan.get(),0,D3D11_MAP_READ,0,&m));
        auto mark=detect(static_cast<const unsigned char*>(m.pData),m.RowPitch,f.sh);
        ctx->Unmap(scan.get(),0);
        observe(mark,std::max(1,MulDiv(35,GetDpiForWindow(f.window),96)));
    }
    static int follow(int offset,int y,int row,int span,int limit){
        if(y<0||row<=0)return std::clamp(offset,0,limit);
        int guard=std::min(row*2,span/5);
        if(y+row>offset+span-guard)offset=y+row+guard-span;
        if(y<offset+guard)offset=y-guard;
        offset=std::clamp(offset,0,limit);
        if(offset>0&&offset<limit)offset=(offset+row/2)/row*row;
        return std::clamp(offset,0,limit);
    }
};
EditorView vs;
void drawEditor(int lower){
    vs.measure(editor);
    float dpi=GetDpiForWindow(pinnedEditor)/96.f;
    const int row=vs.framingRow?vs.framingRow:std::max(1,int(round(35*dpi)));
    int top=std::clamp(int(round(2.76*row)),40,editor.sh-80);
    int end=editor.sh-int(round(1.35*row));
    int base=editorLeft?editor.sw*editorLeft/100:int(round(2.85*row));
    base=std::clamp(base,0,editor.sw-100);
    int available=editor.sw-8-base;
    int full=editorZoom?std::max(90,available*editorZoom/100):std::min(available,40*row);
    int width=std::clamp(MulDiv(full,100,magnification),std::min(available,120),available);
    int span=std::max(1,MulDiv(width,H-lower,W));
    vs.maxSide=available-width;
    vs.maxDown=std::max(0,end-top-span);
    vs.side=std::clamp(vs.side,0,vs.maxSide);
    if(trackRow&&vs.active>=0)codePan=EditorView::follow(codePan,vs.active-top,vs.line,span,vs.maxDown);
    codePan=std::clamp(codePan,0,vs.maxDown);
    int x=base+vs.side;
    block(0x0d1117,float(lower),float(H));
    pane(editor,x,x+width,top,end,lower,H-lower,codePan);
}


// The game across the frame, centered; zoom crops the sides and makes it taller.
// Above and below it, a blurred, darkened copy of the game fills the portrait frame.
com_ptr<ID2D1Effect> gameShrink,gameSoften;
float gameShownWidth(){return 100.f*gameZoomMin/std::max(zoomTop[GAME],gameZoomMin);}   // percent of the game's width on stream
// A blurred, darkened copy of the feed's middle over the whole frame (the Game and Desktop scenes).
void blurFill(Feed& f){
    float sw=float(f.sw),sh=float(f.sh);
    {
        if(!gameShrink){
            dc->CreateEffect(CLSID_D2D1Scale,gameShrink.put());
            dc->CreateEffect(CLSID_D2D1GaussianBlur,gameSoften.put());
            if(gameSoften&&gameShrink)gameSoften->SetInputEffect(0,gameShrink.get());
        }
        if(gameShrink&&gameSoften){
            // Blur a small copy (cheap even for a 4K game), then stretch it over the frame.
            float s=std::min(1.f,240.f/sh);
            gameShrink->SetInput(0,f.bitmap.get());
            gameShrink->SetValue(D2D1_SCALE_PROP_SCALE,D2D1::Vector2F(s,s));
            gameShrink->SetValue(D2D1_SCALE_PROP_INTERPOLATION_MODE,D2D1_SCALE_INTERPOLATION_MODE_MULTI_SAMPLE_LINEAR);
            gameSoften->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION,5.f);
            gameSoften->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE,D2D1_BORDER_MODE_HARD);
            float bw=sh*W/H,bx=(sw-bw)/2,k=W/(bw*s);
            D2D1_MATRIX_3X2_F saved;dc->GetTransform(&saved);
            dc->SetTransform(D2D1::Matrix3x2F::Translation(-bx*s,0)*D2D1::Matrix3x2F::Scale(k,k)*saved);
            dc->DrawImage(gameSoften.get(),D2D1::Point2F(bx*s,0),D2D1::RectF(bx*s,0,(bx+bw)*s,sh*s),D2D1_INTERPOLATION_MODE_LINEAR);
            dc->SetTransform(saved);
            gameShrink->SetInput(0,nullptr);
            ink->SetColor(D2D1::ColorF(0x000000,.5f));
            dc->FillRectangle(D2D1::RectF(0,0,float(W),float(H)),ink.get());
        }
    }
}
void composeGame(){
    if(!game.live||!game.bitmap)return;
    float sw=float(game.sw),sh=float(game.sh);
    float z=std::clamp(zoomTop[GAME],gameZoomMin,gameZoomMax)/100.f;
    float cropW=sw/z,cropH=std::min(sh,cropW*H/W);
    float x=roundf((sw-cropW)/2),y=roundf((sh-cropH)/2);
    float shownH=roundf(W*cropH/cropW),top=roundf((H-shownH)/2);
    if(shownH<H-1&&gameBlur)blurFill(game);
    dc->DrawBitmap(game.bitmap.get(),D2D1::RectF(0,top,float(W),top+shownH),1.f,D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC,D2D1::RectF(x,y,x+cropW,y+cropH));
}
// Structy: the problem panel as last seen with the problem tab selected. It stands in while
// another tab (approach, walkthrough, solution...) is open, so viewers never see those.
Feed structyHeld;unsigned structyHeldFrame=~0u;std::wstring structyHeldTitle;
void holdStructy(int l,int r,int top){
    int sw=web.sw,sh=web.sh;
    if(structyHeld.bitmap&&structyHeld.sw==sw&&structyHeld.sh==sh&&structyHeldFrame==web.fresh)return;
    if(!structyHeld.bitmap||structyHeld.sw!=sw||structyHeld.sh!=sh){
        structyHeld.bitmap=nullptr;structyHeld.live=false;
        auto props=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE));
        if(FAILED(dc->CreateBitmap(D2D1::SizeU(sw,sh),nullptr,0,props,structyHeld.bitmap.put()))){structyHeld.bitmap=nullptr;return;}
        structyHeld.sw=sw;structyHeld.sh=sh;
    }
    l=std::clamp(l,0,sw-1);r=std::clamp(r,l+1,sw);top=std::clamp(top,0,sh-1);
    D2D1_POINT_2U at{UINT(l),UINT(top)};D2D1_RECT_U from{UINT(l),UINT(top),UINT(r),UINT(sh)};
    if(SUCCEEDED(structyHeld.bitmap->CopyFromBitmap(&at,web.bitmap.get(),&from))){
        structyHeld.live=true;structyHeldFrame=web.fresh;structyHeldTitle=webTitle;
    }
}
void composeDesktop();   // desktop.h
void compose(){
    if(scene==GAME){composeGame();return;}
    if(scene==DESKTOP){composeDesktop();return;}
    int sw=web.sw,sh=web.sh;
    float dpi=GetDpiForWindow(chrome)/96.f;
    int bar=int(round(124*dpi));
    if(framed(scene)){
        int mode=framing();
        int left=6,right=sw-8,top=bar+(int)(64*dpi),end=sh-(int)(60*dpi);
        if(scene==WEB){left=0;right=sw;top=bar;end=sh-2;}
        if(mode==0){top=bar;end=sh-6;}
        if(mode==1){
            int span=std::min(right-left,(end-top)*9/16);
            left=(sw-span)/2;right=left+span;
        }
        pane(web,left,right,top,end,0,H,0,mode==2?2:1,zoomTop[scene]);
        return;
    }
    int gutter=focusCode||divider==0?0:divider==1?std::max(4,W/120):std::max(2,W/240);
    bool whole=scene==ALGRO&&sitePanes&&algroWhole;   // one maximized panel: no split
    if(whole)gutter=0;
    int mid=focusCode||whole?0:int(round((H-gutter)*split/100.0));
    int lower=mid+gutter;
    if(gutter)block(divider==1?0x101113:0x5ef5e8,float(mid),float(lower));
    if(scene==LC){
        block(0x262626,0,float(mid));block(0x262626,float(lower),float(H));
        // Trim the description pane's scrollbar off the right edge.
        pane(web,b.left,b.end-int(round(12*dpi)),b.y,sh-16,0,mid,pan,0,zoomTop[LC],0);
        pane(web,b.right,b.edge,b.y,sh-16,lower,H-lower,codePan,0,zoomBottom[LC],1);return;
    }
    if(scene==STRUCTY){
        block(0x0d0d0d,0,float(mid));block(0x0d0d0d,float(lower),float(H));
        // Below the tabs; without the panel's scrollbar and Structy's collapse arrows on the page edges.
        int edge=int(round(20*dpi)),left=b.left+edge,right=b.end-int(round(16*dpi)),top=sl.body;
        if(structyTab==0){holdStructy(left,right,top);pane(web,left,right,top,sh-8,0,mid,pan,0,zoomTop[STRUCTY],0);}
        else if(structyHeld.live&&structyHeld.sw==sw&&structyHeld.sh==sh&&structyHeldTitle==webTitle)
            pane(structyHeld,left,right,top,sh-8,0,mid,pan,0,zoomTop[STRUCTY],0);
        else note(L"Structy  ·  Opening a problem",0,mid);
        pane(web,b.right,b.edge-edge,b.y,sh-8,lower,H-lower,codePan,0,zoomBottom[STRUCTY],1);
        return;
    }
    if(scene==ALGRO){
        if(!sitePanes)return;
        if(algroWhole&&algroColumn){pane(web,b.left,b.edge,b.y,sh-8,0,H,pan,0,zoomTop[ALGRO],0);return;}
        if(algroWhole){pane(web,b.left,std::min(b.edge,b.left+wholeWidth(sw,sh-8-b.y,W,H)),b.y,sh-8,0,H,codePan,0,zoomBottom[ALGRO],1);return;}
        pane(web,b.left,b.end-int(round(12*dpi)),b.y,sh-8,0,mid,pan,0,zoomTop[ALGRO],0);
        pane(web,b.right,b.edge,b.y,sh-8,lower,H-lower,codePan,0,zoomBottom[ALGRO],1);
        return;
    }
    if(scene==READ){
        // The page fills the width; taller than the section, it follows the mouse up and down.
        int l=0,r=sw;
        if(sitePanes&&rb.right>rb.left){int pad=std::max(6,(rb.right-rb.left)/30);l=std::max(0,rb.left-pad);r=std::min(sw,rb.right+pad);}
        block(0x0d0d0d,0,float(mid));
        if(readView==0)pane(web,l,r,0,sh,0,mid,0,1,zoomTop[READ]);
        else if(readView==1)pane(web,l,r,0,sh,0,mid,0,0,zoomTop[READ],0);
        else pane(web,l,r,0,sh,0,mid,0,2,zoomTop[READ]);
        if(editor.live&&editor.window==pinnedEditor&&allowedEditor())drawEditor(lower);
        else{block(0x0d0d0d,float(lower),float(H));note(L"VS Code  ·  Opening a file",lower,H-lower);}
        return;
    }
    int center=sw/2-int(8*dpi);
    int left=std::max(0,center-int(489*dpi)),right=std::min(sw,center+int(192*dpi)),top=bar+int(46*dpi);
    if(sitePanes){
        int pad=std::max(4,(cb.right-cb.left)/64);
        left=std::max(0,cb.left-pad);right=std::max(left+100,cb.right-3);top=cb.top+std::max(2,pad/3);
    }
    pane(web,left,right,top,sh-8,0,mid,pan,0,zoomTop[CSES],0);
    if(editor.live&&editor.window==pinnedEditor&&allowedEditor()){
        drawEditor(lower);
    }else{block(0x0d0d0d,float(lower),float(H));note(L"VS Code  ·  Opening a file",lower,H-lower);}
}
float ease(float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
// Smootherstep: zero velocity and acceleration at both ends, so fades settle gently.
float smooth(float t){t=std::clamp(t,0.f,1.f);return t*t*t*(t*(t*6-15)+10);}
