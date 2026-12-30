// Control panel drawing: the window, header, preview, toast and close card. The pages are in panel-ui.h.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
void renderPanel(HWND w){
    if(!panel){
        RECT r{};GetClientRect(w,&r);
        check_hresult(factory2d->CreateHwndRenderTarget(D2D1::RenderTargetProperties(),
            D2D1::HwndRenderTargetProperties(w,D2D1::SizeU(r.right,r.bottom)),panel.put()));
        panel->SetDpi(96*ui,96*ui);
        propsPanel.made.clear();   // pictures belong to the window they were made for
        check_hresult(panel->CreateSolidColorBrush(D2D1::ColorF(0xffffff),pen.put()));
    }
    // Dark and quiet: near-black, flat controls, one mint accent.
    constexpr int mint=0x86d9c6, lavender=0xb8a8ff, text=0xe9e9e9, muted=0x858585;
    constexpr int surface=0x151515, raised=0x1b1b1b, chosen=0x242424, rule=0x1f1f1f, edge=0x272727, edgeOn=0x383838;
    auto color=[](int c){pen->SetColor(D2D1::ColorF((UINT32)c));};
    auto box=[&](float x,float y,float width,float height,float radius,int c){
        color(c);panel->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x,y,x+width,y+height),radius,radius),pen.get());
    };
    auto label=[&](std::wstring t,float x,float y,float width,float height,int c,IDWriteTextFormat* f,int align=0){
        f->SetTextAlignment(align==0?DWRITE_TEXT_ALIGNMENT_LEADING:align==1?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_TRAILING);
        color(c);panel->DrawText(t.c_str(),(UINT32)t.size(),f,D2D1::RectF(x,y,x+width,y+height),pen.get());
    };
    auto button=[&](int id,float x,float y,float wid,LPCWSTR caption,bool selected){
        box(x,y,wid,32,7,selected?chosen:hover==id?raised:surface);
        color(selected?edgeOn:edge);panel->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x+.5f,y+.5f,x+wid-.5f,y+31.5f),7,7),pen.get());
        label(caption,x,y,wid,32,selected?0xffffff:hover==id?0xd6d6d6:0xa6a6a6,normal.get(),1);
    };
    panel->BeginDraw();panel->Clear(D2D1::ColorF(0x101010));
    drawHeader();
    {   // every page: one layout draws it and finds clicks (panel-ui.h)
    panel->SetTransform(D2D1::Matrix3x2F::Identity());
    Ui u;runPage(u);
    }
    panel->SetTransform(D2D1::Matrix3x2F::Identity());
    if(monitorOpen){
        int y=previewTop();
        box(panelBase,18,1,float(panelH-36),0,rule);
        label(L"Stream preview",previewX,float(y-34),previewW,26,text,normal.get(),0);
        // A screen-like frame: the live thumbnail is drawn over the dark inner area.
        box(previewX-3,float(y-3),previewW+6,previewH+6,9,edge);
        box(previewX-1,float(y-1),previewW+2,previewH+2,7,0x0a0a0a);
        if(!monitorThumb)label(L"Preview unavailable",previewX,float(y),previewW,previewH,muted,normal.get(),1);
        label(L"Still streaming  ·  Ctrl+Alt+H to show",previewX,float(y+previewH+10),previewW,24,muted,normal.get(),0);
    }
    if(toastShowing()){   // a short note over the top of the page, under the tabs
        panel->SetTransform(D2D1::Matrix3x2F::Identity());
        float y=toastTop;
        box(uiL,y,uiW,40,9,0x1c1c1c);
        color(toastWarn?0x6a4a22:0x2e4a44);panel->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(uiL+.5f,y+.5f,uiR-.5f,y+39.5f),9,9),pen.get());
        color(toastWarn?0xffc681:mint);panel->FillEllipse(D2D1::Ellipse({38,y+20},4,4),pen.get());
        label(toastText,50,y,uiW-38,40,0xe0e0e0,tinyLabel.get());
    }
    if(closeAsk){
        pen->SetColor(D2D1::ColorF(0,0,0,.68f));
        panel->FillRectangle(D2D1::RectF(0,0,float(panelW),float(panelH)),pen.get());
        auto c=closeCard();float x0=c.x,y0=c.y;
        box(x0,y0,closeW,closeH,12,0x161616);
        color(0x2e2e2e);panel->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0+.5f,y0+.5f,x0+closeW-.5f,y0+closeH-.5f),12,12),pen.get());
        label(L"Close Upcast?",x0+20,y0+18,closeW-40,28,0xffffff,heading.get());
        {   // the explanation wraps over two lines
            std::wstring t=L"If you're live, TikTok LIVE Studio loses this source and shows whatever sits under it in your scene.";
            com_ptr<IDWriteTextLayout> l;
            if(SUCCEEDED(writing->CreateTextLayout(t.c_str(),(UINT32)t.size(),tinyLabel.get(),closeW-40,48,l.put()))){
                l->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);l->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                l->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);l->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM,18,14);
                color(0x9a9a9a);panel->DrawTextLayout({x0+20,y0+56},l.get(),pen.get());
            }
        }
        float by=y0+closeH-52;
        button(91,x0+20,by,130,L"Cancel",false);
        {   // the one red control in the app: it ends the stream source
            bool over=hover==90;
            box(x0+162,by,130,32,7,over?0x4a1d22:0x351619);
            color(over?0x9c3a44:0x6b2a31);panel->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0+162.5f,by+.5f,x0+291.5f,by+31.5f),7,7),pen.get());
            label(L"Close Upcast",x0+162,by,130,32,over?0xffffff:0xff9a9a,normal.get(),1);
        }
    }
    if(panel->EndDraw()==D2DERR_RECREATE_TARGET){pen=nullptr;panel=nullptr;updatePanel();}
}
