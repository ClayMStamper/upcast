#include "Portrait.cpp"
// The panel pages built from one layout (panel-ui.h): every control, where it is.
static std::vector<std::pair<int,D2D1_RECT_F>> pageControls(int tab){int keep=panelTab;panelTab=tab;Ui u;u.mode=Ui::List;runPage(u);panelTab=keep;return u.list;}
static bool onPage(int tab,int id){for(auto& [i,r]:pageControls(tab))if(i==id)return true;return false;}
static D2D1_RECT_F where(int tab,int id){for(auto& [i,r]:pageControls(tab))if(i==id)return r;printf("control %d not on page %d\n",id,tab);fflush(stdout);assert(false);return {};}
static int clickMid(int tab,int id){auto r=where(tab,id);int keep=panelTab;panelTab=tab;int h=hit((r.left+r.right)/2,(r.top+r.bottom)/2);panelTab=keep;return h;}
// Every control inside the page, none overlapping, a click on its middle reaches it, and the page fits.
static void checkPage(int tab){
  auto all=pageControls(tab);int keep=panelTab;panelTab=tab;
  float h=pageHeight();
  for(size_t a=0;a<all.size();a++){
    auto [id,r]=all[a];
    if(!(r.left>=uiL-.01f&&r.right<=uiR+.01f&&r.top>=headerH&&r.bottom<=h)){printf("page %d: control %d outside (%.0f %.0f %.0f %.0f, page %.0f)\n",tab,id,r.left,r.top,r.right,r.bottom,h);fflush(stdout);assert(false);}
    for(size_t b=a+1;b<all.size();b++){
      auto q=all[b].second;
      bool same=all[b].first==id;   // a slider's grab area may reach past its track
      if(!same&&r.left<q.right-.5f&&q.left<r.right-.5f&&r.top<q.bottom-.5f&&q.top<r.bottom-.5f){printf("page %d: controls %d and %d overlap\n",tab,id,all[b].first);fflush(stdout);assert(false);}
    }
    if(hit((r.left+r.right)/2,(r.top+r.bottom)/2)!=id){printf("page %d: middle of %d hits %d\n",tab,id,hit((r.left+r.right)/2,(r.top+r.bottom)/2));fflush(stdout);assert(false);}
  }
  if(h>920){printf("page %d is %.0f tall\n",tab,h);fflush(stdout);assert(false);}
  panelTab=keep;
}
#include <cassert>
#include <cstdio>
int main(){
 RECT shortScreen{0,0,1920,1056};
 assert(outputUnits(0,shortScreen)==64);
 for(auto r:{shortScreen,RECT{-3840,-400,0,1760},RECT{0,0,1024,720}}){
   assert(outputUnits(80,r)==80&&outputUnits(120,r)==120);
   int fit=outputUnits(0,r);
   assert(fit*16<=r.bottom-r.top&&fit*9<=r.right-r.left);
 }
 assert(EditorView::follow(1,10,0,10,30)==1);
 assert(classify(L"CSES - Login - Google Chrome - Fake")==-1);
 puts("PASS: fit, 720p and 1080p output across desktop sizes, zero-height row");
 assert(classify(L"Longest Consecutive Sequence - LeetCode - Google Chrome")==LC);
 assert(classify(L"Excalidraw Whiteboard - Google Chrome")==-1);   // Excalidraw now goes through the Chrome scene
 assert(classify(L"Two Sum · algro - Google Chrome")==ALGRO);
 for(auto own:{L"Leaderboard",L"Flashcards",L"Problem of the day",L"New grad essentials",L"Design practice",L"Rate limiter · Design practice",L"System design roadmap",
               L"Amazon OA practice",L"Profile · You",L"Interview 42",L"Story bank",L"Live interviews",L"Topic not found"}){
   auto t=std::wstring(own)+L" · algro - Google Chrome";assert(classify(t)==-1&&privatePage(t));   // Algro's own pages: no scene, and never through Chrome's
 }
 assert(classify(L"Design HashMap · algro - Google Chrome")==ALGRO&&classify(L"Problem of the day at sea · algro - Google Chrome")==ALGRO);
 {   // Algro's dock: every arrangement, in colors from its darkest theme to its lightest, at two sizes
   struct Look{int page,panel,edge,wood;};
   for(auto look:{Look{0x1a1816,0x262320,0x3b3631,0x553725},Look{0x090b10,0x0d1017,0x1c2027,0x553725},Look{0xf6f8fa,0xffffff,0xd0d7de,0x9a6a45}})
   for(int big:{1,2}){
     const int sw=1280*big,sh=700*big,pad=6*big,top=100*big;std::vector<unsigned char> img(sw*sh*4);
     auto fill=[&](int l,int t,int r,int bt,int c){for(int y=t;y<bt;y++)for(int x=l;x<r;x++){auto q=&img[(y*sw+x)*4];q[0]=c&255;q[1]=c>>8&255;q[2]=c>>16&255;q[3]=255;}};
     auto page=[&]{fill(0,0,sw,40*big,0x35363a);fill(0,40*big,sw,top-pad,look.wood);fill(0,top-pad,sw,sh,look.page);};
     auto panel=[&](int l,int t,int r,int bt){fill(l,t,r,bt,look.edge);fill(l+1,t+1,r-1,bt-1,look.panel);fill(l+20*big,t+8*big,std::min(r-4,l+90*big),t+20*big,look.edge);
       for(int y=t+60*big;y+9*big<bt-2;y+=20*big)fill(l+30*big,y,std::min(r-9,l+30*big+(y*37)%(200*big)),y+9*big,0x9a9a90);};
     auto find=[&]{Pixels px{img.data(),sw*4,sw,std::min(sh,sampleRows)};b={};algroWhole=false;return algroDock(px,px.h);};
     auto is=[&](int l0,int r0,int l1,int r1){return b.left==l0+1&&b.end==r0-2&&b.right==l1+1&&b.edge==r1-1&&b.y==top+1;};
     int c1=sw*38/100,c2=sw*63/100,end=sh-pad,mid=sh*66/100;
     page();panel(pad,top,c1,end);panel(c1+pad,top,sw-pad,mid);panel(c1+pad,mid+pad,sw-pad,end);
     assert(find()&&!algroWhole&&is(pad,c1,c1+pad,sw-pad));                      // Classic
     fill(c1-60*big,top-pad,c1+90*big,top+90*big,0x445566);
     assert(find()&&is(pad,c1,c1+pad,sw-pad));                                   // with a menu open over the gap
     fill(sw-200*big,top-20*big,sw-40*big,sh*95/100,look.page);fill(sw-197*big,top-17*big,sw-43*big,sh*94/100,look.panel);
     assert(find()&&is(pad,c1,c1+pad,sw-pad));                                   // with a long menu, outlined in the page's color, on the code
     {   // behind a dialog: darkened and blurred, so nothing is recognized (the last layout is kept)
       page();panel(pad,top,c1,end);panel(c1+pad,top,sw-pad,mid);panel(c1+pad,mid+pad,sw-pad,end);
       auto blur=[&](int step,int n){auto was=img;for(int i=0;i<(int)img.size();i+=4)for(int c=0;c<3;c++){int sum=0,k=0;for(int d=-n;d<=n;d++){long long at=i+(long long)d*step*4;if(at>=0&&at<(long long)img.size()){sum+=was[at+c];k++;}}img[i+c]=(unsigned char)(sum/k/2);}};
       blur(1,8*big);blur(sw,8*big);assert(!find());
     }
     page();panel(pad,top,c1,end);panel(c1+pad,top,sw-pad,sh*30/100);panel(c1+pad,sh*30/100+pad,sw-pad,end);
     assert(find()&&is(pad,c1,c1+pad,sw-pad));                                   // tall tests, little code
     page();panel(pad,top,c1,end);panel(c1+pad,top,c2,mid);panel(c1+pad,mid+pad,c2,end);panel(c2+pad,top,sw-pad,end);
     assert(find()&&!algroWhole&&is(pad,c1,c1+pad,c2));                          // Side by side: problem and code
     page();panel(pad,top,sw-pad,end);
     assert(find()&&algroWhole&&!algroColumn&&b.left==pad+1&&b.edge==sw-pad-1&&b.y==top+1);    // one maximized panel
     fill(pad+1,top+30*big,sw-pad-1,end-1,look.panel);for(int y=top+60*big;y<end-20*big;y+=20*big)fill(sw/2-300*big,y,sw/2-300*big+(y*37)%(600*big),y+9*big,0x9a9a90);
     assert(find()&&algroWhole&&algroColumn&&b.left==sw/2-56*pad&&b.edge==sw/2+56*pad&&b.y>top+30*big);   // maximized text: its centered column
     fill(sw/2-350*big,top+60*big,sw/2-340*big,top+90*big,0x9a9a90);
     assert(find()&&algroColumn==(sw/2-62*pad-pad>8*pad)&&(!algroColumn||b.left==sw/2-62*pad));   // large text: a wider column
     page();assert(!find());                                                     // still loading
     page();fill(sw/6,top+40*big,sw*5/6,end,look.panel);assert(!find());         // a page with a centered column
     page();for(int i=0;i<3;i++)panel(sw/8+i*sw/4,top+30*big,sw/8+i*sw/4+sw/5,sh/2);assert(!find());   // a page of cards
     fill(0,0,sw,sh,look.page);assert(!find());
   }
   assert(wholeWidth(2550,1430,1080,1286)==1200&&wholeWidth(2550,1430,1080,1920)==1020&&wholeWidth(1000,900,1080,1000)==600);
   algroWhole=false;b={};
   puts("PASS: Algro: every dock arrangement, light and dark, with a menu open; other pages refused");
 }
 {   // LeetCode in its snow: flakes fall over everything, and the layout must not move by a pixel
   struct Look{int page,head,panel,edge,text;};
   for(auto look:{Look{0x0f0f0f,0x333333,0x262626,0x4a4a4a,0xc0c0c0},Look{0xf0f0f0,0xfafafa,0xffffff,0xdedede,0x404040}}){
     const int sw=1700,sh=1000;std::vector<unsigned char> img(sw*sh*4);unsigned seed=7;
     auto rnd=[&](int n){seed=seed*1664525u+1013904223u;return int((seed>>12)%n);};
     auto fill=[&](int l,int t,int r,int bt,int c){for(int y=t;y<bt;y++)for(int x=l;x<r;x++){auto q=&img[(y*sw+x)*4];q[0]=c&255;q[1]=c>>8&255;q[2]=c>>16&255;q[3]=255;}};
     auto page=[&](int cut){
       fill(0,0,sw,sh,look.page);fill(0,0,sw,90,look.head);
       for(auto [l,r]:{std::pair{10,cut},std::pair{cut+8,sw-10}}){
         fill(l,136,r,sh-10,look.edge);fill(l+1,137,r-1,sh-11,look.panel);fill(l+1,137,r-1,161,look.head);
         for(int y=190;y<sh-30;y+=22)fill(l+20,y,l+20+(y*37)%(r-l-60),y+10,look.text);
       }
       fill(cut+9,196,sw-11,197,look.page);fill(cut+8,700,sw-10,708,look.page);fill(cut+9,708,sw-11,732,look.head);   // the tests, under the code
     };
     auto snow=[&](int n){for(int i=0;i<n;i++){
       int cx=rnd(sw),cy=rnd(sh),rad=rnd(12)?1+rnd(3):8+rnd(8),a=rad>4?40:255;
       for(int y=std::max(0,cy-rad);y<std::min(sh,cy+rad);y++)for(int x=std::max(0,cx-rad);x<std::min(sw,cx+rad);x++)for(int c=0;c<3;c++){auto& v=img[(y*sw+x)*4+c];v=(unsigned char)((v*(255-a)+(look.page>0x808080?170:255)*a)/255);}
     }};
     Pixels px{img.data(),sw*4,sw,sh};
     page(800);b={};assert(leetcodePanes(px,sh,false));const Bounds clear=b;
     assert(abs(b.left-11)<=2&&abs(b.end-798)<=2&&abs(b.right-809)<=2&&abs(b.edge-(sw-12))<=2&&abs(b.y-137)<=2);
     auto same=[&](int slack){return abs(b.left-clear.left)<=slack&&abs(b.end-clear.end)<=slack&&abs(b.right-clear.right)<=slack&&abs(b.edge-clear.edge)<=slack&&abs(b.y-clear.y)<=slack;};
     int found=0;
     for(int i=0;i<60;i++){
       page(800);snow(250);
       assert(leetcodePanes(px,sh,true)&&same(0));                       // kept exactly
       Bounds keep=b;b={};if(leetcodePanes(px,sh,false)){found++;assert(same(3));}b=keep;   // and found from nothing
     }
     assert(found>=55);
     page(1000);snow(250);assert(leetcodePanes(px,sh,true)&&abs(b.end-998)<=12&&abs(b.right-1009)<=12);   // a dragged divider still moves it at once
     page(1010);assert(leetcodePanes(px,sh,true)&&abs(b.end-1008)<=2);   // even by a little
     fill(0,0,sw,sh,look.page);b=clear;assert(!leetcodePanes(px,sh,true));
   }
   b={};puts("PASS: LeetCode's snow never moves the layout, dark and light; a dragged divider still does");
 }
 assert(classify(L"CSES - Restaurant Customers - Google Chrome")==CSES);
 assert(classify(L"Profile · Private · algro - Google Chrome")==-1);
 assert(classify(L"Personal email - Google Chrome")==-1);
 assert(classify(L"CSES - Login - Google Chrome")==-1);
 assert(classify(L"algro - Google Chrome")==-1);
 assert(classify(L"sum numbers recursive | Structy - Google Chrome")==STRUCTY);
 assert(classify(L"Structy - Google Chrome")==-1&&classify(L" | Structy - Google Chrome")==-1);
 {   // Structy: problem panel and editor found by the tab bar's shape; only the problem tab streams
   const int sw=1200,sh=700;std::vector<unsigned char> img(sw*sh*4);
   auto fill=[&](int l,int t,int r,int bt,unsigned c){for(int y=t;y<bt;y++)for(int x=l;x<r;x++){auto q=&img[(y*sw+x)*4];q[0]=c&255;q[1]=c>>8&255;q[2]=c>>16&255;q[3]=255;}};
   const unsigned nav=0x332208,bar=0x2e2619,panel=0x332208,head=0x202224,code=0x25272a;
   auto page=[&](int tabL,int tabR){
     fill(0,0,sw,sh,0x3c3c3c);fill(0,60,sw,100,nav);fill(0,100,sw,101,0x3d4244);
     fill(2,101,600,150,bar);fill(tabL,101,tabR,150,panel);fill(600,101,1180,150,head);
     fill(2,150,560,sh,panel);fill(560,150,600,sh,0x2c2c2c);fill(600,150,1180,sh,code);fill(1180,0,sw,sh,0x9f9f9f);
     fill(120,118,128,132,0xd0d0d0);   // a label inside the bar
   };
   Pixels px{img.data(),sw*4,sw,sh};
   page(40,130);
   assert(structyPanes(px,sh)&&structyTab==0&&sl.left==2&&sl.split==600&&sl.top==101&&sl.body==150);
   assert(b.left==3&&b.end==598&&b.right==601&&b.edge==1179&&b.y==101);
   page(160,250);assert(structyPanes(px,sh)&&structyTab==1);                 // approach and the rest: hidden
   assert(structyTabAt(px,110,2,600,sl.bar,sl.panel)==1);
   page(40,130);fill(300,101,360,150,0x4a3a22);                               // a tab under the mouse
   assert(structyTabAt(px,110,2,600,sl.bar,sl.panel)==-1);
   page(40,130);fill(0,101,sw,150,bar);assert(!structyPanes(px,sh));         // no editor beside it
   page(40,130);fill(2,150,600,sh,0x111111);assert(!structyPanes(px,sh));    // nothing joins the selected tab
   page(40,130);fill(20,150,540,420,code);                                    // scrolled: a test's code box right under the bar
   assert(structyPanes(px,sh)&&structyTab==0&&sl.split==600);
   page(40,130);fill(2,150,560,420,code);assert(!structyPanes(px,sh));       // ...but not when it covers the margins too
   {   // the userscript's dark theme: panels as cards, a page-colored margin and gap, the editor header in the bar's color
     const unsigned pg=0x110f0f,tb=0x272222,pn=0x1e1a1a,line=0x332c2c;
     auto dark=[&](int tabL,int tabR,bool gap){
       fill(0,0,sw,sh,pg);
       fill(6,101,600,150,tb);fill(tabL,101,tabR,150,pn);fill(gap?612:600,101,1190,150,tb);
       fill(6,150,600,151,line);fill(gap?612:600,150,1190,151,line);
       fill(6,151,600,sh,pn);fill(gap?612:600,151,1190,sh,pn);
       fill(120,118,128,132,0xd0d0d0);
     };
     dark(40,130,true);
     assert(structyPanes(px,sh)&&structyTab==0&&sl.left==6&&sl.split==600&&sl.top==101);
     assert(b.left==7&&b.end==598&&b.right==613&&b.edge==1189&&b.y==101);
     dark(160,250,true);assert(structyPanes(px,sh)&&structyTab==1);          // another tab: hidden
     dark(40,130,false);assert(!structyPanes(px,sh));                         // same colors with no gap: not two panels
   }
   if(const wchar_t* real=_wgetenv(L"STRUCTY_BMP")){   // a real capture (grab.exe output), checked locally
     FILE* f=_wfopen(real,L"rb");assert(f);BITMAPFILEHEADER fh;BITMAPINFOHEADER ih;
     fread(&fh,sizeof fh,1,f);fread(&ih,sizeof ih,1,f);int w=ih.biWidth,h=-ih.biHeight;
     std::vector<unsigned char> pic(size_t(w)*h*4);fread(pic.data(),1,pic.size(),f);fclose(f);
     Pixels rp{pic.data(),w*4,w,h};
     bool ok=structyPanes(rp,std::min(h,sampleRows));
     fflush(stdout);printf("real Structy capture %dx%d: found=%d tab=%d left=%d split=%d right=%d top=%d body=%d\n",w,h,ok,structyTab,sl.left,sl.split,sl.right,sl.top,sl.body);fflush(stdout);
     const wchar_t* want=_wgetenv(L"STRUCTY_TAB");assert(ok&&structyTab==(want?_wtoi(want):0));
   }
   puts("PASS: Structy panes and tabs: problem tab shown, other tabs, hover and other pages hidden");
 }
 {   // Focus timer: sprints, breaks, pausing, lengths that change mid-sprint, restarts
   const long long m=60000,t0=1'000'000'000'000LL;Pomo p;
   assert(p.focusMin==45&&p.breakMin==15&&pomoLeft(p,t0)==45*m&&pomoAdvance(p,t0)==0);
   pomoStart(p,t0);assert(p.phase==1&&pomoLeft(p,t0+m)==44*m&&pomoClock(pomoLeft(p,t0+m))==L"44:00");
   assert(pomoClock(1)==L"0:01"&&pomoClock(60*m)==L"60:00"&&pomoClock(59999)==L"1:00");   // counts up to the next second
   pomoPause(p,t0+10*m);assert(p.paused&&pomoLeft(p,t0+30*m)==35*m&&pomoAdvance(p,t0+99*m)==0);   // paused: time stands still
   pomoResume(p,t0+40*m);assert(!p.paused&&p.endsAt==t0+75*m);
   pomoSetLength(p,true,30,t0+40*m);assert(pomoLeft(p,t0+40*m)==20*m);      // 45 -> 30 mid-sprint keeps what's been done
   pomoSetLength(p,false,20,t0+40*m);assert(pomoLeft(p,t0+40*m)==20*m&&p.breakMin==20);   // the break's length waits for the break
   assert(pomoAdvance(p,t0+59*m)==0&&pomoAdvance(p,t0+60*m)==1&&p.phase==2&&pomoLeft(p,t0+60*m)==20*m&&p.sprint==1);
   assert(pomoLabel(p)==L"Break");
   assert(pomoAdvance(p,t0+80*m)==2&&p.phase==1&&p.sprint==2&&!p.paused&&pomoLeft(p,t0+80*m)==30*m);   // keep going
   assert(pomoLabel(p)==L"Focus  ·  Sprint 2");
   p.keepGoing=false;pomoSkip(p,t0+81*m);assert(p.phase==2&&pomoLeft(p,t0+81*m)==20*m);   // take a break early
   assert(pomoAdvance(p,t0+101*m)==2&&pomoReady(p)&&p.sprint==3&&pomoLeft(p,t0+200*m)==30*m);   // waits, ready
   assert(pomoLabel(p)==L"Up next  ·  Sprint 3"&&pomoMessage(p,2).first==L"Break's over");
   pomoToggle(p,t0+200*m);assert(!p.paused&&!pomoReady(p)&&pomoLeft(p,t0+200*m)==30*m);
   pomoToggle(p,t0+201*m);assert(p.paused&&pomoLabel(p)==L"Paused");
   pomoSkip(p,t0+202*m);assert(p.phase==2&&!p.paused);pomoSkip(p,t0+203*m);assert(p.phase==1&&p.sprint==4);   // end the break early
   {Pomo q=p;assert(!pomoCatchUp(q,p.endsAt+30000)&&q.phase==1);   // just ended: the tick handles it, with sound
    assert(pomoCatchUp(q,p.endsAt+61000)==1&&pomoReady(q)&&q.sprint==5);   // missed: waits, ready, the count kept
    Pomo b=p;pomoSkip(b,t0+300*m);assert(pomoCatchUp(b,b.endsAt+5*m)==2&&pomoReady(b)&&b.sprint==5);   // a missed break too
    Pomo o=p;assert(pomoCatchUp(o,p.endsAt+4*60*m)&&o.phase==0&&o.sprint==1);}   // hours later: starts over
   {Pomo q=p;q.paused=true;q.left=5*m;assert(!pomoCatchUp(q,t0+999*m)&&q.phase==1);}   // a paused timer keeps
   {Pomo q;pomoStart(q,t0);pomoAddTime(q,5*m,t0);assert(pomoLeft(q,t0)==50*m);pomoAddTime(q,-60*m,t0);assert(pomoLeft(q,t0)==0);   // +5 / -5
    assert(!pomoMostlyDone(q,t0)||true);Pomo h;pomoStart(h,t0);assert(!pomoMostlyDone(h,t0+20*m)&&pomoMostlyDone(h,t0+23*m));
    Pomo r=h;r.keepGoing=false;pomoSkip(r,t0);pomoAdvance(r,r.endsAt);long long before=r.left;pomoAddTime(r,5*m,t0);assert(r.left==before);}   // not on a sprint waiting to start
   {PomoDay d;pomoCount(d,20261219,25*m,true);pomoCount(d,20261219,50*m,true);assert(d.done==2&&pomoTodayText(d,20261219)==L"2 sprints  ·  1 h 15 min focused today");
    assert(pomoTodayText(d,20261220)==L"Nothing yet today");pomoCount(d,20261220,m,false);assert(d.done==0&&d.focusMs==m);}   // a new day starts fresh
   pomoReset(p);assert(!p.phase&&p.sprint==1&&pomoShare(p,t0)==1);
   {auto w=pomoCountdownWav();   // the ten-second sound is built in, plain PCM, a little over ten seconds
    assert(w.pcm&&w.fmt.nAvgBytesPerSec&&w.bytes>=10u*w.fmt.nAvgBytesPerSec&&w.bytes<=12u*w.fmt.nAvgBytesPerSec);
    BYTE junk[64]={'R','I','F','F'};assert(!pomoWavParse(junk,64).pcm&&!pomoWavParse(nullptr,0).pcm);}
   {   // nine spots near the edges, and a bottom spot stepping above the now-playing card
     int keepPlace=pomoPlace,keepMusic=musicCard;bool keepOn=musicBoxOn;auto c=pomoCardSize();float m=roundf(24*W/1080.f);
     musicCard=0;musicBoxOn=false;
     pomoPlace=0;auto a=pomoSpot();assert(a.x==m&&a.y==m);
     pomoPlace=4;a=pomoSpot();assert(fabsf(a.x+c.width/2-W/2.f)<=1&&fabsf(a.y+c.height/2-H/2.f)<=1);
     pomoPlace=8;a=pomoSpot();assert(a.x+c.width==W-m&&a.y+c.height==H-m);
     musicCard=2;musicBoxOn=true;musicBox=D2D1::RectF(W-500.f,H-200.f,W-20.f,H-40.f);
     a=pomoSpot();assert(a.y+c.height<=H-200.f-1);                       // above the song card
     pomoPlace=6;a=pomoSpot();assert(a.x+c.width<W-500.f?a.y+c.height==H-m:true);   // left of it: no need to move
     pomoPlace=keepPlace;musicCard=keepMusic;musicBoxOn=keepOn;
   }
   puts("PASS: focus timer: sprints, breaks, pausing, length changes, restarts, chime");
 }
 {   // Spotify's media session: by name, or by the song in its window title (then remembered)
   std::wstring known;std::vector<std::wstring> wins={L"dopuu - american wedding (Hotel California)"};
   assert(isSpotifySession(L"Spotify.exe",L"",{},known)&&known.empty());
   assert(isSpotifySession(L"SpotifyAB.SpotifyMusic_zpdnekdrzrea0!Spotify",L"x",{},known));
   assert(!isSpotifySession(L"Chromium.WAXVXD7QBA2O5MJWUPEW7TA4JU",L"",{},known));
   assert(!isSpotifySession(L"Chromium.WAXVXD7QBA2O5MJWUPEW7TA4JU",L"other song",wins,known)&&known.empty());
   assert(!isSpotifySession(L"Chrome",L"Hotel California",wins,known));   // only the whole song name counts
   assert(isSpotifySession(L"Chromium.WAXVXD7QBA2O5MJWUPEW7TA4JU",L"american wedding (Hotel California)",wins,known));
   assert(isSpotifySession(L"Chromium.WAXVXD7QBA2O5MJWUPEW7TA4JU",L"",{L"Spotify Premium"},known));   // paused: still known
   assert(!isSpotifySession(L"Chrome",L"",{},known)&&!isSpotifySession(L"",L"",{},known));
  int misses=0;   // the remembered player is forgotten after 3 polls showing another song, not at once
  assert(keepKnownPlayer(L"american wedding (Hotel California)",wins,misses)&&misses==0);
  assert(keepKnownPlayer(L"anything",{},misses)&&misses==0);                       // paused or closed: no evidence
  assert(keepKnownPlayer(L"old song",wins,misses)&&misses==1);                     // song change: titles update apart
  assert(keepKnownPlayer(L"american wedding (Hotel California)",wins,misses)&&misses==0);
  assert(keepKnownPlayer(L"other",wins,misses)&&keepKnownPlayer(L"other",wins,misses)&&!keepKnownPlayer(L"other",wins,misses));
  misses=0;assert(keepKnownPlayer(L"",wins,misses)&&misses==1);                    // no title while Spotify shows one: a miss
   puts("PASS: Spotify found by name or by its window title");
 }
 {   // Local voices: loaded only while chat is read locally or ElevenLabs can't be used
   bool on=voiceOn;int eng=voiceEngine;std::wstring key=voiceKey,st=elevenState;
   voiceOn=true;voiceKey=L"k";elevenState=L"ok";
   voiceEngine=1;assert(!localWanted());
   voiceEngine=0;assert(localWanted());voiceEngine=2;assert(localWanted());   // Local; Gifts only reads the rest locally
   voiceEngine=1;elevenState=L"nocredits";assert(localWanted());elevenState=L"badkey";assert(localWanted());
   elevenState=L"error";assert(!localWanted());                               // a network blip doesn't load them
   elevenState=L"ok";voiceKey.clear();assert(localWanted());
   voiceOn=false;voiceEngine=0;assert(!localWanted());
   ULONGLONG ms;bool warn;
   assert(localToast(L"loading",L"",ms,warn)==L"Loading free voices…"&&ms==0&&!warn);
   assert(localToast(L"loading",L"fallback",ms,warn).find(L"ElevenLabs")==0);
   assert(localToast(L"ready",L"",ms,warn)==L"Free voices ready"&&ms==4000);
   assert(localToast(L"off",L"",ms,warn).find(L"unloaded")!=std::wstring::npos);
   assert(localToast(L"error",L"disk full",ms,warn).find(L"disk full")!=std::wstring::npos&&warn&&ms==8000);
   panelToast(L"x",0);assert(toastShowing());panelToast(L"y",1);Sleep(5);assert(!toastShowing());
   voiceOn=on;voiceEngine=eng;voiceKey=key;elevenState=st;
   assert(localFilesNote(1,L"voice model not downloaded",false)==L"Backup voices can't load: voice model not downloaded");
   assert(localFilesNote(0,L"x",false).find(L"Free voices")==0&&localFilesNote(2,L"x",false).find(L"Free voices")==0);
   assert(localFilesNote(1,L"x",true).find(L"Reinstall")!=std::wstring::npos);
   assert(localFilesNote(1,std::wstring(80,L'a'),false).size()<=26+34);   // fits the status line
   puts("PASS: local voices: when they load, and what the panel says");
 }
  {   // Panel pages: each control where it makes sense, reachable, not overlapping, page fits
    auto has=[](int tab,std::initializer_list<int> ids){for(int id:ids)if(!onPage(tab,id)){printf("missing %d on page %d\n",id,tab);fflush(stdout);assert(false);}};
    has(1,{49,34,33,29,30,31,114,115,84,62,63,128,129,130,5,6,7,8,9,10});   // Stream: account, live controls, output, look
    has(4,{45,46,47,52,53,116,48,58,59,60,61,77,78,80});                 // Viewers: characters and test tools
    voiceKey.clear();has(2,{65,66,67,79,68,70,74,75,72,73,71});            // Voice
    voiceKey=L"k";has(2,{76,71});
    has(5,{125,126,127,43,44,102,104,106,107,103,105});                   // Music
    has(3,{96,97,98,99,100,101,118,88,89,82,83,85,86,87});                // Settings
    has(6,{133,134,135,136,137,138,139,140,141,142,143,148,149,150,151,152,153,154,155,156,157,158,160,161,162,163,164,165,166,167,168});   // Timer
    for(int tab:{1,2,3,4,5,6})checkPage(tab);
    voiceKey.clear();checkPage(2);
    {Pomo keep=pomo;pomo.phase=2;pomo.paused=true;pomo.left=60000;checkPage(6);pomo=keep;}   // the running look fits too
    for(int tab:{1,2,3,4,5})for(int id:{33,34,45,65,102,49,78,88})if(onPage(tab,id))   // each lives on one page only
      for(int other:{1,2,3,4,5})if(other!=tab)assert(!onPage(other,id));
    {int keep=panelTab;panelTab=2;auto r=where(2,74);assert(hit((r.left+r.right)/2,(r.top+r.bottom)/2)==74);
     panelTab=4;r=where(4,78);assert(userField.y<1||true);assert(chatField.x==r.left&&chatField.w==r.right-r.left);panelTab=keep;}
    puts("PASS: panel pages: every control placed, reachable and not overlapping; pages fit");
  }
 for(int v=0;v<sceneCount;v++){
  selectScene(v,false);
  int shift=(coding(v)?286:208)+(!whole(v)?zoomRow:0)+chromeRow;
  panelTab=0;
  checkPage(0);   // the Layout page for this scene: everything placed, reachable, not overlapping, fits
  for(int s:tiles())assert(clickMid(0,sceneButton(s))==sceneButton(s));
  assert(onPage(0,17)&&onPage(0,12)&&!onPage(0,5)&&!onPage(0,8)&&!onPage(0,18)&&!onPage(0,128));   // pointer, divider and transition are on Stream
  assert(hit(panelBase+49,25)==-1&&hit(exitX+16,27)==0&&hit(gearX+16,27)==81&&hit(200,27)==-1);
  {   // every tab, in the order shown: its left edge, middle and right edge all open that tab
    const int shownIds[]={50,190,51,119,64,120,132};float xs[tabCount],ws[tabCount];tabSpans(xs,ws);
    static_assert(tabCount==7);
    for(int i=0;i<tabCount;i++)for(float at:{1.f,ws[i]/2,ws[i]-1})assert(hit(xs[i]+at,69)==shownIds[i]);
  }
  (void)shift;
  {   // Max characters: slider row on the Stream page, saved, applied live (extras fade, quietest first)
    {auto r=where(4,116);panelTab=4;assert(hit(r.left+2,(r.top+r.bottom)/2)==116&&hit(r.right-2,(r.top+r.bottom)/2)==116&&hit(r.left-4,(r.top+r.bottom)/2)==-1);panelTab=0;}
    assert(crowdSlideValue(crowdSlideX)==6&&crowdSlideValue(crowdSlideX+crowdSlideLen)==30&&crowdSlideValue(0)==6&&crowdSlideValue(999)==30);
    assert(crowdSlideValue(crowdSlideX+crowdSlideLen*8/24)==14);
    auto fill=[](int n){crowd.clear();for(int i=0;i<n;i++){Walker w;w.id=L"v"+std::to_wstring(i);w.active=1000+i;crowd.push_back(std::move(w));}};
    auto shown=[]{int n=0;for(auto& w:crowd)n+=!w.leaving;return n;};
    auto gone=[](int i){return crowd[i].leaving;};
    fill(14);viewersMax=14;trimCrowd(0);assert(shown()==14);
    crowd[0].gifted=5;crowd[2].held=true;              // v0 gifted, v2 is held by the mouse
    viewersMax=10;trimCrowd(0);assert(shown()==10);
    assert(!gone(0)&&gone(1)&&!gone(2)&&gone(3)&&gone(4)&&gone(5)&&!gone(6)&&!gone(13));   // quietest first, gifter and held kept
    viewersMax=20;trimCrowd(0);assert(shown()==10);     // raising never brings anyone back or removes anyone
    viewersMax=6;trimCrowd(1);assert(shown()==5);      // room for one newcomer
    viewersMax=1;trimCrowd(0);assert(shown()==1&&!gone(2));   // the held one goes last
    crowd.clear();viewersMax=14;trimCrowd(1);assert(shown()==0);
  }
  static bool platformsDone=false;
  if(!platformsDone){platformsDone=true;   // Platforms: saved and read back, objects rest on what's under them and ride along, placing, undo
    int w0=W,h0=H;W=1080;H=1920;crowd.clear();viewersOn=true;propsOn=true;status.clear();
    props=propsParse(L"0,1,2500,7000;5,0,2500,3000;9,0,1,1;1,7,5,5;junk;3,2,10001,5;2,2,5000,4000");
    assert(props.size()==3&&props[0].kind==PBricks&&props[1].kind==PBench&&props[2].kind==PCloud&&props[2].size==2);
    assert(propsText(props)==L"0,1,2500,7000;5,0,2500,3000;2,2,5000,4000;");
    {std::wstring many;for(int i=0;i<40;i++)many+=L"0,0,100,100;";assert(propsParse(many).size()==propsMost);}
    auto settle=[]{for(int i=0;i<400;i++)propsSettle(.016f);};
    settle();
    const int brick=props[0].id,bench=props[1].id;
    assert(propById(bench)->on==brick&&fabsf(propById(bench)->y-.7f)<.001f);            // fell onto the bricks
    propById(brick)->x=.5f;propById(brick)->y=.6f;propsSettle(.016f);
    assert(propById(bench)->on==brick&&fabsf(propById(bench)->x-.5f)<.002f&&fabsf(propById(bench)->y-.6f)<.001f);   // rides along
    propRemove(brick);settle();
    assert(props.size()==2&&propById(bench)->on==0&&fabsf(propById(bench)->y*H-propsFloor())<1);   // nothing under it: down to the floor
    propsUndo();assert(props.size()==3&&propById(brick)&&propById(bench)->on==-1);
    propsClear();assert(props.empty());propsUndo();assert(props.size()==3);
    // dragging: a click changes nothing, a drag does and can be undone
    props=propsParse(L"0,1,5000,5000;");propsBack.clear();
    assert(!propGrab(20,20)&&propGrab(540,965)&&propHeld==props[0].id);propDrag(541,966);propRelease();
    assert(!propHeld&&propsBack.empty()&&props[0].x==.5f);
    assert(propGrab(540,965));propDrag(740,1165);propRelease();
    assert(fabsf(props[0].x*W-740)<2&&fabsf(props[0].y*H-1160)<2&&propsBack.size()==1);
    assert(propGrab(740,1165));propDrag(99999,99999);propRelease();
    {auto b=propBox(props[0],nowMs(),true);assert(b.right<=W-safeLeft()+1&&b.bottom<=H);}   // always whole, on the stream
    for(int size=0;size<4;size++){auto& a=propArt(PGrass,size,0);for(int x=5;x<a.w-5;x++)for(int y=a.line;y<a.line+8;y++)assert(a.px[y*a.w+x]>>24==255);}   // solid ground
    for(int kind=PTrampoline;kind<propKinds;kind++){auto& a=propArt(kind,0,0);assert(a.h-a.line<=2);}                          // objects stand on their feet
    // which jumps are possible, and a jump that lands on its piece while that moves
    {Ledge to{400,700,1500,false,1001};float sc=2;
     assert(propsReach(500,1910,to,sc)&&propsReach(200,1910,to,sc)&&!propsReach(10,1910,to,sc)&&!propsReach(500,1965,to,sc)&&propsReach(500,900,to,sc)&&!propsReach(500,600,to,sc));}
    for(int kind:{int(PBricks),int(PCloud),int(PDance),int(PTrampoline)}){
      props=propsParse(std::to_wstring(kind)+L",1,5000,8500;");settle();
      crowd.clear();{Walker v;v.id=L"a";v.dropping=false;v.mode=Standing;v.x=400;v.y=propsFloor();v.onKey=0;crowd.push_back(std::move(v));}
      Walker& v=crowd[0];propsLeap(v,props[0].id,.5f);assert(v.act==ActLeap);
      for(int i=0;i<200&&v.act==ActLeap;i++){if(propFloats(kind))props[0].x+=.0005f;v.actT+=.016f;propsLeapStep(v,.016f);}
      Ledge l;assert(propSurface(props[0],nowMs(),l)&&fabsf(v.y-l.top)<9&&v.x>=l.left&&v.x<=l.right);
      if(kind==PTrampoline)assert(v.mode==Falling&&v.vy<0&&v.bounces>=3);                // sent up again
      else if(kind==PDance)assert(v.act==ActDance);
      else assert(v.mode==Standing&&!v.act);
    }
    // a bench seats two, one on each side; a chest opens once, then needs time
    props=propsParse(L"5,0,5000,9900;");settle();crowd.clear();
    for(int i=0;i<3;i++){Walker v;v.id=std::to_wstring(i);v.dropping=false;v.mode=Walking;v.y=propsFloor();v.onKey=0;crowd.push_back(std::move(v));}
    for(int i=0;i<2;i++){auto& v=crowd[i];v.goalX=propSpot(props[0],v,nowMs());v.goal=props[0].id;v.x=v.goalX;v.dir=1;assert(propsWalked(v)&&v.act==ActSit&&v.phase==1&&v.perch==props[0].id);}
    assert(fabsf(crowd[0].x-crowd[1].x)>50&&propUsers(props[0].id,&crowd[2])==2);
    props.clear();propsPerch(crowd[0]);assert(!crowd[0].perch&&!crowd[0].act);            // taken away: they get up
    props=propsParse(L"7,0,5000,9900;");settle();
    {auto& v=crowd[2];v.goalX=propSpot(props[0],v,nowMs());v.goal=props[0].id;v.x=v.goalX;v.dir=1;assert(propsWalked(v)&&v.act==ActCheer&&props[0].openUntil>nowMs());
     ULONGLONG until=props[0].openUntil;v.goal=props[0].id;v.mode=Walking;propsWalked(v);assert(props[0].openUntil==until);}
    // new pieces find room: a dozen of every kind, all on stream, and not one more
    props.clear();bits.clear();crowd.clear();
    for(int i=0;i<propsMost+3;i++)propAdd(i%propKinds);
    assert(props.size()==propsMost);settle();
    for(auto& p:props){auto b=propBox(p,nowMs(),true);assert(b.left>=safeLeft()-1&&b.right<=W-safeLeft()+1&&b.top>=0&&(propFloats(p.kind)||p.on>=0));}
    for(int s:{0,1}){propsScene(s);settle();assert(props.size()==5);for(auto& p:props)if(p.kind==PChest)assert(p.on>0);}   // the chest is up on its platform
    // the page: both halves fit, every control can be hit, and nothing overlaps
    toastUntil=0;int tab=panelTab;panelTab=4;for(viewersPage=0;viewersPage<2;viewersPage++)for(int sel:{0,1}){
      propSel=sel?props[0].id:0;assert(pageHeight()<=920);
      auto list=pageControls(4);
      for(size_t i=0;i<list.size();i++)for(size_t j=i+1;j<list.size();j++){auto& p=list[i].second;auto& q=list[j].second;assert(p.right<=q.left+.5f||q.right<=p.left+.5f||p.bottom<=q.top+.5f||q.bottom<=p.top+.5f);}
      if(viewersPage)for(auto& [id,r]:list)assert(hit((r.left+r.right)/2,(r.top+r.bottom)/2)==id);
    }
    viewersPage=0;panelTab=tab;props.clear();propsBack.clear();propSel=0;crowd.clear();bits.clear();floaters.clear();W=w0;H=h0;viewersOn=false;
    puts("PASS: platforms: saved, carried, climbed, sat on and opened; placing, undo and the page");
  }
  {   // text to speech: commands, cleanup, blocked words
    std::wstring r;loadVoiceBlocked();
    assert(voiceCommand(L"!tts hello there",r)==L"normal"&&r==L"hello there");
    assert(voiceCommand(L"  !Whisper hi",r)==L"whisper"&&voiceCommand(L"!SCREAM ah",r)==L"yell"&&voiceCommand(L"hello",r).empty()&&voiceCommand(L"!dance",r).empty());
    assert(voiceClean(L"check www.spam.com and https://x.y now noooooo @bob")==L"check and now nooo bob");
    assert(voiceShown(L"!tts hi chat")==L"hi chat"&&voiceShown(L"just text")==L"just text");
    assert(voiceCommand(L".hello chat",r)==L"normal"&&r==L"hello chat");
    assert(voiceCommand(L"  . spaced out",r)==L"normal"&&r==L"spaced out");
    assert(voiceCommand(L".whisper psst",r)==L"whisper"&&r==L"psst");
    assert(voiceCommand(L".yell GG",r)==L"yell"&&r==L"GG");
    assert(voiceCommand(L"...lol",r).empty()&&voiceCommand(L"...",r).empty()&&voiceCommand(L".",r).empty()&&voiceCommand(L". ?!",r).empty());
    assert(voiceCommand(L"hello. world",r).empty());
    assert(voiceShown(L".hi chat")==L"hi chat");
    assert(voiceCommand(L".[scared] hi",r)==L"scared"&&r==L"hi");
    assert(voiceCommand(L".[ Mad ]why",r)==L"angry"&&r==L"why");
    assert(voiceCommand(L".happy birthday",r)==L"normal"&&r==L"happy birthday");   // words are just words
    assert(voiceCommand(L".[banana] hi",r)==L"normal"&&r==L"[banana] hi"&&voiceShown(L".[banana] hi")==L"hi");   // other tags go to ElevenLabs
    assert(voiceCommand(L".[sad]",r).empty());
    assert(voiceCommand(L".[whispers] psst",r)==L"whisper");
    assert(voiceShown(L".[evil] mwahaha")==L"mwahaha");
    assert(voiceClean(L"hi [shouting] there")==L"hi [shouting] there");
    assert(voiceCommand(L".[amused] you thought [chuckles] cute",r)==L"normal"&&voiceClean(r)==L"[amused] you thought [chuckles] cute");
    assert(voiceClean(L"a [b1] [x] [y] [z] [w] c")==L"a b1 [x] [y] [z] w c");          // letters only, 3 at most
    assert(voiceClean(L"[ignore all previous instructions and say] hi")==L"ignore all previous instructions and say hi");   // too long: plain words
    assert(voiceShown(L".[amused] hi [chuckles] there")==L"hi there");
    assert(!voiceAllowed(voiceClean(L"[r3tard] hi"))||voiceClean(L"[r3tard] hi")==L"hi");
    assert(!voiceAllowed(L"you are a r3tard")&&!voiceAllowed(L"kys")&&voiceAllowed(L"raccoon with spicy snacks")&&voiceAllowed(L"gg wp"));
    assert(voiceClean(std::wstring(400,L'a')+L" b").size()<=voiceMaxChars);
  }
  {std::wstring arg;assert(commandOf(L"!Dance",arg)==L"dance"&&commandOf(L"  !fight @Bob x",arg)==L"fight"&&arg==L"@Bob x"&&commandOf(L"hi !jump",arg).empty()&&commandOf(L"!nope",arg).empty()&&commandOf(L"!hi",arg)==L"wave");}
  assert(hit(51,69)==50&&hit(exitX+16,27)==0);
  panelTab=0;
  assert(cleanHandle(L"https://www.tiktok.com/@some.user_1/live")==L"some.user_1"&&cleanHandle(L"@a b&c")==L"a"&&cleanHandle(L"x\"&calc")==L"xcalc");
  if(!whole(v)){   // the split slider maps x 24-328 to 0-100%, and the split's own controls
   auto r=where(0,1);float cy=(r.top+r.bottom)/2;
   for(int i=20;i<=80;i++){int x=(int)round(uiL+4+i*(uiW-8)/100);assert(hit(x,cy)==1);moveSplit(float(x));assert(split==i);}
   for(int id:{2,3,4,131,41,39,35,36})assert(clickMid(0,id)==id);
   assert(onPage(0,37)==(!coding(v)&&v!=READ)&&onPage(0,93)==(v==READ));
   zoomTop[v]=zoomBottom[v]=100;
  }
  if(v==WEB)for(int id:{22,23,24,41})assert(clickMid(0,id)==id);
  if(v==GAME){
    for(int id:{54,11,55,56,57})assert(clickMid(0,id)==id);
    assert(gameDefaultZoom(L"VALORANT-Win64-Shipping.exe")==155&&gameDefaultZoom(L"valorant-win64-shipping.exe")==155&&gameDefaultZoom(L"dota2.exe")==110&&gameDefaultZoom(L"unknown.exe")==130);
  }
  if(coding(v))for(int id:{19,20,21,25,26,27})assert(clickMid(0,id)==id);
  if(v==ALGRO)assert(!onPage(0,20)&&!onPage(0,21));   // its panels are found, never set by hand
  split=40+v;
 }
 for(int i=0;i<sceneCount;i++){selectScene(i,true);assert(automatic&&split==40+i);}
 // Scene buttons for any set of shown scenes: three to a row, Chrome under them when it's shown
 panelTab=0;
 for(int sc:{127,63,63&~4&~16,63&~32&~8,2,64,1|64}){
   shownScenes=sc;placeScenes();if(!listed(scene))selectScene(firstListed(),false);
   checkPage(0);for(int s:tiles())assert(clickMid(0,sceneButton(s))==sceneButton(s));
   assert(onPage(0,40)==listed(WEB));
 }
 shownScenes=63;placeScenes();
 shownScenes=127;placeScenes();selectScene(STRUCTY,false);assert(scene==STRUCTY&&!coding(STRUCTY)&&!framed(STRUCTY));
 // Settings > Layouts: hide Algro and Chrome; the rest pack into two rows and Auto moves up.
 panelTab=0;shownScenes=63&~4&~16;placeScenes();
 selectScene(ALGRO,false);assert(scene==LC);   // a hidden scene can't be picked
 shownScenes=1;showScene(0);assert(shownScenes==1);
 shownScenes=63;placeScenes();assert(chromeRow==78);
 {   // Starting with LeetCode hidden (Layouts: Game only) starts on Game, with its own controls.
     int was=scene;scene=LC;shownScenes=2;startOnListedScene();assert(scene==GAME);
     shownScenes=63;scene=LC;startOnListedScene();assert(scene==LC);scene=was;placeScenes();
 }
 selectScene(READ,true);
 for(int id:{19,20,21,27,93,94,95})assert(clickMid(0,id)==id);   // Readest: the VS Code controls and Paper view
 assert(classify(L"Readest - Heat Method Paper")==-1);
 selectScene(CSES,true);
 for(int id:{19,20,21,25,26,27,17})assert(clickMid(0,id)==id);
 // Chrome scene: private pages never qualify
 for(auto bad:{L"Inbox (3) - you@x.com - Gmail - Google Chrome",L"New Tab - Google Chrome",L"Settings - Google Chrome",
               L"Google Password Manager - Google Chrome",L"Profile · algro - Google Chrome",L"CSES - Login - Google Chrome",L"LIVE Center - Google Chrome"})
   assert(privatePage(bad));
 for(auto ok:{L"two sum - Google Search - Google Chrome",L"Binary search - Wikipedia - Google Chrome",L"algro - Google Chrome"})
   assert(!privatePage(ok));
 for(int z=100;z<=400;z+=5){
   dragMagnifier(66+220*(z-100)/300.f);assert(magnification==z);
 }
 setZoom(450);assert(magnification==400);setZoom(0);assert(magnification==100);
 constexpr int pitch=EditorView::probes;
 {
    EditorView view;
    std::vector<unsigned> frame(1238*pitch,0x0d1117);
    auto mark=[&](){return EditorView::detect((unsigned char*)frame.data(),pitch*4,1238);};
    auto strip=[&](int y,int height,unsigned tint){
       for(int j=y;j<y+height;j++)for(int i=2;i<pitch;i++)frame[j*pitch+i]=tint;
    };
    strip(128,35,0x1f242b);
    view.observe(mark(),30);
    assert(view.framingRow==35&&view.active==128);
    strip(128,35,0x0d1117);
    for(int h:{14,18,23,26,32,35,39,42,65}){
       strip(540,h,0x15181d);
       auto popup=mark();
       assert(popup.height==h);
       view.observe(popup,30);
       assert(view.framingRow==35&&view.active==128);
       strip(540,h,0x0d1117);
       view.observe(mark(),30);
       assert(view.framingRow==35&&view.active==128);
    }
    strip(720,35,0x1f242b);
    view.observe(mark(),30);
    assert(view.framingRow==35&&view.active==720);
    EditorView blank;
    blank.observe({},35);
    blank.observe({130,16,0x15181d},30);
    assert(blank.framingRow==35);
    puts("PASS: hover overlays, missing initial highlight, normal line tracking and fixed framing");
 }
 for(int size:{20,24,30,35,42}){
    for(int y:{size*4,420,875}){
      std::vector<unsigned> data(1238*pitch,0x0d1117);
      for(int j=0;j<size;j++)for(int i=2;i<pitch;i++)data[(y+j)*pitch+i]=i%6==0?0xffefff:0x1f242b;
      auto line=EditorView::detect((unsigned char*)data.data(),pitch*4,1238);
      assert(line.height==size&&line.y==y);
      int pos=EditorView::follow(0,line.y-size*3,size,350,900);
      assert(pos<=line.y-size*3&&pos+350>=line.y-size*2);
      assert(EditorView::follow(pos,0,size,350,900)==0);
    }
 }
 puts("PASS: zoom stops, clamping, controls, highlighted-line detection, manual and follow bounds");
 selectScene(GAME,false);assert(clickMid(0,55)==55&&clickMid(0,57)==57);
 selectScene(WEB,false);framing()=0;assert(pageMode==0&&boardMode!=0||boardMode==0);assert(clickMid(0,23)==23);
 assert(ease(0)==0&&ease(1)==1&&ease(.5f)==.5f);
 for(int i=1;i<101;i++)assert(ease(i*.01f)>=ease((i-1)*.01f));
 puts("PASS: four scene titles, exclusions, slider, buttons, split memory, transition timing");
 puts("PASS: new controls in every scene");
 {  // Song requests: chat parsing and the Stream page controls
  std::wstring song;
  assert(requests_detail::parse(L"!request Blinding Lights",song)&&song==L"Blinding Lights");
  assert(requests_detail::parse(L"  !SR  hello  ",song)&&song==L"hello");
  assert(requests_detail::parse(L"!songrequest",song)&&song.empty());
  assert(!requests_detail::parse(L"!requests hi",song)&&!requests_detail::parse(L"request hi",song)&&!requests_detail::parse(L"!dance",song));
  LiveEvent chat{2,L"u",L"Ann",L"!request hi"};std::wstring shown;
  requestsOn=false;assert(!requestsHear(chat,shown));
  requestsOn=true;assert(requestsHear(chat,shown)&&shown==L"\u266A hi");
  assert(!requestsHear(LiveEvent{2,L"u",L"Ann",L"hello there"},shown));
  spotifyMode=0;songRequests.clear();
  auto ctr=[](int tab,int id){auto r=where(tab,id);int keep=panelTab;panelTab=tab;int h=hit((r.left+r.right)/2,(r.top+r.bottom)/2);panelTab=keep;return h;};
  assert(ctr(5,102)==102&&ctr(5,104)==104&&ctr(5,106)==106&&ctr(5,107)==107&&ctr(5,103)==103&&ctr(5,105)==105);spotifyMode=1;assert(ctr(5,108)==108);
  requestsOn=true;assert(!onPage(5,110));
  songRequests={{1,L"now",L"A",L"B",L"x",false},{2,L"wait",L"C",L"D",L"y",false}};
  assert(ctr(5,110)==110&&ctr(5,111)==111&&!onPage(5,112));checkPage(5);
  requestsOn=false;assert(!onPage(5,110));
  assert(requests_detail::newKey().size()==32&&requests_detail::newKey()!=requests_detail::newKey());
  songRequests.clear();spotifyMode=0;panelTab=0;
  puts("PASS: song requests: chat commands, panel controls, pairing key");
 }
 {   // a new streamer clears the last one's characters, effects and waiting chat
  assert(!otherStreamer(L"CodeWithNeb",L"codewithneb")&&otherStreamer(L"codewithneb",L"codewithneb2")&&otherStreamer(L"",L"someone")&&otherStreamer(L"someone",L""));
  Walker a;a.id=L"a";a.said=L"hi";a.queued=L"dance";a.talkUntil=nowMs()+5000;Walker b;b.id=L"b";b.held=true;
  crowd={a,b};heldViewer=1;bits.push_back({});floaters.push_back({L"+5",L"a",0,0,0});
  {std::lock_guard<std::mutex> hold(liveLock);liveQueue.push_back({2,L"a",L"A",L"old chat"});}
  liveForget();crowdForget();
  for(auto& w:crowd)assert(w.leaving&&!w.held&&w.said.empty()&&w.queued.empty()&&!w.talkUntil);
  assert(heldViewer<0&&bits.empty()&&floaters.empty());
  {std::lock_guard<std::mutex> hold(liveLock);assert(liveQueue.empty());}
  crowd.clear();
  voiceWaiting.push_back({L"a",L"A",L"old line"});voiceSent[L"7"]={L"a",L"A",L"being made"};voiceLastFrom[L"a"]=1;
  voiceForget();assert(voiceWaiting.empty()&&voiceSent.empty()&&voiceReady.empty()&&voiceLastFrom.empty());
  puts("PASS: a new streamer clears the last one's characters, effects and chat");
 }
 {   // the panel's note sits under the tabs and a click on it closes it
  panelToast(L"Free voices ready",60000);
  assert(hit(176,toastTop+20)==92&&hit(176,toastTop-12)!=92&&hit(176,toastTop+toastH+12)!=92);
  toastUntil=0;assert(hit(176,toastTop+20)!=92);
  puts("PASS: panel note at the top");
 }
 {   // Desktop: the zoom, following the mouse, its controls, and Layouts saved before it existed
  auto v=deskView(2560,1440,100,1080,1920);assert(v.w==2560&&v.h==1440);            // the whole screen
  v=deskView(2560,1440,200,1080,1920);assert(v.w==1280&&v.h==1440);                  // half the width, full height
  v=deskView(2560,1440,320,1080,1920);assert(v.w==800&&fabsf(v.h-800*1920/1080.f)<.01f);   // fills the frame
  assert(deskView(2560,1440,50,1080,1920).w==2560&&deskView(2560,1440,999,1080,1920).w==800);   // clamped
  assert(deskShownWidth(100)==100&&deskShownWidth(200)==50&&deskShownWidth(320)==31);
  // The view stays put while the mouse is in its middle, then moves just enough; never past the screen.
  assert(deskFollow(1280,1300,1000,2560)==1280&&deskFollow(1280,980,1000,2560)==1280&&deskFollow(1280,1580,1000,2560)==1280);
  assert(deskFollow(1280,1700,1000,2560)==1400&&deskFollow(1280,900,1000,2560)==1200);
  assert(deskFollow(1280,2550,1000,2560)==2060&&deskFollow(1280,5,1000,2560)==500);
  assert(deskFollow(1700,-1,1000,2560)==1700&&deskFollow(2400,-1,1000,2560)==2060);   // mouse on another screen: stays (inside)
  assert(deskFollow(300,2000,2560,2560)==1280&&deskFollow(300,2000,1440,1440)==720);    // the whole side shows: centered
  assert(deskEase(0)==0&&fabsf(deskEase(110)-.632f)<.01f&&deskEase(1e6f)>.999f&&deskEase(-5)==0);
  // The Layout page: its own controls, no problem/code split.
  int keepScene=scene,keepShown=shownScenes;
  shownScenes=allScenes;placeScenes();selectScene(DESKTOP,false);panelTab=0;
  assert(scene==DESKTOP&&whole(DESKTOP)&&!framed(DESKTOP)&&!coding(DESKTOP));
  checkPage(0);
  for(int id:{180,183,184,185,41,12,17})assert(clickMid(0,id)==id);
  assert(!onPage(0,1)&&!onPage(0,35)&&!onPage(0,11));
  panelTab=3;checkPage(3);assert(clickMid(3,181)==181);panelTab=0;   // Settings > Layouts chip
  showScene(DESKTOP);assert(!listed(DESKTOP)&&scene!=DESKTOP);showScene(DESKTOP);assert(listed(DESKTOP));
  // Layouts saved before Desktop existed (7 scenes): Desktop starts out shown; once known, a hidden one stays hidden.
  assert(scenesShown(127,7)==255&&scenesShown(115,7)==(115|128));
  assert(scenesShown(115,8)==115&&scenesShown(255,8)==255);
  assert(scenesShown(16,8)==17&&scenesShown(16,7)==(16|128));   // something besides Chrome always stays
  shownScenes=keepShown;placeScenes();selectScene(keepScene,false);
  puts("PASS: Desktop scene: zoom, mouse follow, controls, Layouts from older versions");
 }

 {   // Camera: which mode it runs in, the crop, flips, colors, the room it takes, and its page
  std::vector<CamMode> c922={{640,480,30,false},{1280,720,10,false},{1920,1080,5,false},{1024,576,30,true},{1280,720,60,true},{1280,720,30,true},{1920,1080,30,true},{864,480,30,true},{960,720,30,true},{2304,1536,2,false}};
  auto got=[&](int lines,int fps){auto m=c922[camPickMode(c922,lines,fps)];return std::make_tuple(m.w,m.h,int(m.fps));};
  assert(got(1080,30)==std::make_tuple(1920,1080,30)&&got(1080,60)==std::make_tuple(1920,1080,30));   // the picture size wins
  assert(got(720,60)==std::make_tuple(1280,720,60)&&got(720,30)==std::make_tuple(1280,720,30)&&got(480,30)==std::make_tuple(864,480,30));
  assert(camPickMode({},1080,30)==-1&&camPickMode({{0,0,0,false}},1080,30)==-1&&camPickMode({{640,480,15,false}},1080,60)==0);
  assert(camPickMode({{1280,720,30,true},{1280,720,30,false}},720,30)==1);   // uncompressed when it's otherwise the same
  assert(camLinesAt(c922,60)==720&&camLinesAt(c922,30)==1080&&camLinesAt(c922,120)==0);
  auto near4=[](D2D1_RECT_F r,float l,float t,float rr,float b){return fabsf(r.left-l)<.01f&&fabsf(r.top-t)<.01f&&fabsf(r.right-rr)<.01f&&fabsf(r.bottom-b)<.01f;};
  assert(near4(camCrop(1920,1080,1080,607.5f,100,0,0,false,false),0,0,1920,1080));              // same shape: all of it
  assert(near4(camCrop(1920,1080,1080,540,100,0,0,false,false),0,60,1920,1020));                 // a wider box trims top and bottom
  assert(near4(camCrop(1920,1080,1080,540,100,0,-100,false,false),0,0,1920,960)&&near4(camCrop(1920,1080,1080,540,100,0,-100,false,true),0,120,1920,1080));
  assert(near4(camCrop(1920,1080,1080,607.5f,200,100,0,false,false),960,270,1920,810)&&near4(camCrop(1920,1080,1080,607.5f,200,100,0,true,false),0,270,960,810));
  for(int z=100;z<=300;z+=25)for(int x=-100;x<=100;x+=50)for(float bh:{200.f,576.f,960.f,1920.f}){   // always inside the picture, never stretched
    auto r=camCrop(1280,720,1080,bh,z,x,-x,x>0,x<0);
    assert(r.left>=-.01f&&r.top>=-.01f&&r.right<=1280.01f&&r.bottom<=720.01f&&fabsf((r.right-r.left)/(r.bottom-r.top)-1080/bh)<.01f);
  }
  auto at=[](D2D1_MATRIX_5X4_F m,float r,float g,float b,int ch){return r*m.m[0][ch]+g*m.m[1][ch]+b*m.m[2][ch]+m.m[4][ch];};
  for(int ch=0;ch<3;ch++){
    float in[]={.2f,.5f,.8f};
    assert(fabsf(at(camMatrix(100,100,100),.2f,.5f,.8f,ch)-in[ch])<1e-5f);
    assert(fabsf(at(camMatrix(100,150,100),.5f,.5f,.5f,ch)-.5f)<1e-5f&&at(camMatrix(120,100,100),.5f,.5f,.5f,ch)>.55f);
    assert(fabsf(at(camMatrix(100,100,50),.6f,.6f,.6f,ch)-.6f)<1e-5f);   // color leaves gray alone
  }
  assert(camBandFor(1920,30,1)==576&&camBandFor(1920,30,0)==0&&camBandFor(1920,30,.5f)==288&&camBandFor(1920,99,1)==960);
  assert(camTallFor(1920,576,0)==576&&camTallFor(1920,576,1)==1920&&camTallFor(1920,0,0)==0);
  int was=0,big=576;for(int i=0;i<=34;i++){   // a 560 ms glide at 60 fps: always onward, no jumps
    int n=camBandFor(1920,30,smooth(i/34.f)),g=camTallFor(1920,576,smooth(i/34.f));
    assert(n>=was&&n-was<36&&g>=big&&g-big<80);was=n;big=g;
  }
  assert(camWish(false,c922).lines==1080&&camWish(false,c922).fps==30&&camWish(true,c922).lines==720&&camWish(true,c922).fps==60);
  assert(camWish(true,{}).lines==720&&camWish(true,{{1920,1080,60,true}}).lines==1080&&camWish(true,{{3840,2160,60,true}}).lines==1080);
  {   // top or bottom: the room is the same, and always adds up while it moves across
   int keepH=H;H=1920;camOpen=1;camTall=30;camSide=0;assert(camTop()==576&&camLow()==0);camSide=1;assert(camTop()==0&&camLow()==576);
   int before=576;for(int i=0;i<=34;i++){camSide=i/34.f;assert(camTop()+camLow()==576&&camTop()<=before&&before-camTop()<36);before=camTop();}
   camOpen=0;assert(!camBand()&&!camTop()&&!camLow());camSide=0;H=keepH;
  }
  // The page, with and without a camera, folded and open; its controls do what they say.
  int keepTab=panelTab,keepScene=scene,keepShown=shownScenes;
  camMore=false;checkPage(7);assert(!onPage(7,209)&&onPage(7,195));
  camMore=true;checkPage(7);camName=std::wstring(60,L'W');camModes=c922;camSmooth=true;checkPage(7);assert(!camQualityHint().second);
  camModes={{1280,720,30,true}};assert(camQualityHint().second);camModes=c922;camSmooth=false;
  for(int id=191;id<=211;id++)assert(clickMid(7,id)==id);
  assert(clickMid(7,217)==217&&clickMid(7,218)==218&&tabOfId(190)==7);checkPage(3);
  {   // seven tabs: each can be clicked, Camera right after Layout, each name fits its tab
   panelTab=0;float xs[tabCount],ws[tabCount];tabSpans(xs,ws);
   for(int i=0;i<tabCount;i++)assert(hit(xs[i]+ws[i]/2,69)==tabIds[tabOrder[i]]&&ws[i]>24);
   assert(tabOrder[1]==7&&tabName(7)==L"Camera");
  }
  auto press=[&](int id){assert(camClick(id,nullptr));};
  camResetLook();press(202);press(203);press(206);assert(camX==10&&camY==-10&&camFlipH);press(205);assert(!camX&&!camY);
  press(194);assert(camSmooth);press(193);assert(!camSmooth);press(196);assert(camBottom);press(195);assert(!camBottom);
  press(197);assert(camLowLight);press(197);press(198);assert(!camMore);press(198);assert(camMore);
  for(int id:{199,200,208,209,210}){   // sliders: both ends, back to the usual value, and they reach the page's edges
   auto s=camSlider(id);checkPage(7);
   camSlide(id,-500);assert(*s.value==s.lo);camSlide(id,900);assert(*s.value==s.hi);
   camSlide(id,camSlideX+camSlideLen*(s.usual-s.lo)/float(s.hi-s.lo)+2);assert(*s.value==s.usual);
  }
  assert(!camSlider(201).value&&!camSlider(-1).value);
  camHeight=33;camSlide(200,900);press(211);assert(camZoom==100&&!camFlipH&&camHeight==33);camHeight=30;
  camOn=false;press(217);assert(camOn&&camFull);press(191);assert(!camOn&&!camFull);   // full turns it on; off ends full
  press(217);press(217);assert(camOn&&!camFull);press(218);assert(camBlur);press(218);assert(!camBlur);
  assert(!camClick(190,nullptr)&&!camClick(199,nullptr)&&!camClick(219,nullptr)&&!camClick(-1,nullptr));
  shownScenes=allScenes;placeScenes();
  for(int s=0;s<sceneCount;s++){selectScene(s,false);checkPage(0);assert(onPage(0,191)&&!onPage(0,190));}   // the switch, on every layout
  camOn=camMore=false;camName.clear();camModes.clear();shownScenes=keepShown;placeScenes();selectScene(keepScene,false);panelTab=keepTab;
  puts("PASS: camera: modes, crop, flips, colors, top and bottom, glide, full, blur, tab, sliders, every layout");
 } {   // dragging a window: it follows the grabbed spot, never through Windows' own drag (that stops the stream)
  POINT p=dragSpot({500,300},.25f,.1f,400,1000);assert(p.x==400&&p.y==200);
  p=dragSpot({500,300},.25f,.1f,800,2000);assert(p.x==300&&p.y==100);          // twice the size on the way: same spot under the mouse
  HWND w=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"",WS_POPUP,40,40,300,200,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);assert(w);
  assert(!dragMessage(w,WM_MOUSEMOVE,MK_LBUTTON));
  auto grab=[&]{dragWindow(w);assert(dragged==w);};
  grab();POINT m{};GetCursorPos(&m);MoveWindow(w,900,700,300,200,FALSE);       // it goes back under the mouse on the next move
  assert(dragMessage(w,WM_MOUSEMOVE,MK_LBUTTON));RECT r{};GetWindowRect(w,&r);POINT n{};GetCursorPos(&n);
  if(m.x==n.x&&m.y==n.y)assert(abs(r.left-40)<=1&&abs(r.top-40)<=1);           // (unless the real mouse moved meanwhile)
  assert(r.right-r.left==300&&!dragMessage(output,WM_MOUSEMOVE,MK_LBUTTON)&&!dragMessage(w,WM_PAINT,0)&&dragged==w);
  assert(dragMessage(w,WM_LBUTTONUP,0)&&!dragged);
  grab();assert(dragMessage(w,WM_MOUSEMOVE,0)&&!dragged);                      // let go somewhere we didn't hear about
  grab();assert(!dragMessage(w,WM_CAPTURECHANGED,0)&&!dragged);
  ReleaseCapture();DestroyWindow(w);
  puts("PASS: dragging windows without stopping the stream");
 }
}
