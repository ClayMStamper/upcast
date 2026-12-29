// Platforms and objects for the characters (Viewers page > Platforms): put them anywhere on the
// stream and the characters use them. Platforms float where they're put; objects rest on whatever
// is under them (a platform or the floor) and ride along when it moves.
//   Bricks, Grass    something to climb and stand on
//   Cloud            drifts from side to side, and sinks a little under whoever lands on it
//   Dance floor      anyone on it dances
//   Trampoline       bounces, with a flip now and then
//   Bench            seats two
//   Campfire         characters sit around it
//   Chest            opens for whoever walks up to it, then needs a while to fill up again
// The rules (props* on plain values) are tested in zoomcheck.cpp. The art is in props-art.h.
// Part of Upcast; included in order by Portrait.cpp (one build unit), after crowd.h.
#pragma once
enum PropKind{PBricks,PGrass,PCloud,PDance,PTrampoline,PBench,PFire,PChest,propKinds};
const wchar_t* const propNames[]={L"Bricks",L"Grass",L"Cloud",L"Dance floor",L"Trampoline",L"Bench",L"Campfire",L"Chest"};
constexpr int propsMost=12,propsShelf=1000;   // most pieces at once; a piece's surface key is propsShelf+id
bool propFloats(int kind){return kind<=PDance;}
bool propWidens(int kind){return kind<=PDance;}      // comes in three widths
struct Prop{
    int id=0,kind=0,size=1;      // size: 0 small, 1 medium, 2 large (platforms)
    float x=.5f,y=.5f;           // its middle, and the line characters stand on (platforms) or its foot (objects), as shares of the frame
    // Live only:
    int on=-1;                   // objects: the platform they rest on, 0 the floor, -1 falling
    float vy=0,press=0;          // press: just landed on, 1 down to 0
    ULONGLONG openUntil=0,readyAt=0,litAt=0;
};
std::vector<Prop> props;
bool propsOn=true;
int propSel=0,propHeld=0,propNext=1;float propGrabX=0,propGrabY=0;bool propMoved=false;
std::vector<std::vector<Prop>> propsBack;   // for Undo
void restartLive();void updatePanel();void changed();void panelToast(const std::wstring& text,ULONGLONG ms,bool warn);

// ---- Saving: "kind,size,x,y;..." with x and y in ten-thousandths of the frame.
std::wstring propsText(const std::vector<Prop>& list){
    std::wstring t;
    for(auto& p:list)t+=std::to_wstring(p.kind)+L","+std::to_wstring(p.size)+L","+std::to_wstring(lroundf(p.x*10000))+L","+std::to_wstring(lroundf(p.y*10000))+L";";
    return t;
}
std::vector<Prop> propsParse(const std::wstring& text){
    std::vector<Prop> list;size_t a=0;
    while(a<text.size()&&list.size()<propsMost){
        size_t e=text.find(L';',a);if(e==std::wstring::npos)e=text.size();
        int kind=-1,size=-1,x=-1,y=-1;
        if(swscanf(text.substr(a,e-a).c_str(),L"%d,%d,%d,%d",&kind,&size,&x,&y)==4&&kind>=0&&kind<propKinds&&size>=0&&size<=2&&x>=0&&x<=10000&&y>=0&&y<=10000){
            Prop p;p.id=propNext++;p.kind=kind;p.size=size;p.x=x/10000.f;p.y=y/10000.f;list.push_back(p);
        }
        a=e+1;
    }
    return list;
}
void propsLoad(const std::wstring& file){
    wchar_t t[1024]{};GetPrivateProfileStringW(L"Layout",L"Platforms",L"",t,1024,file.c_str());
    props=propsParse(t);propsOn=GetPrivateProfileIntW(L"Layout",L"PlatformsOn",1,file.c_str())!=0;
}
void propsSave(const std::wstring& file){
    WritePrivateProfileStringW(L"Layout",L"Platforms",propsText(props).c_str(),file.c_str());
    WritePrivateProfileStringW(L"Layout",L"PlatformsOn",propsOn?L"1":L"0",file.c_str());
}

// ---- Art and geometry
int propWide(int kind,int size){
    static const int bricks[]={80,120,180,56},grass[]={80,130,190,56},cloud[]={80,120,170,56},dance[]={75,120,180,56};   // the last: a short one for the panel
    return kind==PBricks?bricks[size]:kind==PGrass?grass[size]:kind==PCloud?cloud[size]:kind==PDance?dance[size]:0;
}
const PropArt& propArt(int kind,int size,int frame){
    static std::map<int,PropArt> made;
    int key=kind*100+(propWidens(kind)?size:0)*10+frame;
    auto it=made.find(key);if(it!=made.end())return it->second;
    using namespace prop_art;int w=propWide(kind,size);
    return made[key]=kind==PBricks?bricks(w):kind==PGrass?grass(w):kind==PCloud?cloud(w):kind==PDance?dance(w,frame):
        kind==PTrampoline?trampoline(frame):kind==PBench?bench():kind==PFire?fire(frame):chest(frame);
}
int propFrame(const Prop& p,ULONGLONG now){
    switch(p.kind){
    case PDance:return int(now/480)%4;
    case PTrampoline:return p.press>.66f?2:p.press>.2f?1:0;
    case PFire:return int(now/95+p.id*2)%6;
    case PChest:return now<p.openUntil?(p.openUntil-now>3350||p.openUntil-now<180?1:2):0;
    default:return 0;
    }
}
float propsFloor(){return float(H-camLow())-roundf(6*fxk());}
// How far a cloud has drifted from its place, in stream pixels.
float propDrift(const Prop& p,ULONGLONG now){return p.kind==PCloud&&p.id!=propHeld?sinf(now%14000/14000.f*6.28319f+p.id)*34*crowdScale():0;}
struct PropBox{float left,top,right,bottom,line,middle;};   // the art on stream; line: where characters stand, or its foot
PropBox propBox(const Prop& p,ULONGLONG now,bool still=false){
    auto& a=propArt(p.kind,p.size,0);float sc=crowdScale(),w=a.w*sc,h=a.h*sc,in=safeLeft();
    float room=std::max(0.f,W-2*in-w),mid=p.x*W;
    if(!still)mid+=propDrift(p,now);
    mid=std::clamp(mid,in+w/2,in+w/2+room);
    float floor=propsFloor(),line=p.y*H;
    line=propFloats(p.kind)?std::clamp(line,std::min(60*sc,floor),std::max(60*sc,floor-(a.h-a.line)*sc)):std::min(line,floor);
    if(p.kind==PCloud)line+=p.press*4*sc;
    float left=roundf(mid-w/2),top=roundf(line-a.line*sc);
    return {left,top,left+w,top+h,roundf(line),mid};
}
Prop* propById(int id){for(auto& p:props)if(p.id==id)return &p;return nullptr;}
bool propsShown(){return propsOn&&viewersOn&&!props.empty()&&status!=breakText;}   // Be right back has platforms of its own
// Where a character's feet can be on it. A trampoline's mat is up on its legs.
bool propSurface(const Prop& p,ULONGLONG now,Ledge& out){
    if(!propFloats(p.kind)&&p.kind!=PTrampoline)return false;
    auto b=propBox(p,now);float sc=crowdScale(),in=(p.kind==PCloud?15:p.kind==PTrampoline?9:7)*sc;
    float top=p.kind==PTrampoline?b.top+8*sc:b.line;
    out={b.left+in,b.right-in,roundf(top),false,propsShelf+p.id};
    return true;
}
void propsLedges(std::vector<Ledge>& out){
    if(!propsShown())return;
    ULONGLONG now=nowMs();Ledge l;
    for(auto& p:props)if(propSurface(p,now,l))out.push_back(l);
}

// ---- Objects fall until something holds them
void propsSettle(float dt){
    ULONGLONG now=nowMs();float k=fxk(),floor=propsFloor();
    static std::map<int,D2D1_POINT_2F> was;   // where each platform was last time, to carry what's on it
    for(auto& p:props){
        p.press=std::max(0.f,p.press-dt*(p.kind==PCloud?1.6f:4.f));
        if(propFloats(p.kind)||p.id==propHeld)continue;
        if(p.on>0){
            Prop* q=propById(p.on);
            if(!q||!propFloats(q->kind))p.on=-1;
            else{
                auto b=propBox(*q,now);auto last=was.find(q->id);
                if(last!=was.end())p.x+=(b.middle-last->second.x)/W;
                p.y=b.line/H;p.vy=0;
                float mid=propBox(p,now).middle;
                if(mid<b.left||mid>b.right)p.on=-1;
                continue;
            }
        }
        if(p.on==0){p.y=floor/H;p.vy=0;continue;}
        float y=p.y*H,mid=propBox(p,now).middle,rest=floor;int on=0;
        for(auto& q:props)if(propFloats(q.kind)&&q.id!=p.id){
            auto b=propBox(q,now);
            if(mid>=b.left&&mid<=b.right&&b.line>=y-3*k&&b.line<rest){rest=b.line;on=q.id;}
        }
        p.vy=std::min(p.vy+2600*k*dt,2400*k);y+=p.vy*dt;
        if(y>=rest){y=rest;p.vy=0;p.on=on;}
        p.y=y/H;
    }
    was.clear();
    for(auto& p:props)if(propFloats(p.kind)){auto b=propBox(p,now);was[p.id]={b.middle,b.line};}
}

// ---- Characters: getting onto things, and what they do there
int propUsers(int id,const Walker* but=nullptr){int n=0;for(auto& w:crowd)n+=&w!=but&&!w.leaving&&(w.perch==id||w.goal==id);return n;}
int propRoom(int kind){return kind==PBench||kind==PFire?2:1;}
// Where the next one to come sits (bench, campfire) or walks to.
float propSpot(const Prop& p,const Walker& w,ULONGLONG now){
    float sc=crowdScale(),mid=propBox(p,now).middle;
    float off=p.kind==PBench?15:p.kind==PFire?33:p.kind==PChest?26:0;
    float side=w.x<mid?-1.f:1.f;
    if(p.kind==PBench||p.kind==PFire)for(auto& o:crowd)
        if(&o!=&w&&(o.perch==p.id||o.goal==p.id)&&((o.perch?o.x:o.goalX)-mid)*side>0)side=-side;   // taken: the other side
    return mid+side*off*sc;
}
// Whether a jump from (x,y) can land on this surface, in stream pixels.
bool propsReach(float x,float y,const Ledge& to,float sc){
    float dx=x<to.left?to.left-x:x>to.right?x-to.right:0,up=y-to.top;
    return dx<=190*sc&&up<=230*sc&&up>=-420*sc;
}
void propsLeap(Walker& w,int id,float share){
    ULONGLONG now=nowMs();Prop* p=propById(id);Ledge l;
    if(!p||!propSurface(*p,now,l))return;
    float k=fxk(),sc=crowdScale();
    w.goal=id;w.goalX=share;w.fromX=w.x;w.fromY=w.y;
    w.toX=l.left+share*(l.right-l.left);w.toY=l.top;
    w.arc=fabsf(w.fromY-w.toY)/2+34*sc;
    w.act=ActLeap;w.actT=0;w.actLen=std::clamp(hypotf(w.toX-w.fromX,w.toY-w.fromY)/(820*k),.5f,.95f);
    w.mode=Falling;w.vx=w.toX>=w.fromX?1.f:-1.f;w.vy=0;w.dir=w.vx<0?-1:1;w.squash=.1f;w.perch=0;
}
// Pressed on landing. Returns true when it sends them up again (the trampoline).
bool propsLanded(Walker& w,int key){
    if(key<propsShelf)return false;
    Prop* p=propById(key-propsShelf);if(!p)return false;
    float k=fxk(),sc=crowdScale(),g=2600*k;ULONGLONG now=nowMs();
    p->press=1;
    if(p->kind==PDance&&!w.act&&!w.leaving){startAct(w,L"dance",L"");w.actLen=roll(4.f,8.f);w.nextPlay=now+ULONGLONG(roll(3000,9000));return false;}
    if(p->kind!=PTrampoline||w.leaving)return false;
    if(w.bounces<=0)w.bounces=4+dice()%4;
    w.bounces--;
    auto b=propBox(*p,now);bool last=w.bounces==0;
    float high=(last?40:roll(62,118))*sc,air=2*sqrtf(2*high/g);
    w.vy=-sqrtf(2*g*high);w.mode=Falling;w.squash=.16f;
    if(last){float side=roll(0,1)<.5f?-1.f:1.f;w.vx=side*(44*sc+side*(b.middle-w.x))/air*1.05f;w.act=ActNone;w.tilt=0;w.nextPlay=now+ULONGLONG(roll(7000,14000));}
    else{
        w.vx=(b.middle+roll(-9,9)*sc-w.x)/air;
        if(high>84*sc&&roll(0,1)<.5f){w.act=ActFlip;w.actT=0;w.actLen=air;}else{w.act=ActAir;w.tilt=0;}
    }
    w.dir=w.vx<0?-1:1;
    return true;
}
// One step of a jump onto a piece: it follows the piece when that moves.
void propsLeapStep(Walker& w,float dt){
    ULONGLONG now=nowMs();Prop* p=propsShown()?propById(w.goal):nullptr;Ledge l;
    float before=w.x;
    if(!p||!propSurface(*p,now,l)){w.act=ActNone;w.goal=0;w.vx=0;w.vy=0;return;}   // it's gone: just fall
    w.toX=l.left+w.goalX*(l.right-l.left);w.toY=l.top;
    float u=std::min(1.f,w.actT/w.actLen);
    w.x=w.fromX+(w.toX-w.fromX)*u;w.y=w.fromY+(w.toY-w.fromY)*u-4*u*(1-u)*w.arc;
    if(fabsf(w.x-before)>.01f)w.vx=w.x<before?-1.f:1.f;
    w.anim+=dt*14;
    if(u<1)return;
    w.x=w.toX;w.y=w.toY;w.vx=w.vy=0;w.mode=Standing;w.act=ActNone;w.goal=0;w.squash=.12f;w.timer=roll(.5f,1.6f);
    if(p->kind!=PTrampoline&&!w.queued.empty()){auto c=w.queued,a=w.queuedArg;w.queued.clear();w.queuedArg.clear();startAct(w,c,a);}
    propsLanded(w,l.key);
}
// Something to do next, instead of just wandering. Returns true when they've set off.
bool propsPlan(Walker& w){
    ULONGLONG now=nowMs();
    w.goal=0;
    if(!propsShown()||w.act||w.leaving||w.dropping||now<w.nextPlay)return false;
    w.nextPlay=now+ULONGLONG(roll(1500,5000));
    if(roll(0,1)<.3f)return false;
    float sc=crowdScale();int here=w.onKey>=propsShelf?w.onKey-propsShelf:w.onKey;   // the piece they're on, or 0 the floor
    bool floor=w.onKey==0;
    struct Want{int id;float weight;int how;};std::vector<Want> wants;   // how: 0 walk to it, 1 jump onto it, 2 dance here
    auto jump=[&](const Prop& p,float weight){Ledge l;if(propSurface(p,now,l)&&propsReach(w.x,w.y,l,sc))wants.push_back({p.id,weight,1});};
    for(auto& p:props){
        if(propFloats(p.kind)){
            if(w.onKey>=propsShelf&&here==p.id){if(p.kind==PDance)wants.push_back({p.id,3,2});}
            else jump(p,p.kind==PDance?1.6f:1);
            continue;
        }
        if(p.on<0||p.id==propHeld||propUsers(p.id,&w)>=propRoom(p.kind)||(p.kind==PChest&&now<p.readyAt))continue;
        bool same=p.on==0?floor:w.onKey>=propsShelf&&here==p.on;
        if(same){if(fabsf(propBox(p,now).middle-w.x)<520*sc)wants.push_back({p.id,p.kind==PChest?2.4f:2,0});}
        else if(p.on>0)if(Prop* q=propById(p.on))jump(*q,1);
    }
    float all=0;for(auto& t:wants)all+=t.weight;
    if(all<=0)return false;
    float at=roll(0,all);const Want* pick=&wants.back();
    for(auto& t:wants){if(at<t.weight){pick=&t;break;}at-=t.weight;}
    Prop* p=propById(pick->id);
    if(pick->how==2){startAct(w,L"dance",L"");w.actLen=roll(4.f,8.f);return true;}
    if(pick->how==1){propsLeap(w,p->id,roll(.12f,.88f));return true;}
    w.goalX=propSpot(*p,w,now);w.goal=p->id;
    w.mode=Walking;w.turnAtEdge=true;w.dir=w.goalX<w.x?-1:1;w.timer=fabsf(w.goalX-w.x)/(34*sc)+1.5f;
    return true;
}
// Walked up to it: sit down, hop on or open it. Returns true when they stopped walking.
bool propsWalked(Walker& w){
    if(!w.goal)return false;
    ULONGLONG now=nowMs();Prop* p=propsShown()?propById(w.goal):nullptr;
    if(!p||p->id==propHeld||p->on<0){w.goal=0;return false;}
    if((w.goalX-w.x)*w.dir>0)return false;                       // not there yet
    float sc=crowdScale();
    if(fabsf(w.goalX-w.x)>14*sc||fabsf(propBox(*p,now).line-w.y)>2){w.goal=0;return false;}   // turned around, or it was moved
    w.goal=0;w.mode=Standing;w.nextPlay=now+ULONGLONG(roll(6000,14000));
    if(p->kind==PTrampoline){propsLeap(w,p->id,.5f);return true;}
    w.act=ActNone;
    if(p->kind==PChest){
        if(now<p->readyAt)return true;
        auto b=propBox(*p,now);
        p->openUntil=now+3500;p->readyAt=now+ULONGLONG(roll(24000,40000));
        coinsBurst(b.middle,b.top+12*sc,9);sparks(b.middle,b.top+8*sc,8);
        w.dir=b.middle<w.x?-1:1;startAct(w,L"cheer",L"");return true;
    }
    if(w.cannot&(1u<<ASit)){startAct(w,L"wave",L"");return true;}
    w.x=w.goalX;w.dir=propBox(*p,now).middle<w.x?-1:1;w.perch=p->id;
    startAct(w,L"sit",L"");w.phase=p->kind==PBench?1:2;w.actLen=roll(9.f,20.f);
    return true;
}
// Sitting on something: they get up when it's moved or taken away.
void propsPerch(Walker& w){
    if(!w.perch)return;
    Prop* p=propsShown()?propById(w.perch):nullptr;
    if(w.act!=ActSit||w.mode==Falling){w.perch=0;return;}
    if(!p||p->id==propHeld||fabsf(propBox(*p,nowMs()).line-w.y)>3){w.perch=0;w.act=ActNone;w.phase=0;w.timer=.3f;return;}
    float mid=propBox(*p,nowMs()).middle,off=(p->kind==PBench?15:33)*crowdScale();
    w.x=mid+(w.x<mid?-off:off);
}

// ---- Drawing
struct PropPictures{std::map<const PropArt*,com_ptr<ID2D1Bitmap>> made;};
ID2D1Bitmap* propPicture(PropPictures& keep,ID2D1RenderTarget* on,const PropArt& a){
    auto& b=keep.made[&a];
    if(!b)on->CreateBitmap(D2D1::SizeU(a.w,a.h),a.px.data(),a.w*4,D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),b.put());
    return b.get();
}
PropPictures propsStage;
com_ptr<ID2D1RadialGradientBrush> propsGlow;   // the campfire's light
// Drawn just before the characters, so they stand and sit in front.
void drawProps(){
    static ULONGLONG last=0;ULONGLONG now=nowMs();
    float dt=last?std::clamp((now-last)/1000.f,0.f,.05f):0;last=now;
    if(!propsShown())return;
    propsSettle(dt);
    float sc=crowdScale(),k=fxk();
    // Platforms first, then the objects on them.
    for(int pass=0;pass<2;pass++)for(auto& p:props){
        if(propFloats(p.kind)!=(pass==0))continue;
        auto b=propBox(p,now);auto& a=propArt(p.kind,p.size,propFrame(p,now));
        float w=b.right-b.left;
        if(pass==0&&p.kind!=PCloud){                      // a soft shadow under it
            for(int i=0;i<4;i++){ink->SetColor(D2D1::ColorF(0,.07f));float in=(p.kind==PGrass?w*.16f:2*sc)-i*2*k;
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(b.left+in,b.line+8*sc,b.right-in,b.bottom+(2+i*1.5f)*sc),6*sc,6*sc),ink.get());}
        }else if(pass==1&&p.on>=0){
            for(int i=0;i<3;i++){ink->SetColor(D2D1::ColorF(0,.13f));dc->FillEllipse(D2D1::Ellipse({b.middle,b.line},w*(.5f-i*.04f),(3.4f-i*.7f)*sc),ink.get());}
        }
        if(p.kind==PFire){                                // its light on what's around it
            float flick=1+.05f*sinf(now/70.f+p.id)+.04f*sinf(now/43.f);
            if(!propsGlow){
                const D2D1_GRADIENT_STOP stops[]={{0,D2D1::ColorF(0xff8a2a,.30f)},{.35f,D2D1::ColorF(0xff7a20,.15f)},{.7f,D2D1::ColorF(0xff6a18,.045f)},{1,D2D1::ColorF(0xff6a18,0)}};
                com_ptr<ID2D1GradientStopCollection> list;
                if(SUCCEEDED(static_cast<ID2D1RenderTarget*>(dc.get())->CreateGradientStopCollection(stops,4,list.put())))
                    dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({0,0},{0,0},1,1),list.get(),propsGlow.put());
            }
            if(propsGlow){
                D2D1_ELLIPSE light{{b.middle,b.line-14*sc},84*sc*flick,72*sc*flick};
                propsGlow->SetCenter(light.point);propsGlow->SetRadiusX(light.radiusX);propsGlow->SetRadiusY(light.radiusY);
                dc->FillEllipse(light,propsGlow.get());
            }
            if(now>=p.litAt){p.litAt=now+260+ULONGLONG(roll(0,420));Bit e{BSpark,b.middle+roll(-6,6)*sc,b.line-24*sc,roll(-14,14)*k,-roll(60,130)*k,roll(.7f,1.2f),roll(3,5)*k,0xffa53d};addBit(e);}
        }
        if(auto pic=propPicture(propsStage,dc.get(),a))
            dc->DrawBitmap(pic,D2D1::RectF(b.left,b.top,b.left+a.w*sc,b.top+a.h*sc),1.f,D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
    }
}
// Called from tick(): fire, lights and clouds keep moving with nobody around, at a gentler rate.
void propsTick(){
    if(!propsShown())return;
    static ULONGLONG next=0;ULONGLONG now=nowMs();
    bool lively=propHeld!=0;for(auto& p:props)lively=lively||(!propFloats(p.kind)&&p.on<0);
    if(lively){dirty=true;updatePanel();}
    else if(now>=next){for(auto& p:props)if(p.kind==PCloud||p.kind==PDance||p.kind==PFire||now<p.openUntil){dirty=true;next=now+50;break;}}
}

// ---- Placing them: from the panel, or by dragging on the viewer. Coordinates are stream pixels.
void propsRemember(){propsBack.push_back(props);if(propsBack.size()>30)propsBack.erase(propsBack.begin());}
void propsUndo(){
    if(propsBack.empty())return;
    props=propsBack.back();propsBack.pop_back();propHeld=0;
    for(auto& p:props)if(!propFloats(p.kind))p.on=-1;
    if(!propById(propSel))propSel=0;
    changed();
}
int propAt(float x,float y,bool still=false){
    ULONGLONG now=nowMs();float slack=4*crowdScale();
    for(int pass=1;pass>=0;pass--)for(int i=int(props.size())-1;i>=0;i--){
        auto& p=props[i];if(propFloats(p.kind)!=(pass==0))continue;
        auto b=propBox(p,now,still);
        if(x>=b.left-slack&&x<=b.right+slack&&y>=b.top-slack&&y<=b.bottom+slack)return p.id;
    }
    return 0;
}
bool propOver(float x,float y){return propsShown()&&propAt(x,y);}
bool propGrab(float x,float y,bool still=false){
    if(!still&&!propsShown())return false;
    int id=propAt(x,y,still);
    if(id!=propSel){propSel=id;updatePanel();}
    if(!id)return false;
    auto b=propBox(*propById(id),nowMs(),still);
    propsRemember();propHeld=id;propMoved=false;propGrabX=b.middle-x;propGrabY=b.line-y;dirty=true;
    return true;
}
void propDrag(float x,float y){
    Prop* p=propById(propHeld);if(!p)return;
    auto b=propBox(*p,nowMs(),true);float half=(b.right-b.left)/2,in=safeLeft(),sc=crowdScale();
    float nx=std::clamp(x+propGrabX,in+half,std::max(in+half,W-in-half))/W,ny=std::clamp(y+propGrabY,60*sc,propsFloor())/H;
    if(!propMoved&&fabsf(nx-p->x)*W<3&&fabsf(ny-p->y)*H<3)return;   // a click, not a drag
    propMoved=true;p->x=nx;p->y=ny;p->on=-1;p->vy=0;dirty=true;updatePanel();
}
void propRelease(){
    if(!propHeld)return;
    if(!propMoved&&!propsBack.empty())propsBack.pop_back();
    propHeld=0;changed();
}
// A free spot for a new piece: platforms like steps up from the floor, objects along the floor.
D2D1_POINT_2F propsFreeSpot(int kind,int size){
    ULONGLONG now=nowMs();float floor=propsFloor(),sc=crowdScale(),in=safeLeft(),w=propArt(kind,size,0).w*sc;
    D2D1_POINT_2F best{W/2.f,floor};float most=-1e9f;
    for(int row=0;row<(propFloats(kind)?4:1);row++)for(int col=0;col<7;col++){
        float x=in+w/2+(W-2*in-w)*(col+.5f)/7,y=propFloats(kind)?floor-(95+row*88)*sc:floor,clear=1e9f;
        if(y<120*sc)continue;
        for(auto& p:props){
            auto b=propBox(p,now,true);
            float gapX=std::max(b.left-(x+w/2),(x-w/2)-b.right),gapY=std::max(b.top-y,y-b.bottom)-(propFloats(kind)?40*sc:0);
            clear=std::min(clear,std::max(gapX,gapY));
        }
        float score=std::min(clear,30*sc)-row*4*sc-fabsf(x-W/2.f)*.02f;   // clear of the others, then low, then central
        if(score>most){most=score;best={x,y};}
    }
    return best;
}
void propsWake(){if(!viewersOn){viewersOn=true;restartLive();}propsOn=true;}
void propAdd(int kind){
    if(props.size()>=propsMost){panelToast(L"That's the most pieces at once ("+std::to_wstring(propsMost)+L")",3500,true);return;}
    propsWake();propsRemember();
    Prop p;p.id=propNext++;p.kind=kind;p.size=propWidens(kind)?1:0;
    auto at=propsFreeSpot(kind,p.size);p.x=at.x/W;p.y=at.y/H-(propFloats(kind)?0:.06f);   // objects drop in
    props.push_back(p);propSel=p.id;changed();
}
void propRemove(int id){
    propsRemember();
    props.erase(std::remove_if(props.begin(),props.end(),[&](const Prop& p){return p.id==id;}),props.end());
    propSel=0;changed();
}
void propResize(int size){Prop* p=propById(propSel);if(p&&propWidens(p->kind)&&p->size!=size){propsRemember();propById(propSel)->size=size;changed();}}
void propsClear(){if(props.empty())return;propsRemember();props.clear();propSel=0;changed();}
// Ready-made scenes, laid out over the height above the floor (the camera may have the bottom).
void propsScene(int which){
    struct At{int kind,size;float x,up;};   // up: how high over the floor, in art pixels
    static const std::vector<At> park{{PGrass,2,.30f,128},{PCloud,1,.72f,218},{PBench,0,.72f,0},{PFire,0,.24f,0},{PChest,0,.30f,128}},
        playground{{PBricks,1,.20f,105},{PDance,1,.72f,150},{PBricks,0,.30f,232},{PTrampoline,0,.50f,0},{PChest,0,.30f,232}};
    propsWake();propsRemember();props.clear();propSel=0;
    float floor=propsFloor(),sc=crowdScale(),k=std::min(1.f,(floor-120*sc)/(250*sc));   // squeezed into a short frame
    for(auto& a:which?playground:park){
        Prop p;p.id=propNext++;p.kind=a.kind;p.size=a.size;p.x=a.x;
        p.y=(floor-a.up*sc*std::max(.4f,k)-(propFloats(a.kind)?0:3*sc))/H;props.push_back(p);
    }
    changed();
}
