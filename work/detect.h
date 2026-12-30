// Layout detection: where each site's panes are in the captured page.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
// ---- Layout detection -------------------------------------------------------
// Reads the top of the Chrome frame on the CPU and finds where each site's panes are,
// so crops follow Chrome's page zoom and window size. Unrecognized layouts are refused.
struct Pixels {
    const unsigned char* p;int pitch,w,h;
    const unsigned char* at(int x,int y)const{return p+(size_t)y*pitch+4*(size_t)x;}
    bool gray(int x,int y)const{auto q=at(x,y);return q[0]>=46&&q[0]<=56&&abs(q[0]-q[1])<=3&&abs(q[0]-q[2])<=3;}
    bool dark(int x,int y)const{auto q=at(x,y);return q[0]<=24&&q[1]<=24&&q[2]<=24;}
    int dist(int x,int y,const unsigned char* r)const{auto q=at(x,y);return abs(q[0]-r[0])+abs(q[1]-r[1])+abs(q[2]-r[2]);}
};
// LeetCode (and Algro before its dock): two adjacent charcoal pane headers spanning the window.
bool panesClassic(const Pixels& px,int limit){
    int sw=px.w;
    for(int y=12;y<limit-25;y++){
        if(!px.gray(sw*4/5,y)||!px.gray(sw*4/5,y+18)||!px.gray(sw*39/100,y+6))continue;
        int row=y+7,x=0;
        struct Run {int l,r;};
        Run runs[2]{};int n=0;
        while(x<sw && n<2){
            while(x<sw&&!px.gray(x,row))++x;
            int l=x;
            while(x<sw&&px.gray(x,row))++x;
            if(x-l>sw*0.15)runs[n++]={l,x};
        }
        if(n!=2||runs[0].l>sw*.06||runs[1].r<sw*.94||runs[1].l-runs[0].r>sw*.05)continue;
        if(px.gray(sw*4/5,y-8)||px.gray(sw*39/100,y-8))continue;
        b={runs[0].l+1,runs[0].r-2,runs[1].l+1,runs[1].r-2,y+1};
        return true;
    }
    return false;
}
// Same pattern, but a row splits into panes only at near-black page background,
// so a tooltip or menu lying over a header no longer breaks detection.
bool panesTolerant(const Pixels& px,int limit){
    int sw=px.w;
    auto frac=[&](int y,int l,int r){int n=0;for(int x=l;x<r;x++)n+=px.gray(x,y);return float(n)/std::max(1,r-l);};
    for(int y=12;y<limit-25;y++){
        int row=y+7,x=0;
        struct Seg{int l,r;};Seg segs[3]{};int n=0;
        while(x<sw){
            while(x<sw&&px.dark(x,row))++x;
            int l=x;
            while(x<sw&&!(px.dark(x,row)&&x+2<sw&&px.dark(x+1,row)&&px.dark(x+2,row)))++x;
            if(x-l>sw*0.15){if(n<3)segs[n]={l,x};n++;}
        }
        if(n!=2)continue;
        auto [l0,r0]=segs[0];auto [l1,r1]=segs[1];
        if(l0>sw*.06||r1<sw*.94||l1-r0>sw*.05)continue;
        if(std::min(frac(row,l0,r0),frac(row,l1,r1))<.6f)continue;
        if(std::min({frac(y,l0,r0),frac(y,l1,r1),frac(y+18,l0,r0),frac(y+18,l1,r1)})<.5f)continue;
        if(std::max(frac(y-8,l0,r0),frac(y-8,l1,r1))>.2f)continue;
        b={l0+1,r0-2,l1+1,r1-2,y+1};
        return true;
    }
    return false;
}
// Any theme: two side-by-side panels on a page background, found by the thin
// background-colored gap between them rather than by a particular header color.
bool panesByGap(const Pixels& px,int limit){
    int sw=px.w;
    if(limit<300)return false;
    auto isBg=[&](int x,int y,const unsigned char* c){return px.dist(x,y,c)<=6;};
    // One row to read, made of each column's middle value over the lower half: text, snowflakes and
    // the gap between code and tests come and go down a column, the page and the panels stay.
    std::vector<unsigned char> line(sw*4);
    const int rows=41;
    for(int x=0;x<sw;x++)for(int c=0;c<3;c++){
        unsigned char v[rows];for(int k=0;k<rows;k++)v[k]=px.at(x,limit/2+k*(limit*2/5)/rows)[c];
        std::nth_element(v,v+rows/2,v+rows);line[x*4+c]=v[rows/2];
    }
    Pixels row{line.data(),sw*4,sw,1};
    unsigned char bg[3];memcpy(bg,row.at(std::max(1,sw/400),0),3);
    auto gap=[&](int x){return row.dist(x,0,bg)<=6;};
    // Background must be at both edges; on the right, a page scrollbar may come first.
    int side=0;for(int x=sw-sw/30;x<sw;x++)side+=gap(x);
    if(side<3)return false;
    // Split it into non-background segments; background runs under 3 px count as panel.
    struct Seg{int l,r;};Seg seg[8];int n=0;
    for(int x=0;x<sw&&n<8;){
        while(x<sw&&gap(x))++x;
        int l=x;
        while(x<sw){
            if(gap(x)){int k=x;while(k<sw&&gap(k))++k;if(k-x>=3||k==sw)break;x=k;}
            else ++x;
        }
        if(x-l>sw/100)seg[n++]={l,x};   // ignore slivers such as the window edge
    }
    if(n!=2)return false;
    int L=seg[0].l,E=seg[0].r,R=seg[1].l,G=seg[1].r;
    if(L>sw*.06||G<sw*.94||R-E>sw*.05||E-L<sw*.15||G-R<sw*.15)return false;
    // Panel top: walk up inside each panel until a row is mostly page background.
    auto top=[&](int l,int r){
        auto page=[&](int y){int n=0;for(int i=1;i<=40;i++)n+=isBg(l+(r-l)*i/41,y,bg);return n>=28;};
        int y=int(limit*.55f);
        for(;y>2;--y)if(page(y-1)&&page(y-2)&&page(y-3))break;   // a real gap, not a 1 px line under a toolbar
        return y;
    };
    int left=top(L,E),right=top(R,G),y=std::max(left,right);
    // The right column can be split (code over test results), and walking up it then stops at
    // that split. Both columns start level, so take the left one's top when the right has an edge there too.
    if(right>left+4&&left>=8){
        int edges=0;
        for(int i=1;i<=5;i++){int x=R+(G-R)*i/6;edges+=isBg(x,left-3,bg)&&!isBg(x,left+3,bg);}
        if(edges>=3)y=left;
    }
    if(y<8||y>limit*.5f)return false;
    b={L+1,E-2,R+1,G-2,y};
    return true;
}
// Whether the panels in b are still exactly there: page color just outside each side and above the
// top, panel just inside. Most of each edge has to agree, not all of it, so LeetCode's falling snow
// can't nudge the layout, while dragging the divider still moves it at once.
bool panesStill(const Pixels& px,int limit){
    int sw=px.w,from=b.y+12,rows=0;
    if(b.left<4||b.y<8||b.edge>sw-4||b.end-b.left<sw*.14||b.edge-b.right<sw*.14||b.right-b.end<5||from>limit-150)return false;
    std::vector<int> side[3];
    for(int y=from;y<limit-4;y+=7){rows++;for(int c=0;c<3;c++)side[c].push_back(px.at(b.left-3,y)[c]);}
    unsigned char page[3];
    for(int c=0;c<3;c++){std::nth_element(side[c].begin(),side[c].begin()+rows/2,side[c].end());page[c]=(unsigned char)side[c][rows/2];}
    auto isPage=[&](int x,int y){return px.dist(x,y,page)<=12;};
    auto edge=[&](int x,int out){   // out: the way to the page, -1 left or 1 right
        int n=0;
        for(int y=from;y<limit-4;y+=7)n+=!isPage(x-out,y)&&(isPage(x+out*2,y)||isPage(x+out*3,y));
        return n>=rows*.7f;
    };
    if(!edge(b.left,-1)||!edge(b.end,1)||!edge(b.right,-1)||!edge(b.edge,1))return false;
    int above=0,inside=0,all=0;
    for(int x=b.left+8;x<b.edge-8;x+=5){if(x>b.end-8&&x<b.right+8)continue;all++;above+=isPage(x,b.y-3);inside+=!isPage(x,b.y+2);}
    return above>=all*.7f&&inside>=all*.7f;
}
// LeetCode, in any theme. keep: b holds this window's last layout.
bool leetcodePanes(const Pixels& px,int limit,bool keep){
    if(keep&&panesStill(px,limit))return true;
    // Snow can also fool a detector: one whose answer lines up with real edges goes first.
    int head=std::min(limit,800);
    Bounds first{};bool any=false;
    for(int i=0;i<3;i++){
        if(!(i==0?panesTolerant(px,head):i==1?panesClassic(px,head):panesByGap(px,limit)))continue;
        if(panesStill(px,limit))return true;
        if(!any){first=b;any=true;}
    }
    if(any)b=first;
    return any;
}
// ---- Algro --------------------------------------------------------------------------
// The problem page is a dock: framed panels on one flat page color, with the same narrow gap
// around and between them. That holds in every color theme and arrangement, so the page color is
// read from the left edge and the panels are what lies between the gaps running top to bottom:
//   Classic            problem | code over tests
//   Whiteboard         whiteboard | code over tests
//   Side by side       problem | code over tests | whiteboard   (the first two are shown)
//   a maximized panel  one panel                                (algroWhole)
// Algro's other pages have no such frame and are never taken for a problem.
// A maximized panel is far too wide for a phone: show its left part, as wide as fills the frame top to bottom.
int wholeWidth(int page,int panelHeight,int frameWidth,int frameHeight){
    return std::clamp(int((long long)panelHeight*frameWidth/std::max(1,frameHeight)),page*2/5,page*3/5);
}
bool algroWhole=false;   // one panel fills the page: b.left to b.edge
bool algroColumn=false;  // ...and it's text, which Algro centers in a column: b.left to b.edge is that column
bool algroDock(const Pixels& px,int limit){
    int sw=px.w;
    if(sw<600||limit<300)return false;
    unsigned char page[3];memcpy(page,px.at(2,limit*7/10),3);
    auto isPage=[&](int x,int y){return px.dist(x,y,page)<=3;};   // flat: behind a dialog the page is blurred, which isn't a layout
    for(float f:{.4f,.55f,.85f,.95f})if(!isPage(2,int(limit*f))||!isPage(sw-3,int(limit*f)))return false;
    // The strip of page color above the panels: the first few rows that are nearly all page color
    // with panels right under them. A menu open over part of it is fine.
    auto share=[&](int y){int n=0,all=0;for(int x=2;x<sw-2;x+=5){all++;n+=isPage(x,y);}return float(n)/all;};
    int top=0;
    for(int y=3,strip=0;y<limit*.6f&&!top;y++){
        float s=share(y);
        if(s>=.7f)strip++;
        else{if(strip>=3&&strip<=limit/12&&s<.3f)top=y;strip=0;}
    }
    if(top<8)return false;
    // Columns of page color from there down are the gaps; what's between them are the panels.
    struct Run{int l,r;};std::vector<Run> panels;
    int from=top+(limit-top)/8,rows=0;
    for(int y=from;y<limit-4;y+=7)rows++;
    auto gap=[&](int x){int n=0;for(int y=from;y<limit-4;y+=7)n+=isPage(x,y);return n>=rows*.8f;};
    for(int x=0;x<sw;){
        while(x<sw&&gap(x))++x;
        int l=x;while(x<sw&&!gap(x))++x;
        if(x-l<3)continue;
        // A gap is as wide as the page's margin; anything thinner is a line, such as an open menu's outline.
        if(!panels.empty()&&l-panels.back().r<panels.front().l*.6f)panels.back().r=x;
        else panels.push_back({l,x});
    }
    if(panels.empty()||panels.size()>6||panels.front().l<2||panels.front().l>sw*.03f||panels.back().r<sw*.97f||panels.back().r>sw-2)return false;
    for(size_t i=0;i<panels.size();i++){
        if(panels[i].r-panels[i].l<sw*.06f)return false;
        // Sharp edges: behind a dialog the page is blurred, and its panels run into each other.
        int sharp=0;for(int y=from;y<limit-4;y+=7)sharp+=px.dist(panels[i].l,y,page)>=12;
        if(sharp<rows*.7f)return false;
        if(i&&(panels[i].l-panels[i-1].r<3||panels[i].l-panels[i-1].r>sw*.03f))return false;
    }
    algroWhole=panels.size()==1;algroColumn=false;
    auto& one=panels[0];auto& two=panels[algroWhole?0:1];
    b={one.l+1,one.r-2,two.l+1,two.r-1,top+1};
    if(algroWhole){
        // Everything scales with the page's margin (6 units): the tab bar is 38, the text column 660, or 748 with large text.
        int m=one.l,middle=(one.l+one.r)/2,body=top+8*m;
        for(int half:{56,62}){
            int left=middle-half*m,hits=0;
            if(algroColumn||left-one.l<=8*m||body>=limit-40)continue;
            unsigned char back[3];memcpy(back,px.at(one.l+4,body),3);
            for(int y=body;y<limit-4*m&&hits<6;y+=3)for(int x=one.l+4;x<left;x+=4)hits+=px.dist(x,y,back)>10;
            if(hits<6){algroColumn=true;b.left=b.right=left;b.edge=middle+half*m;b.end=b.edge-1;b.y=top+m*13/2;}
        }
    }
    return true;
}
// CSES task page: the line under TASK/STATISTICS, the sidebar divider and the top bar.
struct ColumnCrop{int left=0,right=0,top=0;};
ColumnCrop cb{};
bool csesColumn(const Pixels& px,int limit){
    int sw=px.w,sh=px.h;
    if(sw<600||sh<400)return false;
    int mx=std::max(4,sw/40);
    for(int y=40;y<limit-120;y++){
        unsigned char ref[3];memcpy(ref,px.at(mx,y),3);
        auto isLine=[&](int x){auto q=px.at(x,y);
            return px.dist(x,y,ref)>25&&abs(q[0]-q[1])<=14&&abs(q[1]-q[2])<=14;};
        int bl=0,br=0,x=0;
        while(x<sw){
            while(x<sw&&!isLine(x))++x;
            int l=x;
            while(x<sw&&isLine(x))++x;
            if(x-l>br-bl){bl=l;br=x;}
        }
        if(br-bl<sw*.3||bl<sw*.02||br>sw*.98)continue;
        int mid=(bl+br)/2,thick=1;
        while(thick<4&&y+thick<sh&&px.dist(mid,y+thick,ref)>25)thick++;
        if(thick>=4||y<2||y+thick+1>=sh||px.dist(mid,y-2,ref)>25||px.dist(mid,y+thick+1,ref)>25)continue;
        // Sidebar divider: leftmost column in the right half of the line that stays
        // non-background for a run of rows, with background just to its left.
        int y0=y+thick+6,y1=std::min(sh-1,y+thick+90),divider=0;
        for(int xx=bl+(br-bl)/2;xx<br-4&&!divider;xx++){
            bool solid=true;int leftBg=0,rightBg=0;
            for(int yy=y0;yy<y1&&solid;yy++){
                solid=px.dist(xx,yy,ref)>25;
                leftBg+=px.dist(xx-3,yy,ref)<=25;rightBg+=px.dist(xx+3,yy,ref)<=25;
            }
            if(solid&&leftBg>.9f*(y1-y0)&&rightBg>.6f*(y1-y0))divider=xx;
        }
        // Top: walk up the column's left margin until the page background ends.
        int xm=std::max(0,bl-6),top=y;
        while(top>0&&px.dist(xm,top-1,ref)<=12)top--;
        cb={bl,divider?divider:br,top};
        return true;
    }
    return false;
}
// Readest: the page (or the two pages of a spread) is every column that differs from the
// reader background, taken from the left edge. The top bar and the bottom row are skipped.
// The crop only moves for a real change, so text lines of different lengths don't jitter it.
struct { int left=0,right=0; } rb;
bool readerPage(const Pixels& px,int limit){
    int sw=px.w;
    if(sw<300||limit<240)return false;
    int y0=std::min(limit/6,72),y1=limit-std::min(limit/10,48);
    unsigned char ref[3];memcpy(ref,px.at(3,(y0+y1)/2),3);
    int l=sw,r=-1;
    for(int y=y0;y<y1;y+=3)
        for(int x=4;x<sw-4;x+=2)
            if(px.dist(x,y,ref)>28){l=std::min(l,x);r=std::max(r,x);}
    if(r<0||r-l<sw/8)return false;
    int slack=std::max(8,sw/50);
    if(!rb.right||abs(l-rb.left)>slack||abs(r-rb.right)>slack)rb={l,r};
    return true;
}
// ---- Structy ----------------------------------------------------------------------
// The problem panel on the left (tabs: problem, approach, walkthrough, solution, submissions)
// and the editor on the right. The tab bar is one band of the bar color; the selected tab is
// drawn in the panel's own color, joining the panel below it; the editor's header runs from
// the split to the right edge. Found by that shape, not by exact colors, so themes still work,
// including one that frames the panels as cards with a margin and a gap of page color.
// Only the first tab (problem) is ever streamed: any other tab, or anything not recognized,
// hides the problem panel.
struct StructyLayout{int left=0,split=0,right=0,top=0,body=0,row=0;unsigned char bar[3]{},panel[3]{};};
StructyLayout sl{};
int structyTab=-1;   // 0: the problem tab is selected; 1: another tab; -1: not known (hidden too)
struct ColorRun{int l,r;unsigned char c[3];};
bool sameColor(const unsigned char* a,const unsigned char* c){return abs(a[0]-c[0])+abs(a[1]-c[1])+abs(a[2]-c[2])<=8;}
// One row as runs of near-equal color; runs under 3 px (anti-aliased edges) are left out.
std::vector<ColorRun> colorRuns(const Pixels& px,int y,int l,int r){
    std::vector<ColorRun> out;
    for(int x=l;x<r;){
        ColorRun run{x,x,{}};memcpy(run.c,px.at(x,y),3);
        while(x<r&&sameColor(px.at(x,y),run.c))++x;
        run.r=x;
        if(run.r-run.l>=3)out.push_back(run);
    }
    return out;
}
// The tab bar row between l and r: 0 when the first tab (problem) is selected, 1 for another
// tab, -1 when it isn't a tab bar in these colors (a tab under the mouse, a menu, another page).
int structyTabAt(const Pixels& px,int y,int l,int r,const unsigned char* bar,const unsigned char* panel){
    int width=r-l,barPx=0,otherPx=0,tabs=0,tabL=0,tabR=0;
    if(width<100)return -1;
    for(auto& run:colorRuns(px,y,l,r)){
        int w=run.r-run.l;
        if(sameColor(run.c,bar))barPx+=w;
        else if(sameColor(run.c,panel)){tabs++;tabL=run.l;tabR=run.r;}
        else otherPx+=w;
    }
    if(tabs!=1||barPx<width*.55f||otherPx>width*.03f)return -1;
    if(tabR-tabL<width*.03f||tabR-tabL>width*.35f)return -1;
    return tabL-l<width*.15f?0:1;
}
// The panel's own margins, just under the tab bar: its color at both sides, a few rows down.
// Test cases' code boxes can cover the middle when the panel is scrolled, never the margins.
bool structyMargins(const Pixels& px,int left,int split,int bottom,int limit,const unsigned char* panel){
    int width=split-left,reach=std::max(12,width/10);   // the right side may have a scrollbar first
    for(int dy:{4,16,32}){
        int y=bottom+dy;if(y>=limit)return false;
        for(int x=left+1;x<left+7;x++)if(!sameColor(px.at(x,y),panel))return false;
        int x=split-1;
        while(x>split-reach&&!sameColor(px.at(x,y),panel))--x;
        if(x<=split-reach)return false;
        for(int k=0;k<6;k++)if(!sameColor(px.at(x-k,y),panel))return false;
    }
    return true;
}
bool structyPanes(const Pixels& px,int limit){
    int sw=px.w;
    if(sw<600||limit<300)return false;
    for(int y=40;y<limit-120;y++){
        auto runs=colorRuns(px,y,0,sw);
        if(runs.size()<3)continue;
        // A theme can draw the panels as cards with a thin margin of page color around them
        // (the Upcast userscript's dark theme does): that margin isn't the tab bar.
        int s=runs.size()>3&&runs[0].r-runs[0].l<sw*.015f?1:0;
        if(runs[s].l>sw*.02f)continue;
        // The editor header: the last long run, reaching the right edge (slivers may follow).
        int e=-1;
        for(int i=(int)runs.size()-1;i>s;i--)if(runs[i].r-runs[i].l>=sw*.25f){e=i;break;}
        if(e<0||runs[e].r<sw*.95f||runs[e].l<sw*.25f||runs[e].l>sw*.75f)continue;
        unsigned char bar[3],panel[3];memcpy(bar,runs[s].c,3);
        int found=-1;
        for(int i=s+1;i<e;i++)if(!sameColor(runs[i].c,bar)){found=i;break;}
        if(found<0)continue;
        memcpy(panel,runs[found].c,3);
        int left=runs[s].l,split=runs[e].l,panelRight=split;
        // A thin gap of another color between the two panels: the problem panel ends where it starts.
        auto& g=runs[e-1];
        if(e-1>found&&g.r-g.l<=sw*.02f&&!sameColor(g.c,bar)&&!sameColor(g.c,panel))panelRight=g.l;
        // The editor header may share the bar's color only when such a gap sets the two apart.
        if(sameColor(runs[e].c,bar)&&panelRight==split)continue;
        int tab=structyTabAt(px,y,left,panelRight,bar,panel);
        if(tab<0)continue;
        // The bar's height: walk down the bar color at a few points (labels stop some early).
        int bottom=y;
        for(int i=1;i<=6;i++){
            int x=left+(panelRight-left)*i/7,yy=y;
            if(!sameColor(px.at(x,y),bar))continue;
            while(yy+1<limit&&sameColor(px.at(x,yy+1),bar))++yy;
            bottom=std::max(bottom,yy+1);
        }
        if(bottom-y<16||bottom-y>160||bottom+8>=limit)continue;
        // Rounded card corners make the bar's first rows narrower: take the sides from its middle
        // row, where the bar and the editor header run their full width (only ever widening).
        {
            int mid=(y+bottom)/2,most=std::max(2,sw/50);
            auto reach=[&](int x,int dir,const unsigned char* c){
                int n=0;while(n<most&&x+dir>=0&&x+dir<sw&&sameColor(px.at(x+dir,mid),c)){x+=dir;n++;}
                return x;
            };
            unsigned char head[3];memcpy(head,runs[e].c,3);
            if(sameColor(px.at(left,mid),bar))left=reach(left,-1,bar);
            if(sameColor(px.at(panelRight-1,mid),bar))panelRight=reach(panelRight-1,1,bar)+1;
            if(sameColor(px.at(split,mid),head))split=reach(split,-1,head);
            if(sameColor(px.at(runs[e].r-1,mid),head))runs[e].r=reach(runs[e].r-1,1,head)+1;
            if(panelRight>split)panelRight=split;
        }
        // Under the bar: the panel color, which the selected tab joins.
        int body=0;
        for(int i=1;i<=6;i++)body+=sameColor(px.at(left+(panelRight-left)*i/7,bottom+4),panel);
        if(body<4&&!structyMargins(px,left,panelRight,bottom,limit,panel))continue;   // scrolled: a code box right under the bar
        sl={left,panelRight,runs[e].r,y,bottom,y,{},{}};memcpy(sl.bar,bar,3);memcpy(sl.panel,panel,3);
        structyTab=tab;
        b={left+1,panelRight-2,split+1,runs[e].r-1,y};
        return true;
    }
    return false;
}
// Between full detections, each new frame's tab bar row alone is read, so selecting another
// tab hides the problem in that same frame.
int structyTabNow(ID3D11Texture2D* frame){
    if(sl.split-sl.left<100||sl.row<0||sl.row>=std::min(web.sh,sampleRows)||sl.split>web.sw)return -1;
    D3D11_BOX box{(UINT)sl.left,(UINT)sl.row,0,(UINT)sl.split,(UINT)sl.row+1,1};
    ctx->CopySubresourceRegion(web.sample.get(),0,0,0,0,frame,0,&box);
    D3D11_MAPPED_SUBRESOURCE map{};
    check_hresult(ctx->Map(web.sample.get(),0,D3D11_MAP_READ,0,&map));
    Pixels px{(const unsigned char*)map.pData,(int)map.RowPitch,sl.split-sl.left,1};
    int tab=structyTabAt(px,0,0,sl.split-sl.left,sl.bar,sl.panel);
    ctx->Unmap(web.sample.get(),0);
    return tab;
}
// The picture a lost layout was refused on, kept to find out why: rejected-1.bmp to -3 next to
// layout.ini, oldest overwritten. The browser window only, and it stays on this PC.
int keepRejected(int w,int h){
    static int kept=0;
    D3D11_MAPPED_SUBRESOURCE map{};
    if(!web.sample||FAILED(ctx->Map(web.sample.get(),0,D3D11_MAP_READ,0,&map)))return 0;
    int rows=std::min(h,sampleRows),number=kept++%3+1;
    std::vector<unsigned char> px(size_t(w)*rows*4);
    for(int y=0;y<rows;y++)memcpy(px.data()+size_t(y)*w*4,(const char*)map.pData+size_t(y)*map.RowPitch,size_t(w)*4);
    ctx->Unmap(web.sample.get(),0);
    std::wstring path=prefs.substr(0,prefs.find_last_of(L'\\'))+L"\\rejected-"+std::to_wstring(number)+L".bmp";
    std::thread([path,w,rows,px=std::move(px)]{   // off the drawing thread: several MB
        BITMAPFILEHEADER file{};BITMAPINFOHEADER info{};
        file.bfType=0x4D42;file.bfOffBits=sizeof(file)+sizeof(info);file.bfSize=file.bfOffBits+DWORD(px.size());
        info.biSize=sizeof(info);info.biWidth=w;info.biHeight=-rows;info.biPlanes=1;info.biBitCount=32;
        if(FILE* f=_wfopen(path.c_str(),L"wb")){
            fwrite(&file,sizeof(file),1,f);fwrite(&info,sizeof(info),1,f);fwrite(px.data(),1,px.size(),f);fclose(f);
        }
    }).detach();
    return number;
}
extern std::wstring webTitle;
bool sitePanes=false;           // true when the panes in b/cb came from detection
struct { bool ok=false;int sw=0,sh=0,scene=-1;ULONGLONG at=0,failSince=0;std::wstring title; } lastLayout;
// Frame filter for web.take(). Re-detects at most every 400 ms, keeps the last good
// layout while the window size and page stay the same (menus, tooltips, popups), and
// (up to 8 s), and lets CSES fall back to its fixed crop when nothing was ever detected.
bool detectLayout(ID3D11Texture2D *frame){
    int sw=web.sw,sh=web.sh;
    ULONGLONG now=nowMs();
    // Same window size and scene: a new problem or a loading page keeps the last layout briefly.
    bool same=lastLayout.ok&&lastLayout.sw==sw&&lastLayout.sh==sh&&lastLayout.scene==scene;
    bool fresh=same&&lastLayout.title==webTitle;
    if(fresh&&now-lastLayout.at<400){
        if(scene==STRUCTY)structyTab=structyTabNow(frame);
        return true;
    }
    bool ok=false;
    if(sw>=600&&sh>=400){
        int limit=std::min(sh,sampleRows);
        D3D11_BOX box{0,0,0,(UINT)sw,(UINT)limit,1};
        ctx->CopySubresourceRegion(web.sample.get(),0,0,0,0,frame,0,&box);
        D3D11_MAPPED_SUBRESOURCE map{};
        check_hresult(ctx->Map(web.sample.get(),0,D3D11_MAP_READ,0,&map));
        Pixels px{(const unsigned char*)map.pData,(int)map.RowPitch,sw,limit};
        if(scene==CSES)ok=csesColumn(px,limit);
        else if(scene==READ)ok=readerPage(px,limit);
        else if(scene==STRUCTY)ok=structyPanes(px,limit);
        else if(scene==ALGRO)ok=algroDock(px,limit);
        else if(sw>=750&&sh>=540)ok=leetcodePanes(px,limit,same);
        ctx->Unmap(web.sample.get(),0);
    }
    if(ok){lastLayout={true,sw,sh,scene,now,0,webTitle};sitePanes=true;return true;}
    if(scene==STRUCTY)structyTab=-1;   // not recognized: the problem stays hidden
    // Hold the last layout through short overlays, but not for a lasting layout change.
    // Structy holds only on the same page: a new page must be recognized first.
    // Algro's dialogs blur the whole page; on the same problem its panels are still where they were.
    if(same&&(scene!=STRUCTY||fresh)){if(!lastLayout.failSince)lastLayout.failSince=now;if(now-lastLayout.failSince<8000||(scene==ALGRO&&fresh)){lastLayout.at=now;return true;}}
    if(lastLayout.ok)logLine(L"layout lost: %s panes not found in a %dx%d page (kept as rejected-%d.bmp)",names[scene],sw,sh,keepRejected(sw,sh));
    lastLayout.ok=false;sitePanes=false;
    return scene!=LC&&scene!=STRUCTY&&scene!=ALGRO;   // these refuse unknown layouts; CSES uses the fixed crop
}
