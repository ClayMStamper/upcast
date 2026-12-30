// Pixel art for the platforms and objects characters play on (props.h), drawn by code at the
// characters' own pixel size, so there are no image files and any width works.
// Part of Upcast; included in order by Portrait.cpp (one build unit).
#pragma once
// line: how many rows down from the top of the art characters stand (platforms), or the ground is (objects).
struct PropArt{int w=0,h=0,line=0;std::vector<uint32_t> px;};
namespace prop_art{
    struct Canvas{
        PropArt a;
        Canvas(int w,int h,int line){a.w=w;a.h=h;a.line=line;a.px.assign(size_t(w)*h,0);}
        bool in(int x,int y)const{return x>=0&&y>=0&&x<a.w&&y<a.h;}
        uint32_t get(int x,int y)const{return in(x,y)?a.px[size_t(y)*a.w+x]:0;}
        // Never inlined: the optimizer (MSVC 2022, /O2) dropped some of grass()'s writes when it was.
        __declspec(noinline) void set(int x,int y,uint32_t rgb){if(in(x,y))a.px[size_t(y)*a.w+x]=0xff000000|rgb;}
        void box(int l,int t,int r,int b,uint32_t rgb){for(int y=t;y<b;y++)for(int x=l;x<r;x++)set(x,y,rgb);}
        void oval(float cx,float cy,float rx,float ry,uint32_t rgb){
            for(int y=int(cy-ry)-1;y<=cy+ry+1;y++)for(int x=int(cx-rx)-1;x<=cx+rx+1;x++){
                float dx=(x+.5f-cx)/rx,dy=(y+.5f-cy)/ry;if(dx*dx+dy*dy<=1)set(x,y,rgb);
            }
        }
        // A dark line around everything drawn so far, like the characters have.
        void outline(uint32_t rgb){
            auto was=a.px;auto solid=[&](int x,int y){return in(x,y)&&was[size_t(y)*a.w+x];};
            for(int y=0;y<a.h;y++)for(int x=0;x<a.w;x++)
                if(!solid(x,y)&&(solid(x-1,y)||solid(x+1,y)||solid(x,y-1)||solid(x,y+1)))set(x,y,rgb);
        }
    };
    uint32_t noise(int x,int y,int s){uint32_t h=uint32_t(x)*374761393u+uint32_t(y)*668265263u+uint32_t(s)*2246822519u;h=(h^(h>>13))*1274126177u;return h^(h>>16);}
    uint32_t shade(uint32_t c,float f){
        auto part=[&](int s){return uint32_t(std::clamp(int(((c>>s)&255)*f),0,255))<<s;};
        return part(16)|part(8)|part(0);
    }
    // The Be right back platform: two rows of stone bricks under a lighter lip.
    PropArt bricks(int w){
        Canvas c(w+2,23,1);
        c.box(1,1,w+1,22,0x24262b);                                  // mortar
        for(int row=0,n=0;row<2;row++){
            int y=5+row*8;
            for(int x=1-(row?10:0);x<w+1;x+=20,n++){
                int l=std::max(1,x+(x>1)),r=std::min(w+1,x+20);
                if(r-l<2)continue;
                uint32_t base=shade(0x565a64,.88f+.24f*(noise(n,row,3)%100)/100.f);
                c.box(l,y,r,y+7,base);
                c.box(l,y,r,y+1,shade(base,1.25f));                  // the top edge catches the light
                c.box(l,y+6,r,y+7,shade(base,.7f));
                if(noise(n,row,9)%3==0)c.box(l+4+noise(n,row,5)%6,y+3,l+7+noise(n,row,5)%6,y+4,shade(base,.8f));   // a chip
            }
        }
        c.box(1,1,w+1,4,0x858a96);c.box(1,1,w+1,2,0xb4b9c4);c.box(1,4,w+1,5,0x3a3d45);
        c.outline(0x121317);
        return c.a;
    }
    // A floating piece of meadow: tufts and flowers on top, earth tapering away underneath.
    PropArt grass(int w){
        const int line=6;Canvas c(w+2,line+27,line);
        // How deep the earth goes under each column.
        std::vector<int> depth(w+1,0);
        for(int x=1;x<=w;x++){
            long long side=std::abs(2*x-1-w),full=(long long)w*w*w,left=full-side*side*side;
            depth[x]=6+int(17*sqrt(double(left)/double(full)))-int(noise(x/3,0,1)%3u);
        }
        for(int x=1;x<=w;x++){
            const int deep=depth[x];
            for(int d=0;d<deep;d++){
                uint32_t col=d<deep*.55f?0x8a5a3a:0x6b4430;
                uint32_t n=noise(x/2,d/2,2);
                if(n%11==0)col=shade(col,1.22f);else if(n%9==0)col=shade(col,.8f);
                if(d>8&&n%37==0)col=0x9a948c;                         // a stone
                c.set(x,line+d,col);
            }
            int hang=4+int(noise(x/2,7,4)%4);                         // the grass hangs over the edge, unevenly
            for(int d=0;d<hang&&d<deep;d++)c.set(x,line+d,d==0?0x9be15d:d==hang-1?0x3f8f3a:d<2?0x7ccb4a:0x5fb443);
            uint32_t t=noise(x,3,5);
            if(t%4==0){int up=1+t/7%3;for(int i=1;i<=up;i++)c.set(x,line-i,i==up?0x9be15d:0x5fb443);}   // blades
        }
        for(int x=9;x<w-6;x+=19+noise(x,1,6)%12){                     // flowers
            uint32_t petal=std::array<uint32_t,4>{0xffffff,0xffd34d,0xff8fb3,0xb9a5ff}[noise(x,2,7)%4];
            c.set(x,line-1,0x3f8f3a);c.set(x,line-2,0x3f8f3a);
            c.set(x-1,line-3,petal);c.set(x+1,line-3,petal);c.set(x,line-4,petal);c.set(x,line-3,petal==0xffd34d?0xffffff:0xffc83a);
        }
        c.outline(0x1f2a16);
        return c.a;
    }
    // A cloud, flat enough on top to stand in up to the ankles.
    PropArt cloud(int w){
        const int h=34,line=9;Canvas c(w+2,h,line);
        std::vector<std::array<float,3>> puffs;
        int count=std::max(3,w/20);
        for(int i=0;i<count;i++){
            float u=(i+.5f)/count,mid=1-fabsf(u*2-1);
            float r=7.5f+4.5f*mid+noise(i,w,3)%3;
            puffs.push_back({1+r+(w-2*r)*u,line+7.5f-1.5f*mid,r});
        }
        auto fill=[&](float dx,float dy,float grow,uint32_t col){for(auto& p:puffs)c.oval(p[0]+dx,p[1]+dy,p[2]+grow,p[2]+grow-1,col);};
        fill(0,3,0,0x9fb4d8);c.box(16,line+8,w-14,line+17,0x9fb4d8);     // the shaded underside
        fill(0,1,0,0xc7d6ee);c.box(15,line+6,w-13,line+14,0xc7d6ee);
        fill(0,-1,-1,0xeaf1fb);c.box(15,line+3,w-13,line+10,0xeaf1fb);
        fill(-1,-3,-3.5f,0xffffff);                                     // lit from the top left
        c.outline(0x7d93bb);
        return c.a;
    }
    // A light-up floor seen slightly from above. beat 0-3: which tiles glow.
    PropArt dance(int w,int beat){
        Canvas c(w+2,20,5);
        static const uint32_t lights[]={0xff4f8b,0x4fd8ff,0xffd34d,0x8f6bff,0x5ff0a8};
        int tiles=std::max(4,w/15);
        c.box(1,1,w+1,12,0x1a1b24);
        for(int row=0;row<2;row++)for(int i=0;i<tiles;i++){
            int l=1+i*w/tiles,r=1+(i+1)*w/tiles,t=row?7:2,b=row?12:6;
            bool on=(i+row*2+beat)%3!=0;
            uint32_t col=shade(lights[(i*2+row+beat)%5],on?1.f:.38f);
            c.box(l+(i>0),t,r,b,col);
            if(on)c.box(l+(i>0)+1,t,r-1,t+1,shade(col,1.35f));
        }
        c.box(1,1,w+1,2,0x9aa0b4);c.box(1,12,w+1,13,0x6d7286);          // the metal rim
        c.box(1,13,w+1,19,0x2b2d3b);c.box(1,18,w+1,19,0x1b1c26);
        for(int x=4;x<w-1;x+=6)c.box(x,15,x+3,17,(x/6+beat)%2?0xff4f8b:0x5a2440);   // bulbs along the front
        c.outline(0x0d0e13);
        return c.a;
    }
    // press 0-2: how far the mat is pushed down.
    PropArt trampoline(int press){
        Canvas c(58,24,23);
        for(int x:{8,47}){c.box(x,10,x+3,23,0x8d94a3);c.box(x,10,x+1,23,0xc4cad6);}      // legs
        for(int x:{20,35}){c.box(x,12,x+3,21,0x6b7180);c.box(x,12,x+1,21,0x9aa1b0);}
        c.oval(29,8,27,7,0x2563b8);c.oval(29,7,27,6.5f,0x3f8cf0);c.oval(29,6.4f,26,5.6f,0x68aaff);   // the padded ring
        c.oval(29,7,21,4.4f,0x11131a);c.oval(29,7.4f,20,3.8f,0x262a36);
        if(press)c.oval(29,7.5f+press,14,2.f+press*.7f,0x0c0d12);
        else for(int x=17;x<41;x+=4)c.set(x,6,0x3a4050);
        for(int i=0;i<9;i++){float t=.35f+i*.305f;c.set(int(29-23.5f*cosf(t)),int(7+5.f*sinf(t)),0xdfe5f0);}   // springs
        c.outline(0x10131c);
        return c.a;
    }
    PropArt bench(){
        Canvas c(70,29,28);
        auto plank=[&](int l,int t,int r,int b,uint32_t col){
            c.box(l,t,r,b,col);c.box(l,t,r,t+1,shade(col,1.25f));c.box(l,b-1,r,b,shade(col,.72f));
            for(int x=l+3;x<r-6;x+=9+noise(x,t,1)%7)c.box(x,t+1+noise(x,t,2)%std::max(1,b-t-2),x+4,t+2+noise(x,t,2)%std::max(1,b-t-2),shade(col,.88f));   // grain
        };
        for(int x:{8,59}){c.box(x,2,x+3,28,0x4b505c);c.box(x,2,x+1,28,0x727887);}         // iron frame
        plank(2,3,68,8,0xb5763f);plank(2,10,68,15,0xa96b38);                              // the back
        c.box(4,17,66,18,0x3a2416);
        plank(1,16,69,19,0xc98a4e);plank(1,19,69,22,0x96602f);                            // the seat, and its front edge
        for(int x:{6,61}){c.box(x,22,x+3,28,0x5a606e);c.box(x,22,x+1,28,0x848b9b);}
        for(int x:{9,60}){c.set(x,5,0xd9dee8);c.set(x,12,0xd9dee8);}                      // bolts
        c.outline(0x22150d);
        return c.a;
    }
    // Six frames of flame over crossed logs and a ring of stones.
    PropArt fire(int frame){
        Canvas c(40,42,41);
        float t=frame/6.f*6.2832f;
        auto flame=[&](float width,float height,uint32_t col,float sway){
            for(int y=0;y<height;y++){
                float u=y/height,half=width*sqrtf(std::max(0.f,1-u))*(1-.35f*u)*(1+.12f*sinf(t*2+u*7));
                float mid=20+sway*u*u*4*sinf(t+u*3)+u*1.5f*sinf(t*2+1);
                for(int x=int(roundf(mid-half));x<int(roundf(mid+half));x++)c.set(x,33-y,col);
            }
        };
        flame(10,27+2*sinf(t),0xe8431f,1);flame(8,21+2*sinf(t+1),0xff7a1f,1);
        flame(5.6f,15+2*sinf(t+2),0xffb52e,.8f);flame(3.2f,9+1.5f*sinf(t+3),0xfff0a0,.6f);
        for(int i=0;i<2;i++){                                                              // loose tongues
            int y=6+(frame*3+i*9)%12,x=20+(i?5:-6)+int(2*sinf(t+i*2));
            c.box(x,y,x+2,y+2,i?0xffb52e:0xff7a1f);
        }
        auto log=[&](bool flip){
            for(int i=0;i<24;i++){
                int x=flip?31-i:8+i,y=37-i/4;
                c.set(x,y-1,0x9a6238);c.set(x,y,0x7a4a2a);c.set(x,y+1,0x5c361e);c.set(x,y+2,0x45270f);
            }
            int e=flip?31:7;c.box(e,36,e+2,39,0xd8a56a);
        };
        log(false);log(true);
        for(int i=0;i<7;i++){float x=5+i*5.f;c.oval(x,39,3.2f,2.4f,i%2?0x7d828e:0x676c78);c.set(int(x)-1,37,0xb0b5c0);}
        c.outline(0x1d1210);
        return c.a;
    }
    // open 0 closed, 1 opening, 2 open with gold showing.
    PropArt chest(int open){
        Canvas c(38,36,35);
        const uint32_t wood=0x9a5b2c,dark=0x6e3d1b,gold=0xf2b632,bright=0xffe08a;
        auto band=[&](int t,int b){for(int x:{3,32}){c.box(x,t,x+3,b,gold);c.box(x,t,x+1,b,bright);}};
        if(open){
            int top=open==1?8:3,h=open==1?9:12;                                            // the lid, tipped back
            c.box(2,top,36,top+h,dark);c.box(3,top+1,35,top+h-1,shade(dark,.75f));c.box(2,top,36,top+2,gold);c.box(2,top,36,top+1,bright);band(top,top+h);
            c.box(2,16,36,22,0x2a1608);
            for(int i=0;i<(open==2?16:9);i++){                                             // the gold
                float x=6+(i*11)%27,y=open==2?14.f+noise(i,1,8)%4:17.f+noise(i,1,8)%2;
                c.oval(x,y,2.8f,2.2f,gold);c.set(int(x)-1,int(y)-1,bright);
            }
            if(open==2){c.box(17,11,20,14,0x4fd8ff);c.set(17,11,0xd8f7ff);c.box(27,12,29,14,0xff4f6d);}
        }else{
            for(int y=0;y<11;y++){int in=y<2?2-y:0;c.box(2+in,9+y,36-in,10+y,y<2?shade(wood,1.3f):y%4==3?dark:wood);}
            band(9,20);
        }
        c.box(2,20,36,35,wood);
        for(int y:{24,29})c.box(2,y,36,y+1,dark);
        c.box(2,20,36,22,gold);c.box(2,20,36,21,bright);c.box(2,33,36,35,shade(gold,.8f));band(20,35);
        c.box(16,open?21:18,22,open?27:25,gold);c.box(16,open?21:18,22,open?22:19,bright);c.box(18,open?23:21,20,open?26:24,0x2a1608);   // the lock
        c.outline(0x23120a);
        return c.a;
    }
}
